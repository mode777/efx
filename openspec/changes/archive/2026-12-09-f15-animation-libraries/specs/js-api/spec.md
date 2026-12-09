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
`setBlendMode`, `setCamera2D`, `setCamera3D`, `setClearColor`,
`setDirectionalLight`, `setFog`, `setLight`, `setPostEffects`, `setRenderScale`,
and `setShadows` —
plus the engine-owned read-only `whiteTexture` Texture property.
`setAmbientLight` SHALL take a `Color` or `null` and configure the scene
ambient defined by the `lighting` capability; it adds no resource, class, or
slot bank. The operations on a native-backed class instance SHALL be methods on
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

### Requirement: Resource classification and fixed limits

Every engine resource type that scripts can create or reference SHALL be
classified in the reference as exactly one of: JS-managed (plain script
objects, garbage collected), native-backed class (an opaque JS object
wrapping a native handle with an explicit `destroy()` release method; such
a class MAY additionally expose documented read-only query properties, which
MUST be listed in the reference — the instances are Texture's `width` and
`height`, MeshData's and Mesh's read-only `surfaceCount` delivered by F3,
Mesh's `jointCount`, `jointNames`, and `animationLibraryNames` delivered by
F15, RenderTarget's `width` and `height` delivered by F5a, Font's `size`,
`lineHeight`, `ascent`, and `descent` delivered by F8, ParticleSystem's
`count` delivered by F11, GltfDocument's `meshNames` and `animationNames` and
AnimationLibrary's `clipNames` delivered by F15, and the physics
`Body`'s `position`, `velocity`, `contacts`, and `transform` and `Character`'s
`position`, `velocity`, and `onFloor` delivered by F12), or slot-based
(a fixed pre-allocated bank of indexed resources).
The native-backed classes SHALL be exactly: MeshData, ImageData, Mesh,
Texture, RenderTarget, FontData, Font, ParticleSystem, Body, Character,
AudioData, AudioStream, Audio, GltfDocument, and AnimationLibrary.
Skeletons SHALL remain implicit Mesh payload and SHALL NOT be a separate
resource; a mesh's imported animation clips SHALL form its initial default
library, while an external `AnimationLibrary` is a native-backed resource
whose clips are copied into mesh slots by `Mesh.setAnimationLibrary`.
Extending the class list requires a `js-api` delta. A live RenderTarget SHALL
be accepted wherever a
live Texture is accepted (quad drawing, material channel `map`s, and
`alphaMask`), referenced directly by handle with identical validation and
error behavior — the engine SHALL NOT create or expose any alias Texture
object for a RenderTarget. Phong **materials** (the parameter objects bound
per mesh surface from F4a) SHALL be classified as JS-managed: the engine
snapshots their channel values at binding time and they hold no native handle
or `destroy()`. A JS-managed material MAY carry per-channel maps that
reference native-backed `Texture` or `RenderTarget` objects (F4b; RenderTargets
accepted from F5a); the engine snapshots the texture handles at binding time
and **retains** the referenced resources while the material stays bound, so
the material does not own them and its
classification and release contract are unchanged. Post-effect chain entries
and their option bags (F5b) SHALL be classified JS-managed: plain objects
snapshotted at `setPostEffects` call time, holding no native handle and no
`destroy()`. A `ParticleSystem` SHALL be a native-backed class (F11) whose
configuration is plain value state snapshotted by the engine; it SHALL retain
the `Texture` or `RenderTarget` it draws with until the system is destroyed.
The audio classes SHALL be native-backed (F14): `AudioData` holds fully-decoded
PCM and exposes no query properties; `AudioStream` holds a compressed resource
plus an incremental decoder and exposes no query properties; `Audio` is one
playback handle with a read-only `playing` and `paused` and read-write
`volume`, `pan`, `pitch`, and `loop`, plus `stop`, `pause`, `resume`, and
`destroy()`. The engine's fixed playback bank is engine-owned and SHALL NOT be
a script-visible slot bank; scripts hold per-playback handles, not indices.
Every resource requiring
native storage MUST be a
native-backed class — released deterministically by its `destroy()`,
reclaimed by its GC finalizer if the script never calls it, and finalized
at runtime teardown — unless its count is fixed by design, in which case it
is slot-based. The runtime MUST factor native allocation sizes (CPU and GPU)
into GC pressure and MUST run collection at frame end, bounding
unreferenced native waste to roughly one frame. Resources recorded into the
display list MUST stay alive until playback completes, and a `Texture` or
`RenderTarget` referenced by a bound material map MUST stay alive until that
binding is released. The reference SHALL
document the engine's fixed limits: 4 point lights, 1 directional light,
1 camera, 16 surfaces per mesh (F3), a post-effect chain of at most
8 entries (F5b), at most 65536 particles per particle system (F11), a cap of
4 concurrent streamed sources and 32 playback voices (F14);
lights are the only slot bank.

