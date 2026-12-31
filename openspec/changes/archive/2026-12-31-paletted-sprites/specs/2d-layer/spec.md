# Spec Delta

## MODIFIED Requirements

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

## ADDED Requirements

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
