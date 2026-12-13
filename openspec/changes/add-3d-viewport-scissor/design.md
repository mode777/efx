# Design

## Context

See `proposal.md` for motivation. Current renderer facts that shape the
approach:

- 3D projection is built per record from the recorded camera and the active
  surface's aspect (`view_projection` / `rec_aspect`), then drawn with the
  pass's full viewport and scissor (`src/platform/pipeline.c`).
- 2D and 3D records interleave in record order (ADR 0080); F17 adds a
  frame-local 2D scissor that is resolved per 2D record and reset before every
  non-2D draw.
- Mesh culling and `screenRay` both consume the same aspect (`3d-core` camera
  requirement); shadows are fitted from the first lit mesh record's camera and
  aspect.
- Cold-path validation is shared through the prelude and a marshal-only
  `natives` object (ADR 0049); desktop and web bindings expose the same
  script contract.

## Goals / Non-Goals

**Goals:**

- A frame-space 3D viewport that is a real projection viewport (NDC remap +
  aspect), not a scissor-only cut.
- Correct surface aspect under a non-uniform 2D frame stretch.
- Persistent layout state that can be changed per frame, with per-record
  snapshots and sequential viewports in one frame.
- Full-surface clear/depth behavior preserved, with a documented shared-depth
  contract for overlapping viewports.
- Consistent camera projection, culling, `screenRay`, shadows, RenderTargets,
  and render scale.
- Independent coexistence with F17's 2D clip.

**Non-Goals:**

- Per-viewport clear flags, depth ranges, MSAA resolve, or post-effect chains.
- Multiple simultaneous 3D cameras, off-axis projection controls, or a
  scissor-only mode.
- Nested/push-pop viewports, getters, or engine-managed save/restore.
- Any 2D draw or 2D clip behavior change.

## Decisions

### D1. Frame-space rect with a surface-derived aspect

`setViewport3D(rect | null)` stores one frame-space rect. At record time the
engine maps it to the active surface with the same pixel-center rule as F17's
clip:

- `sx = surface_w / frame_w`, `sy = surface_h / frame_h`
- `x0 = ceil(x * sx - 0.5)`, `x1 = ceil((x + w) * sx - 0.5)`, clamped to
  `[0, surface_w]`; the same for y.
- The viewport is the integer surface rect; `aspect = vp_w / vp_h` (or the
  full surface aspect when no viewport is set).

The viewport is applied with `sg_apply_viewport(x, y, w, h, true)` plus a
matching scissor, so NDC maps into the sub-rect and the camera projection uses
the mapped surface aspect. This keeps a sphere round on screen even when the
2D frame stretches non-uniformly.

Alternatives rejected:

- **Surface pixels**: physically simple, but every caller using a virtual
  frame would convert layout coordinates by hand, and mouse/frame coordinates
  would need another conversion.
- **Frame aspect**: consistent with the virtual frame's proportions, but a
  non-uniform frame stretch would also distort 3D.
- **Scissor only**: cheaper, but it cannot satisfy F18's correct
  aspect/projection requirement.

### D2. Persistent single slot, `null` clears

The viewport is layout state like `setCamera3D`: it persists across frames and
is reset by a game swap (`efx_render_reset_state`), not at frame start. Each
call replaces the rect; `null` restores the full surface. There is no stack,
getter, or engine restore. Sequential viewports in one frame are supported
because every 3D record snapshots the resolved viewport.

Rejected: frame-local reset (requires setting it in every render hook); a
stack (extra state for a rare nesting case); a getter (callers save their own
rect).

### D3. Full-surface clear and shared depth

The pass keeps clearing color and depth for the whole active surface once. The
viewport only limits 3D rasterization/projection. Outside the rect stays the
clear color or 2D content. Depth is one buffer for the pass: non-overlapping
viewports do not interact; overlapping viewports may occlude each other. A
per-viewport clear flag was rejected because it breaks frame-start determinism
and complicates the existing 2D clear contract.

### D4. All 3D scene draws; 2D and the 2D clip untouched

The viewport applies to `drawMesh`, `drawBillboard`, `drawParticles` (both
spaces), and 3D physics debug lines (which are mesh records). It does not
apply to 2D quads, sprites, text, shapes, or a RenderTarget sampled as a 2D
texture. `setClipRect` remains a separate state slot. This matches the agreed
scope and keeps the two F17/F18 features independent.

### D5. Snapshot the resolved viewport in every 3D record

