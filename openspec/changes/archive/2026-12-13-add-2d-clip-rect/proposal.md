# Proposal

## Why

F17 is the next item on the post-F14 roadmap now that both P0 blockers (B1
draw-order/glyph corruption and B2 non-deterministic capture) are fixed and
gated. EFX has no 2D clip or scissor rectangle: consumers fake scrolling lists,
panels, and minimaps with painter-order tricks and text ellipsis, which breaks
as soon as content must be cut at an arbitrary rectangle. The `efx-playground`
consumer needs a viewport-shaped 2D cut without reordering its UI or trimming
strings by hand.

## What Changes

- Add `efx.graphics.setClipRect(rect | null)` plus a reusable `ClipRect`
  value type `{ x, y, w, h }` in 2D **frame pixels**.
- The rect is a hard, axis-aligned, non-antialiased screen-space mask. The 2D
  camera's view transform (pan, zoom, rotation) does **not** move the rect:
  content moves under a fixed clip window. When no explicit frame is set, the
  active rendering surface (window or render target) supplies the frame, so
  inside a render target the rect is in target pixels.
- The clip applies to 2D draw records only: `drawQuad`, `drawSprites`,
  `drawText`, `drawRect`, `drawCircle`, `drawPolygon`, and `drawLine`,
  including draws recorded into an active render target and a render target
  sampled as a texture. It does **not** apply to `drawMesh`, `drawBillboard`,
  `drawParticles`, post effects, or any clear.
- The active rect is value-snapshotted into each 2D record at record time, so a
  later `setClipRect` never changes an earlier record. It is frame-local state
  reset to "no clip" at the start of every frame, like the blend state.
- A single active rect: each call replaces it and `null` clears it. There is no
  stack, push/pop, or engine-owned restore; callers compose or restore clips
  with their own saved variable. `w`/`h` of `0` are a valid empty clip;
  negative or non-finite values throw, unknown fields or wrong types throw,
  and the previous clip is unchanged on a throw.
- Update the `feature-roadmap` F17 entry to match this flat single-active-rect
  scope instead of the earlier "nested/push-pop or equivalent" wording, and
  record that F18's 3D viewport/scissor is a separate state slot that only
  shares the rectangle value shape.
- Type the new API in `gallery/src/api/efx.d.ts`, extend the type test, update
  `docs/js-api.md` with the frame-space/single-slot rule, regenerate the
  committed `docs/api/` reference (plus the root `llms.txt` /
  `llms-full.txt`), and add a golden scene, unit tests, and portable script
  tests.
- Record the durable coordinate-space / scope decision in a new ADR and index
  it in `docs/decisions/README.md`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `2d-layer`: adds the rectangular 2D clip behavior, its frame-space mapping,
  record-time snapshot, frame reset, target interaction, and error/empty-clip
  semantics.
- `js-api`: adds `setClipRect` and `ClipRect` to the `efx.graphics` surface and
  the type/reference contract.
- `feature-roadmap`: rewrites the F17 backlog entry from nested/push-pop to the
  single-active-rect API and clarifies that F18 remains a separate 3D state
  slot.

## Impact

- Engine: a new `setClipRect` binding in `src/api/api_2d.c` (with shared
  validation as appropriate), clip state and validation in
  `src/render/render_records.c`, scissor application at 2D playback in
  `src/platform/pipeline.c`, and record/state definitions in
  `src/render/render.h` / `render_internal.h`.
- Docs: `gallery/src/api/efx.d.ts`, `gallery/src/api/efx.type-test.ts`,
  `docs/js-api.md`, generated `docs/api/`, `llms.txt`, `llms-full.txt`, the
  new ADR `docs/decisions/0082-2d-clip-rect.md`, and the ADR index.
- Tests: headless unit tests for validation, snapshot, frame reset, camera
  independence, empty clips, and render-target mapping; portable script tests
  on desktop and web; at least one golden scene covering quad, text, shape,
  sprite, and target draws at clip edges, compared on all four targets.
- No new third-party dependency is introduced, so no dependency evaluation is
  required by the roadmap rule.
- No consumer, gallery sample, or `efx-playground` code changes are required;
  the consumer keeps its workaround until this upstream fix passes the gate.

## Non-goals

- No 3D viewport or scissor, no change to 3D camera aspect/projection, and no
  clipping of 3D meshes, billboards, or particles. F18 owns that surface.
- No nested/push/pop clipping, no `getClipRect`, and no engine-owned save /
  restore.
- No arbitrary paths, rounded rectangles, rotated clip boundaries, soft or
  antialiased edges, or alpha-mask clipping.
- No clip effect on clears, post effects, render-scale resolution, or the
  display-list budget contract beyond the existing per-record budget.
- No async loading, animation metadata, or other F19/F20 work.

## ADR

New ADR `docs/decisions/0082-2d-clip-rect.md`: the frame-space, single-slot,
2D-only clip decision is a durable cross-cutting API and renderer invariant
(especially the separation from F18's 3D viewport), so it belongs in the ADR
index rather than only in the change record.
