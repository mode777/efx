# Design

## Context

See `proposal.md` — Why. The pieces this design builds on already exist:

- `efx_render_mesh` in `src/render/render_records.c` records one
  `EFX_RECORD_MESH` per draw, after record-time frustum culling and the
  feedback guard. The record snapshots the camera, light set, fog, per-surface
  blend/alpha routing, `skinned`, and `depthWrite`.
- `efx_render_runs` and `efx_render_billboard_runs` are the existing
  playback-plan precedent: the render module owns adjacency/batching metadata,
  and `src/platform/pipeline.c` consumes it.
- `play_records` in `pipeline.c` already walks records in order, draws
  coalesced quad/billboard runs, and defers alpha-blend mesh surfaces to a
  per-pass transparent sub-pass sorted by record origin.
- Sokol exposes `SG_VERTEXSTEP_PER_INSTANCE`, per-buffer vertex layouts,
  `sg_draw(..., num_instances)`, and `sg_bindings.vertex_buffer_offsets`.
  `SG_MAX_VERTEX_ATTRIBUTES` is 16 on every backend.
- The mesh vertex is 5 attributes: `pos` (3), `normal` (3), `uv0` (2),
  `uv1` (2), `color` (4), 56 bytes interleaved.
- The mesh vertex shader computes `mvp * pos` with a CPU-composed MVP and
  `normal_mat * normal` with a CPU-composed inverse-transpose normal matrix.
  The fragment shader normalizes the normal and applies the `tint` uniform.

The change must keep the script surface untouched and must not change the
display-list record shape, culling, budget, or shadow contracts.

## Goals / Non-Goals

**Goals:**

- Coalesce consecutive compatible mesh records into one instanced draw per
  surface at playback, with no public API change.
- Keep the per-copy model matrix and tint while sharing camera, lights, fog,
  materials, blend routing, `skinned`, `depthWrite`, and target.
- Preserve the existing transparent-pass ordering, skinned-pose behavior,
  culling, budget, and shadow output.
- Make the optimization verifiable without a GPU (run-plan unit tests) and
  visually (golden scenes + the four-target gate).
- Ship a curated showcase that exercises the existing `drawMesh` loop pattern.

**Non-Goals:**

- No new script API, option, resource class, or type-document change.
- No per-instance materials, textures, UVs, blend modes, depth state, or
  animation poses.
- No instanced shadow pass; no instanced transparent pass beyond the existing
  per-record fallback.
- No persistent instance buffer or cross-frame caching.
- No reordering of non-consecutive mesh records.
- No change to the display-list record struct, record budget, or culling.

## Decisions

### D1 — Coalesce existing records; do not add a batch record or public API

The renderer already has one record per draw with all the state needed for
compatibility. Consecutive compatible records can be grouped exactly like
billboard runs. A dedicated batch record (one record plus an instance array)
would save record memory but would require a new record kind, an instance
arena, and new plumbing through culling, transparency, budget, shadows, and
tests. Those savings are not needed for this change, and the public API can be
added later on top of the same playback mechanism if scripts ever need one.

*Rejected:* `drawMeshInstances`/`drawMeshInstanced` public batch API for this
change — useful ergonomics, but not required for the renderer win and it would
add a script surface, type document, error catalog, and two binding
implementations. *Rejected:* a dedicated `EFX_RECORD_MESH_BATCH` and instance
arena — more invasive for a memory optimization the current scenes do not
need. *Rejected:* implicit grouping across non-consecutive records — would
weaken painter's-order and transparent-sort guarantees.

### D2 — The render module owns the run plan

Add an internal `efx_mesh_run { int start; int count; }` and
`efx_render_mesh_runs` to `render.h`/`render_records.c`, alongside the existing
quad and billboard plans. A run contains consecutive `EFX_RECORD_MESH` records
that share:

- the same Mesh handle (generation included);
- the same `target`;
- the same recorded `camera`, `lights`, and `fog` snapshots;
- the same resolved `surface_blend[]` and `surface_alpha[]` arrays;
- the same `skinned` and `depth_write` flags;
- the same frame `blend` fallback.

Per-record `transform` and `color` are deliberately excluded; they become
per-instance data. A run is emitted only for two or more records; a single
record keeps the existing path. The scan stops at any non-mesh record, so
quads, sprites, text, billboards, particles, and target switches break runs.
Records are zero-initialized before their fields are set, so field-by-field or
`memcmp` comparison of the snapshot structs is deterministic.