#### Scenario: Fixed limits stated

- **WHEN** the reference document's limits section is read
- **THEN** it states 4 point lights, 1 directional light, 1 camera, 16 surfaces per mesh, the 8-entry post-effect chain cap, the 65536-particle system cap, the concurrent streamed-source cap, and 32 playback voices, matching vision.md and the 3d-core, post-fx, particles, and audio capabilities

#### Scenario: Unreleased native resource is reclaimed

- **WHEN** a script creates textures in a loop and never calls `destroy()` on them
- **THEN** the native sizes drive GC pressure, finalizers reclaim the objects within roughly a frame of them becoming unreachable, and nothing leaks at runtime shutdown

#### Scenario: Destroyed resource is safe

- **WHEN** a script calls `destroy()` on a resource that the display list recorded earlier in the same frame
- **THEN** the native release is deferred until playback completes, and subsequent use of the destroyed resource throws

#### Scenario: Query properties are documented per class

- **WHEN** the reference document's native-backed class entries are read
- **THEN** the Texture and RenderTarget entries list the read-only `width` and `height`, the MeshData and Mesh entries list the read-only `surfaceCount`, the Mesh entry additionally lists `jointCount`, `jointNames`, and `animationLibraryNames`, the GltfDocument entry lists `meshNames` and `animationNames`, the AnimationLibrary entry lists `clipNames`, the Font entry lists the read-only `size`, `lineHeight`, `ascent`, and `descent`, the ParticleSystem entry lists the read-only `count`, the Body entry lists `position`, `velocity`, `contacts`, and `transform`, the Character entry lists `position`, `velocity`, and `onFloor`, the Audio entry lists the read-only `playing` and `paused` and the read-write `volume`, `pan`, `pitch`, and `loop`, the AudioData, AudioStream, and FontData entries list none, and every other entry states that it has none

#### Scenario: Render targets are accepted wherever textures are

- **WHEN** the reference document's render-target and texture entries are read
- **THEN** they state that a live RenderTarget is accepted wherever a live Texture is accepted — `drawQuad`, material `map`s, `alphaMask` — with identical error behavior, and that no alias Texture object exists for a target

#### Scenario: Materials are classified JS-managed

- **WHEN** the reference document's material entries are read
- **THEN** materials are stated to be plain JS objects with no native handle and no `destroy()`, and lights are stated to be the only slot-based bank

#### Scenario: Material maps reference native textures

- **WHEN** a material with a map is bound and the reference document's material entry is read
- **THEN** it states that the map references a native-backed `Texture` or `RenderTarget` that the engine retains while bound, and that the material itself remains JS-managed with no `destroy()`

#### Scenario: Post-effect entries are classified JS-managed

- **WHEN** the reference document's post-effect entries are read
- **THEN** chain entries and option bags are stated to be plain JS objects snapshotted at call time, with no native handle and no `destroy()`, and the native effect passes are stated to be engine-owned (never script-visible)

