# Tasks

## 1. Stroke tessellator core

- [x] 1.1 Add path normalization for the stroker: closed vs open point lists,
  consecutive duplicate removal, closed-path winding normalization, and the
  "fewer than two distinct points" no-op. Verify: unit tests cover open,
  closed, clockwise/counter-clockwise, duplicate, and collapsed paths.
- [x] 1.2 Implement the NanoVG-style join calculation: adjacent edge normals,
  average miter vector, miter ratio, `miterLimit` bevel fallback, and the inner
  bevel rule for short/concave segments. Verify: unit tests assert the miter
  ratio for 90°, 45°, and 20° corners, limit 4 vs 10, and an explicit bevel.
- [x] 1.3 Emit the stroke triangles: paired outer/inner cross-sections,
  segment quads, miter/bevel join wedges, and closed-path wrap. Verify: the
  triangle-area sum matches the analytic band area for a rectangle and a
  straight polygon edge, with no overlapping triangles in the sum.
- [x] 1.4 Add open-path caps: butt and square for the first and last
  cross-sections, with the documented half-width extension. Verify: unit
  tests compare segment length/area with and without square caps.
- [x] 1.5 Implement the over-wide rect/circle rule: a stroke at least as wide
  as the shape's minimum extent fills its outer extent. Verify: unit tests
  show a filled outer rectangle/circle with no interior hole.

## 2. Shape line mode

- [x] 2.1 Route `drawRect`, `drawCircle`, and `drawPolygon` through the
  stroker in `mode: 'line'`: rectangle corners, circle rim points from
  `segments`, polygon points; keep `mode: 'fill'` on the tier-1 path. Verify:
  unit tests compare fill output unchanged and line output has the expected
  band around each boundary.
- [x] 2.2 Implement `drawLine(points, opts?)`: two-or-more-point open paths,
  interior joins, butt/square caps, duplicate-point skipping, and a single
  recorded triangle batch. Verify: unit tests cover a two-point segment, a
  multi-point polyline, square-cap extension, duplicate points, and malformed
  inputs.
- [x] 2.3 Apply the shape transform to the stroke in local space: rotation,
  uniform `scale`, and `origin` pivot per shape; `lineWidth` scales with
  `scale`. Verify: unit tests compare a rotated/scaled line-mode shape's vertex
  bounds and width against the expected geometry.
- [x] 2.4 Add stroke camera/blend snapshotting and painter-order record tests
  (the tier-1 record path should already do this, but line mode must exercise
  it). Verify: a stroke recorded before a camera/blend change is unaffected by
  the later change, and record order matches quads/text.

## 3. Script API and bindings

- [x] 3.1 Add shared-prelude validation and install for `mode`, `lineWidth`,
  `join`, `miterLimit`, and `cap`, plus the `drawLine` verb and its point-list
  validation. Regenerate `src/prelude/prelude.h`. Verify:
  `python3 tools/gen_prelude.py --check` passes and portable validation cases
  throw the canonical classes/messages.
- [x] 3.2 Add desktop prelude natives and Emscripten bridge exports that
  forward normalized stroke options and point arrays to the same C shape
  functions. Verify: portable scripts record line-mode shapes and polylines
  through both runtimes and the error catalog is byte-identical.
- [x] 3.3 Add `drawLine` to the `efx.graphics` membership entries and update
  the exact-membership unit test. Verify: `tests/unit/api_tests.c` passes and
  the no-root-alias check is green.

## 4. Tests, docs, and ADR

- [x] 4.1 Extend `tests/scripts/s_2d_validation.js` and the error catalog with
  line-mode defaults, miter/bevel/cap validation, polyline point validation,
  degenerate no-ops, and headless acceptance. Verify: the portable 2D case
  passes on both runtimes.
- [x] 4.2 Add the `mode`/stroke fields and `drawLine` / `DrawLineOptions` to
  `gallery/src/api/efx.d.ts`; add valid/invalid type-test cases. Add a
  `docs/js-api.md` note covering centered strokes, miter limit/fallback, caps,
  and the no-resource rule. Verify: `npm --prefix gallery run check` passes.
- [x] 4.3 Regenerate `docs/api/` with
  `npm --prefix gallery run docs:markdown`; verify drift checks pass.
- [x] 4.4 Write the ADR
  `docs/decisions/0075-2d-strokes-use-a-miter-tessellator.md` (next free number
  at implementation time): modal line mode, centered strokes, NanoVG-style
  miter/inner-bevel math, default limit 4, raylib rejected as a reference, no
  vendored dependency, no new shader/resource. Add it to
  `docs/decisions/README.md`. Verify: the index links it and it matches the
  implemented behavior.

## 5. Golden and integration

- [x] 5.1 Add a `tests/goldens/shapes2d_stroke/` scene with a static camera,
  a line-mode rectangle, a line-mode concave polygon with a mitered point and a
  beveled sharp point, a multi-point `drawLine` with square caps, and one
  translucent wide stroke over a background. Capture `golden.png` on the
  verification server with the documented llvmpipe recipe. Verify:
  `ctest -R '^golden_shapes2d_stroke$'` passes; the tier-1 fill golden and all
  existing goldens are unchanged.
- [x] 5.2 Run the native and web golden comparisons, portable scripts, `ctest`,
  and `npx openspec validate "add-2d-shape-strokes" --type change --strict`;
  then commit, push, run `python3 tools/verify_remote.py all <branch>`, dispatch
  the four-target gate, and fix until green. Verify: all four targets pass and
  the change is ready to merge.

## Workflow follow-up

- Apply `add-2d-shape-fills` first; merge and archive this change only after
  that tier is green.
- Archive this change and apply the `2d-layer` / `js-api` deltas.
- Proceed to tier 3 (`adopt-2d-shapes-in-samples`) only after both API tiers
  are available.
