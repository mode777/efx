# 2d-layer Specification

## Purpose
Defines the 2D drawing behavior of the engine: the virtual-pixel projection
frame and camera transform that all 2D draws share, quad drawing with
sub-rectangle, rotation, scale, and tint, the CPU/GPU texture resources and
the engine-owned white texture, blending modes, and the display-list
record→playback contract between the script API and the renderer.

## Requirements

### Requirement: 2D projection frame and camera
`setCamera2D(opts)` SHALL establish both the 2D projection frame and the
view transform. The frame is a virtual pixel size (`frame: [width, height]`);
every 2D draw coordinate and size SHALL be expressed in frame pixels. The
frame SHALL map onto the active rendering surface with a stretch policy: the
frame's full area fills the surface's full area, scaling non-uniformly if
the aspect ratios differ; no letterboxing or cropping. Frame origin SHALL be
the top-left corner with y pointing down, and 2D rotation angles SHALL be
degrees measured clockwise in this frame. The view fields `x` and `y` SHALL
name the world point displayed at the frame's center, and `zoom` and
`rotation` SHALL transform around that center: zoom 2 displays exactly half
the frame's world extent, still centered on `x`/`y`. When the script never
calls `setCamera2D`, the default camera SHALL have a frame equal to the
current rendering surface's size — the window, or the active
RenderTarget's extent while a begin/end pair is recording (pixel
coordinates match surface pixels; after a window resize, the default frame
follows the new size). Camera state SHALL apply to draws recorded after
the call; a recorded draw MUST NOT observe camera changes recorded later.

#### Scenario: Virtual frame decouples drawing from window size
- **WHEN** a script sets `frame: [640, 480]` and draws content in frame coordinates, and the window is resized to a different size and aspect
- **THEN** the same coordinates produce the same relative layout, stretched to fill the whole window

#### Scenario: Zoom pivots on the frame center
- **WHEN** the view is at `x`/`y` and zoom changes from 1 to 2
- **THEN** the world point at the frame center stays fixed at the center and the visible world extent halves

#### Scenario: Rotation pivots on the frame center
- **WHEN** the view is at `x`/`y` and rotation is set to 90 (degrees)
- **THEN** the world rotates 90° clockwise around the screen position of `x`/`y`, which remains at the frame center