Putting the plan in the render module keeps it headless-testable and mirrors
the existing `efx_render_runs`/`efx_render_billboard_runs` architecture.

### D3 — Pre-emit instance data once per frame, then play back

The pipeline pre-pass mirrors the existing quad path: build all instance
vertices into a CPU scratch array before the first pass, upload once to an
engine-owned dynamic vertex buffer, then bind per-run slices during playback.
This avoids multiple buffer updates inside passes and gives a deterministic
frame shape.

```
record stream
  ├─ mesh runs (render module) ──► per-run { start, count }
  └─ playback pre-pass
        for each run: VP × model per record ──► instance scratch
        one sg_update_buffer(inst_vbuf, all instances)
        per-run byte offsets

play_records
  └─ mesh run
        bind mesh vbuf + inst_vbuf[offset] + maps
        one sg_draw(0, index_count, run.count) per opaque/mask surface
```

The instance buffer is pipeline-owned: no script handle, no GC finalizer, no
`destroy()`. That is the resource-model answer for this change — it adds no
new unmanaged resource to the script surface. The existing `Mesh` ownership
and display-list lifetime rules are untouched.

### D4 — Per-instance MVP, model, and tint; cofactor normals; flat tint

Each instance carries:

```
struct pipe_mesh_instance {
    float mvp[16];    // CPU: view-projection × record.transform
    float model[16];  // record.transform
    float tint[4];    // record.color
};                    // 36 floats / 144 bytes
```

The instanced vertex shader reconstructs both matrices, computes
`gl_Position = mvp * pos` and `world = model * pos` exactly as the
non-instanced shader does, and derives the normal with the cofactor of
`mat3(model)`:

```
n = cofactor(mat3(model)) * a_normal
```

The cofactor equals `det(M) · inverse-transpose(M)`; the fragment shader
normalizes the normal, so the determinant scale disappears and the direction
matches the CPU normal matrix for non-singular transforms. This keeps the
attribute count at 14 of 16:

```
mesh vertex:  pos(3) + normal(3) + uv0(2) + uv1(2) + color(4) = 5
instance:     mvp (4 × vec4) + model (4 × vec4) + tint (vec4) = 9
                                                               ─────
                                                               14 of 16
```

The per-instance tint is passed as a `flat` varying and multiplied in the
fragment shader (`tint_total = tint * efx_inst_tint`), so both the instanced
and non-instanced paths perform the same tint multiplication at the same
stage. The non-instanced vertex shader writes `efx_inst_tint = (1,1,1,1)`;
multiplication by one is exact, so existing mesh goldens should not shift.

*Rejected:* composing `mvp = VP × model` in the shader from a per-instance
model and a uniform VP — cheaper attributes, but the matrix-multiplication
order changes and risks golden drift. *Rejected:* passing the full normal
matrix as three more attributes without repacking the mesh vertex — 17
attributes, over the 16-attribute limit. *Rejected:* `mat3(model)` normals —
wrong under non-uniform scale. *Rejected:* a second fragment shader just for
the instanced tint — duplicated large shader source; the flat varying is
smaller and exact.

**Fallback if the equivalence gate fails:** pack `uv0` and `uv1` into one
`vec4` attribute in the instanced pipeline's mesh layout (freeing one slot),
then pass the CPU-composed normal matrix as three attributes. That reaches
exactly 16 attributes and reproduces the non-instanced normal math bit-for-bit.
It is a contingency, not the planned path, because it removes all attribute
headroom and adds a per-instance `glm` inverse.

### D5 — Opaque and mask surfaces instance; blend surfaces stay per record

The run's opaque and alpha-mask surfaces take the full rendering path and can
be drawn in one instanced call per surface. Alpha-blend surfaces keep the
existing behavior: each record's blend surfaces are deferred to the pass's
transparent sub-pass and sorted back-to-front by that record's origin. A run
therefore never instanced-draws a blend surface, and the transparent output is
unchanged. A run with only blend surfaces exists in the plan but emits no
instanced draw.

The instanced pipeline carries the same blend and depth-write variants as the
non-instanced mesh pipeline (three blend modes × two depth-write states × two
winding states), so `depthWrite: false` and render-target winding flips keep
working.

### D6 — Skinned runs share the current pose

A skinned record draws the Mesh's current CPU-posed buffer. In a run, that
buffer is uploaded once per pose revision and bound for the whole run; the
per-instance model matrix transforms each copy. All copies of a run therefore
share one pose, matching per-record playback of the same sequence (which also
reads the final pose at playback). Different poses per copy remain out of
scope and would need a per-instance joint palette or GPU skinning.

