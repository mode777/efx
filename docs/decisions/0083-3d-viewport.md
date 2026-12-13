# 0083 — 3D viewport is one frame-space rect with a surface aspect

Status: Accepted (2026-12, `add-3d-viewport-scissor`)

## Context

F18 needs a 3D stage inside a sub-rectangle while a 2D HUD uses the rest of the
frame. A scissor alone is not enough: the projection aspect must come from the
stage, not the full surface, and 3D and 2D records interleave in record order
(ADR 0080). F17 established a frame-space, single-slot 2D clip with a
record-time scissor; this decision deliberately does not reuse that state slot
because a 3D stage and a 2D HUD clip must coexist and have different projection
and lifetime rules. See `openspec/changes/add-3d-viewport-scissor/` for the
full process record.

## Decision

`efx.graphics.setViewport3D(rect | null)` is the single active 3D viewport.

- The rect is `{ x, y, w, h }` in 2D **frame pixels**. At record time it maps
  to the active surface (window, RenderTarget, render scale) with the same
  pixel-center rule as F17's clip. The mapped integer surface rect's `w/h` is
  the 3D projection aspect, and `sg_apply_viewport` maps NDC into that rect.
  A non-uniform 2D frame stretch therefore does not distort 3D.
- It applies to all 3D scene draws: meshes, billboards, particles (world and
  screen space), and 3D physics debug lines. It never applies to 2D draws, the
  2D clip, post effects, or clears.
- The state is persistent like `setCamera3D`: it does not reset at frame start
  and is cleared by a game swap. It is single-slot; `null` restores the full
  surface. The resolved viewport is snapshotted into every 3D record, so
  sequential viewports in one frame are valid.
- The pass still clears color and depth for the whole active surface. The
  viewport limits rasterization/projection only; depth is shared, so
  overlapping viewports may occlude each other.
- Playback applies each 3D record/run's viewport and matching scissor, restores
  the full viewport before every 2D, target, and post boundary, mirrors the GL
  render-target y-flip (`surface_h - (y + h)`), and applies the recorded
  viewport to the deferred transparent-mesh pass.
- `view_projection`, mesh frustum culling, the directional shadow fit, and
  `screenRay` all use the viewport's surface aspect. `screenRay` maps through
  the live viewport (full surface when none), and an empty viewport has no
  visible 3D region and throws `Error`.

## Consequences

- A 3D stage gets correct projection and cheap clipping in one state slot; no
  off-axis camera or opaque-panel workaround is needed.
- 2D and 3D layout share the frame coordinate space while the 3D projection
  uses physical surface aspect. A square frame-space viewport may be a
  non-square surface rect by design.
- Viewport changes split mesh/billboard batches because the viewport is part of
  the run key. Sequential stages are valid but cost runs.
- Every 3D record grows by a small viewport struct; the display-list budget
  contract is unchanged.
- The renderer must reset the viewport/scissor at every non-3D boundary; that
  ordering is now a testable invariant.
- `screenRay` off-center rays change when the 2D frame aspect differs from the
  surface and no viewport is set; this aligns picking with drawn geometry.
- Overlapping viewports share depth by contract; callers that need isolation
  use non-overlapping rects or a render target.

## Rejected alternatives

- **Scissor only** — cannot correct the projection aspect; 3D would stretch.
- **Surface-pixel rect** — physically exact but forces virtual-frame callers to
  convert layout and mouse coordinates by hand.
- **Frame-space aspect** — consistent with the virtual frame but lets a
  non-uniform frame stretch distort 3D.
- **Reuse the F17 clip slot / one flag** — a 2D HUD clip and a 3D stage must
  coexist, and their lifetime, draw scope, and clear semantics differ.
- **Frame-local reset** — requires setting the stage in every render hook;
  `setCamera3D` already establishes layout state as persistent.
- **Per-viewport clear/depth ranges** — expands the API and breaks the
  full-surface clear contract for a case a render target or non-overlapping
  rects already covers.
