# Spec Delta

## ADDED Requirements

### Requirement: 2D rectangular clipping

`efx.graphics.setClipRect(rect)` SHALL set the frame-local 2D clip to one
axis-aligned rectangle in 2D frame pixels, or clear it when `rect` is `null`.
`rect` SHALL be a `ClipRect` value `{ x, y, w, h }` of finite numbers, where
`x`/`y` is the top-left corner and `w`/`h` the extent in frame pixels. The clip
SHALL be a hard, axis-aligned, non-antialiased mask in 2D frame (screen) space:
the 2D camera's view transform SHALL transform the drawn content but MUST NOT
move, scale, or rotate the clip rectangle. The rect SHALL be resolved against
the 2D frame extent in effect when each draw is recorded — the explicit
`setCamera2D` frame, or the active rendering surface's extent when no explicit
frame is set.

`setClipRect` SHALL apply to the 2D draw records `drawQuad`, `drawSprites`,
`drawText`, `drawRect`, `drawCircle`, `drawPolygon`, and `drawLine`, including
draws recorded while a RenderTarget is active and a RenderTarget sampled as a
texture. It SHALL NOT apply to `drawMesh`, `drawBillboard`, `drawParticles`,
post effects, or any frame or render-target clear.

The active clip SHALL be value-snapshotted into each covered record at record
time; a later `setClipRect` call MUST NOT change any already-recorded draw. The
clip SHALL be frame-local state reset to "no clip" at the start of every frame,
so a clip set at load time MUST NOT carry into a later frame. There SHALL be
exactly one active rect and no nesting or stack: every call replaces the
previous clip, and `null` clears it.

`setClipRect` SHALL validate atomically and leave the previous clip unchanged
when it throws. A call with no argument, `undefined`, a non-object, or an object
missing any of `x`, `y`, `w`, or `h` SHALL throw `TypeError`. A field that is
present but not a number SHALL throw `TypeError`, and an unknown field SHALL
throw `TypeError`. A non-finite field SHALL throw `RangeError`, and a negative
`w` or `h` SHALL throw `RangeError`. `w` or `h` equal to 0 SHALL be valid: it
sets an empty clip that throws nothing and fully clips every covered draw.
`x`/`y` MAY be negative or place the rect partly or wholly outside the frame.
The engine SHALL copy the rect, so mutating the caller's object after the call
MUST NOT change the active clip.

The clip SHALL be a half-open frame-space rectangle: a point `(px, py)` is
inside when `x <= px < x + w` and `y <= py < y + h`. A rendering-surface pixel
SHALL be kept when its center maps inside the rect; clip edges SHALL NOT be
antialiased or blended. This rule applies unchanged to render-target pixels.

#### Scenario: Clip cuts a quad at the rectangle edge
- **WHEN** a large textured quad is drawn with `setClipRect({ x: 10, y: 10, w: 20, h: 20 })`
- **THEN** only the quad fragments whose surface pixel centers map inside the
  20×20 frame-space rect are drawn, and the rest of the frame is unchanged

#### Scenario: Clip applies to every 2D draw verb
- **WHEN** `drawQuad`, `drawSprites`, `drawText`, `drawRect`, `drawCircle`,
  `drawPolygon`, and `drawLine` are recorded while a clip is active
- **THEN** every one of those draws is cut to the same rectangle at playback

#### Scenario: Camera motion does not move the clip rectangle
- **WHEN** a clip is set, then `setCamera2D` changes `x`/`y`, `zoom`, and
  `rotation`, then content is recorded and drawn through the clip
- **THEN** the clip stays fixed in frame space while the content pans, zooms,
  and rotates under it

#### Scenario: Clip composes with a render target
- **WHEN** a clip is set and a quad, text, or shape is drawn while a RenderTarget
  is active, and the target is later drawn as a texture under another clip
- **THEN** the first draws are cut in target pixels by the first rectangle and
  the target's own quad is cut in the drawing frame by the second rectangle

#### Scenario: Clip is snapshotted per record
- **WHEN** a quad is recorded under clip A, `setClipRect` changes to clip B, and
  another quad is recorded
- **THEN** playback clips the first quad to A and the second quad to B

#### Scenario: Clip resets every frame
- **WHEN** a script calls `setClipRect` at load time or in one frame and records
  a draw in a later frame without calling it again
- **THEN** the later draw is not clipped, because the frame started with no clip

#### Scenario: Null clears the clip
- **WHEN** `setClipRect(null)` is called after a clip was set and a full-frame
  quad is then recorded
- **THEN** the quad is drawn without clipping

#### Scenario: Each call replaces, it does not nest
- **WHEN** clips A and B overlap, `setClipRect(A)` then `setClipRect(B)` are
  called, and a draw is recorded
- **THEN** the draw is clipped to B alone, not to the intersection of A and B,
  and no restore or pop operation exists

#### Scenario: Zero extent is an empty clip
- **WHEN** `setClipRect({ x: 0, y: 0, w: 0, h: 10 })` or
  `{ x: 0, y: 0, w: 10, h: 0 }` is set between two valid draws
- **THEN** no error is thrown, and the draw recorded while it is active is fully
  clipped while the surrounding draws are unchanged

#### Scenario: Invalid rect throws and preserves the active clip
- **WHEN** `setClipRect` receives a missing field, an unknown field, a string
  field, `NaN`, `Infinity`, or a negative `w`/`h` while a valid clip is active
- **THEN** the call throws (`TypeError` or `RangeError` as appropriate) and the
  previously active clip still applies to later draws

#### Scenario: Caller mutation does not change the active clip
- **WHEN** a script sets a clip from an object, mutates that object's fields,
  and records a draw
- **THEN** the draw uses the values captured at the `setClipRect` call

#### Scenario: Clip leaves 3D and scene effects alone
- **WHEN** a clip is active and a mesh, billboard, or particle batch is recorded,
  or the frame is cleared
- **THEN** the 3D and scene draws are not clipped and the clear still covers the
  whole surface

#### Scenario: Pixel-center edge rule is deterministic
- **WHEN** a frame of one size is mapped onto a rendering surface of another
  size and a clip rect with fractional frame coordinates is set
- **THEN** the kept surface pixels are exactly those whose centers map into the
  half-open frame-space rect, identically on every target
