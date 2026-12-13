# Proposal

## Why

F18 is the next roadmap item after F17's 2D clip. 3D still renders the full
surface: consumers fake a stage with a full-window pass, an off-axis camera,
and opaque 2D panels around it, which distorts the projection and wastes fill.
There is no way to render a 3D scene into a sub-rectangle with correct aspect
while a 2D HUD occupies the rest of the frame.

## What Changes

- Add `efx.graphics.setViewport3D(rect | null)` plus a reusable
  `ViewportRect` value type `{ x, y, w, h }` in 2D **frame pixels**.
- The rect is a persistent single-slot 3D viewport. It maps to the active
  surface (window or RenderTarget, including render scale) and derives the 3D
  projection aspect from the mapped **surface** rect, so 3D stays round even
  when the 2D frame stretches non-uniformly. `null` restores the full surface.
- It is a true viewport, not a scissor alone: NDC maps into the sub-rect and
  the camera aspect becomes the viewport's surface aspect. It applies to all
  3D scene draws — meshes, billboards, particles (world and screen space), and
  3D physics debug lines. 2D draws remain full-frame and are unaffected.
- The viewport is snapshotted into every 3D record at record time, like the
  camera. Sequential viewports can be rendered in one frame by changing the
  slot between draws; there is no nesting or stack.
- The pass still clears the full active surface's color and depth. The
  viewport only limits 3D rasterization/projection; outside the rect keeps the
  clear color or 2D content. Depth is shared, so overlapping viewports
  interact and non-overlapping ones do not.
- `screenRay` maps frame points through the active viewport (and through the
  full surface when no viewport is set), so `screenRay(...efx.mouse.position)`
  picks the drawn stage correctly. Frustum culling and the camera projection
  use the same viewport aspect.
- Validation: missing/wrong-typed rect or unknown field → `TypeError`;
  non-finite or negative `w`/`h` → `RangeError`; `w` or `h` of 0 is a valid
  empty viewport; values are copied. A failed call leaves the previous
  viewport unchanged.
- Type the API in `gallery/src/api/efx.d.ts`, extend the type test, update
  `docs/js-api.md`, regenerate `docs/api/` and `llms*.txt`, and add unit,
  script, and golden coverage.
- Record the durable decision in a new ADR and index it.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `3d-core`: adds the 3D viewport and its projection/rasterization semantics;
  updates the 3D camera aspect, screen-to-world ray, and frustum-culling
  requirements to use the viewport.
- `js-api`: adds `setViewport3D` and `ViewportRect` to the `efx.graphics`
  surface and the type/reference contract.

## Impact

- Engine: a shared-prelude validator and desktop/web wires (ADR 0049), 3D
  viewport state in `src/render`, viewport snapshots in mesh/billboard/
  particle records, viewport-aware culling and `screenRay`, and per-record
  viewport/scissor playback with full-surface restore for 2D and post passes
  in `src/platform/pipeline.c`.
- Docs: `gallery/src/api/efx.d.ts`, `gallery/src/api/efx.type-test.ts`,
  `docs/js-api.md`, generated `docs/api/`, `llms.txt`, `llms-full.txt`, the
  new ADR `docs/decisions/0083-3d-viewport.md`, and the ADR index.
- Tests: headless unit tests for validation, persistence, record snapshots,
  mapped aspect, culling, and `screenRay`; portable script tests on desktop and
  web; at least one golden scene with a 3D stage in a sub-rect, a 2D HUD around
  it, a sequential second viewport, and a RenderTarget, compared on all four
  targets.
- No new third-party dependency is introduced.
- The existing 2D clip (`setClipRect`) is unchanged; the two are independent
  state slots.
- Process dependency: `add-2d-clip-rect` (F17) is merged but may still be
  unarchived. Archive it before archiving this change so the shared `js-api`
  Graphics namespace requirement layers cleanly (this delta already includes
  the F17 `setClipRect` surface).

## Non-goals

- No 2D clip change, nested viewports, push/pop, or `getViewport3D`.
- No per-viewport color/depth clear flag, viewport depth ranges, or scissor-only
  mode.
- No multiple simultaneous 3D cameras, off-axis projection options, or
  per-viewport post-effect chains.
- No change to 2D draws, post FX resolution, clear color semantics, or the
  display-list budget contract.
- No F19/F20 work.

## ADR

New ADR `docs/decisions/0083-3d-viewport.md`: the frame-space, surface-aspect,
single-slot 3D viewport and its full-surface clear/shared-depth contract are
durable renderer and API invariants, especially where they diverge from F17's
2D clip.