#### Scenario: Particle system is a native-backed class

- **WHEN** the reference document's particle entries are read
- **THEN** `ParticleSystem` is listed as a native-backed class with a `count` query property, a `destroy()` release, and a retained texture, and its configuration is stated to be plain value state snapshotted by the engine

#### Scenario: Audio classes are classified native-backed

- **WHEN** the reference document's audio entries are read
- **THEN** `AudioData`, `AudioStream`, and `Audio` are stated to be native-backed classes with an idempotent `destroy()` and a GC-finalizer backstop, the fixed playback bank is stated to be engine-owned (not a script slot bank), and the fixed-limits table lists the concurrent streamed-source cap and 32 playback voices

#### Scenario: Resource without a classification

- **WHEN** a change proposes exposing a new resource type to scripts without classifying it as JS-managed, native-backed class, or slot-based
- **THEN** the change is incomplete and MUST NOT update the API reference

#### Scenario: Physics classes are classified native-backed

- **WHEN** the reference document's physics entries are read
- **THEN** `Body` and `Character` are stated to be native-backed classes with an idempotent `destroy()` that the world holds while live (an unreferenced one keeps simulating until `destroy()` or `efx.physics.clear()`), and the fixed-limits table is unchanged (physics uses dynamic allocation with a documented soft guidance, not a fixed cap)

#### Scenario: Animation and container classes are classified native-backed

- **WHEN** the reference document's glTF-document and animation-library
  entries are read
- **THEN** `GltfDocument` and `AnimationLibrary` are stated to be
  native-backed classes with idempotent `destroy()` and GC-finalizer
  backstops, their query properties are listed, and no separate skeleton,
  scene-graph, or playback resource is cataloged

### Requirement: Resource operation methods

An operation whose subject is a native-backed class instance SHALL be a
method on that class's prototype, not a free function in `efx.graphics`. The
subject SHALL be the receiver (`this`); the method's own arguments SHALL
follow the argument-passing convention with the subject implicit. The script
API SHALL provide:

- `Font.measure(text, opts?)` → the laid-out bounds `{ width, height, lines }`
  for `text` under the receiver `Font`, without recording a draw.
- `Mesh.pose(pose)` → CPU-poses the receiver skinned `Mesh` from a single
  sample `{ clip, time, weight? }` or an array of samples, with default and
  `'library/clip'` addressing.
- `Mesh.setSurfaceMaterial(surfaceIndex, mat)` → binds a snapshot of `mat`
  (or `null` for the engine default) to surface `surfaceIndex` of the
  receiver `Mesh`.
- `Mesh.setAnimationLibrary(lib, name?)` → copies and rebinds a live
  `AnimationLibrary` into the receiver mesh's default or named slot.
- `Mesh.removeAnimationLibrary(name?)` → removes the default or named slot.
- `Mesh.jointMatrix(nameOrIndex)` / `Mesh.skinMatrix(nameOrIndex)` → return a
  fresh `Mat4` for the receiver's last pose (or bind pose).

The corresponding free functions `efx.graphics.measureText`,
`efx.graphics.poseMesh`, `efx.graphics.setMeshSurfaceMaterial`, and
`efx.graphics.setAnimationLibrary` SHALL NOT exist (hard cut, no aliases, no
deprecation shim). A method invoked with the wrong receiver type, or on a
destroyed receiver, SHALL throw `TypeError`; the method's argument validation,
defaults, and error classes SHALL be unchanged from the free-function forms.
Error messages SHALL remain byte-identical across the desktop and web
bindings: receiver errors use the class liveness guard (`expected a
Mesh`/`expected a Font`/`using a destroyed resource`), and a message that named
the removed free-function argument form SHALL be updated to the method form,
with the cross-runtime error catalog updated in the same change. The methods
SHALL exist with identical names, signatures, semantics, and error behavior on
every runtime binding (quickjs desktop and the Emscripten web bridge).
`efx.graphics` SHALL hold constructors, factories, and stateless operations; it
SHALL NOT re-take a native-backed class instance as a free-function argument
for an operation on that instance.

