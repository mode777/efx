# Design

## Context

See `proposal.md` for motivation. The relevant current state:

- All 2D draws — `drawQuad`, `drawSprites`, `drawText`, and the shape verbs —
  become `EFX_RECORD_QUAD` or `EFX_RECORD_TRIANGLES` records in the per-frame
  display list (`src/render/render_records.c`). Records already snapshot
  record-time state such as the 2D camera, blend mode, and target (ADR 0019).
- Playback batches consecutive quad/triangle records that share texture and
  blend into `efx_draw_run`s (`efx_render_runs`) and emits them into one quad
  strip (`src/platform/pipeline.c`). 2D, mesh, billboard, particle, target, and
  post records are interleaved in record order after B1/ADR 0080.
- `sg_begin_pass` resets the Sokol viewport and scissor to the full framebuffer;
  nothing in the renderer changes the scissor today.
- Cold-path option-bag validation is centralized in the shared prelude behind
  a marshal-only `natives` object (ADR 0049), and both the desktop quickjs
  binding and the Emscripten bridge expose the same script contract.

## Goals / Non-Goals

**Goals:**

- A single, frame-local, 2D-only rectangular clip whose coordinate space is the
  2D frame, not world/draw space.
- Deterministic, cross-target pixel output with a hard, non-antialiased edge.
- Record-time snapshot semantics so deferred playback and later state changes
  cannot retroactively alter a draw.
- Exact behavior in the default frame, an explicit `setCamera2D` frame, a
  render target, and after a mid-frame frame change.
- Shared validation and identical errors on desktop and web.
- No new GPU resource, dependency, or script-visible object.

**Non-Goals:**

- World-space or rotated clips, arbitrary paths, rounded corners, feathered or
  alpha-mask edges.
- Nested/push-pop state, `getClipRect`, or engine-owned save/restore.
- Clipping 3D meshes, billboards, particles, post effects, or clears. F18 owns
  the 3D viewport/scissor and its aspect/projection and clear/depth semantics.
- A generic renderer-wide scissor API or a unified 2D/3D clip flag.

## Decisions

### D1. Frame-space, camera-independent rectangle

The rect is resolved in 2D frame pixels after the 2D camera view transform. The
camera's `x`/`y`, `zoom`, and `rotation` change where content lands in the
frame, but never the clip window. The default frame is the active surface
(window or render target), so inside a render target the rect is in target
pixels.

Alternatives rejected:

- **World/draw-space rect**: intuitive for content-space clipping, but camera
  rotation turns the boundary into a rotated rectangle, which Sokol's scissor
  cannot express; an exact path needs fragment discard or CPU geometry
  clipping, a materially larger change.
- **Camera scale/translate only**: exact for zoom/pan but silently ignores
  rotation, which is worse than an explicit screen-space rule.

Frame space matches the fixed-viewport use case (scrolling lists, panels,
minimaps) and the screen-space nature of F18's future viewport/scissor.

### D2. One active rect, `null` clears

`setClipRect(rect | null)` replaces the active rect; there is no stack. The
roadmap entry is updated to say so. Callers that need nesting intersect their
own rects and keep their own saved value. This was the agreed API surface; a
stack was rejected as extra state and surface for the common single-viewport
case.

### D3. 2D-only; F18 remains a separate state slot

The clip applies only to 2D records. It does not touch mesh, billboard,
particle, post, or clear paths. F18's 3D viewport is not a scissor alone: it
changes the projection aspect and NDC mapping and needs defined clear/depth
behavior, and a 2D HUD clip must be able to coexist with a 3D scene viewport.
The two APIs share only the `{ x, y, w, h }` value shape.

Rejected: one `setClipRect(rect, { target: '2d' | '3d' })` entry point. It would
be two independent state slots with different semantics behind one name, force
F17 to document F18's projection/clear behavior, and still cannot use one slot
for both because they must coexist.

### D4. Shared-prelude validation, marshal-only native wire

`setClipRect` is a cold-path state call, so its bag validation lives once in
`src/prelude/prelude.js` behind the private `natives` object (ADR 0049). The
prelude validates `null` vs object, required fields, unknown fields, number
types, finiteness, negative extents, and copies the values. It then calls a
marshal-only native wire with normalized `(active, x, y, w, h)` values.

- Desktop: a new `efx_js_set_clip_rect_wire` in `src/api/api_2d.c`, registered
  on `build_prelude_natives` in `src/runtime/runtime.c`.
- Web: a new `natives.setClipRect` in the web namespace setup
  (`src/web/js/audio.js`, where the web `natives` object lives) calling a new
  `_efx_bridge_set_clip_rect` in `src/web/bridge_render2d.c`.

Both wires call the same `efx_render_set_clip_rect` in the render module, so
there is one state implementation. Native validation is a defensive guard
only; the prelude owns the script-visible errors. Duplicated native + JS
validation was rejected because the cross-runtime error catalog must match
byte-for-byte.

