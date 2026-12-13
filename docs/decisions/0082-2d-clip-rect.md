# 0082 — 2D clip is one frame-space scissor rectangle

Status: Accepted (2026-12, `add-2d-clip-rect`)

## Context

F17 needs a rectangular 2D clip for scrolling lists, panels, and minimaps.
The engine records 2D draws into the display list and plays them back in record
order (ADR 0019, ADR 0080), so clip state must be snapshotted per record rather
than applied at API-call time. Sokol offers an axis-aligned scissor but no
rotated clip, and the GL-family backends render into render targets through a
y-flipped projection (`P.rt_flip`). The post-F14 roadmap also reserves F18 for
a 3D viewport/scissor that changes aspect/projection and clear/depth semantics.
See `openspec/changes/add-2d-clip-rect/` for the full process record.

## Decision

`efx.graphics.setClipRect(rect | null)` is the single active 2D clip.

- The rect is `{ x, y, w, h }` in 2D **frame pixels** after the 2D camera view
  transform. Camera pan, zoom, and rotation move content under a fixed clip
  window; the rect never rotates or follows world/draw coordinates.
- The clip applies only to 2D records (`drawQuad`, `drawSprites`, `drawText`,
  the shape/line verbs, and draws into or sampled from a RenderTarget). It
  never applies to meshes, billboards, particles, post effects, or clears.
- At record time the render module resolves the rect against the active
  surface to an integer surface-pixel scissor using the half-open pixel-center
  rule (`ceil(coord * scale - 0.5)`). The record carries the resolved bounds;
  `efx_draw_run` includes them in the run key. Empty extents are a valid empty
  clip and skip the draw.
- Playback applies each 2D run's scissor and restores the full-surface scissor
  before every non-2D record and pass boundary. The GL render-target y-flip is
  mirrored into the scissor y (`surface_h - (y + h)`).
- The state is frame-local (reset at frame start) and single-slot: each call
  replaces the previous rect and `null` clears it. There is no stack, getter,
  or engine-owned restore, and no native resource/class/`destroy()`.
- F18 remains a separate state slot and API. Only the rectangle value shape is
  shared; a 2D HUD clip and a 3D viewport must be able to coexist.

## Consequences

- The clip is exact and cheap for the common axis-aligned viewport case; no
  shader, stencil, or CPU geometry-clipping path is needed.
- Clip changes split 2D batches because the resolved bounds are part of the
  run key. Setting one clip per UI region is cheap; toggling it per draw costs
  runs.
- Every 2D record grows by four integers, which reduces the number of records
  that fit the existing byte budget (the budget contract itself is unchanged).
- Playback must reset the scissor at every non-2D boundary; that ordering is
  now a testable renderer invariant.
- Nested clipping is the caller's job (intersect and restore a saved value).
  A future stack would be a new API decision, not a silent extension.

## Rejected alternatives

- **World/draw-space rect** — camera rotation makes the boundary a rotated
  rectangle, which Sokol's scissor cannot express; an exact path needs
  fragment discard or CPU clipping, a materially larger change.
- **Camera scale/translate but not rotation** — exact for zoom/pan but
  silently ignores rotation, a worse contract than an explicit screen-space
  rule.
- **Nested push/pop or `beginClip`/`endClip`** — extra state and surface for
  the common single-viewport case; callers can compose rects themselves.
- **One `setClipRect(rect, { target: '2d' | '3d' })`** — would be two
  independent state slots with different projection/clear semantics behind
  one name, and F18 is not a scissor alone.
- **Resolve the rect at playback** — playback would need the record's original
  frame/surface mapping after target switches, and the pixel rule would be
  harder to test.
- **Store a clip-table index per record** — avoids 16 bytes per record but adds
  indirection and lifecycle complexity for no measurable gain.
