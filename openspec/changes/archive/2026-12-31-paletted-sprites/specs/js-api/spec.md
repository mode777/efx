# Spec Delta

## MODIFIED Requirements

### Requirement: Graphics namespace API

The script API SHALL expose the graphics drawing, state, and resource surface
as the sub-namespace `efx.graphics` of the single `efx` object, with no new
free globals. `efx.graphics` SHALL contain exactly these function members,
each with its unchanged name, signature, semantics, defaults, layer tag, and
error behavior: `beginRenderTarget`, `createFont`, `createImageData`,
`createMesh`, `createMeshData`, `createParticleSystem`, `createRenderTarget`,
`createTexture`, `drawBillboard`, `drawCircle`, `drawLine`, `drawMesh`,
`drawParticles`, `drawPolygon`, `drawQuad`, `drawRect`, `drawSprites`,
`drawText`, `endRenderTarget`, `loadAnimationLibrary`, `loadFontData`,
`loadGltf`, `loadImage`, `loadIndexedImage`, `loadMeshData`, `makeCapsule`,
`makeCube`, `makeHeightfield`, `makePlane`, `makeSphere`, `screenRay`,
`setAmbientLight`, `setBlendMode`, `setCamera2D`, `setCamera3D`,
`setClearColor`, `setClipRect`, `setDirectionalLight`, `setFog`, `setLight`,
`setPalette`, `setPostEffects`, `setRenderScale`, `setShadows`, and
`setViewport3D` —
plus the engine-owned read-only `whiteTexture` Texture property.
`setAmbientLight` SHALL take a `Color` or `null` and configure the scene
ambient defined by the `lighting` capability; it adds no resource, class, or
slot bank. `setClipRect` SHALL take a `ClipRect` value or `null` and configure
the single 2D clip defined by the `2d-layer` capability; it adds no resource,
class, or slot bank, and it SHALL NOT clip 3D, billboard, particle, post-effect,
or clear output. `setViewport3D` SHALL take a `ViewportRect` value or `null`
and configure the single 3D viewport defined by the `3d-core` capability; it
adds no resource, class, or slot bank, and it SHALL NOT clip 2D output, post
effects, or clears. `setPalette` SHALL configure the fixed palette table
defined by the `2d-layer` capability; it adds no resource, class, or slot
bank. `loadIndexedImage` SHALL decode indexed PNGs per the `resource-loading`
capability. The operations on a native-backed class instance SHALL be methods on
that class, not free functions: `poseMesh`, `setMeshSurfaceMaterial`,
`setAnimationLibrary`, and `measureText` SHALL NOT be members of
`efx.graphics` (see the Resource operation methods requirement). None of these
names SHALL also exist as members of the `efx` root: the move is a hard cut
with no deprecated root aliases and no compatibility shims. The `efx` root
SHALL keep only the runtime/lifecycle members (`log`, `quit`, the `args`
property, `registerUpdateHook`, `registerRenderHook`) and the domain
sub-namespaces (`math`, `io`, `color`, `keyboard`, `mouse`, `window`, `physics`,
`gamepad`, `audio`, `time`); `whiteTexture`, `loadText`, and the math helpers
are no longer root members.
The sub-namespace
SHALL exist on every runtime binding (quickjs desktop and the Emscripten web
bridge) with identical membership, and every entry SHALL behave identically
across them. The generated reference (`docs/api/` from
`gallery/src/api/efx.d.ts`), the guidelines (`docs/js-api.md`), and this
capability's sibling requirements SHALL use the `efx.graphics.*` paths.

#### Scenario: Graphics functions are reachable through the sub-namespace
- **WHEN** a script calls `efx.graphics.drawQuad(...)` — and likewise every
  other listed member — without imports or setup
- **THEN** the call succeeds on every target platform with the exact
  behavior it had at the root before the move

#### Scenario: White texture lives in the graphics sub-namespace
- **WHEN** a script reads `efx.graphics.whiteTexture` and `efx.whiteTexture`
- **THEN** the first is the engine-owned 1×1 opaque-white `Texture` (same
  object on every read; `destroy()` throws) and the second is absent

#### Scenario: No root aliases remain
- **WHEN** a script reads any moved name at the root (for example
  `efx.drawQuad`, `efx.makeCube`, or `efx.whiteTexture`) and enumerates
  `efx.graphics`
- **THEN** the moved names are absent from the root, `efx.graphics` holds
  exactly the listed members, and the root exposes only the lifecycle
  facilities and the domain sub-namespaces

#### Scenario: Resource operations are not graphics members
- **WHEN** a script reads `efx.graphics.measureText`, `efx.graphics.poseMesh`,
  and `efx.graphics.setMeshSurfaceMaterial` and enumerates `efx.graphics`
