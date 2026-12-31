[**EFX API**](../README.md)

***

[EFX API](../README.md) / EfxGraphics

# Interface: EfxGraphics

## Methods

### beginRenderTarget()

> **beginRenderTarget**(`rt`): `void`

Redirect subsequently recorded draws into a render target, clearing it on entry.

#### Parameters

##### rt

[`EfxRenderTarget`](EfxRenderTarget.md)

Target to draw into.

#### Returns

`void`

***

### createFont()

> **createFont**(`fontData`, `size`, `opts?`): [`EfxFont`](EfxFont.md)

Bake a fixed glyph atlas from FontData.

#### Parameters

##### fontData

[`EfxFontData`](EfxFontData.md)

Parsed source font.

##### size

`number`

Pixel size baked into the atlas (must be > 0).

##### opts?

Optional charset, gutter, filter, and baked effects.

###### filter?

`"linear"` \| `"nearest"`

Atlas sampler filter (default `'linear'`).

###### glyphs?

`string`

Codepoints to bake; defaults to the printable Latin-1 set.

###### outline?

[`FontOutline`](FontOutline.md) \| `null`

Baked outline ring; `null`/omitted bakes none.

###### padding?

`number`

Atlas gutter in pixels (default 1).

###### shadow?

[`FontShadow`](FontShadow.md) \| `null`

Baked blurred shadow; `null`/omitted bakes none.

#### Returns

[`EfxFont`](EfxFont.md)

The baked Font.

***

### createImageData()

> **createImageData**(`width`, `height`, `pixels`, `opts?`): [`EfxImageData`](EfxImageData.md)

Build CPU pixels as an ImageData.

#### Parameters

##### width

`number`

Image width in pixels (must be > 0).

##### height

`number`

Image height in pixels (must be > 0).

##### pixels

`number`[] \| `Uint8Array`\<`ArrayBufferLike`\>

Flat RGBA8 bytes of length `width * height * 4`, or palette-index bytes of length `width * height` with `{ format: 'indexed8' }`.

##### opts?

Optional pixel format (`'rgba8'` default or `'indexed8'`).

###### format?

`"rgba8"` \| `"indexed8"`

Pixel format (default `'rgba8'`). `'rgba8'` takes `width * height * 4`
bytes in RGBA order; `'indexed8'` takes `width * height` palette-index
bytes (each a color index `0..255`), for use with an indexed texture.

#### Returns

[`EfxImageData`](EfxImageData.md)

The new ImageData.

***

### createMesh()

> **createMesh**(`meshData`): [`EfxMesh`](EfxMesh.md)

Upload all surfaces of MeshData to a GPU mesh.

#### Parameters

##### meshData

[`EfxMeshData`](EfxMeshData.md)

Source CPU mesh data.

#### Returns

[`EfxMesh`](EfxMesh.md)

The new GPU mesh.

***

### createMeshData()

> **createMeshData**(`surfaces`, `materials?`, `opts?`): [`EfxMeshData`](EfxMeshData.md)

Build multi-surface MeshData from a surface list.

#### Parameters

##### surfaces

[`MeshSurfaceData`](MeshSurfaceData.md)[]

1..16 surfaces, each a Godot surface / glTF primitive.

##### materials?

([`Material`](Material.md) \| `null`)[]

Optional parallel array; `null` selects the engine default.

##### opts?

Optional bag; `bounds` replaces the engine-computed mesh
  bounds (used by frustum culling) with the given box.

###### bounds?

\{ `max`: [`Vec3`](../type-aliases/Vec3.md); `min`: [`Vec3`](../type-aliases/Vec3.md); \}

Box replacing the engine-computed bounds (the axis-aligned hull of all
surface positions). Stored verbatim — an inverted box fails open at
cull time. Use it when post-processing MeshData moves geometry outside
the original positions, or to cover a skinned mesh's whole animation.

###### bounds.max

[`Vec3`](../type-aliases/Vec3.md)

###### bounds.min

[`Vec3`](../type-aliases/Vec3.md)

#### Returns

[`EfxMeshData`](EfxMeshData.md)

The new CPU MeshData.

***

### createParticleSystem()

> **createParticleSystem**(`texture`, `max`, `lifetime`, `opts?`): [`EfxParticleSystem`](EfxParticleSystem.md)

Create a native-backed CPU particle system.

#### Parameters

##### texture

[`EfxSample`](../type-aliases/EfxSample.md)

Live texture or render target for every particle quad.