### D7 — Culling, budget, and shadows stay per record

Record-time frustum culling is untouched: culled draws never create records
and never enter a run. The record budget is charged per record, exactly as
today. `shadow_collect_casters` and `shadow_play` continue to iterate records,
so every copy remains a caster and shadow output is unchanged; the shadow pass
is not instanced in this change.

### D8 — Verification is a golden pair plus headless run-plan tests

Add two deterministic scenes:

- `tests/goldens/mesh_instancing/` — the coalescing scene (a grid of cubes
  from one Mesh, per-copy tints, one camera/light/fog state).
- `tests/goldens/mesh_instancing_reference/` — the same visuals, but each mesh
  draw is separated by a 1×1 fully transparent quad. The quad breaks the run,
  forcing per-record playback; alpha 0 leaves the framebuffer unchanged.

Both scenes compare against the same committed `golden.png` (copy the
llvmpipe-captured image byte-for-byte into both directories). Each scene's
golden test therefore passes only if its own path matches the shared reference;
together they are the equivalence receipt. The web golden job runs both
scenes through the pinned browser and compares them to the same image.

Headless unit tests in `tests/unit/render_tests.c` exercise
`efx_render_mesh_runs`: compatible transform/color-only runs coalesce; camera,
light, fog, mesh, `depthWrite`, `skinned`, blend-routing, and target changes
split; intervening quad/billboard/particle/target records split; culled draws
do not appear; runs of one are not emitted. These run on all four targets
without a GPU.

### D9 — Showcase is a curated, asset-less sample

`gallery/samples/curated/mesh-swarm/main.js` draws at least 256 copies of one
procedural cube mesh in a single consecutive `drawMesh` loop, with per-copy
transforms and tints and no state changes between copies. The camera orbits and
the swarm animates so the density and per-copy variation are visible. It ships
only `main.js` (no asset pack), is listed in the curated manifest, and is
covered by the existing gallery smoke run. It uses only the public `efx` API,
so it is portable to the player as a resource root.

## Risks / Trade-offs

| Risk | Mitigation |
|---|---|
| Cofactor normals differ from the CPU normal matrix by floating-point noise and shift a golden past tolerance. | The MVP, world position, and tint math are exact; only normal-derived lighting can differ. The golden pair is the acceptance gate. If it fails, use the D4 fallback: pack uv0/uv1 and pass the exact normal matrix (16 attributes). |
| The instanced path uses 14 of 16 attributes, leaving little headroom for future mesh attributes. | Documented constraint. Future mesh attributes can use the D4 fallback packing, move instance data to a texture/storage path, or split the pipeline. |
| Instance buffer overflow or growth churn. | The pre-pass knows the exact run-record count before upload and grows the buffer to that size, mirroring `P.vbuf`. No per-run append and no in-pass updates. |
| WebGL2/GLES3 instancing or flat-varying quirks differ from native. | The pinned four-target gate (Linux first, then Windows/macOS) and the web golden comparison are the acceptance gate. `flat` is core GLSL ES 3.00; the fallback is tint in the vertex shader with a white fragment uniform. |
| Existing goldens shift because scenes with consecutive compatible mesh draws now take the instanced path. | The exact-position/tint design plus the equivalence pair. Run the full golden suite on the verification server before dispatching the gate; investigate any drift before re-baselining. |
| Transparent-heavy or skinned-crowd scenes do not gain draw-call reduction. | Documented limitation of this change; output is preserved. Single-surface sorted transparent batches and per-instance poses are separate future changes. |
| Record memory remains N full mesh records. | Acceptable for this scope; a compact batch record is a later optimization if large static scenes need it. |
| A run of two records pays a pipeline switch for a small gain. | Runs start at two, which still removes one draw and shares setup; measure on the gate scenes. Output is unaffected if the threshold is tuned later. |

## Migration Plan

No script migration. Existing `drawMesh` calls keep their signatures, defaults,
errors, and record semantics; coalescing is internal to playback. Existing
scenes that do not contain two compatible consecutive mesh records use the old
path unchanged. Rollback is removing the run plan/pipeline branch and the
instanced shader; there is no stored data or public contract to migrate.

## Open Questions

- Whether any existing golden scene with compatible consecutive mesh draws
  drifts beyond tolerance under the cofactor-normal path; the equivalence pair
  and the full golden suite answer this during apply.
- Whether a two-record run is ever slower than two ordinary draws on a target;
  measurable during apply without changing the approach or the spec.