`render.h` gains a small `efx_viewport3d { int x, y, w, h; float aspect; }`,
stored in `efx_mesh_record`, `efx_billboard_record`, and
`efx_particle_record`. Mesh/billboard run compatibility includes the viewport,
so runs split when it changes. Playback applies the record's viewport and
scissor before each 3D run/record, then restores the full viewport/scissor
before 2D, target, and post work. The deferred transparent-mesh flush applies
the recorded viewport per transparent record.

The viewport/scissor y is mirrored (`surface_h - (y + h)`) for the GL-family
render-target flip, exactly like F17's scissor, and both use
`origin_top_left=true`. `sg_begin_pass` resets the viewport, but explicit
resets at every segment boundary keep the state proof local and testable.

### D6. Projection, culling, screenRay, and shadows use the viewport

- `view_projection` uses the record's `viewport.aspect` instead of
  `rec_aspect`'s surface-only aspect.
- `drawMesh` frustum culling resolves the active viewport at record time and
  tests against that aspect; a narrower viewport can cull a mesh that the
  full-surface frustum would keep.
- `screenRay` maps frame coordinates to surface pixels, then into the live
  viewport's NDC. It uses the live viewport and live camera, not a record
  snapshot. With no viewport it maps through the full surface and uses the
  surface aspect; this corrects an existing mismatch when the 2D frame aspect
  differs from the surface aspect. An empty viewport (zero width or height)
  has no visible 3D region, so `screenRay` throws `Error` there.
- The shadow fit uses the first lit mesh record's viewport aspect, so a narrow
  or wide stage does not under-cover the visible frustum. The shadow pass
  itself is light-space and ignores the screen viewport.

### D7. Shared-prelude validation, marshal-only wires

`setViewport3D` is a cold-path state call: validation lives once in
`src/prelude/prelude.js` behind `natives.setViewport3D`, with desktop/web wires
calling the same `efx_render_set_viewport3d` state setter. The validator
accepts `null`; requires exactly `x`/`y`/`w`/`h`; throws `TypeError` for
missing/unknown/wrong-typed fields; throws `RangeError` for non-finite or
negative extents; accepts zero extents as an empty viewport; and copies the
values. The native guard is defensive only.

### D8. Documentation and reference contract

`gallery/src/api/efx.d.ts` gains `ViewportRect` and `setViewport3D`;
`gallery/src/api/efx.type-test.ts` gains positive/negative cases.
`docs/js-api.md` records the frame-space/surface-aspect/persistent/2D-only
rule and its independence from `setClipRect`. `docs/api/`, `llms.txt`, and
`llms-full.txt` are regenerated. ADR 0083 records the durable decision and is
indexed.

## Risks / Trade-offs

- **Viewport leakage into 2D/post/clear** → Centralize apply/reset helpers and
  reset the full viewport at every 2D run, non-3D record, target boundary, and
  post chain; cover with a golden scene that interleaves 3D stages and 2D HUD.
- **Batching fragmentation** → The viewport is part of mesh/billboard run keys;
  changing it splits runs. That is correct for sequential viewports.
- **Aspect rounding** → The integer viewport and its aspect use the same
  pixel-center mapping as F17; a fractional/non-uniform frame stretch is pinned
  by a golden scene.
- **GL render-target y-flip** → Mirror the viewport y exactly as the F17
  scissor and the 3D projection's `flip`; test a viewport inside a RenderTarget
  on Linux/GL and on the other backends.
- **Empty viewport** → Renders no 3D and makes `screenRay` throw; the script
  test distinguishes this from validation errors.
- **ScreenRay behavior correction** → Off-center rays change when the frame
  aspect differs from the surface and no viewport is set; this aligns picking
  with drawn geometry. Record it in the proposal/ADR and test it.
- **Shadow fit** → Use the canonical lit mesh record's viewport aspect; a
  viewport that changes after that record does not retroactively change the
  frame's shadow map.
- **Shared depth across overlapping viewports** → Documented; callers that
  need isolation use non-overlapping viewports or a render target.

## Migration Plan

Additive API; existing scripts render exactly as before when no viewport is
set, except for `screenRay` off-center rays when the 2D frame aspect differs
from the surface (a correctness fix). No consumer code changes are required.

## Open Questions

None. Coordinate space, aspect source, lifetime, clear/depth semantics, draw
scope, and `screenRay` behavior were settled before drafting.
