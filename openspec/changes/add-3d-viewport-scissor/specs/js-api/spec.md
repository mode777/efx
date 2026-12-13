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
`loadGltf`, `loadImage`, `loadMeshData`, `makeCapsule`, `makeCube`,
`makeHeightfield`, `makePlane`, `makeSphere`, `screenRay`, `setAmbientLight`,
`setBlendMode`, `setCamera2D`, `setCamera3D`, `setClearColor`, `setClipRect`,
`setDirectionalLight`, `setFog`, `setLight`, `setPostEffects`, `setRenderScale`,
`setShadows`, and `setViewport3D` —
plus the engine-owned read-only `whiteTexture` Texture property.
`setAmbientLight` SHALL take a `Color` or `null` and configure the scene
ambient defined by the `lighting` capability; it adds no resource, class, or
slot bank. `setClipRect` SHALL take a `ClipRect` value or `null` and configure
the single 2D clip defined by the `2d-layer` capability; it adds no resource,
class, or slot bank, and it SHALL NOT clip 3D, billboard, particle, post-effect,
or clear output. `setViewport3D` SHALL take a `ViewportRect` value or `null`
and configure the single 3D viewport defined by the `3d-core` capability; it
adds no resource, class, or slot bank, and it SHALL NOT clip 2D output, post
effects, or clears. The operations on a native-backed class instance SHALL be methods on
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