##### max

`number`

Maximum live particles (integer, 1..65536).

##### lifetime

`number` \| \[`number`, `number`\]

Particle lifetime in seconds: a number or `[min, max]`.

##### opts?

[`ParticleSystemCreateOptions`](ParticleSystemCreateOptions.md)

Optional emitter, motion, appearance, and blending options.

#### Returns

[`EfxParticleSystem`](EfxParticleSystem.md)

The new particle system.

***

### createRenderTarget()

> **createRenderTarget**(`width`, `height`): [`EfxRenderTarget`](EfxRenderTarget.md)

Create a GPU render target with a color and depth attachment.

#### Parameters

##### width

`number`

Target width in pixels (positive integer, 1..4096).

##### height

`number`

Target height in pixels (positive integer, 1..4096).

#### Returns

[`EfxRenderTarget`](EfxRenderTarget.md)

The new render target.

***

### createTexture()

> **createTexture**(`imageData`, `opts?`): [`EfxTexture`](EfxTexture.md)

Upload ImageData to a GPU texture.

Indexed data is uploaded as a single-channel texture sampled with nearest
filtering and no mipmaps; linear filtering and mipmaps throw `TypeError`
for indexed data. Dynamic updates must use the same pixel format as the
texture.

#### Parameters

##### imageData

[`EfxImageData`](EfxImageData.md)

Source pixels.

##### opts?

Optional wrap, filter, and mipmap settings.

###### dynamic?

`boolean`

Create the texture for streaming pixel updates via
`EfxTexture.update` (default `false`). Dynamic textures are
single-level: combining `dynamic: true` with `mipmaps: true` throws
`TypeError`. Updates must match the texture's pixel format.

###### filter?

`"linear"` \| `"nearest"`

Texture filter (default `'linear'`; indexed textures default to and
require `'nearest'`); also drives the mipmap filter.

###### mipmaps?

`boolean`

Build and use a full mip chain (default `false`). Indexed textures do
not support mipmaps (`mipmaps: true` throws `TypeError`).

###### wrap?

`"repeat"` \| `"clamp"` \| `"mirror"`

Texture wrap mode (default `'repeat'`).

#### Returns

[`EfxTexture`](EfxTexture.md)

The new texture.

***

### drawBillboard()

> **drawBillboard**(`texture`, `pos`, `opts?`): `void`

Record one world-space billboard quad.

#### Parameters

##### texture

[`EfxSample`](../type-aliases/EfxSample.md)

Live texture or render target to sample (the thing drawn leads).

##### pos

[`Vec3`](../type-aliases/Vec3.md)

World position `[x, y, z]`.

##### opts?

Optional size, tint, facing, and depth options.

###### blend?

[`EfxBlendMode`](../type-aliases/EfxBlendMode.md)

Blend mode for this billboard; overrides the frame's blend state for this draw only.

###### color?

[`Color`](../type-aliases/Color.md)

Tint `[r, g, b, a]` (default opaque white).

###### depthTest?

`boolean`

Depth-test against opaque geometry (default `true`); never writes depth.

###### facing?

[`EfxFacing`](../type-aliases/EfxFacing.md)

`'view'` (default, full camera-facing), `'y'` (world-up), or `'plane'` (fixed oriented plane).

###### normal?

[`Vec3`](../type-aliases/Vec3.md)

Plane orientation normal for `facing: 'plane'` (default `[0, 1, 0]`).

###### palette?

`number`

Palette row `0..255` selecting the fixed palette table entry when the
texture is an indexed texture (default `0`); ignored for RGBA8 textures.

###### rotation?

`number`

In-plane rotation in degrees (default 0).

###### size?

`number` \| [`Vec2`](../type-aliases/Vec2.md)

World-unit size: a single number or `[w, h]` (default 1).

###### sourceRect?

[`SourceRect`](SourceRect.md)

Texture-pixel atlas region; defaults to the full texture.

#### Returns

`void`

***

### drawCircle()

> **drawCircle**(`x`, `y`, `radius`, `opts?`): `void`

Record one circle, filled by default or stroked in line mode.

#### Parameters

##### x

`number`

Circle center x in frame pixels.

##### y

`number`

Circle center y in frame pixels.

##### radius

`number`

Circle radius in frame pixels (finite; ≤ 0 is a no-op).

##### opts?

[`DrawCircleOptions`](DrawCircleOptions.md)

Optional mode, color, transform, pivot, stroke controls, blend, and segment count.