#### Scenario: Default camera matches the window
- **WHEN** a script draws at pixel coordinates without ever calling `setCamera2D`, on the window and inside an active render target
- **THEN** the drawing appears at the same position relative to the current rendering surface (the window, following resizes; or the target, whose extent plays the window's role), pixel-for-pixel

#### Scenario: Camera is value-snapshotted per record
- **WHEN** a script records a quad, then calls `setCamera2D` with a different view, then records another quad
- **THEN** playback renders each quad with the camera state at its record time

### Requirement: Quad drawing
`drawQuad(texture, x, y, opts?)` SHALL record one textured quad, with the
sampled `texture` leading the argument list. `x` and `y` SHALL place the
quad's top-left corner in frame pixels. The `texture`
argument SHALL be required and MUST be a live Texture or a live
RenderTarget (F5a) — passing nothing, a value that is neither, or a
destroyed Texture or RenderTarget SHALL throw `TypeError`.

The quad's size SHALL be determined in frame pixels by the first match of:
`opts.size` — a `[width, height]` array of finite numbers, both required;
else the drawn texture region's extent when `opts.sourceRect` is given;
else the texture's pixel size (for a RenderTarget, its `width`/`height`).
A `size` entry that is non-numeric or infinite SHALL throw (`TypeError` /
`RangeError` respectively) and record nothing. A `size` entry that is
finite but ≤ 0 SHALL be a **degenerate draw**: the call SHALL record
nothing, SHALL NOT throw, and SHALL leave all render state (blend mode,
camera, clear color) untouched — callers can draw health bars and meters
that shrink to zero without guarding. A `sourceRect` of zero extent
in either dimension SHALL throw `RangeError` and record nothing. `opts.scale`
SHALL apply after the size is determined: size is pre-scale frame pixels and
scale multiplies the drawn extents.

Options: `color` (tint `[r, g, b, a]`, default opaque white), `rotation`
(degrees clockwise, default 0), `scale` (uniform positive factor, default 1;
non-finite SHALL throw `TypeError`, ≤ 0 SHALL throw `RangeError`),
`sourceRect` (the texture region drawn, `{ x, y, w, h }` in texture pixels —
for a RenderTarget, target pixels — default the full texture; a region
extending outside the texture bounds SHALL throw `RangeError`), `origin`
(a `[px, py]` array of finite numbers — the pivot point for rotation and
scale, expressed in quad-local frame pixels relative to the quad's top-left;
default the determined size's center), `blend` (a blend mode string
`'alpha'` | `'additive'` | `'subtractive'`; when present it overrides the
frame's blend render state for this draw only, and when absent the frame
state at record time applies), and `palette` (an integer `0..255` selecting
the palette row for an indexed texture, default `0`; ignored for RGBA8
textures; a non-number or non-integer value or one outside `0..255` SHALL
throw and record nothing). The origin offset SHALL NOT itself be
rotated or scaled, and an unrotated, unscaled quad SHALL place its top-left
corner at `(x, y)` regardless of `origin`. Unknown or wrongly-typed option
fields SHALL throw `TypeError`; a `blend` that is present but not one of the
three mode strings SHALL throw `TypeError` and record nothing.

#### Scenario: Textured quad with defaults
- **WHEN** a script calls `drawQuad(tex, 0, 0)` for a 128×128 texture with known pixel colors
- **THEN** the full texture is drawn 1:1, tinted white, into the 128×128 frame area at the requested position

#### Scenario: Size derives from the source rect
- **WHEN** `drawQuad(tex, 40, 40, { sourceRect: { x: 0, y: 0, w: 64, h: 32 } })` is called on a 128×128 texture
- **THEN** the named region is drawn 1:1 into a 64×32 frame area at the requested position

#### Scenario: Explicit size overrides derivation
- **WHEN** `opts.size` names a different area than the source region or texture size, e.g. a 64×32 source region drawn with `size: [128, 128]`
- **THEN** the region is stretched to fill the named size, overriding the source-rect and texture-size derivation

#### Scenario: Scale applies after size determination
- **WHEN** a 64×64 texture is drawn with `size: [32, 16]` and `scale: 2`
- **THEN** the drawn quad covers a 64×32 frame area, pivoting on its center

#### Scenario: Source rect selects a texture region
- **WHEN** `sourceRect` names the top-left quarter of the texture
- **THEN** only that region is sampled and drawn, stretched to the destination size

#### Scenario: Out-of-bounds source rect throws
- **WHEN** `sourceRect` extends beyond the texture's pixel dimensions
- **THEN** the call throws `RangeError` and records nothing

#### Scenario: Zero-extent source rect throws
- **WHEN** `sourceRect` has `w` or `h` equal to 0
- **THEN** the call throws `RangeError` and records nothing

#### Scenario: Rotation and scale pivot on the quad center
- **WHEN** a quad is drawn with rotation 90 and scale 2 and no `origin`
- **THEN** the quad's center stays at the center of the determined size's rectangle at `x, y`, and the quad rotates clockwise and doubles in size around it

#### Scenario: Origin moves the pivot
- **WHEN** a quad is drawn with `origin: [0, 0]` and rotation 90
- **THEN** the quad rotates clockwise around its top-left corner, which stays fixed at `(x, y)`

#### Scenario: Origin does not move an untransformed quad
- **WHEN** two identical quads are drawn without rotation or scale, one with and one without `origin`
- **THEN** both render pixel-identically with their top-left corner at `(x, y)`

#### Scenario: Invalid size or origin values throw
- **WHEN** `drawQuad` is called with `size: [10]`, `size: 'big'`, or `origin: [NaN, 0]`
- **THEN** the call throws (`RangeError` for out-of-range numbers, `TypeError` for wrong types) and records nothing

#### Scenario: Degenerate size records nothing
- **WHEN** `drawQuad` is called with `size: [0, 10]`, `size: [12, 0]`, or `size: [-4, 10]`, between two valid draws
- **THEN** no error is thrown, no quad is recorded for those calls, and the frame is identical to one where the calls were absent

#### Scenario: Missing or destroyed texture throws
- **WHEN** `drawQuad` is called with no texture, a value that is neither a Texture nor a RenderTarget, a destroyed Texture, or a destroyed RenderTarget
- **THEN** the call throws `TypeError` and records nothing

#### Scenario: Render target drawn like a texture
- **WHEN** a 512×512 RenderTarget rendered with known content is passed to `drawQuad(rt, 0, 0, { sourceRect: { x: 0, y: 0, w: 256, h: 256 } })`
- **THEN** the top-left quarter of the target's content is drawn into a 256×256 frame area, exactly as the same call with a Texture would

#### Scenario: Per-draw blend overrides the frame state
- **WHEN** the frame's blend state is `'alpha'` and a script records
  `drawQuad(tex, x, y, { blend: 'additive' })` followed by
  `drawQuad(tex, x, y)`
- **THEN** the first quad is additive and the second uses the frame state
  (`'alpha'`), and a later `setBlendMode` does not change either

#### Scenario: Invalid blend throws
- **WHEN** `drawQuad` is called with `blend: 'multiply'` or `blend: 1`
- **THEN** the call throws `TypeError` and records nothing

### Requirement: Image and texture resources
`createImageData({ width, height, pixels, format? })` SHALL build CPU-side
pixel data: `pixels` is a flat byte array in RGBA8 order of length exactly
`width × height × 4` when `format` is `'rgba8'`, and a flat palette-index
byte array of length exactly `width × height` when `format` is `'indexed8'`;
wrong lengths SHALL throw `RangeError`, and `format` defaults to `'rgba8'`.
An unsupported format value SHALL throw `RangeError` and create nothing.
`createTexture(imageData, opts?)`
SHALL upload image data to a GPU Texture — an opaque native-backed class
released by `destroy()` with GC finalizer backstop (ADR 0011/0013); the
ImageData remains valid afterwards. The optional `opts` object SHALL accept
`wrap` (`'repeat'` default, `'clamp'`, or `'mirror'`), `filter`
(`'linear'` default or `'nearest'`), `mipmaps` (boolean, `false` default),
and `dynamic` (boolean, `false` default); an unknown field or an
unknown/wrongly-typed value SHALL throw `TypeError`. When `mipmaps` is
`true`, the texture SHALL be created with a full mip chain and minification
SHALL select mip levels, using the mipmap variant of `filter` (`'linear'` →
linear-mipmap/trilinear, `'nearest'` → nearest-mipmap); when `mipmaps` is
`false` or omitted, the texture SHALL have a single level and minification
SHALL NOT use mipmaps, preserving the existing behavior exactly. When
`dynamic` is `true`, the texture SHALL be created for streaming updates: its
pixels MAY be replaced after creation via `update(imageData)`, which SHALL
accept only an ImageData of exactly the texture's `width` × `height` size and
SHALL replace the full texture contents in one operation. `update` SHALL
throw `TypeError` when the argument is not an ImageData, when its size or
pixel format does not match the texture, when the texture was not created
with `dynamic: true`,
or when the texture has been destroyed. An `update` SHALL be visible to every
draw played after the call: texture bindings resolve at playback time, so a
draw recorded before an `update` SHALL sample the updated pixels when it is
played after it. A dynamic texture SHALL have a single mip level and SHALL
NOT combine `mipmaps: true` with `dynamic: true` (passing both SHALL throw
`TypeError`). An `'indexed8'` texture SHALL be single-channel, sampled with
nearest filtering, and SHALL reject `mipmaps: true` and `filter: 'linear'`
with `TypeError`; omitting `filter` for an indexed texture SHALL sample
nearest. In a run mode without a rendering surface, creating a dynamic
texture and calling `update` SHALL be validated and accepted but upload
nothing, like any created resource (ADR 0052). A live Texture SHALL expose read-only `width` and
`height` properties naming its pixel size; reading either on a destroyed
texture SHALL throw `TypeError`. The engine SHALL expose
`efx.graphics.whiteTexture`, an engine-owned 1×1 opaque-white Texture usable
in any draw in every run mode, including run modes without a rendering
surface: scripts SHALL NOT destroy it — `destroy()` on it SHALL throw
`TypeError` — and it SHALL remain valid for the whole run. In a run mode
without a rendering surface the white texture (like any created resource)
SHALL be CPU-only: it reports its size and is accepted by recorded draws, but
nothing is uploaded or rendered. The former root member `efx.whiteTexture`
SHALL be removed (hard cut, no alias).

#### Scenario: Image to texture round trip
- **WHEN** a script builds an ImageData of known colors, creates a texture,
  and draws it full-frame
- **THEN** the rendered frame shows exactly those pixel colors

#### Scenario: Texture reports its pixel size
- **WHEN** a script reads `width` and `height` on a Texture created from a
  64×32 ImageData, and on `efx.graphics.whiteTexture`
- **THEN** the values are 64 and 32, and 1 and 1 respectively

#### Scenario: Destroyed texture getters throw
- **WHEN** a script reads `width` or `height` on a Texture after calling
  `destroy()` on it
- **THEN** reading throws `TypeError`

#### Scenario: White texture draws solid rects
- **WHEN** a script draws `efx.graphics.whiteTexture` with `color: [1, 0, 0, 1]`
- **THEN** a solid red rectangle appears, and calling
  `efx.graphics.whiteTexture.destroy()` throws `TypeError`

#### Scenario: White texture is available without a rendering surface
- **WHEN** a `--script` run reads `efx.graphics.whiteTexture` at the top level
- **THEN** it receives a 1×1 Texture that can be passed to a recorded draw, and
  `destroy()` on it throws `TypeError`

#### Scenario: Created texture is CPU-only without a surface
- **WHEN** a `--script` run creates a texture from an ImageData
- **THEN** the texture reports its `width` and `height` and is accepted by a
  recorded draw, though nothing is rendered

#### Scenario: Pixel buffer length is validated
- **WHEN** `createImageData` receives a `pixels` array whose length does not
  match `width × height × 4` for `'rgba8'` or `width × height` for
  `'indexed8'`
- **THEN** the call throws `RangeError`

#### Scenario: Sampler options apply
- **WHEN** a script creates a texture with `{ wrap: 'clamp', filter: 'nearest' }`
- **THEN** the texture samples with clamp wrapping and nearest filtering, and
  omitting `opts` preserves the default repeat/linear sampling

#### Scenario: Mipmaps build a full chain and apply mip filtering
- **WHEN** a script creates a texture with a mip chain (`mipmaps: true`) from
  an ImageData larger than one pixel and draws it minified
- **THEN** the texture has mip levels down to 1×1 and minification blends
  across them, differing from the same draw with `mipmaps` omitted

#### Scenario: Mipmaps default off
- **WHEN** `mipmaps` is omitted or `false`
- **THEN** the texture has a single level and minification never selects a
  minified mip level

#### Scenario: Invalid sampler options throw
- **WHEN** `createTexture` receives an unknown option field, an unsupported
  wrap or filter value, or a non-boolean `mipmaps`
- **THEN** the call throws `TypeError` and creates no texture

#### Scenario: Invalid mipmap option throws
- **WHEN** `createTexture` receives a `mipmaps` value that is present but not a
  boolean
- **THEN** the call throws `TypeError` and creates no texture

#### Scenario: Dynamic texture shows updated pixels
- **WHEN** a script creates a texture with `dynamic: true` from an ImageData,
  draws it full-frame, then calls `update` with a differently colored
  same-size ImageData and draws it again in the same frame
- **THEN** the first draw samples the original colors and the second draw
  samples the updated colors

#### Scenario: Update requires a matching size
- **WHEN** a script calls `update` on a dynamic texture with an ImageData
  whose width or height differs from the texture
- **THEN** the call throws `TypeError` and the texture keeps its previous
  pixels

#### Scenario: Update on a default texture throws
- **WHEN** a script calls `update` on a texture created without
  `dynamic: true`
- **THEN** the call throws `TypeError` and the texture is unchanged

#### Scenario: Update on a destroyed texture throws
- **WHEN** a script calls `update` on a dynamic texture after `destroy()`
- **THEN** the call throws `TypeError`

#### Scenario: Recorded draws sample the latest pixels at playback
- **WHEN** a script records a draw of a dynamic texture, then updates the
  texture, then the display list plays
- **THEN** the played draw shows the updated pixels, not the pixels current
  when the draw was recorded

#### Scenario: Dynamic and mipmap options are exclusive
- **WHEN** a script creates a texture with both `dynamic: true` and
  `mipmaps: true`
- **THEN** the call throws `TypeError` and creates no texture

#### Scenario: Dynamic texture is CPU-only without a surface
- **WHEN** a `--script` run creates a texture with `dynamic: true` and calls
  `update` on it with a valid same-size ImageData
- **THEN** the call succeeds, size queries still work, and nothing is
  uploaded or rendered

### Requirement: Blending modes
`setBlendMode(mode)` SHALL select how recorded draws that do not carry their
own blend combine with the existing frame content: `'alpha'` (source-over
weighted by source alpha), `'additive'` (destination plus source weighted by
source alpha), and `'subtractive'` (destination minus source weighted by
source alpha, clamped at zero). The selected mode SHALL be the engine's blend
**render state**. The engine SHALL reset the blend render state to `'alpha'`
at the start of every frame, so a mode set at load time does not carry into
later frames; the default at frame start SHALL be `'alpha'`.

The blend render state SHALL apply to every draw record type that does not
specify a per-object blend: 2D quads and sprite batches, 3D mesh surfaces
whose bound material does not specify a blend, and billboards. The state
SHALL be value-snapshotted into each record at record time (ADR 0019), so a
recorded draw MUST NOT observe a later `setBlendMode` change. A draw that
supplies a per-object `blend` override SHALL use that value instead of the
frame state. Particle systems SHALL use their own configured blend when they
have one and otherwise the frame state in effect when `drawParticles` is
recorded. Draws recorded before a `setBlendMode` call MUST NOT be affected.

#### Scenario: Alpha is the default
- **WHEN** a partially transparent quad is drawn without ever calling
  `setBlendMode`
- **THEN** it blends over the background with source-over alpha

#### Scenario: Additive and subtractive modes
- **WHEN** the same quad is drawn with `'additive'` and with
  `'subtractive'` in separate frames
- **THEN** the additive frame is brighter than the alpha frame and the
  subtractive frame is darker, per the equations above

#### Scenario: Mode is value-snapshotted per record
- **WHEN** a script records a quad, switches the blend mode, records another
  quad
- **THEN** playback blends each quad with the mode active at its record time

#### Scenario: The state resets every frame
- **WHEN** a script calls `setBlendMode('additive')` at load time and records
  a quad in a later frame without calling `setBlendMode` again
- **THEN** the quad uses `'alpha'`, because the frame began by resetting the
  blend render state

#### Scenario: Per-object override wins over the frame state
- **WHEN** the frame's blend state is `'additive'` and a draw supplies its own
  `blend` of `'subtractive'`
- **THEN** only that draw is subtractive and other draws in the frame keep the
  frame state

#### Scenario: Invalid mode throws
- **WHEN** `setBlendMode` is called with an unknown mode string, a non-string,
  or no argument
- **THEN** the call throws `TypeError` and the blend render state is unchanged

### Requirement: Display list record and playback
All `draw*` calls SHALL record into an internal per-frame display list that
is played back after the frame hooks return; there SHALL be no
script-visible flush and no script-visible inspection of records. The
renderer MAY re-order records for efficiency, but reordering MUST be a
stable sort by an explicit sort key: records with equal keys MUST play back
in record order, so overlapping draws with equal keys keep painter's order.
The list SHALL enforce a documented hard per-frame record budget; exceeding
it SHALL stop the run by throwing (exit non-zero per the error conventions).

#### Scenario: Painter's order within a sort key
- **WHEN** two overlapping quads using the same texture are recorded in a
  known order
- **THEN** the later-recorded quad appears on top

#### Scenario: No manual flush
- **WHEN** a render hook only records draws and never calls a flush-like
  function
- **THEN** the frame still appears on screen

#### Scenario: Record budget overflow throws
- **WHEN** a script records more draws in one frame than the documented
  budget allows
- **THEN** the run stops with a thrown error and a non-zero exit code

### Requirement: Frame clear color
`setClearColor(color)` SHALL set the color the frame is cleared with before
draws play back; the default SHALL be opaque black. The clear color is
plain engine state: the most recent value at frame start applies.

#### Scenario: Custom clear color
- **WHEN** a script sets `setClearColor([0, 1, 0, 1])` and records nothing
- **THEN** the frame is fully green

### Requirement: Batched 2D sprite drawing

`efx.graphics.drawSprites(texture, sprites, opts?)` SHALL record one textured 2D quad per
entry in `sprites`, each exactly equivalent to a `drawQuad(texture, sprite.x,
sprite.y, sprite)` call with the entry's fields. It SHALL be C-implemented
mid-level and 2D-only: sprites SHALL be placed and transformed in the current
2D camera frame and SHALL NOT be oriented in 3D or depth-tested.

`texture` SHALL be required and MUST be a live Texture or RenderTarget —
otherwise the call SHALL throw `TypeError` and record nothing. `sprites` SHALL
be a required array; a non-array value SHALL throw `TypeError`. Each entry
SHALL be an object carrying `x` and `y` (required finite numbers, frame
pixels) plus the `drawQuad` options `size`, `sourceRect`, `color`, `rotation`,
`scale`, and `origin`, with the same types, defaults, and error behavior as
`drawQuad`. If any entry is invalid, the call SHALL throw (`TypeError` or
`RangeError` as appropriate) and SHALL record none of the call's sprites.

The optional trailing `opts` bag SHALL accept only `blend`, a batch-level
blend mode string (`'alpha'` | `'additive'` | `'subtractive'`) applied to
every sprite recorded by the call, and `palette`, a batch-level integer
`0..255` palette row (default `0`) applied to every sprite recorded by the
call; an unknown field, an invalid `blend` value, or an invalid `palette`
value SHALL throw (`TypeError` for wrong types, `RangeError` for an
out-of-range integer) and record none of the call's sprites. Each
recorded sprite SHALL snapshot the 2D camera in effect at the time of the
call, the batch blend: `opts.blend` when supplied, otherwise the frame's
blend render state at call time, and the selected batch palette. There SHALL
be no per-entry `blend` or `palette` field.
The sprites SHALL play back in entry order, consistent with the display-list
painter's-order contract. Consecutive sprites sharing a texture, blend mode,
and palette selection SHALL render identically to the equivalent sequence of
individual `drawQuad`
calls.

#### Scenario: Equivalent to individual quad draws

- **WHEN** a script calls `drawSprites(tex, entries)` in one frame and, in
  another frame, calls `drawQuad` once per entry with the same `x`, `y`, and
  options
- **THEN** the two frames are pixel-identical

#### Scenario: Per-sprite options apply

- **WHEN** entries use `sourceRect` atlas regions, `rotation`, `scale`,
  `color`, and `origin`
- **THEN** each sprite is drawn exactly as the corresponding `drawQuad` call
  would draw it

#### Scenario: Batch blend applies to every sprite

- **WHEN** `drawSprites(tex, entries, { blend: 'additive' })` is recorded while
  the frame state is `'alpha'`
- **THEN** every sprite in the call is additive and a subsequent `drawQuad`
  without a `blend` uses the frame state

#### Scenario: Entry order is painter's order

- **WHEN** two overlapping sprites are supplied with the same texture, in a
  known order
- **THEN** the later entry appears on top

#### Scenario: Invalid argument records nothing

- **WHEN** `drawSprites` is called with a non-array `sprites`, with a missing
  or destroyed texture, with an entry missing `x`/`y` or holding an invalid
  option, or with an unknown `opts` field or invalid `blend` or `palette`
- **THEN** the call throws (`TypeError` or `RangeError` as appropriate) and
  records no sprites from the call

#### Scenario: Empty array records nothing

- **WHEN** `drawSprites` is called with an empty array
- **THEN** the call succeeds and records no draws

### Requirement: Filled rectangle drawing

`drawRect(x, y, width, height, opts?)` SHALL record one filled, axis-aligned
rectangle. `x`/`y` SHALL place its top-left corner in the current 2D frame
pixels; `width`/`height` SHALL be finite numbers. A finite component ≤ 0 SHALL
be a degenerate draw that records nothing and throws nothing. Non-numeric
values SHALL throw `TypeError`; non-finite values SHALL throw `RangeError`.

#### Scenario: Default rectangle fill

- **WHEN** `drawRect(20, 30, 100, 40)` is recorded in a 640×480 frame
- **THEN** a white rectangle covers `x` 20..120 and `y` 30..70 and the rest of
  the frame is unchanged

#### Scenario: Rectangle color and transform

- **WHEN** `drawRect(20, 30, 100, 40, { color: [1, 0, 0, 1], rotation: 90,
  scale: 2 })` is recorded
- **THEN** a red 200×80 rectangle is drawn rotated 90° clockwise around its
  default center pivot

#### Scenario: Degenerate rectangle records nothing

- **WHEN** `drawRect` is called with width 0, height 0, or a negative
  dimension between two valid draws
- **THEN** no error is thrown and the frame is identical to one where the
  degenerate calls were absent

#### Scenario: Invalid rectangle dimensions throw

- **WHEN** `drawRect` receives a missing dimension, a string dimension, or an
  infinite dimension
- **THEN** the call throws `TypeError` or `RangeError` respectively and
  records nothing

### Requirement: Filled circle drawing

`drawCircle(x, y, radius, opts?)` SHALL record one filled circle centered at
`x`/`y` in the current 2D frame pixels. `radius` SHALL be a finite number; a
finite radius ≤ 0 SHALL be a degenerate no-op. `opts.segments` SHALL select the
rim subdivision count as an integer in `3..4096` (default 32). The tessellation
SHALL be a triangle fan whose first rim point is on the `+x` axis and advances
clockwise in the y-down frame.

#### Scenario: Circle is centered on the requested point

- **WHEN** `drawCircle(320, 240, 100)` is recorded in a 640×480 frame
- **THEN** the filled region is centered at `(320, 240)` and extends 100 pixels
  in every direction within the tessellation error

#### Scenario: Segment count changes the tessellation deterministically

- **WHEN** the same circle is recorded with `segments: 3`, `segments: 32`, and
  the default
- **THEN** the default is identical to `segments: 32`, and the `segments: 3`
  draw is a triangle covering a smaller area

#### Scenario: Degenerate circle records nothing

- **WHEN** `drawCircle` is called with radius 0 or a negative radius
- **THEN** no error is thrown and no shape is recorded

#### Scenario: Invalid circle arguments throw

- **WHEN** `drawCircle` receives a non-numeric radius, an infinite radius, a
  non-integer `segments`, or `segments` outside `3..4096`
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Filled polygon drawing

`drawPolygon(points, opts?)` SHALL record one filled simple polygon from
`points`, an array of `[x, y]` pairs in current 2D frame pixels. It SHALL accept
concave simple polygons and triangulate them deterministically. At least three
finite points SHALL be required; malformed points or more than 4096 points SHALL
throw `TypeError` or `RangeError`. Zero-area input SHALL be a degenerate no-op;
winding SHALL NOT change the filled region.

#### Scenario: Concave polygon fills its interior

- **WHEN** a star-shaped simple polygon is recorded
- **THEN** the entire enclosed area is filled, including the concave points,
  and no triangle covers the outside of the polygon

#### Scenario: Winding does not change the fill

- **WHEN** the same polygon points are supplied clockwise and
  counter-clockwise
- **THEN** both calls record the same filled region

#### Scenario: Degenerate polygon records nothing

- **WHEN** the points are collinear, all identical, or enclose zero area
- **THEN** no error is thrown and no shape is recorded

#### Scenario: Invalid polygon points throw

- **WHEN** `drawPolygon` receives fewer than three points, a point that is not
  a two-number array, a non-finite coordinate, or more than 4096 points
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Shape option semantics

Shape fills SHALL accept `color` (default opaque white), `rotation` (degrees
clockwise, default 0), `scale` (uniform, default 1, > 0), `origin` (Vec2), and
`blend` (per-draw override). Each record SHALL snapshot the 2D camera and blend
state at call time. Unknown fields or wrong types SHALL throw `TypeError`;
non-finite values SHALL throw `RangeError`. `origin` is shape-local: from the
rectangle's top-left, the circle's center, or the polygon's bounding-box center.

#### Scenario: Origin changes the rotation pivot

- **WHEN** a rectangle is recorded with `origin: [0, 0]` and rotation 90 and
  another with the default origin
- **THEN** the first rotates around its top-left corner and the second around
  its center

#### Scenario: Camera state is snapshotted per record

- **WHEN** a shape is recorded, then `setCamera2D` changes the view, then
  another shape is recorded
- **THEN** each shape renders with the camera state at its own record time

#### Scenario: Per-draw blend overrides the frame state

- **WHEN** the frame blend state is `alpha` and a shape is recorded with
  `blend: 'additive'`
- **THEN** only that shape is additive and a later shape without `blend` uses
  the frame state at its record time

#### Scenario: Invalid shape options throw

- **WHEN** a shape call receives an unknown option field, a wrong-typed
  `color`/`origin`/`blend`, a non-finite `rotation`, or a `scale` ≤ 0
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Shape display-list behavior

Shape fills SHALL be display-list records, not native resources: one shape call
SHALL record one triangle batch in painter's order. Consecutive shape records
and white-textured quad records sharing a blend MAY batch into the same 2D
strip; shape geometry SHALL count toward the existing per-frame display-list
budget. Shapes SHALL record in surface-less run modes and SHALL respect
render-target segmentation and the active blend state.

#### Scenario: Painter's order includes shapes

- **WHEN** a shape is recorded between two overlapping quads
- **THEN** the shape is covered by the later quad and covers the earlier one

#### Scenario: Shape geometry is budgeted

- **WHEN** a script records shape geometry until the per-frame display-list
  budget is exceeded
- **THEN** the run stops with the documented budget error and a non-zero exit
  code

#### Scenario: Shapes record without a rendering surface

- **WHEN** a `--script` run calls `drawRect`, `drawCircle`, or `drawPolygon`
- **THEN** the calls succeed without uploading or rendering anything

#### Scenario: Shapes render inside a render target

- **WHEN** a shape is recorded between `beginRenderTarget` and
  `endRenderTarget`
- **THEN** the shape appears in the target's content exactly as the equivalent
  quad draw would, with the target's coordinate orientation

#### Scenario: No shape resource is exposed

- **WHEN** a script calls a shape verb and enumerates `efx.graphics`
- **THEN** the call returns `undefined`, no `Shape`/`ShapeData` class or handle
  exists, and there is no shape destroy path

### Requirement: 2D shape line mode

The shape verbs SHALL accept `mode: 'fill' | 'line'` (default `'fill'`). Line
mode SHALL stroke the closed boundary centered on it with `lineWidth` (default
1, frame pixels). Fill mode is unchanged. The shape's rotation, scale, and
origin SHALL transform the whole stroke, including its width.

#### Scenario: Default mode remains fill

- **WHEN** `drawRect`, `drawCircle`, or `drawPolygon` is called without `mode`
- **THEN** the result is identical to the tier-1 filled shape

#### Scenario: Closed shapes stroke their boundary

- **WHEN** a rectangle, circle, or polygon is recorded with `mode: 'line'` and
  `lineWidth: 4`
- **THEN** a 4-pixel band centered on the closed boundary is drawn, the
  interior is untouched, and the band joins at every vertex

#### Scenario: Stroke transforms with the shape

- **WHEN** a line-mode rectangle is recorded with rotation, scale, and an
  explicit origin
- **THEN** the entire stroke rotates and scales with the shape, including its
  line width

### Requirement: Line mode validation and extreme widths

Line mode SHALL treat a finite `lineWidth` ≤ 0 as a no-op, throw `TypeError`
for a non-numeric width or unknown `mode`, and throw `RangeError` for a
non-finite width. A stroke at least as wide as a rect/circle's minimum extent
SHALL fill its outer extent. Stroke records SHALL inherit the tier-1 camera,
blend, target, and display-list contract.

#### Scenario: Over-wide rect and circle strokes fill their outer extent

- **WHEN** a rect's `lineWidth` is at least its smaller side, or a circle's
  `lineWidth` is at least twice its radius
- **THEN** the whole outer stroke extent is filled without an interior hole

#### Scenario: Invalid line mode arguments throw

- **WHEN** a shape receives an unknown `mode`, a non-numeric `lineWidth`, or an
  infinite `lineWidth`
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

#### Scenario: Stroke camera and blend are snapshotted

- **WHEN** a stroke is recorded, then `setCamera2D` or `setBlendMode` changes,
  then another stroke is recorded
- **THEN** each stroke renders with the camera and blend state at its own
  record time

### Requirement: Miter and bevel joins

Line mode SHALL accept `join: 'miter' | 'bevel'` (default `'miter'`) and
`miterLimit` (default 4, finite, ≥ 1). A miter join SHALL use the adjacent
offset intersection; when its miter-length/line-width ratio exceeds
`miterLimit`, the join SHALL bevel. `join: 'bevel'` always bevels. At sharp
concave vertices the inner side SHALL bevel when its offset would overshoot, so
a translucent stroke does not double-blend at joins. Self-intersecting paths
are unsupported.

#### Scenario: Right-angle corners miter

- **WHEN** a line-mode rectangle is recorded with the default join and limit
- **THEN** each corner is a sharp mitered corner, not a chamfer

#### Scenario: Miter limit falls back to bevel

- **WHEN** a polygon has a corner sharper than `miterLimit: 4` allows and is
  recorded with the default miter join
- **THEN** that corner is beveled; the same corner with `miterLimit: 10` draws
  a mitered point

#### Scenario: Explicit bevel join

- **WHEN** a shape is recorded with `join: 'bevel'`
- **THEN** every corner is chamfered regardless of the miter limit

#### Scenario: Translucent joins do not double-blend

- **WHEN** a translucent wide stroke is recorded around a sharp or concave
  vertex
- **THEN** the joined area has the same opacity as the straight segments, with
  no darker overlap patch

#### Scenario: Invalid join settings throw

- **WHEN** a shape receives an unknown `join`, a non-numeric `miterLimit`, a
  non-finite limit, or a limit below 1
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Polyline drawing and caps

`drawLine(points, opts?)` SHALL record one open polyline from two or more
`[x, y]` points in frame pixels, with joins at interior vertices and caps at
the ends; it SHALL NOT close the path. Consecutive duplicate points SHALL be
skipped; fewer than two distinct points SHALL be a no-op. `cap` SHALL be
`'butt'` (default) or `'square'`; square extends half the line width past each
endpoint. A one-point input, malformed points, or more than 4096 points SHALL
throw; `lineWidth` ≤ 0 records nothing.

#### Scenario: Two-point line with butt caps

- **WHEN** `drawLine([[10, 20], [110, 20]], { lineWidth: 4 })` is recorded
- **THEN** a 4-pixel horizontal band ends exactly at x=10 and x=110 with
  perpendicular ends

#### Scenario: Multi-point line joins at interior vertices

- **WHEN** a polyline with three or more points is recorded
- **THEN** each interior vertex uses the selected join and only the two outer
  ends receive caps

#### Scenario: Square caps extend the line

- **WHEN** the same two-point line is recorded with `cap: 'square'`
- **THEN** the band extends half the line width beyond each endpoint along the
  segment direction

#### Scenario: Duplicate points are skipped

- **WHEN** a polyline contains repeated consecutive coordinates but still has
  at least two distinct points
- **THEN** the zero-length segments are ignored and the visible line is
  unchanged; a path with fewer than two distinct points records nothing

#### Scenario: Invalid polyline arguments throw

- **WHEN** `drawLine` receives one point, a point that is not a two-number
  array, a non-finite coordinate, more than 4096 points, an unknown `cap`, or a
  non-numeric `lineWidth`
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

#### Scenario: Closed outlines use polygon line mode

- **WHEN** a caller needs a closed outline
- **THEN** `drawPolygon` with `mode: 'line'` closes the path and applies joins
  at every vertex, while `drawLine` never closes it

### Requirement: 2D playback across interleaved 3D records

Every 2D draw record type — textured quads, text quads, sprite batches, and
shape triangle batches — SHALL render identically to the same record sequence
without 3D records when a 3D mesh record precedes it, follows it, or sits
between two of its records. The renderer MUST NOT drop, reorder, merge, or
corrupt a 2D record because of an intervening record of another kind.

Interleaving SHALL NOT change painter's order among 2D records, render-target
segmentation, per-record camera and blend snapshots, or the sampled region of
a 2D texture. In particular, a glyph-atlas texture bound by a text record
SHALL sample the same region and content after any 3D records as it would
without them.

#### Scenario: Text batch after a skinned mesh
- **WHEN** a frame records a skinned-mesh draw and then a substantial text
  batch using a font baked before the 3D draw
- **THEN** every text record plays back, the glyphs sample the baked atlas,
  and no text record is lost or garbled

#### Scenario: Interleaved 2D records keep painter's order
- **WHEN** a frame records overlapping 2D quads with a 3D mesh record between
  two of them
- **THEN** the 2D quads keep their record order relative to each other, and
  the interleaved mesh record does not change which 2D quad is on top

#### Scenario: 2D texture sampling is unchanged by 3D records
- **WHEN** a 2D quad samples a known region of a texture before and after a 3D
  mesh record in the same frame
- **THEN** both draws sample the same region and render the same pixels in
  their uncovered areas

#### Scenario: Render-target segments stay isolated
- **WHEN** 2D records inside a `beginRenderTarget`/`endRenderTarget` segment
  are interleaved with 3D records
- **THEN** each segment's 2D content lands in its own surface exactly as it
  does without 3D records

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

### Requirement: Indexed8 image format

`createImageData` SHALL accept `format: 'indexed8'`: `pixels` is a flat array
or `Uint8Array` of exactly `width × height` bytes, each a palette index.
Wrong lengths SHALL throw `RangeError`; unsupported formats SHALL throw
`RangeError`. `format` defaults to `'rgba8'`. The returned `ImageData` has
the same `width`/`height` and `destroy()` lifecycle as RGBA8 data.

#### Scenario: Indexed image is built from one byte per pixel

- **WHEN** a script calls `createImageData(2, 2, new Uint8Array([0, 1, 2, 3]), { format: 'indexed8' })`
- **THEN** it receives a live `ImageData` with width 2 and height 2 that can be
  passed to `createTexture`

#### Scenario: Indexed image length is validated

- **WHEN** `createImageData` is called with `format: 'indexed8'` and a pixel array whose length is not `width × height`
- **THEN** the call throws `RangeError` and returns no ImageData

#### Scenario: Unsupported image format is rejected

- **WHEN** `createImageData` is called with `format: 'rgb565'` or another unsupported value
- **THEN** the call throws `RangeError` and returns no ImageData

### Requirement: Indexed texture upload and sampling

`createTexture` SHALL upload an `'indexed8'` ImageData as a single-channel
`R8` texture sampled nearest and without mipmaps; `filter: 'linear'` and
`mipmaps: true` SHALL throw `TypeError`. `wrap` and `dynamic` follow normal
rules; `update` accepts only same-size `'indexed8'` data and rejects
`'rgba8'` with `TypeError`.

#### Scenario: Indexed texture draws with nearest sampling

- **WHEN** a script creates an indexed texture from a known index image with
  no `filter` option and draws it enlarged
- **THEN** the texture samples nearest-neighbor texels and the texture reports
  the source `width` and `height`

#### Scenario: Linear filtering and mipmaps are rejected for indexed textures

- **WHEN** `createTexture` receives an `'indexed8'` ImageData with `filter: 'linear'` or `mipmaps: true`
- **THEN** the call throws `TypeError` and creates no texture

#### Scenario: Dynamic indexed texture updates match the format

- **WHEN** a dynamic indexed texture is created, then updated with a same-size `'indexed8'` ImageData and drawn, and later updated with an `'rgba8'` ImageData
- **THEN** the valid update replaces the indices and the later `'rgba8'` update throws `TypeError` without changing the texture

#### Scenario: Indexed texture in CPU-only mode

- **WHEN** a `--script` run creates an indexed texture and records a draw of it
- **THEN** creation and recording are accepted without a rendering surface and `width`/`height` report the source size

### Requirement: Fixed palette table

The engine SHALL own a fixed 256×256 RGBA8 palette table: 256 palette rows,
each with 256 colors. All rows SHALL start as the opaque identity grayscale
ramp; row 0 is the default palette. The table is engine-owned fixed value
state, not a resource class or slot bank; changes persist until game
swap/reset and are visible to every draw played after the call, including
earlier records in the same frame.

#### Scenario: Default palette 0 renders grayscale indices

- **WHEN** a script creates an indexed texture holding indices `0, 64, 128, 255` and draws it without changing any palette
- **THEN** the resulting texels render as opaque grayscale ramps matching those index values

#### Scenario: Palette updates are visible at playback

- **WHEN** a script records a draw using palette row 1, then calls `setPalette(1, newColors)`, and the frame plays
- **THEN** the played draw uses `newColors`, not the row contents at record time

#### Scenario: Palette state is CPU-only without a surface

- **WHEN** a `--script` run calls `setPalette(0, colors)` and records a draw of an indexed texture
- **THEN** validation succeeds and palette state is stored without a GPU upload

### Requirement: Palette updates

`efx.graphics.setPalette(index, colors)` SHALL replace one palette table row,
requiring an integer `index` in `0..255` and exactly 256 `Color` values (3-
or 4-component). Invalid input SHALL throw `TypeError`/`RangeError` and leave
the previous row unchanged; calls are accepted without a rendering surface
and upload nothing there.

#### Scenario: setPalette replaces a palette row

- **WHEN** a script calls `setPalette(2, colors)` with 256 distinct colors and draws an indexed texture with `palette: 2`
- **THEN** each index samples the corresponding color from row 2, including that color's alpha

#### Scenario: Invalid palette updates leave the row unchanged

- **WHEN** `setPalette` is called with a non-integer or out-of-range index, a wrong-length colors array, or an invalid color entry
- **THEN** the call throws `TypeError` or `RangeError` and the previous palette row remains in effect

### Requirement: Paletted draw selection

Indexed textures SHALL render through an engine-owned palette-lookup path
with the palette row as a per-draw uniform. Draws select a row with `palette`
(integer `0..255`, default `0`); the looked-up color is multiplied by the
draw tint and blended normally. Invalid palette values SHALL throw and record
nothing. RGBA8 draws keep the existing path and ignore palette.

#### Scenario: Per-draw palette selects a row

- **WHEN** the same indexed texture is drawn twice in a frame with `palette: 1` and `palette: 2`, where those rows hold different colors
- **THEN** the two draws show the colors of their respective palette rows

#### Scenario: Draw tint and blending apply after palette lookup

- **WHEN** an indexed draw with palette row 3 is tinted with `color: [1, 0.5, 0.5, 1]` and uses an additive or alpha blend
- **THEN** the palette color is multiplied by the tint and blended like an equivalent RGBA8 texture

#### Scenario: Invalid palette option throws and records nothing

- **WHEN** `drawQuad`, `drawSprites`, `drawBillboard`, or `createParticleSystem` receives a non-integer or out-of-range `palette` value
- **THEN** the call throws `TypeError` or `RangeError` and records/creates nothing

#### Scenario: RGBA8 draws keep the existing path

- **WHEN** a script draws RGBA8 textures with and without a `palette` option, alongside the existing golden scenes
- **THEN** the rendered frames are pixel-identical to the pre-change output

### Requirement: Paletted batching

Consecutive indexed draws sharing texture, blend mode, clip rect, and palette
row SHALL coalesce into one draw run; a palette change SHALL start a new run.
RGBA8 runs SHALL NOT split on palette because RGBA8 draws ignore it.

#### Scenario: Palette changes break batching without changing output

- **WHEN** consecutive indexed draws alternate palette rows and are played back
- **THEN** each run resolves its own palette row and the frame matches per-draw playback

#### Scenario: Same-palette draws share a run

- **WHEN** several consecutive indexed draws share a texture, blend, clip, and palette row
- **THEN** playback issues one draw run and the frame is identical to per-draw playback

#### Scenario: RGBA8 batching ignores palette

- **WHEN** consecutive RGBA8 draws differ only by a supplied `palette` option
- **THEN** they remain in the same draw run and render identically to draws without the option

### Requirement: Indexed texture sampling compatibility

An indexed Texture SHALL be accepted everywhere the quad shader path samples
a texture — `drawQuad`, `drawSprites`, `drawBillboard`, and particle systems
— and SHALL be rejected with `TypeError` when bound as a 3D mesh material map
or alpha mask, where the RGBA material shader would otherwise sample a
single-channel index as red. RenderTargets and RGBA8 Textures remain accepted
wherever Textures are accepted.

#### Scenario: Indexed texture is rejected as a material map

- **WHEN** a script passes a live indexed Texture as a mesh material `map` or `alphaMask`
- **THEN** the binding call throws `TypeError` and does not bind the map

#### Scenario: Indexed texture is accepted for sprite paths

- **WHEN** an indexed Texture is passed to `drawQuad`, `drawSprites`, `drawBillboard`, or `createParticleSystem`
- **THEN** the call succeeds and records draws using palette lookup

### Requirement: Region texture updates

On a `dynamic: true` Texture, `update(imageData, x, y, opts?)` SHALL place
the whole ImageData or its optional `opts.sourceRect` crop at integer pixel
offset `(x, y)`, preserving texels outside that rectangle. `x`, `y`, and
`sourceRect` fields are integers; `opts` accepts only `sourceRect`. The
single-argument exact-size `update(imageData)` is unchanged. Validation is
atomic, updates in a frame apply in call order, and every draw played in the
frame sees the final state.

#### Scenario: Region update replaces only its destination rectangle
- **WHEN** a script creates a 64×64 dynamic RGBA8 texture from known colors,
  calls `update` with a 16×16 differently colored ImageData at `(24, 16)`,
  and draws it full-frame
- **THEN** the 16×16 destination area shows the new colors and every texel
  outside it keeps the original colors

#### Scenario: Region update content persists without further updates
- **WHEN** a script performs a region update in one frame and draws the
  texture in a later frame without another update
- **THEN** the patched region and the unchanged surrounding texels are both
  still present

#### Scenario: Source rectangle uploads only its crop
- **WHEN** a script calls `update` with a larger ImageData, destination
  `(x, y)`, and `opts.sourceRect` selecting a sub-rectangle, then draws the
  texture
- **THEN** only the cropped pixels appear at `(x, y)` and destination texels
  outside that rectangle are unchanged

#### Scenario: Indexed texture region update preserves surrounding indices
- **WHEN** a script updates an `indexed8` dynamic texture from an `indexed8`
  ImageData at an offset, including a crop whose row width is not a multiple
  of four bytes, and draws it with a palette
- **THEN** the destination indices show the new palette colors and all
  surrounding indices and colors are unchanged

#### Scenario: Multiple updates in one frame apply in call order
- **WHEN** a script calls the region overload several times on one texture in
  the same frame, including overlapping destination rectangles, then records
  draws
- **THEN** the updates apply in call order with the last write winning on
  overlap, and every draw played in that frame samples the final state

#### Scenario: Invalid region coordinates or bounds throw RangeError
- **WHEN** a script passes non-integer or non-finite coordinates, a zero or
  negative source extent, or a destination/source rectangle extending outside
  its texture or ImageData bounds
- **THEN** the call throws `RangeError` and leaves every texel unchanged

#### Scenario: Region update rejects invalid arguments with TypeError
- **WHEN** a script passes a non-ImageData value, a wrong-typed coordinate,
  a non-object options value, an unknown option field, a malformed
  `sourceRect`, a non-dynamic or destroyed texture, or an ImageData whose
  pixel format differs from the texture
- **THEN** the call throws `TypeError` and leaves every texel unchanged

#### Scenario: Region update is CPU-only without a rendering surface
- **WHEN** a `--script` run creates a dynamic texture and calls the region
  overload with valid arguments
- **THEN** the call succeeds, `width` and `height` still report the texture
  size, and nothing is uploaded or rendered
