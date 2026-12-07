# Tasks

## 1. Renderer triangle batch

- [x] 1.1 Add the shape triangle record and frame-transient vertex pool to
  `src/render/render.h` / `src/render/render_records.c`: record type, vertex
  layout `{ x, y, packed_rgba }`, pool reset/grow/release, and budget charge
  for record plus vertex bytes. Verify: headless build compiles and a unit
  probe records one batch, reads it back, and sees the expected byte charge.
- [x] 1.2 Extend `efx_render_runs` and the 2D emitter in
  `src/platform/pipeline.c` to merge adjacent quad and triangle records that
  share texture + blend, bridging triangles with the existing degenerate
  vertex pattern. Verify: unit tests cover quad-only frames (unchanged
  output), triangle-only frames, mixed runs, and runs broken by a mesh or
  target record; existing 2D goldens stay byte-identical.
- [x] 1.3 Add the white-texture resolution and camera/frame snapshot path for
  shape records so a shape works in surface-less mode and inside a render
  target. Verify: a `--script` shape call exits 0, and a render-target unit
  test records the shape into the target segment.

## 2. Fill geometry

- [x] 2.1 Implement `drawRect` fill geometry as two triangles under the
  existing `efx_quad_matrix` transform, with top-left anchoring, default
  center origin, and finite `width`/`height` ≤ 0 no-ops. Verify: unit tests
  cover position/size, rotation/scale/origin, and degenerate dimensions.
- [x] 2.2 Implement `drawCircle` fill as a triangle fan with pinned default
  `segments: 32`, `+x` first rim point, clockwise y-down advance, and a
  `3..4096` integer range. Verify: unit tests cover center/radius, default vs
  custom segment counts, and invalid radius/segments.
- [x] 2.3 Implement `drawPolygon` fill: absolute points, consecutive
  duplicate removal, winding normalization, zero-area no-op, 3..4096 point
  validation, and deterministic ear clipping for simple concave polygons.
  Verify: unit tests cover convex, concave/star, CW/CCW, duplicate points,
  zero-area, malformed tuples, and the point cap; triangle areas sum to the
  polygon area without overlap.
- [x] 2.4 Add the shared anchor/origin rules and transform composition:
  rectangle top-left default center pivot, circle center pivot, polygon
  bounding-box center pivot. Verify: unit tests show each shape rotating and
  scaling about its documented default and an explicit `origin`.
- [x] 2.5 Add the minimum cross-runtime deterministic geometry receipts
  (vertex counts, first/last rim points, ear-clipping vertex order) so the
  native and web builds produce identical streams. Verify: the receipts pass
  in both the native and Emscripten test runs.

## 3. Script API and bindings

- [x] 3.1 Add shared-prelude validators and install `drawRect`, `drawCircle`,
  and `drawPolygon` with the `DrawShapeOptions` bag; validate `color`,
  `rotation`, `scale`, `origin`, `blend`, circle `segments`, unknown fields,
  and canonical error classes/messages. Regenerate
  `src/prelude/prelude.h`. Verify: `python3 tools/gen_prelude.py --check`
  passes and portable validation cases throw the expected classes.
- [x] 3.2 Add desktop prelude natives and the Emscripten bridge exports that
  forward normalized values to the same C shape functions. Verify: a
  portable script records the three shapes through both runtimes and the
  error catalog is byte-identical.
- [x] 3.3 Add the `efx.graphics` membership entries and update the
  exact-membership unit test (including the existing `setFog` entry). Verify:
  `tests/unit/api_tests.c` passes and the no-root-alias check is green.

## 4. Tests, docs, and ADR

- [x] 4.1 Extend `tests/scripts/s_2d_validation.js` and the error catalog
  with shape defaults, option validation, degenerate no-ops, point errors,
  and headless acceptance. Verify: the portable 2D validation case passes on
  both runtimes.
- [x] 4.2 Add `gallery/src/api/efx.d.ts` declarations and
  `gallery/src/api/efx.type-test.ts` valid/invalid cases for the three fill
  verbs and their option bag; add a short `docs/js-api.md` note covering
  shape anchors, camera/blend snapshots, and the no-resource rule. Verify:
  `npm --prefix gallery run check` passes.
- [x] 4.3 Regenerate `docs/api/` from the type document with
  `npm --prefix gallery run docs:markdown`; verify `docs:check` / drift
  checks pass.
- [x] 4.4 Write the ADR `docs/decisions/0074-2d-shape-fills-on-the-quad-strip.md`
  (next free number at implementation time) recording the triangle-batch-on-
  the-existing-strip decision, the fill-only tier boundary, rejected SDF/
  texture/MeshData alternatives, and the no-AA choice; add it to
  `docs/decisions/README.md`. Verify: the decision index links it and the ADR
  matches the implemented record/pipeline behavior.

## 5. Golden and integration

- [ ] 5.1 Add a `tests/goldens/shapes2d_fill/` scene with a static camera,
  frame-sized clear color, a filled rect with rotation/scale, a filled circle
  at the default and a custom segment count, a concave star, and overlapping
  painter-order quads. Capture `golden.png` on the verification server with
  the documented llvmpipe recipe. Verify:
  `ctest -R '^golden_shapes2d_fill$'` passes and existing goldens are
  unchanged.
- [ ] 5.2 Run the native and web golden comparisons, the portable script
  cases, `ctest`, and `npx openspec validate "add-2d-shape-fills" --type
  change --strict`; then commit, push, run
  `python3 tools/verify_remote.py all <branch>`, dispatch the four-target
  gate, and fix until green. Verify: all four targets pass and the change is
  ready to merge.

## Workflow follow-up

- Merge the change on green, archive it, and apply the `2d-layer` / `js-api`
  spec deltas.
- Proceed to tier 2 (`add-2d-shape-strokes`) only after tier 1 is archived or
  explicitly stacked on this branch.