#### Returns

`void`

***

### drawLine()

> **drawLine**(`points`, `opts?`): `void`

Record one open polyline with miter/bevel joins and butt/square caps.

`drawLine` is always stroked and never closes the path. Consecutive
duplicate points are skipped, and fewer than two distinct points is a
no-op. Use `drawPolygon` with `mode: 'line'` for a closed outline.

#### Parameters

##### points

[`Vec2`](../type-aliases/Vec2.md)[]

Two or more `[x, y]` points in frame pixels (at most 4096).

##### opts?

[`DrawLineOptions`](DrawLineOptions.md)

Optional color, width, join, miter limit, cap, and blend.

#### Returns

`void`

***

### drawMesh()

> **drawMesh**(`mesh`, `opts?`): `void`

Draw a whole mesh, depth-tested, under the recorded 3D camera.

The draw is frustum-culled by default: a mesh whose transformed bounds
lie fully outside the current 3D camera's view records nothing (skinned
draws are never culled). Pass `cull: false` to disable.

#### Parameters

##### mesh

[`EfxMesh`](EfxMesh.md)

Live mesh to draw (required positional argument).

##### opts?

Optional transform, tint, skinned flag, depth-write, and frustum-cull flag.

###### color?

[`Color`](../type-aliases/Color.md)

Tint multiplying vertex colors (default opaque white).

###### cull?

`boolean`

Frustum culling (default `true`). When `true`, the draw is skipped
entirely when the mesh's bounds, transformed by `transform`, lie fully
outside the current 3D camera's view (posed/skinned draws are never
culled — bind-pose bounds do not describe posed geometry). `false`
disables the test for this draw. This is *frustum* culling only —
unrelated to face culling.

###### depthWrite?

`boolean`

Depth writing (default `true`). When `false`, the mesh is depth-tested but
does not write depth, so later geometry is never occluded by it — used to
draw a camera-locked sky before the scene.

###### skinned?

`boolean`

`true` draws the current CPU-posed vertices; absent/false the bind pose.

###### transform?

[`Mat4`](../type-aliases/Mat4.md)

Column-major transform (default identity).

#### Returns

`void`

***

### drawParticles()

> **drawParticles**(`system`): `void`

Record one batch for a particle system's live particles.

#### Parameters

##### system

[`EfxParticleSystem`](EfxParticleSystem.md)

System whose live particles to draw.

#### Returns

`void`

***

### drawPolygon()

> **drawPolygon**(`points`, `opts?`): `void`

Record one simple polygon, filled by default or stroked closed in line
mode. Concave polygons are supported; self-intersecting input is not.

#### Parameters

##### points

[`Vec2`](../type-aliases/Vec2.md)[]

Polygon points in frame pixels.

##### opts?

[`DrawShapeOptions`](DrawShapeOptions.md)

Optional mode, color, transform, pivot, stroke controls, and blend.

#### Returns

`void`

***

### drawQuad()

> **drawQuad**(`texture`, `x`, `y`, `opts?`): `void`

Record one textured quad.

#### Parameters

##### texture

[`EfxSample`](../type-aliases/EfxSample.md)

Live texture or render target to sample (the thing drawn leads).

##### x

`number`

Quad top-left x in frame pixels.

##### y

`number`

Quad top-left y in frame pixels.

##### opts?

Optional tint, transform, size, origin, source rect, and blend.

###### blend?

[`EfxBlendMode`](../type-aliases/EfxBlendMode.md)

Blend mode for this quad; overrides the frame's blend state for this draw only.

###### color?

[`Color`](../type-aliases/Color.md)

Tint `[r, g, b, a]` (default opaque white).

###### origin?

[`Vec2`](../type-aliases/Vec2.md)