### D5. Resolve to an integer surface scissor at record time

`R` gains `clip_active` and `clip_rect[4]` (frame-space floats).
`efx_render_begin_frame` clears them, alongside the blend reset.
`efx_render_set_clip_rect` stores/copies the values (or clears them).

At record time, `efx_render_quad` and `efx_render_shape_triangles` resolve the
active rect to an integer surface-pixel scissor and store it in the record:

- `sx = surface_w / frame_w`, `sy = surface_h / frame_h`, where the surface is
  the active window or render target and `frame_w/h` is the record's frame
  extent.
- `x0 = ceil(x * sx - 0.5)`, `x1 = ceil((x + w) * sx - 0.5)`, clamped to
  `[0, surface_w]`; the same for y.
- `clip_w = max(0, x1 - x0)`, `clip_h = max(0, y1 - y0)`.

The half-pixel terms implement the spec's pixel-center rule exactly: a surface
pixel is kept when its center maps inside the half-open frame rect. Zero or
negative extent produces an empty scissor; the record still exists but playback
skips it, and validation remains eager. An alternative of storing the
frame-space rect and resolving at playback was rejected because playback would
need the record's original frame/surface mapping (especially after a target
switch) and would make the pixel rule harder to test. A per-frame clip table
with record indices was rejected for indirection and lifecycle complexity;
16 bytes per 2D record is cheap beside the existing record payload.

### D6. Scissor per 2D run, full-surface restore at every non-2D boundary

`efx_draw_run` gains the resolved clip bounds and `efx_render_runs` includes
them in the run key, so a clip change splits a run even when texture and blend
match. Playback applies the run's scissor before drawing it and restores the
full-surface scissor before:

- any mesh, billboard, particle, target, or post record,
- the post chain and the final blit,
- leaving playback.

This preserves record order and the B1/ADR 0080 interleaving guarantee; a
separate clipped 2D pass was rejected because it would reorder 2D relative to
3D. The rect is computed in top-left surface coordinates and applied with
`sg_apply_scissor_rect(x, y, w, h, true)`, so Sokol converts GL's bottom-left
framebuffer origin. The GL-family render-target y-flip (`P.rt_flip`, the same
`flip` the quad vertices use) must also flip the scissor y as
`surface_h - (y + h)`; the height is the active pass attachment's height (the
scene target when post is active, otherwise the window or user target). Without
that flip a clip would cut the mirror image of the intended region on GL
targets. The exact pixel rule is computed on the CPU rather than relying on
`sg_apply_scissor_rectf`'s truncation.

### D7. No resource or lifecycle object

The clip is plain frame-local state, like blend. There is no native handle,
class, `destroy()`, or GC concern, so the memory-discipline rules for
unmanaged resources do not apply. The rect object is copied; mutating it after
the call cannot change engine state.

### D8. Documentation and reference contract

`gallery/src/api/efx.d.ts` gains `ClipRect` and `setClipRect` with TSDoc;
`gallery/src/api/efx.type-test.ts` gains positive and negative type cases.
`docs/js-api.md` records the frame-space, single-slot, 2D-only rule under the
render-state conventions. `docs/api/`, `llms.txt`, and `llms-full.txt` are
regenerated. ADR 0082 records the durable decision and is indexed.

## Risks / Trade-offs

- **Scissor leakage into interleaved 3D/scene draws** → Centralize
  apply/reset helpers and call the full-surface reset at every non-2D record
  boundary, post chain, and pass end; cover with a golden scene that
  interleaves clipped 2D runs between 3D, billboard, and particle draws.
- **Batching fragmentation** → The clip is part of the run key, so changing it
  splits runs. This is correct and expected; typical code sets one clip for a
  UI region rather than toggling per draw.
- **Record growth** → Four extra `int`s per quad/triangle record reduce how many
  records fit the existing byte budget. The budget contract is unchanged; a
  budget-pressure test ensures the documented error still fires.
- **Backend origin/rounding differences** → Apply the scissor in top-left
  coordinates, mirror the GL render-target y-flip (`surface_h - (y + h)`) when
  `P.rt_flip` is active, and use the CPU pixel-center rule; the golden scene
  uses a non-integer frame-to-surface ratio and a render target to pin both the
  flip and the rounding on all four targets.
- **Mid-frame frame/target changes** → Resolve per record, not per
  `setClipRect` call, and test an explicit frame change and a target switch
  between clipped draws.
- **Empty-clip semantics** → `w`/`h` of 0 is valid and draws nothing visible;
  tests must distinguish that from the `TypeError`/`RangeError` cases so the
  error catalog stays correct.

## Migration Plan

Additive API; no existing script changes and no breaking behavior. The
`efx-playground` consumer keeps its painter-order workaround until this change
passes the four-target gate, per the roadmap rule.

## Open Questions

None. The API shape, coordinate space, nesting behavior, and F18 separation
were settled before this change was drafted.
