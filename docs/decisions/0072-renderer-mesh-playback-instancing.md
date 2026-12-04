# 0072 — Mesh playback instancing coalesces consecutive compatible records

Status: Accepted (2026-12, change `add-mesh-instancing`)

Supports: ADR 0015 (engine-owned canned shaders), ADR 0019 (record-time value
snapshots), ADR 0021 (sokol-shdc shaders), ADR 0025 (depth/A-D folds),
ADR 0064 (per-surface alpha routing), ADR 0065 (record-time culling).

## Context

A scene that draws the same Mesh many times — props, debris, voxels, crowds —
records one full mesh record and issues one draw call per copy, even when the
camera, lights, fog, materials, blend routing, and depth state are identical.
The quad and billboard paths already coalesce consecutive compatible records
at playback; mesh records were the remaining unbatched path. Sokol exposes
per-instance vertex steps and `sg_draw(..., num_instances)`, and the display
list already has the right shape for a playback-only optimization. No
script-facing instancing concept is needed: a plain `drawMesh` loop should be
enough. Full process record: `openspec/changes/add-mesh-instancing/`.

## Decision

- **Coalesce existing records at playback, not in the record shape.** The
  render module adds an internal `efx_mesh_run` plan (like the quad/billboard
  plans) that groups consecutive `EFX_RECORD_MESH` records sharing the Mesh
  handle, target, camera/lights/fog snapshots, resolved per-surface
  blend/alpha arrays, `skinned`, `depthWrite`, and frame blend fallback.
  Transform and tint are the only per-record values and become per-instance
  data. Runs start at two records; any intervening non-mesh record breaks the
  run. The display-list record struct, culling, and budget are untouched.
- **Pre-emit instance data once per frame.** A pipeline-owned dynamic vertex
  buffer holds `{ mvp[16], model[16], tint[4] }` per copy. The playback
  pre-pass composes `view-projection × model` with the same ADR 0025 depth
  fold as the per-record path, uploads the frame's whole instance stream once,
  and binds per-run byte offsets. No script handle, GC finalizer, or
  `destroy()` is introduced.
- **Add one instanced vertex program.** `mesh_inst_vs` consumes the per-instance
  MVP, model, and tint attributes and shares `mesh_fs`; normals use the model
  cofactor (the fragment shader normalizes, cancelling the determinant), and
  the tint travels as a `flat` varying so both paths multiply at the fragment
  stage. The layout uses 14 of Sokol's 16 vertex attributes (5 mesh + 4 MVP +
  4 model + 1 tint); the three blend modes × two depth-write states × two
  winding states mirror the mesh pipeline.
- **Route by surface.** Opaque and alpha-mask surfaces issue one instanced draw
  per surface. Alpha-blend surfaces stay in the existing per-record deferred
  transparent pass and keep their origin sort. A run with only blend surfaces
  emits no instanced draw.
- **Preserve the per-record contracts.** Culling stays at record time, the
  budget is charged per record, and every copy remains a shadow caster; the
  shadow pass is not instanced. Skinned runs draw the current CPU-posed buffer
  once and apply per-copy transforms, so all copies share one pose.
- **Prove output equivalence.** `mesh_instancing` and
  `mesh_instancing_reference` render the same deterministic cube grid; the
  reference inserts a 1×1 alpha-0 quad between copies to force the per-record
  path. Both compare against one committed llvmpipe golden, and the web golden
  job checks the same image.

## Consequences

- Existing `drawMesh` loops with compatible consecutive records become one
  draw per surface with no source change. There is no new API, option,
  resource class, or type-document entry.
- Alpha-heavy meshes, skinned crowds with different poses, and the shadow pass
  do not gain draw-call reduction in this change; their output is unchanged.
- Record memory is still one mesh record per copy. A compact batch record or a
  persistent instance resource is a later optimization if very large static
  scenes need it.
- The instanced path has two attribute slots of headroom. A future mesh
  attribute that needs more can pack `uv0`/`uv1` into one `vec4` and pass the
  CPU-composed normal matrix (exactly 16 attributes), or move instance data to
  a texture/storage path.
- A future `drawMeshInstances`-style API can be layered on the same run plan;
  it is deliberately not part of this change.

## Rejected alternatives

- **Public batch API now (`drawMeshInstances`).** Useful ergonomics, but not
  required for the renderer win; it would add a script surface, type document,
  error catalog, and two binding implementations in the same change.
- **A dedicated `EFX_RECORD_MESH_BATCH` plus instance arena.** Saves record
  memory but adds a record kind and plumbing through culling, transparency,
  budget, shadows, and tests; the existing records already carry every needed
  snapshot.
- **Compose `mvp = VP × model` in the vertex shader.** Saves four attributes
  but changes matrix-multiplication order and risks golden drift; the CPU
  composition matches the per-record path exactly.
- **Pass the full normal matrix as three more attributes.** The naive layout is
  17 attributes, over the 16-attribute limit; cofactor normals are
  mathematically equivalent after normalization.
- **Instance blend surfaces.** The transparent pass sorts per record origin;
  one instanced draw cannot preserve that order across other records.
- **Instance the shadow pass in this change.** Correct but extra shader and
  binding work; shadows are not the draw-call bottleneck this change targets.
- **Always use the instanced pipeline for single draws.** Every ordinary
  `drawMesh` would need a per-draw instance upload; two pipeline families keep
  the existing path untouched.