#### Scenario: Measure is a Font method
- **WHEN** a script calls `font.measure('hello', { width: 200 })` on a live
  `Font` and then renders a frame
- **THEN** it receives the same `{ width, height, lines }` bounds the former
  `measureText('hello', font, { width: 200 })` returned, and no glyphs are
  drawn

#### Scenario: Pose is a Mesh method
- **WHEN** a script calls `mesh.pose({ clip: 'Walk', time: t })`,
  `mesh.pose([{ clip: 0, time: t, weight: 1 }])`, and
  `mesh.pose({ clip: 'loco/Run', time: t })` after setting the `loco` slot on
  a live skinned `Mesh`
- **THEN** the receiver's posed buffer reflects the sampled clip, with
  default/named lookup, weight normalization, and time wrapping unchanged

#### Scenario: Bind is a Mesh method
- **WHEN** a script calls `mesh.setSurfaceMaterial(1, material)` and then
  `mesh.setSurfaceMaterial(1, null)`
- **THEN** surface 1 is bound to a snapshot of `material` and then reset to
  the engine default, with the receiver's other surfaces unchanged

#### Scenario: Library slots are Mesh methods
- **WHEN** a script calls `mesh.setAnimationLibrary(lib, 'loco')` and then
  `mesh.removeAnimationLibrary('loco')`
- **THEN** the receiver's `loco` slot is populated and then removed, while the
  default library and other slots are unchanged

#### Scenario: Rig queries are Mesh methods
- **WHEN** a script calls `mesh.jointMatrix('Hand.R')` and
  `mesh.skinMatrix(0)` on a live posed `Mesh`
- **THEN** both return fresh `Mat4` values and `efx.graphics.jointMatrix` /
  `efx.graphics.skinMatrix` do not exist

#### Scenario: No free-function forms remain
- **WHEN** a script reads `efx.graphics.measureText`, `efx.graphics.poseMesh`,
  `efx.graphics.setMeshSurfaceMaterial`, and
  `efx.graphics.setAnimationLibrary`
- **THEN** all four are `undefined`, and the operations are reachable only as
  methods on their native-backed classes

#### Scenario: Wrong receiver or destroyed resource is rejected
- **WHEN** `Font.measure`, `Mesh.pose`, `Mesh.setSurfaceMaterial`,
  `Mesh.setAnimationLibrary`, `Mesh.jointMatrix`, or `Mesh.skinMatrix` is
  called with a receiver that is not a live instance of that class (including
  a destroyed one)
- **THEN** the call throws `TypeError` and performs no operation

#### Scenario: Identical behavior on both runtimes
- **WHEN** the same method calls are run on the desktop player and in the web
  player, including invalid calls
- **THEN** both runtimes return identical results and throw the same error
  class with the byte-identical message

## REMOVED Requirements

### Requirement: Skinned mesh data and implicit rig payload

**Reason**: The rule that clips and joints are strictly invisible blocks the
shared-library and bone-attachment requirements. The skeleton remains implicit,
but joints become queryable by name and external clip libraries become
first-class resources. `createMeshData`'s joints/weights contract is unchanged.

**Migration**: Existing skinned meshes keep working with `Mesh.pose` by name or
index. New code may query joints and set libraries; no existing function is
removed or re-signed.

## ADDED Requirements

### Requirement: Skinned mesh data, implicit skeleton, and library clips