- **THEN** all three are absent from `efx.graphics`, and the equivalent
  operations exist only as `Font.measure`, `Mesh.pose`, and
  `Mesh.setSurfaceMaterial`

#### Scenario: The move changes no observable behavior
- **WHEN** the in-repo script corpus (golden scenes, portable script tests,
  curated samples) is re-pathed from `efx.<fn>` to `efx.graphics.<fn>` (and
  `efx.whiteTexture` to `efx.graphics.whiteTexture`) and run through both
  runtimes
- **THEN** every golden frame stays pixel-identical, the cross-runtime
  error catalog stays byte-identical, and no signature, default, or error
  message changes

#### Scenario: Shadow toggle is a graphics member
- **WHEN** a script calls `efx.graphics.setShadows(true)` and reads
  `efx.setShadows`
- **THEN** the first call succeeds, the second is absent, and no shadow-map
  resource or class is exposed

#### Scenario: Scene ambient setter is a graphics member
- **WHEN** a script calls `efx.graphics.setAmbientLight([0.1, 0.12, 0.16, 1])`
  and `efx.graphics.setAmbientLight(null)` and reads `efx.setAmbientLight`
- **THEN** both calls succeed, the root member is absent, and no ambient
  resource, class, or slot bank is exposed

#### Scenario: Document and animation loaders are graphics members
- **WHEN** a script calls `efx.graphics.loadGltf(path)` and
  `efx.graphics.loadAnimationLibrary(path)`
- **THEN** both are members of `efx.graphics` (not the root), and
  `loadAnimationLibrary` is a one-shot library loader while `loadGltf`
  returns a document

#### Scenario: Shape fill verbs are graphics members
- **WHEN** a script calls `efx.graphics.drawRect(0, 0, 8, 8)`,
  `efx.graphics.drawCircle(0, 0, 4)`, and
  `efx.graphics.drawPolygon([[0, 0], [8, 0], [4, 8]])` and reads the same
  names on the `efx` root
- **THEN** all three calls succeed, the root names are absent, and no shape
  resource or class is exposed

#### Scenario: Polyline verb is a graphics member
- **WHEN** a script calls `efx.graphics.drawLine([[0, 0], [8, 8]])` and reads
  `efx.drawLine`
- **THEN** the call succeeds, the root name is absent, and no line or shape
  resource or class is exposed

#### Scenario: Clip setter is a graphics member
- **WHEN** a script calls `efx.graphics.setClipRect({ x: 0, y: 0, w: 8, h: 8 })`
  and `efx.graphics.setClipRect(null)` and reads `efx.setClipRect`
- **THEN** both calls succeed, the root name is absent, and no clip resource or
  class is exposed

#### Scenario: Viewport setter is a graphics member
- **WHEN** a script calls
  `efx.graphics.setViewport3D({ x: 0, y: 0, w: 320, h: 180 })` and
  `efx.graphics.setViewport3D(null)` and reads `efx.setViewport3D`
- **THEN** both calls succeed, the root name is absent, and no viewport
  resource or class is exposed

### Requirement: Resource loading and texture composition

The script API SHALL provide a resource-loading layer that reads files from
the resource root by relative path and returns engine resources. Each function
SHALL be tagged with its layer in the reference: `efx.io.loadText` and
`efx.io.loadData` — members of the `efx.io` sub-namespace — and
`efx.graphics.loadImage` and `efx.graphics.loadIndexedImage` are
C-implemented loaders. There SHALL be no separate
texture loader: a texture is created by composing the public API,
`efx.graphics.createTexture(efx.graphics.loadImage(path), opts?)` (or
`createTexture(loadIndexedImage(path).image, opts?)` with palette setup),
matching the
mesh flow where `createMesh` consumes `loadMeshData`. Loading SHALL be
synchronous from the script's point of view on every target. A missing,
unreadable, or undecodable resource SHALL throw a standard ES6 `Error`; a
malformed path argument SHALL throw `TypeError`. The reference document
(`docs/js-api.md`) and the gallery type document
(`gallery/src/api/efx.d.ts`) SHALL be updated in the same change that delivers
these functions.

#### Scenario: loadText returns decoded text
- **WHEN** a script calls `efx.io.loadText(path)` for a text resource in the root
- **THEN** it receives the file's contents as a string

#### Scenario: loadData returns raw bytes
- **WHEN** a script calls `efx.io.loadData(path)` for a binary resource in the root
- **THEN** it receives a `Uint8Array` copy of the file's bytes, with no
  decoding applied

