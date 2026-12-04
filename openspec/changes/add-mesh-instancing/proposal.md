# Proposal

**Roadmap position:** Post-ladder enhancement of **F3 (3D core)**. It does
not start or reopen a ladder milestone; F3's verification gate has already
passed. The change extends the existing whole-mesh drawing path without
changing the roadmap's milestone order or verification rules.

## Why

EFX games naturally draw the same mesh many times — props, debris, voxels,
crowds, repeated scenery — but every `drawMesh` call becomes its own
display-list record and its own draw call. The geometry, materials, camera,
lights, and fog are often identical; only the model matrix and tint differ.
That leaves two costs on the table: a JS→native call and a full record
snapshot per copy, and one GPU draw submission per copy. The 2D quad and
billboard paths already coalesce consecutive compatible records at playback,
but mesh records are the remaining unbatched path. Sokol exposes per-instance
vertex steps and `sg_draw(..., num_instances)`, so the renderer can close the
gap entirely behind the existing API.

This is the smallest useful version of the idea: no new script API, no new
resource, no per-instance materials or poses. A plain `drawMesh` loop gets
hardware instancing automatically. The showcase sample advertises that
existing pattern, and the verification work proves that coalescing is an
optimization only.

## What Changes

- **Mesh-run detection at playback.** Consecutive `drawMesh` records that
  share the same mesh, camera, lights, fog, resolved per-surface blend and
  alpha routing, `skinned`, `depthWrite`, and render target are grouped into
  one mesh run.
- **Instanced mesh pipeline.** Add an engine-owned instanced vertex shader
  and pipeline variants (blend × depth-write × winding), plus a dynamic
  per-frame instance buffer. Per-copy data is the CPU-composed MVP, the model
  matrix, and the tint; normals are derived from the model matrix in the
  vertex shader.
- **Output-preserving routing.** Opaque and alpha-mask surfaces draw once per
  surface with N instances. Blend surfaces stay in the existing per-record
  deferred transparent pass, so their per-record depth sort is unchanged.
- **Shared pose for skinned runs.** All copies of a skinned mesh use the
  mesh's current CPU-posed vertex buffer once; the per-copy transform is
  applied by the instanced vertex shader.
- **Unchanged record semantics.** Record-time frustum culling, the record
  budget, shadow caster collection, and shadow playback stay per record. There
  is no new script-visible state, option, or resource.
- **Showcase sample.** Add `gallery/samples/curated/mesh-swarm/` — hundreds of
  lit cubes drawn from one mesh in a plain `drawMesh` loop with per-copy
  transforms and tints — plus its curated manifest entry.
- **Verification.** Add a deterministic golden scene and a per-record
  reference scene that compare against the same committed golden, headless
  unit tests for the run plan, and the standard four-target gate.
- **Docs.** Add ADR `docs/decisions/0072-renderer-mesh-playback-instancing.md`
  and index it. No `docs/js-api.md`, `gallery/src/api/efx.d.ts`, or `docs/api/`
  change: the script-facing API is untouched.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `3d-core`: ADD a **Mesh playback instancing** requirement covering the
  coalescing rules, output equivalence, split conditions, transparent and
  skinned behavior, and the rule that culling, budget, shadows, and the
  script API are unchanged.
- `web-gallery`: ADD an **Instanced mesh showcase sample** requirement for the
  `mesh-swarm` curated sample, its one-mesh `drawMesh` loop, manifest entry,
  public-API portability, and gallery smoke coverage.

## Impact

- **Renderer:** `src/render/render.h` and `src/render/render_records.c` gain
  the internal mesh-run plan; `src/platform/pipeline.c` gains the instanced
  pipelines, instance buffer, run playback, and per-instance math;
  `shaders/mesh.glsl` and the committed generated `shaders/mesh.h` gain the
  instanced vertex program.
- **Tests:** `tests/unit/render_tests.c` gains run-plan and split-condition
  cases; `tests/CMakeLists.txt` registers `mesh_instancing` and
  `mesh_instancing_reference` golden scenes; both scene directories and their
  committed images are added.
- **Gallery:** `gallery/samples/curated/mesh-swarm/main.js` and the curated
  `manifest.json` entry; the generated catalog is rebuilt by the existing
  generator. No gallery shell, runner, or type-document change.
- **Docs:** new ADR 0072 plus the `docs/decisions/README.md` index row.
- **Dependencies:** none. Sokol's existing instancing support is used; no new
  vendored library.
- **Compatibility:** no public API, type, error, or lifecycle change. Existing
  scripts and samples keep working; existing goldens are expected to stay
  within tolerance because the coalesced path must reproduce per-record
  playback.

## Non-goals

- No public instancing API (`drawMeshInstances`, an instance-buffer resource,
  or `drawMesh` option changes).
- No per-instance materials, textures, UVs, blend modes, depth state, or
  animation poses.
- No instanced shadow pass; shadow casters remain per record.
- No instanced transparent pass beyond the per-record sorted fallback.
- No persistent or cached instance buffer; instance data is rebuilt each
  frame from the display list.
- No change to record-time frustum culling, the record budget, `drawMesh`
  defaults/errors, or the display-list record shape.
- No new third-party dependency.
- No re-baseline of existing golden images; the change is expected to be
  output-neutral within the settled golden tolerance.