`createMeshData` surfaces SHALL accept optional `joints` and `weights`
attributes for skinned meshes (four influences per vertex, glTF-style), with
the same count as the surface's positions. The skeleton and a mesh's imported
animation clips SHALL remain implicit `MeshData`/`Mesh` payload — no separate
`Skeleton` resource — while joint names, joint matrices, and skin matrices are
exposed as read-only `Mesh` queries and posing is exposed through `Mesh.pose`
and the `skinned` draw option. External animation clips SHALL be provided as
native-backed `AnimationLibrary` resources and copied into mesh-scoped
default/named slots by `Mesh.setAnimationLibrary`; a mesh's imported clips
SHALL form its initial default library. No engine playback state SHALL be
added.

#### Scenario: Skinned surface accepted
- **WHEN** `createMeshData` receives a surface with `joints` and `weights`
  arrays matching its vertex count
- **THEN** the MeshData is built and `createMesh` carries the attributes and
  any imported rig payload onto the `Mesh`

#### Scenario: Attribute count mismatch rejected
- **WHEN** a surface's `joints` or `weights` count does not match its vertex
  count
- **THEN** `createMeshData` throws `RangeError` and records nothing

#### Scenario: No separate skeleton resource
- **WHEN** the API reference and gallery type document are read after this
  change
- **THEN** they catalog the joint/query surface and `AnimationLibrary`, and no
  separate skeleton resource, scene graph, or playback object

#### Scenario: Imported clips form the default library
- **WHEN** a script imports a skinned asset with animations and does not call
  `setAnimationLibrary`
- **THEN** bare clip names and default-library indices resolve exactly as in
  F7

### Requirement: glTF document and animation library API

The script API SHALL additionally expose:

- `efx.graphics.loadGltf(path)` → a live native-backed `GltfDocument` with
  read-only `meshNames` and `animationNames`, `createMeshData(opts?)`,
  `createAnimationLibrary()`, and idempotent `destroy()`.
- `efx.graphics.loadAnimationLibrary(path)` → a live native-backed
  `AnimationLibrary` with read-only `clipNames` and idempotent `destroy()`.
- `Mesh.setAnimationLibrary(lib, name?)`, `Mesh.removeAnimationLibrary(name?)`,
  and read-only `Mesh.animationLibraryNames`.
- Read-only `Mesh.jointCount`, `Mesh.jointNames`, `Mesh.jointMatrix`, and
  `Mesh.skinMatrix`.
- Godot-style `PoseSample.clip` strings: bare names for the default library
  and `'library/clip'` for named slots; numbers index the default library.

These entries SHALL have identical names, signatures, semantics, and error
behavior on every runtime binding. Their behavior SHALL be the one pinned by
the `gltf-document`, `animation-library`, `rig-import`, and
`skinning-animation` capabilities. The declaration
`gallery/src/api/efx.d.ts` SHALL type the new classes, properties, methods,
and clip forms, and the committed `docs/api/` reference SHALL be regenerated
from it in the same change.

#### Scenario: Document extraction is exposed
- **WHEN** a script calls `loadGltf`, reads `meshNames`/`animationNames`, and
  calls `createMeshData` / `createAnimationLibrary`
- **THEN** the calls type-check and return independent native-backed resources

#### Scenario: Library slots and addressing are exposed
- **WHEN** a script calls `mesh.setAnimationLibrary(lib, 'loco')` and then
  `mesh.pose({ clip: 'loco/Run', time: t })`
- **THEN** both type-check and the pose samples the `loco` slot

#### Scenario: Runtime replacement is exposed
- **WHEN** a script calls `mesh.setAnimationLibrary(newLib, 'loco')` on a mesh
  already using a `loco` slot
- **THEN** the slot's copied clips are replaced and later poses use only the
  new library

#### Scenario: Type document covers the new surface
- **WHEN** the gallery type document and generated reference are read
- **THEN** they catalog `GltfDocument`, `AnimationLibrary`, the new `Mesh`
  properties and methods, and `'library/clip'` pose strings, and they
  reject unknown sample fields

#### Scenario: Destroyed resources rejected
- **WHEN** a destroyed `GltfDocument` or `AnimationLibrary` is used
- **THEN** the call throws `TypeError` and performs no operation
