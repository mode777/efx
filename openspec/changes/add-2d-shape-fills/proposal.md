# Proposal

## Why

EFX's 2D layer can draw textured quads, sprite batches, and text, but it has
no shape primitive. Solid HUD elements are written as
`drawQuad(whiteTexture, ...)`, and the curated samples have accumulated local
`bar`, `rect`, and stacked-rectangle `disc` helpers to fill the gap. The 3D
side already has procedural primitives; 2D has none.

This is **tier 1 of a three-change stack** for 2D shapes:

1. `add-2d-shape-fills` — filled rectangles, circles, and concave polygons.
2. `add-2d-shape-strokes` — `mode: 'line'`, line width, miter joins, and
   multi-point `drawLine`.
3. `adopt-2d-shapes-in-samples` — migrate the existing curated samples to the
   new verbs.

Tier 1 is the foundation: a flat-colored 2D triangle batch recorded by the
existing display list. Tier 2 adds stroke geometry on top of the same batch;
tier 3 changes no engine code. This is a post-ladder extension of F2's 2D
layer, not a new roadmap milestone.

## What Changes

- Add three script-facing fill verbs under `efx.graphics`:
  - `drawRect(x, y, width, height, opts?)`
  - `drawCircle(x, y, radius, opts?)`
  - `drawPolygon(points, opts?)`
- Shared `DrawShapeOptions`: `color`, `rotation`, `scale`, `origin`, `blend`,
  and `segments` (circles only). All coordinates are 2D frame pixels; the 2D
  camera and blend state are value-snapshotted at record time, and painter's
  order is preserved.
- Deterministic geometry in the mid-level C layer: a rectangle is two
  triangles, a circle is a triangle fan with a pinned default tessellation,
  and a polygon is ear-clipped so concave simple polygons fill correctly.
  Option bags are validated once in the shared prelude (ADR 0049); the native
  wire functions marshal normalized values. The web bridge calls the same C
  geometry.
- Add one internal display-list record type for flat-colored triangle
  batches, backed by a frame-transient vertex pool. The existing 2D run
  builder merges consecutive shape and white-textured quad records into the
  same triangle strip, so the existing `quad.glsl` shader and quad pipeline
  are reused unchanged.
- Publish the new API in `gallery/src/api/efx.d.ts`, regenerate `docs/api/`,
  add the shape drawing note to `docs/js-api.md`, and record the
  triangle-batch-on-the-quad-strip decision in a new ADR.
- No new shader, pipeline, resource class, fixed limit, or third-party
  dependency is introduced.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `2d-layer`: ADD a **2D shape fills** requirement covering the three fill
  verbs, their option semantics, anchor and transform rules, deterministic
  rectangle/circle/polygon tessellation, degenerate no-ops, error behavior,
  camera/blend snapshots, painter's order, and the display-list budget charge
  for shape geometry. The existing quad, sprite, text, camera, blend, and
  display-list contracts are unchanged.
- `js-api`: MODIFY the **Graphics namespace API** requirement so the exact
  `efx.graphics` membership includes `drawRect`, `drawCircle`, and
  `drawPolygon`, while the root keeps no aliases. The same edit reconciles the
  pre-existing omission of `setFog` from that enumeration (the runtime and the
  exact-membership unit test already include it).

## Impact

- **Code**: `src/render/render.h` (triangle record + vertex pool API),
  `src/render/render_records.c` (record, run merge, budget), a new
  `src/render/render_shapes.c` (fill tessellation), `src/platform/pipeline.c`
  (emit/draw shape records in the existing strip), `src/api/api_2d.c` or a new
  shape API module (wire functions), `src/runtime/runtime.c` (prelude
  natives), `src/web/bridge_render2d.c` (web bridge), `src/prelude/prelude.js`
  (shared validators/install), the regenerated `src/prelude/prelude.h`, and
  `CMakeLists.txt`.
- **Script API**: `gallery/src/api/efx.d.ts`, its type test, the regenerated
  `docs/api/` reference, and a `docs/js-api.md` guideline note. New ADR
  `docs/decisions/0074-2d-shape-fills-on-the-quad-strip.md` (next free number
  at time of writing), indexed in `docs/decisions/README.md`.
- **Verification**: C unit tests for fill tessellation, record/run merging,
  camera snapshotting, and budget accounting; portable validation cases in
  `tests/scripts/s_2d_validation.js` and the error catalog; a new golden fill
  scene captured server-side under llvmpipe; the standard four-target gate.
  No new dependency or harness.
- **Out of scope (non-goals)**: `mode`, `lineWidth`, stroking, miter joins,
  caps, `drawLine`, and polygon outlines (tier 2); migrating existing samples
  (tier 3); anti-aliasing or SDF shape shaders; gradients; arcs, rings, pies,
  ellipses, rounded rectangles, dashes, and textured shapes; a public
  `drawTriangles` escape hatch; 3D line/primitive drawing; a new `Shape`
  resource class, fixed slot bank, shader, pipeline, or dependency.
