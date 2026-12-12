# Proposal

## Why

The roadmap records B1 as a P0 release blocker: a large 2D text batch drawn
after a skinned-mesh 3D draw intermittently corrupts glyph atlases or drops a
frame, and consumers work around it by reordering UI, avoiding meshes, and
pre-warming fonts. The engine contract already says playback is record order
with no ordering constraints, so the defect is an engine bug, not a consumer
mistake. It must be reproduced with a failing regression scene and fixed
upstream before F17–F20 may proceed (ADR 0079).

## What Changes

- **Add a minimal upstream regression scene** that draws a skinned mesh and
  then a large text batch in one frame, with the text depending on the font
  atlas baked before the 3D warm-up. The scene is committed with its golden
  image and fails on unfixed `main`.
- **Fix the engine so arbitrary interleaving of 2D and 3D records renders
  correctly and deterministically**, with no draw-order or warm-up
  constraints. The fix preserves painter's order, render-target segmentation,
  value-snapshotted state, and the fixed-function API; it does not add a
  script-visible flush, sort key, or pass control.
- **Harden the font-atlas and 2D-batch playback path** so a preceding or
  interleaved skinned mesh cannot corrupt atlas sampling, drop glyph quads, or
  lose the 2D run.
- **Add a repeated-run stability check** for the regression scene on all four
  targets: the same scene captured N times must not garble text or drop the
  frame, and every capture matches the committed golden within the ADR 0020
  tolerance.
- **Record the durable interleaving invariant** in a new ADR and index it, so
  future playback optimizations (batching, instancing, culling) cannot
  reintroduce an order dependency.
- **Keep the consumer workarounds** in `efx-playground` until the four-target
  gate passes; the fix does not require or accept a consumer-side workaround
  as the resolution.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `2d-layer`: adds a requirement that 2D records play back intact when 3D
  records are interleaved before, between, or after them, including texture
  sampling of a glyph atlas.
- `3d-core`: adds a requirement that 3D mesh records do not perturb later or
  interleaved 2D playback state, including skinned-mesh playback and its
  dynamic vertex uploads.
- `font-text`: adds a requirement that a baked font atlas samples correctly
  regardless of creation order relative to 3D draws and of interleaved
  skinned-mesh records.
- `verification`: adds the interleaved 2D/3D regression scene, the mandatory
  failing-before-fix demonstration, and the repeated-run stability check to
  the gate.

## Impact

- **Engine/renderer**: `src/render/render_records.c`, `src/render/text.c`,
  `src/render/render_mesh.c`, and/or `src/platform/pipeline.c` (playback and
  2D/3D interleaving), plus any unit tests for the affected record and run
  helpers.
- **Tests**: a new golden scene under `tests/goldens/` with assets, script,
  and committed golden; a repeated-run wrapper in the ctest harness; unit
  coverage for record/run ordering where the bug is reproducible without a
  GPU.
- **Docs**: no script-facing API change, so no `gallery/src/api/efx.d.ts`,
  `docs/api/`, or `docs/js-api.md` change is expected. `AGENTS.md` needs no
  change beyond the roadmap pointer that already names B1. New ADR
  `docs/decisions/0080-2d-3d-playback-interleaving.md` and its index row
  record the durable rule.
- **Verification**: the change requires the regression scene, repeated-run
  checks, golden-image comparison, and the full four-target gate. The
  consumer removes its ordering and warm-up workarounds only after that gate
  is green.
- **No BREAKING changes**: no public API, file format, or payload changes.

## Non-goals

- No fix for B2 (`--capture-frame` determinism); B2 is a separate P0 change
  and owns byte-identical repeated capture. This change only requires the B1
  scene not to garble text or drop a frame across repeated runs.
- No 2D clipping/scissor (F17), 3D viewport/scissor (F18), animation clip
  metadata (F19), or async resource loading (F20).
- No new script API, type-document, generated-reference, or gallery sample
  change.
- No reordering, renumbering, or rewriting of roadmap milestones, and no
  changes to the `efx-playground` consumer.
- No acceptance of a consumer-side ordering or font pre-warm workaround as
  the fix.

## ADR

New ADR `docs/decisions/0080-2d-3d-playback-interleaving.md`: the
order-independent 2D/3D playback rule (and the state isolation a fix must
preserve) is a durable invariant that outlives this change and constrains
future batching, instancing, and culling work. It is written and indexed
before archive.