Pivot `[px, py]` in quad-local pixels for rotation/scale (default the size's center).

###### palette?

`number`

Palette row `0..255` selecting the fixed palette table entry used when
`texture` is an indexed texture (default `0`). Ignored for RGBA8
textures and render targets; the looked-up color is multiplied by `color`.

###### rotation?

`number`

Rotation in degrees clockwise (default 0).

###### scale?

`number`

Uniform scale factor applied after the size is determined (default 1, must be > 0).

###### size?

[`Vec2`](../type-aliases/Vec2.md)

Quad size `[width, height]` in frame pixels; defaults to the source rect or texture size.

###### sourceRect?

[`SourceRect`](SourceRect.md)

Texture-pixel region to sample; defaults to the full texture.

#### Returns

`void`

***

### drawRect()

> **drawRect**(`x`, `y`, `width`, `height`, `opts?`): `void`

Record one rectangle, filled by default or stroked in line mode.

#### Parameters

##### x

`number`

Rectangle top-left x in frame pixels.

##### y

`number`

Rectangle top-left y in frame pixels.

##### width

`number`

Rectangle width in frame pixels (finite; ≤ 0 is a no-op).

##### height

`number`

Rectangle height in frame pixels (finite; ≤ 0 is a no-op).

##### opts?

[`DrawShapeOptions`](DrawShapeOptions.md)

Optional mode, color, transform, pivot, stroke controls, and blend.

#### Returns

`void`

***

### drawSprites()

> **drawSprites**(`texture`, `sprites`, `opts?`): `void`

Record a batch of 2D sprite quads from one texture.

#### Parameters

##### texture

[`EfxSample`](../type-aliases/EfxSample.md)

Live texture or render target to sample.

##### sprites

`object`[]

One options bag per quad; validation is atomic.

##### opts?

Optional batch-level blend mode.

###### blend?

[`EfxBlendMode`](../type-aliases/EfxBlendMode.md)

Blend mode applied to every sprite in the batch; overrides the frame's blend state.

###### palette?

`number`

Palette row `0..255` applied to every sprite in the batch (default `0`);
used by indexed textures and ignored for RGBA8 textures.

#### Returns

`void`

***

### drawText()

> **drawText**(`text`, `font`, `x`, `y`, `opts?`): [`TextBounds`](TextBounds.md)

Lay out and record 2D text quads.

#### Parameters

##### text

`string`

Text to draw (supports newlines).

##### font

[`EfxFont`](EfxFont.md)

Baked font to draw with.

##### x

`number`

Anchor x in frame pixels.

##### y

`number`

Anchor y in frame pixels.

##### opts?

Optional alignment, wrap, colors, rotation, and scale.

###### align?

`"left"` \| `"center"` \| `"right"` \| `"justify"`

Horizontal alignment (default `'left'`); `'justify'` requires `width`.

###### color?

[`Color`](../type-aliases/Color.md)

Fill color (default opaque white).

###### lineHeight?

`number`

Line advance in pixels; defaults to the font's `lineHeight`.

###### outlineColor?

[`Color`](../type-aliases/Color.md)

Baked-outline color (default black).

###### rotation?

`number`

Rotation in degrees about the anchor (default 0).

###### scale?

`number`

Uniform scale (default 1).

###### shadowColor?

[`Color`](../type-aliases/Color.md)

Baked-shadow color (default black).

###### valign?

`"top"` \| `"middle"` \| `"bottom"`

Vertical alignment relative to `y` (default `'top'`).

###### width?

`number`

Wrap width in pixels; required for `'justify'`.

#### Returns

[`TextBounds`](TextBounds.md)

The laid-out bounds.

***

### endRenderTarget()

> **endRenderTarget**(): `void`

Return to the default target.

#### Returns

`void`

***

### loadAnimationLibrary()

> **loadAnimationLibrary**(`path`): [`EfxAnimationLibrary`](EfxAnimationLibrary.md)

Load every animation in a glTF/GLB asset into an independent library.
Equivalent to `loadGltf(path).createAnimationLibrary()` plus document
cleanup.

#### Parameters

##### path

`string`

Resource-root-relative path.

#### Returns

[`EfxAnimationLibrary`](EfxAnimationLibrary.md)

A live AnimationLibrary.

***

### loadFontData()

> **loadFontData**(`path`): [`EfxFontData`](EfxFontData.md)

Parse a `.ttf`/`.otf` font into FontData.

#### Parameters

##### path

`string`

Resource-root-relative path.

#### Returns

[`EfxFontData`](EfxFontData.md)

The parsed FontData.

***

### loadGltf()

> **loadGltf**(`path`): [`EfxGltfDocument`](EfxGltfDocument.md)

Load a glTF/GLB container for extracting multiple resources. Extracted
resources own deep copies and remain valid after `doc.destroy()`.

#### Parameters

##### path

`string`

Resource-root-relative path.

#### Returns

[`EfxGltfDocument`](EfxGltfDocument.md)

A live GltfDocument.

***

### loadImage()

> **loadImage**(`path`): [`EfxImageData`](EfxImageData.md)

Decode a PNG/JPEG image resource to RGBA8.

#### Parameters

##### path

`string`

Resource-root-relative path.

#### Returns

[`EfxImageData`](EfxImageData.md)

The decoded ImageData.

***

### loadIndexedImage()

> **loadIndexedImage**(`path`): [`IndexedImage`](IndexedImage.md)

Decode an indexed PNG resource to raw palette indices and its palette.

Supports PNG color type 3 (indexed), bit depth 8, non-interlaced, with
PLTE and optional tRNS; returns a live `indexed8` ImageData holding the
original indices plus 256 `Color` entries (unused entries transparent).
Compose with `setPalette` and `createTexture` to draw it.

#### Parameters

##### path

`string`

Resource-root-relative path.

#### Returns

[`IndexedImage`](IndexedImage.md)

`{ image, palette }`.

***

### loadMeshData()

> **loadMeshData**(`path`, `opts?`): [`EfxMeshData`](EfxMeshData.md)

Import a glTF/GLB mesh (materials converted and bound per surface).

#### Parameters

##### path

`string`

Resource-root-relative path.

##### opts?

Optional mesh selector.

###### mesh?

`string` \| `number`

Mesh selector: a non-negative index or a mesh name; defaults to the first mesh.

#### Returns

[`EfxMeshData`](EfxMeshData.md)

The imported CPU MeshData.

***

### makeCapsule()

> **makeCapsule**(`opts?`): [`EfxMeshData`](EfxMeshData.md)

Build single-surface vertical capsule MeshData.

#### Parameters

##### opts?

Optional radius, height, segments, and bound material.

###### height?

`number`

Total tip-to-tip length including caps; must be >= 2 * radius (default 2).

###### material?

[`Material`](Material.md) \| `null`

Material bound to the primitive's single surface; `null` = engine default.

###### radius?

`number`

Capsule radius (default 1, must be > 0).

###### segments?

`number`

Longitude/latitude subdivisions (positive integer, default 16).

#### Returns

[`EfxMeshData`](EfxMeshData.md)

The new CPU MeshData.

***

### makeCube()

> **makeCube**(`opts?`): [`EfxMeshData`](EfxMeshData.md)

Build single-surface cube MeshData.

#### Parameters

##### opts?

Optional size and bound material.

###### inverted?

`boolean`

Point normals inward and reverse winding so the inside renders (default `false`).

###### material?

[`Material`](Material.md) \| `null`

Material bound to the primitive's single surface; `null` = engine default.

###### size?

`number`

Edge length (default 1, must be > 0).

#### Returns

[`EfxMeshData`](EfxMeshData.md)

The new CPU MeshData.

***

### makeHeightfield()

> **makeHeightfield**(`image`, `opts?`): [`EfxMeshData`](EfxMeshData.md)

Build single-surface heightfield MeshData from an image's per-pixel
luminance: a grid in the XZ plane facing `+Y`, centered on the origin,
where Rec. 709 luminance (0..1, alpha ignored) becomes vertex height.
uv maps the full image, so the loaded image textures the field with no
rewrapping; normals follow the sampled surface. Builds can be large —
one vertex per sampled pixel — so `step` decimates big heightmaps.

#### Parameters

##### image

[`EfxImageData`](EfxImageData.md)

Source pixels (from `loadImage`, `createImageData`, or
               `noise.imageData`).

##### opts?

Optional region, decimation step, height scale, world
              size, and bound material.

###### height?

`number`

World-space height scale (default 1): vertex y is the pixel's Rec. 709
luminance times this. Luminance 0 maps to y = 0, luminance 1 to
y = `height`. Must be finite; may be negative to invert.

###### material?

[`Material`](Material.md) \| `null`

Material bound to the primitive's single surface; `null` = engine default.

###### region?

\[`number`, `number`, `number`, `number`\]

Source sub-rect `[x, y, w, h]` in pixels (non-negative integers,
`w`/`h` positive; default: the whole image). Clamped to the image
bounds; a region that is degenerate after clamping throws
`RangeError`.

###### size?

`number`

World-space x extent (default: the region's pixel width, i.e. one
world unit per pixel). The z extent follows the region's aspect ratio
so texels stay square. Must be > 0.

###### step?

`number`

Decimation stride: sample every `step`-th pixel in x and y
(positive integer, default 1). The grid is
`floor((regionW - 1) / step) + 1` columns (rows analogously); fewer
than 2 columns or rows throws `RangeError`.

#### Returns

[`EfxMeshData`](EfxMeshData.md)

The new CPU MeshData.

***

### makePlane()

> **makePlane**(`opts?`): [`EfxMeshData`](EfxMeshData.md)

Build single-surface plane MeshData (on XZ, facing +Y).

#### Parameters

##### opts?

Optional size, segments, and bound material.

###### material?

[`Material`](Material.md) \| `null`

Material bound to the primitive's single surface; `null` = engine default.

###### segments?

`number`

Grid subdivisions per side (positive integer, default 1).

###### size?

`number`

Edge length (default 1, must be > 0).

###### uvs?

`number` \| \[`number`, `number`\]

UV span: a positive number tiles both axes (default 1), or `[u, v]`
tiles each axis independently.

#### Returns

[`EfxMeshData`](EfxMeshData.md)

The new CPU MeshData.

***

### makeSphere()

> **makeSphere**(`opts?`): [`EfxMeshData`](EfxMeshData.md)

Build single-surface UV sphere MeshData.

#### Parameters

##### opts?

Optional radius, segments, and bound material.

###### inverted?

`boolean`

Point normals inward and reverse winding so the inside renders (default `false`); use for a sky dome.

###### material?

[`Material`](Material.md) \| `null`

Material bound to the primitive's single surface; `null` = engine default.

###### radius?

`number`

Sphere radius (default 1, must be > 0).

###### segments?

`number`

Longitude/latitude subdivisions (positive integer, default 16).

#### Returns

[`EfxMeshData`](EfxMeshData.md)

The new CPU MeshData.

***

### screenRay()

> **screenRay**(`x`, `y`): [`ScreenRay`](ScreenRay.md)

Cast a world-space ray through a frame-space screen point under the
current 3D camera. `x, y` use the same space mouse input reports (the
active 2D frame; the rendering surface when no frame was set), so
`screenRay(...efx.mouse.position)` picks what the cursor is over.

#### Parameters

##### x

`number`

Screen x in frame pixels.

##### y

`number`

Screen y in frame pixels.

#### Returns

[`ScreenRay`](ScreenRay.md)

The ray `{ origin, direction }` (eye position, unit direction); throws `Error` before any `setCamera3D`.

***

### setAmbientLight()

> **setAmbientLight**(`color`): `void`

Set the scene ambient light, the flat unshadowed fill used by lit mesh
surfaces that do not supply their own `Material.ambient` colour.

A material's explicit ambient colour replaces this colour for that surface;
an omitted colour inherits the value captured when each `drawMesh` was
recorded, so a mid-frame change affects only later draws. The state
persists across frames until changed, like the lights and cameras, and a
game swap resets it to black. Unlit materials, 2D quads, billboards, and
particles ignore it. It is applied before fog and is not scaled by
directional shadows.

#### Parameters

##### color

[`Color`](../type-aliases/Color.md) \| `null`

Ambient color, or `null` to disable it (the default black).

#### Returns

`void`

***

### setBlendMode()

> **setBlendMode**(`mode`): `void`

Set the frame-local blend render state.

Applies to draws that do not carry their own `blend` (2D quads and
sprite batches, mesh surfaces without a material blend, and billboards).
The engine resets it to `'alpha'` at the start of every frame, so set it
inside the render hook. Particle systems without a configured `blend`
inherit it at draw time.

#### Parameters

##### mode

[`EfxBlendMode`](../type-aliases/EfxBlendMode.md)

`'alpha'` (frame default), `'additive'`, or `'subtractive'`.

#### Returns

`void`

***

### setCamera2D()

> **setCamera2D**(`opts`): `void`

Set the 2D virtual pixel frame and its projection state.

#### Parameters

##### opts

Frame, center, zoom, and rotation.

###### frame?

[`Vec2`](../type-aliases/Vec2.md)

Virtual resolution `[width, height]`; defaults to the current window size.

###### rotation?

`number`

Rotation in degrees around the frame center (default 0).

###### x?

`number`

World x shown at the frame center (default: frame center).

###### y?

`number`

World y shown at the frame center (default: frame center).

###### zoom?

`number`

Zoom factor around the frame center (default 1, must be > 0).

#### Returns

`void`

***

### setCamera3D()

> **setCamera3D**(`pos`, `target`, `fov`, `opts?`): `void`

Set the single 3D camera (separate from the 2D frame).

#### Parameters

##### pos

[`Vec3`](../type-aliases/Vec3.md)

Camera position in world units.

##### target

[`Vec3`](../type-aliases/Vec3.md)

Point the camera looks at, in world units.

##### fov

`number`

Vertical field of view in degrees.

##### opts?

Optional near and far clip planes.

###### far?

`number`

Far plane distance (default 100).

###### near?

`number`

Near plane distance (default 0.1).

#### Returns

`void`

***

### setClearColor()

> **setClearColor**(`color`): `void`

Set the frame clear color.

#### Parameters

##### color

[`Color`](../type-aliases/Color.md)

Clear color `[r, g, b, a]` (default black).

#### Returns

`void`

***

### setClipRect()

> **setClipRect**(`rect`): `void`

Set the single 2D rectangular clip, or clear it with `null`.

The rectangle is in 2D frame pixels (screen space): the 2D camera's pan,
zoom, and rotation move the drawn content under a fixed clip window. It
clips `drawQuad`, `drawSprites`, `drawText`, and the shape/line verbs,
including draws into an active RenderTarget and a RenderTarget sampled as
a texture. It does not clip meshes, billboards, particles, post effects,
or clears.

The clip is frame-local state reset to "no clip" at the start of every
frame, and each call replaces the previous rectangle (there is no nesting
or restore). The rectangle is snapshotted into each draw record, so a
later call never changes an earlier draw.

#### Parameters

##### rect

[`ClipRect`](ClipRect.md) \| `null`

Axis-aligned rectangle in frame pixels, or `null` to clear.

#### Returns

`void`

***

### setDirectionalLight()

> **setDirectionalLight**(`opts`): `void`

Set the single directional light.

#### Parameters

##### opts

\{ `color`: [`Color`](../type-aliases/Color.md); `dir`: [`Vec3`](../type-aliases/Vec3.md); \} \| `null`

Light options, or `null` to disable it.

###### Type Literal

\{ `color`: [`Color`](../type-aliases/Color.md); `dir`: [`Vec3`](../type-aliases/Vec3.md); \}

Light options, or `null` to disable it.

###### color

[`Color`](../type-aliases/Color.md)

Light color `[r, g, b, a]` (alpha ignored).

###### dir

[`Vec3`](../type-aliases/Vec3.md)

Direction the light travels (the direction to the light is `-dir`).

***

`null`

#### Returns

`void`

***

### setFog()

> **setFog**(`opts`): `void`

Set the engine-wide fog (mesh draws only; unlit materials are
unaffected). Distance-based: linear `near`→`far` ramp, or exponential
density falloff. Fragments blend toward the fog color after lighting.

Fog affects mesh draws only — billboards, particles and 2D quads are
unaffected — and never unlit materials, so unlit-rendered skyboxes stay
crisp above a fogged scene. For seamless horizons set the clear color
to the fog color: the engine does not tint the clear color for you.

#### Parameters

##### opts

\{ `color`: [`Color`](../type-aliases/Color.md); `density?`: `number`; `far?`: `number`; `mode?`: `"linear"` \| `"exp"` \| `"exp2"`; `near?`: `number`; \} \| `null`

Fog options, or `null` to disable fog (the default).

###### Type Literal

\{ `color`: [`Color`](../type-aliases/Color.md); `density?`: `number`; `far?`: `number`; `mode?`: `"linear"` \| `"exp"` \| `"exp2"`; `near?`: `number`; \}

Fog options, or `null` to disable fog (the default).

###### color

[`Color`](../type-aliases/Color.md)

Fog color `[r, g, b, a]` (alpha ignored).

###### density?

`number`

Exp modes: fog density (`> 0`).

###### far?

`number`

Linear mode: full fog at this distance.

###### mode?

`"linear"` \| `"exp"` \| `"exp2"`

Fog model (default `'linear'`).

###### near?

`number`

Linear mode: fog starts at this distance (`0 <= near < far`).

***

`null`

#### Returns

`void`

***

### setLight()

> **setLight**(`slot`, `opts`): `void`

Set a point-light slot.

#### Parameters

##### slot

`number`

Slot index `0..3`.

##### opts

\{ `color`: [`Color`](../type-aliases/Color.md); `pos`: [`Vec3`](../type-aliases/Vec3.md); `range?`: `number`; \} \| `null`

Light options, or `null` to disable the slot.

###### Type Literal

\{ `color`: [`Color`](../type-aliases/Color.md); `pos`: [`Vec3`](../type-aliases/Vec3.md); `range?`: `number`; \}

Light options, or `null` to disable the slot.

###### color

[`Color`](../type-aliases/Color.md)

Light color `[r, g, b, a]` (alpha ignored).

###### pos

[`Vec3`](../type-aliases/Vec3.md)

Light position in world units.

###### range?

`number`

Attenuation radius (finite, >= 0; default 0 = no falloff).

***

`null`

#### Returns

`void`

***

### setPalette()

> **setPalette**(`index`, `colors`): `void`

Set one row of the fixed 256-palette table used by indexed textures.

The engine owns a fixed 256×256 RGBA8 palette table (256 palettes × 256
colors). All rows start as the opaque identity grayscale ramp, so palette
row 0 renders an indexed texture as grayscale until replaced. This is
persistent plain engine state (like the cameras and lights), not a
resource class or slot bank: it resets to the default ramp on a game
swap, and changes are visible to every draw played after the call
(including records created earlier in the same frame).

#### Parameters

##### index

`number`

Palette row, an integer in `0..255` (palette 0 is the default).

##### colors

[`Color`](../type-aliases/Color.md)[]

Exactly 256 `Color` entries (`[r, g, b]` or `[r, g, b, a]`).

#### Returns

`void`

***

### setPostEffects()

> **setPostEffects**(`list`): `void`

Set the declarative post-effect chain.

#### Parameters

##### list

[`EfxPostEffect`](../type-aliases/EfxPostEffect.md)[] \| `null`

Up to 8 effect entries, or `null`/`[]` to clear the chain.

#### Returns

`void`

***

### setRenderScale()

> **setRenderScale**(`scale`, `opts?`): `void`

Set the scene-resolution scale and final blit filter.

`scale: 2` with `filter: 'linear'` is 2× supersampling: cleaner edges and
text for four times the scene fragments. The engine-owned scene target is
clamped to its maximum target dimension, so a very large surface resolves
the chain at the cap instead of dropping it.

#### Parameters

##### scale

`number`

Scene resolution ratio in `(0, 2]` (default 1).

##### opts?

Optional blit filter.

###### filter?

`"linear"` \| `"nearest"`

Final blit filter (default `'linear'`).

#### Returns

`void`

#### Example

```js
efx.graphics.setRenderScale(2, { filter: 'linear' }); // supersampled
efx.graphics.setRenderScale(1);                       // native
```

***

### setShadows()

> **setShadows**(`enabled`): `void`

Enable or disable the directional-light shadow map.

Shadowing is a frame-global renderer effect, not a per-draw option: the
state persists across frames until changed (like the cameras and lights)
and a game swap turns it off. When enabled and a directional light is
present, the engine renders one automatically fitted shadow map per frame
over a fixed near range (30 world units) of the view and darkens only the
directional light's contribution; receivers beyond that range stay lit.
Ambient, emissive, point lights, and fog are unchanged. Opaque and alpha-mask meshes cast
(including skinned meshes); `'blend'` surfaces and `depthWrite: false`
draws do not. Unlit materials do not receive shadows, while unlit opaque
geometry still casts. There is no shadow-map resource, resolution, bias,
or shadow camera exposed to scripts.

#### Parameters

##### enabled

`boolean`

Whether directional shadows are enabled.

#### Returns

`void`

***

### setViewport3D()

> **setViewport3D**(`rect`): `void`

Set the single 3D viewport, or restore the full surface with `null`.

The rectangle is in 2D frame pixels. It maps to the active surface
(window or RenderTarget, including render scale), and the mapped surface
rect's width divided by its height is the 3D projection aspect. NDC maps
into the sub-rectangle, so 3D stays round even when the 2D frame
stretches non-uniformly.

The viewport limits `drawMesh`, `drawBillboard`, `drawParticles`, and
3D physics debug lines. It does not affect 2D draws, the 2D clip, post
effects, or clears. The pass still clears color and depth for the whole
surface; depth is shared across overlapping viewports.

Unlike `setClipRect`, the viewport is persistent state like
`setCamera3D`: it does not reset each frame, and a game swap resets it to
the full surface. Each call replaces the previous rectangle (no nesting),
and the rect is snapshotted into each 3D record so sequential viewports
are possible.

#### Parameters

##### rect

[`ViewportRect`](ViewportRect.md) \| `null`

Axis-aligned rectangle in frame pixels, or `null` to restore
              the full surface.

#### Returns

`void`

## Properties

### whiteTexture

> `readonly` **whiteTexture**: [`EfxTexture`](EfxTexture.md)

Engine-owned 1×1 opaque-white texture usable in any draw (read-only;
`destroy()` on it throws).