#### Scenario: loadImage returns ImageData
- **WHEN** a script calls `efx.graphics.loadImage(path)` for a PNG or JPEG in the root
- **THEN** it receives an `ImageData` with read-only pixel dimensions and
  decoded RGBA pixels, releasable with `destroy()`

#### Scenario: Texture creation composes loadImage and createTexture
- **WHEN** a script calls `efx.graphics.createTexture(efx.graphics.loadImage(path), opts?)`
- **THEN** it receives a live `Texture` carrying the image's pixels plus any
  requested sampler and mipmap options, with the same `destroy()` lifecycle

#### Scenario: No texture-loading convenience
- **WHEN** the API reference and gallery type document are read after this
  change
- **THEN** they catalog `loadImage` and `createTexture` and do not catalog a
  `loadTexture` function

#### Scenario: Undecodable or missing resource throws
- **WHEN** a script loads a path that does not exist or is not a decodable
  image (for `loadImage` or `loadIndexedImage`)
- **THEN** the call throws an `Error` and no resource object is returned

#### Scenario: Malformed argument throws TypeError
- **WHEN** a script passes a non-string path to a load function
- **THEN** the call throws `TypeError`

#### Scenario: Indexed PNG loader composes with the palette API
- **WHEN** a script calls `efx.graphics.loadIndexedImage(path)` for an indexed PNG in the root
- **THEN** it receives an `indexed8` ImageData with read-only dimensions plus a 256-color palette, and composing `setPalette` with `createTexture` uploads an indexed texture with no separate texture loader

## ADDED Requirements

### Requirement: Palette table API

The engine SHALL expose `efx.graphics.setPalette(index, colors)` and
`efx.graphics.loadIndexedImage(path)` on desktop and web with identical
behavior. The reference SHALL document the palette table as engine-owned
fixed value state of 256 palettes × 256 colors (not a resource class or
slot bank) and `CreateImageDataOptions.format` as `'rgba8' | 'indexed8'`; the
declaration and generated reference SHALL be updated in the same change.

#### Scenario: Palette and indexed loader are cataloged

- **WHEN** the API reference is read after this change
- **THEN** it catalogs `setPalette` and `loadIndexedImage` under `efx.graphics` with their signatures, validation, and the indexed format rules

#### Scenario: Palette table is not a resource or slot bank

- **WHEN** the reference's resource classification and fixed-limits sections are read
- **THEN** the palette table is documented as fixed engine-owned value state of 256 palettes × 256 colors, no palette class or slot bank is exposed, and lights remain the only slot-based bank

#### Scenario: Type document accepts indexed calls

- **WHEN** a script type-checks `createImageData(w, h, bytes, { format: 'indexed8' })`, `setPalette(0, colors)`, `loadIndexedImage(path)`, and the per-draw `palette` options
- **THEN** the gallery type document accepts those forms and rejects invalid palette/index types and indexed format on unsupported options

### Requirement: Paletted draw options

The per-draw `palette` option (integer `0..255`, default `0`) SHALL be part
of `DrawQuadOptions`, `DrawSpritesOptions`, `DrawBillboardOptions`, and the
particle-system creation options accepted by `createParticleSystem` and
`ParticleSystem.set`. Indexed textures select that palette table row; RGBA8
textures ignore it. The reference and type document SHALL document the
option, its default, and its validation.

#### Scenario: Palette option is documented on every draw path

- **WHEN** the reference entries for `drawQuad`, `drawSprites`, `drawBillboard`, `createParticleSystem`, and `ParticleSystem.set` are read
- **THEN** each documents the `palette` option with integer `0..255` validation, default `0`, and its effect on indexed textures versus RGBA8 textures

#### Scenario: Invalid palette option is rejected on both runtimes

- **WHEN** a script passes a non-integer or out-of-range `palette` value to any documented draw path on desktop and web
- **THEN** both runtimes throw the same `TypeError` or `RangeError` and record or configure nothing

### Requirement: Palette state model

The API guidelines SHALL document the palette table as persistent plain state
(like clear color, cameras, and lights), reset on game swap/reset, not as
frame-local render state, and the palette index as a per-draw override rather
than a frame default. Palette mutations apply at playback time to every draw
played after the call. Palette lookup SHALL remain an engine-owned canned
shader path with no script-visible shader or palette resource.

#### Scenario: Guidelines document palette persistence

- **WHEN** `docs/js-api.md` is read after this change
- **THEN** it states the palette table persists until game swap/reset, `setPalette` is not a frame-local default, and `palette` is a per-draw option with default `0`

#### Scenario: Game swap resets the palette table

- **WHEN** a script sets a non-default palette, the game root is swapped, and the new script draws an indexed texture without setting a palette
- **THEN** palette row 0 renders the default grayscale ramp and no previous game's palette state leaks into the new game
