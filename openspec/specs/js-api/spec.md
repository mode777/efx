# js-api

## Purpose

Defines the contract for the engine's script-facing JavaScript API: one global
namespace, the two-layer (C-implemented / pure-JS) structure, the resource
memory model with fixed limits, and the normative developer-facing reference
document that catalogs every public API function by delivery milestone.

## Requirements

### Requirement: Single global API namespace
All engine-provided script functions SHALL be exposed as members of one
well-known global namespace object (the `efx` object established by F1),
available to every script without imports or setup. Scripts SHALL access
engine functionality only through this namespace and standard ES6 built-ins;
the reference document SHALL state this rule. This covers both C-implemented
functions and engine-provided high-level JS functions. Domain functionality
SHALL be organized in sub-namespaces of this one object; the graphics
drawing, state, and resource functions SHALL live in `efx.graphics` (see the
Graphics namespace API requirement), the pure-JS math helpers in `efx.math`,
the resource loaders in `efx.io`, and the named color constants in
`efx.color`. The `efx` root SHALL hold only the runtime/lifecycle facilities —
`log`, `quit`, the read-only `args` property, and `registerUpdateHook` /
`registerRenderHook` — plus the domain sub-namespaces. The CommonJS module
facilities `require`, `module`, and `exports` (F10) are module-scoped
authoring facilities and SHALL NOT be members of the `efx` namespace or free
globals; `require` returns a module's exports and is not an engine API entry.

#### Scenario: Namespace available without setup
- **WHEN** a script calls `efx.log` without any import or setup code
- **THEN** the call succeeds on every target platform

#### Scenario: No scattered engine globals
- **WHEN** a reviewer checks how a script reaches an engine function
- **THEN** every engine-provided function is reachable as a member of the
  single namespace, not as an additional free global

#### Scenario: Sub-namespaces are members of the single namespace
- **WHEN** a script reaches input through `efx.keyboard`, `efx.mouse`, or
  `efx.window`, graphics through `efx.graphics`, math through `efx.math`,
  loading through `efx.io`, or colors through `efx.color`
- **THEN** those objects are members of the single `efx` namespace object and
  add no free global

#### Scenario: Graphics functions are members of the single namespace
- **WHEN** a script reaches graphics functionality through `efx.graphics`
- **THEN** `efx.graphics` is a member of the single `efx` namespace object
  (one level deep) and adds no free global

#### Scenario: Script arguments are a read-only property
- **WHEN** a script reads `efx.args` without calling it
- **THEN** it receives a `string[]` of the host `--script <file> [args…]`
  tail (empty when none were given), `efx.args` is not a function, and
  mutating the returned array does not affect the engine

#### Scenario: Module facilities are not engine globals
- **WHEN** a script inspects the `efx` namespace and the global scope outside a
  module's scope
- **THEN** `require`, `module`, and `exports` are absent from both; they exist
  only inside a module's own scope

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

### Requirement: Two-layer API with strict layering

The script API SHALL consist of exactly two layers: low/mid-level functions
implemented in C/C++ and registered through the engine binding, and
high-level convenience functions implemented in pure ES6. High-level
functions MUST be implemented using only the public low/mid-level API and
standard ES6 built-ins — they MUST NOT use private bindings or host
facilities that are not part of the public API. The API design guidelines
SHALL state this two-layer rule. Because the layer is an implementation
concern and the reference is end-user facing, the generated per-symbol
reference SHALL NOT be required to tag entries by layer.

A low/mid-level function MAY validate and normalize its arguments in the
engine-bundled pure-ES6 layer before its C/C++ implementation runs. This
argument handling SHALL be written once and shared by every runtime, and it
SHALL reach the native implementation only through an engine-internal binding
object that is neither a member of the `efx` namespace nor a global. Such a
function remains a low/mid-level, C-implemented function: its observable
behavior and its documented signature, defaults, and errors are unchanged,
and the shared argument handling SHALL NOT be callable by scripts on its own.

#### Scenario: High-level function built on public API
- **WHEN** a high-level convenience function (e.g. a model or text drawer) is
  implemented
- **THEN** it calls only documented public API functions and standard ES6

#### Scenario: Layer tag present
- **WHEN** the API design guidelines are read
- **THEN** they state the two-layer structure (C-implemented versus pure-JS)
  and that high-level functions build only on the public low/mid-level API,
  and no generated per-symbol entry carries a layer tag

#### Scenario: Shared argument handling stays private
- **WHEN** a script enumerates the `efx` namespace and the global scope
- **THEN** no engine-internal binding object or argument validator used by a
  C-implemented function is reachable from either

#### Scenario: Shared validation keeps the function's layer
- **WHEN** a C-implemented function validates its option object in the shared
  pure-ES6 layer before entering native code
- **THEN** it remains a C-implemented function with its documented signature,
  defaults and errors unchanged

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

### Requirement: Explicit lifecycle hook registration
The engine SHALL expose `efx.registerUpdateHook(fn)` and
`efx.registerRenderHook(fn)` as public C-implemented functions on the single
`efx` namespace, on every runtime binding, with identical names, signatures,
semantics, and error behavior. Each call SHALL require `fn` to be a function
and SHALL throw `TypeError` otherwise. Registration SHALL append to the
respective hook list; hooks SHALL stack and run in registration order, with
all update hooks (each receiving `dt`, seconds since the previous frame)
before all render hooks (called with no arguments), once per frame. Each
registration SHALL return an unsubscribe function; calling it SHALL remove
that registration and SHALL be idempotent. An uncaught exception in any hook
SHALL stop the run with the non-zero exit-code contract. The F1 global
`update`/`render` functions SHALL remain supported as load-time sugar: when
defined at the end of evaluating `main.js`, they SHALL be registered in load
order, after any hooks registered during evaluation, and scripts that use only
the globals SHALL keep working (their update callback now also receives `dt`).

#### Scenario: Hooks stack in registration order
- **WHEN** a script registers two update hooks and one render hook, then a
  frame runs
- **THEN** both update hooks run in registration order, each receiving `dt`,
  before the render hook runs

#### Scenario: Unsubscribe removes a hook
- **WHEN** a script registers a hook and then calls the returned unsubscribe
  function
- **THEN** the hook no longer runs on subsequent frames, and calling the
  unsubscribe function again is a no-op

#### Scenario: Update hooks receive frame time
- **WHEN** an update hook runs
- **THEN** its first argument is a finite number of seconds since the previous
  frame

#### Scenario: Global hooks are load-time sugar
- **WHEN** a `main.js` defines global `update` and `render` functions and
  registers no explicit hooks
- **THEN** both globals are registered after evaluation and run once per frame
  in load order, with no behavior change other than the global `update`
  receiving `dt`

#### Scenario: Non-function registration is rejected
- **WHEN** a script calls `efx.registerUpdateHook` or
  `efx.registerRenderHook` with a non-function value
- **THEN** the call throws `TypeError` and registers nothing

#### Scenario: Hook exception stops the run
- **WHEN** any registered hook throws an uncaught exception
- **THEN** the frame loop stops, the error is reported on stderr/error
  channel, and the player exits non-zero

### Requirement: Normative API reference document

The project SHALL maintain the script API's per-symbol reference as generated
output, not hand-written prose. The TypeScript declaration
`gallery/src/api/efx.d.ts` SHALL be the single source of truth for the
reference: its TSDoc comments define each symbol's summary, parameters,
return value, defaults, constraints, and examples. The reference SHALL be
produced from that declaration by a pinned generator and published in two
renderings: a Markdown rendering committed under `docs/api/`, and an HTML
rendering published on the gallery site under `/api`. The generated reference
SHALL be organized domain-first: it SHALL lead with the `efx` global and the
sub-namespaces it offers (`graphics`, `math`, `io`, `physics`, `keyboard`,
`mouse`, `gamepad`, `window`, `audio`, `color`) and SHALL group the remaining
symbols by domain rather than by reflection kind. Per-operation configuration
option types MAY be rendered inline in the operations that accept them
instead of as standalone index entries. Module-scoped authoring facilities
(`require`, `module`, `exports`, `__dirname`, `__filename`) SHALL NOT appear
in the reference. A short, curated hand-authored landing page MAY be merged
as the root of both renderings; per-symbol detail SHALL remain generated from
the declaration.

`docs/js-api.md` SHALL be maintained as the API **design guidelines**. It
SHALL state the design rules future API additions must follow — the single
namespace and its sub-namespace organization, the two-layer structure,
naming and option-bag conventions, units and colors, the error model, the
resource and memory model, the fixed limits, the lifecycle model (loading
`main.js` as the implicit init, explicit stacking hook registration with `dt`
and unsubscribe, and the load-time `update`/`render` sugar), the CommonJS
module model, and the gamepad, audio, math, io, and color namespace models —
and it SHALL direct readers to the generated reference for per-symbol detail
rather than cataloging every function itself.

Any change that adds, modifies, or removes a public API function SHALL update
the declaration in the same change and SHALL regenerate the committed
Markdown reference from it. The generated Markdown SHALL NOT be hand-edited.
The reference SHALL NOT tag entries by internal roadmap milestone, and
entries SHALL NOT be marked provisional.

#### Scenario: Callable-today vs planned is distinguishable
- **WHEN** a reader opens the reference
- **THEN** every documented symbol describes current shipped behavior, and no
  entry is marked provisional

#### Scenario: Milestone change updates the reference
- **WHEN** a feature change adds or changes an API function
- **THEN** the same change updates the declaration and regenerates
  `docs/api/`, with no internal milestone tag added to the reference

#### Scenario: Input namespaces are documented
- **WHEN** the reference is read
- **THEN** it documents `efx.keyboard`, `efx.mouse`, and `efx.window` with
  their query functions, event registrations, read-only properties, the
  key/button name set, and the surface-pixel coordinate rule

#### Scenario: Module model is documented
- **WHEN** the API design guidelines are read
- **THEN** they document the CommonJS module format, the synchronous resolver
  and its supported/unsupported specifier forms, module caching and cycles,
  JSON modules, the module-shaped entry hooks, and that Node/npm
  compatibility is not provided

#### Scenario: Particle, billboard, and sprite API is documented
- **WHEN** the reference is read
- **THEN** it documents `drawBillboard`, `drawSprites`, `createParticleSystem`,
  and `drawParticles` with their options, error behavior, the `ParticleSystem`
  class and its lifecycle, and the `facing` render modes

#### Scenario: Gamepad namespace is documented
- **WHEN** the reference is read
- **THEN** it documents `efx.gamepad` with its `count`/`get`, the pad view's
  query methods and read-only properties, the semantic button/axis name sets,
  the canonical range and trigger threshold, and the raw fallback

#### Scenario: Audio namespace is documented
- **WHEN** the reference is read
- **THEN** it documents `efx.audio` with its entry points, the
  `AudioData`/`AudioStream`/`Audio` classes and their properties, the
  decoded-PCM-only rule, the no-device and web-unlock behavior, and the fixed
  limits

#### Scenario: Math, io, and color namespaces are documented
- **WHEN** the reference is read
- **THEN** it documents `efx.math` with `mat4`/`vec3`/`quat`, `efx.io` with
  `loadText`/`loadData`, and `efx.color` with its 17 named `Color` constants,
  and the guidelines state that `efx.args` is a read-only property

#### Scenario: Catalog derived from vision
- **WHEN** the guidelines' vision traceability is checked against vision.md
- **THEN** every capability vision.md names for the consumer API (2D quads,
  meshes, vertex colors, cameras, lights, Phong materials with maps, alpha
  masks, blending modes, render targets, post FX, resource loading,
  keyboard/mouse input query and events, gamepad input, audio playback,
  script modules, skinning/animation, high-level text drawing) has a
  corresponding documented symbol or an explicitly noted open question

#### Scenario: Reference is generated, not hand-written
- **WHEN** a reader consults the per-symbol API reference
- **THEN** it was generated from `gallery/src/api/efx.d.ts`, the committed
  Markdown lives under `docs/api/`, and the published HTML is served under
  `/api`

#### Scenario: API change updates declaration and reference
- **WHEN** a change adds, modifies, or removes a public API function
- **THEN** the same change updates `gallery/src/api/efx.d.ts` and regenerates
  `docs/api/` from it

#### Scenario: Committed reference cannot go stale
- **WHEN** the committed `docs/api/` is compared with a fresh generation from
  the declaration
- **THEN** any difference fails verification

#### Scenario: Guidelines carry the design rules
- **WHEN** `docs/js-api.md` is read
- **THEN** it states the design rules (namespace organization, two layers,
  conventions, units and colors, errors, resource model, limits, lifecycle,
  modules, and the gamepad/audio/math/io/color namespace models) and points to
  the generated reference for per-symbol detail

#### Scenario: No internal milestone tags
- **WHEN** a symbol entry in the generated reference is read
- **THEN** it carries no roadmap milestone tag and no provisional marker

#### Scenario: Hand-written per-function catalog is retired
- **WHEN** `docs/js-api.md` is searched for per-function signature catalogs
- **THEN** none are present; per-symbol detail lives only in the generated
  reference

#### Scenario: Reference leads with the efx global
- **WHEN** a reader opens the reference index
- **THEN** the `efx` global and the sub-namespaces it offers are presented
  before the supporting types, and the index is grouped by domain rather than
  by reflection kind

#### Scenario: Configuration types do not crowd the index
- **WHEN** a reader browses the reference index
- **THEN** single-use per-operation option types do not appear as standalone
  index entries, shared configuration bags are collected under a dedicated
  `Configuration` heading, and every option field remains reachable from the
  operations that accept it

#### Scenario: Authoring facilities are absent from the reference
- **WHEN** the reference is searched for `require`, `module`, `exports`,
  `__dirname`, or `__filename`
- **THEN** they are not documented as part of the public API

#### Scenario: Curated landing page introduces the API
- **WHEN** a reader opens the reference root
- **THEN** a curated introduction presents EFX and points into the generated
  reference, while per-symbol pages remain generated from the declaration

### Requirement: glTF mesh import API

The script API SHALL provide a glTF import function that returns a `MeshData`
with surfaces, converted and bound materials, and imported textures. The
function is C-implemented and synchronous from the script's point of view; the
resulting `MeshData` is the existing native-backed class, releasable with
`destroy()`, and `createMesh(meshData)` uploads it. The optional selection
object SHALL accept a mesh index or name and SHALL reject unknown fields with
`TypeError`. A load, format, or selection failure SHALL throw a standard ES6
`Error`. The reference document and the gallery type document SHALL be updated
in the same change, and the provisional `loadMesh` entry SHALL be removed.

#### Scenario: Import returns MeshData
- **WHEN** a script calls the import function on a glTF asset
- **THEN** it receives a `MeshData` whose surfaces carry imported geometry and
  whose materials are bound with imported textures

#### Scenario: Import then upload
- **WHEN** a script passes the imported `MeshData` to `createMesh`
- **THEN** the mesh uploads and draws with its imported materials

#### Scenario: Mesh selector validated
- **WHEN** the selection object names an unknown mesh or contains an unknown
  field
- **THEN** the call throws (`Error` for an unknown mesh, `TypeError` for an
  unknown field) and returns no resource

#### Scenario: No loadMesh convenience
- **WHEN** the API reference is read after this change
- **THEN** it catalogs the import function and does not catalog a separate
  `loadMesh`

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

### Requirement: Gallery type document accuracy

The gallery type document `gallery/src/api/efx.d.ts` SHALL accurately
describe the valid call shapes of the public script API: every documented
call form MUST type-check, and invalid calls MUST be rejected at compile
time. It SHALL express the argument convention — required inputs positional,
optional inputs in a trailing all-optional bag — so that a required input
cannot be omitted from an options bag and an unknown or optional-only bag
field is rejected. It SHALL type operations on a native-backed class instance
as methods on that class (`Font.measure`, `Mesh.pose`,
`Mesh.setSurfaceMaterial`), with the subject implicit as the receiver and the
method's own required inputs positional. `createMeshData` SHALL type one
positional surface list (`MeshSurfaceData[]`) plus an optional positional
materials array, with no single-surface shorthand form. It SHALL be updated
in the same change as any script-facing API change, alongside
`docs/js-api.md`, and its declarations MUST agree with that reference
document. Because it is the source of truth for the generated reference, the
committed Markdown reference `docs/api/` SHALL be regenerated from it in that
same change. The document SHALL type the `efx.math`, `efx.io`, and `efx.color`
sub-namespaces and the read-only `efx.args` property, and SHALL reject the
removed root members.

#### Scenario: Batch form does not require shorthand fields

- **WHEN** `efx.graphics.createMeshData([surface, surface])` is type-checked
- **THEN** it compiles with the surface list positional and no single-surface
  shorthand attributes

#### Scenario: Mixing construction forms is rejected

- **WHEN** a call supplies the removed single-surface shorthand bag (a bare
  surface object instead of a surface list) alongside or instead of the
  positional surface list
- **THEN** the type document reports a compile-time error

#### Scenario: Required inputs are typed positionally

- **WHEN** `efx.graphics.createRenderTarget(512, 256)` and
  `efx.physics.createBody(shape, { dynamic: true })` are type-checked
- **THEN** both compile, while an empty bag cannot supply the required
  dimensions/`shape` and such a call is rejected

#### Scenario: drawMesh takes a positional mesh

- **WHEN** `efx.graphics.drawMesh(mesh, { transform, color, skinned })` and
  `efx.graphics.drawMesh(mesh)` are type-checked
- **THEN** both compile, and the former option bag holds only
  `transform`/`color`/`skinned` (a `mesh` field in the bag is rejected)

#### Scenario: Posing API is typed

- **WHEN** `mesh.pose({ clip: 'Walk', time: 1 })` and
  `mesh.pose([{ clip: 0, time: 1, weight: 0.5 }])` are type-checked
- **THEN** both compile, the sample `clip` accepts a name or index, and an
  unknown sample field is rejected

#### Scenario: Surface material and measurement methods are typed

- **WHEN** `mesh.setSurfaceMaterial(0, material)` and
  `font.measure('hello', { width: 200 })` are type-checked, and the removed
  `efx.graphics.poseMesh`, `efx.graphics.measureText`, and
  `efx.graphics.setMeshSurfaceMaterial` forms are type-checked
- **THEN** the first two compile and the removed forms are rejected at
  compile time

#### Scenario: Primitive material option is typed

- **WHEN** `efx.graphics.makeCube({ size: 1, material })` is type-checked with a
  material object
- **THEN** it compiles and the material argument is accepted as a material
  object or `null`

#### Scenario: New namespaces and removed roots are typed

- **WHEN** `efx.math.mat4.identity()`, `efx.io.loadData(path)`,
  `efx.color.white`, and reading `efx.args` are type-checked, and
  `efx.mat4`, `efx.loadText`, and `efx.args()` are type-checked
- **THEN** the first four compile and the last three are rejected at compile
  time

#### Scenario: Type document agrees with the reference

- **WHEN** a script-facing API change updates `gallery/src/api/efx.d.ts`
- **THEN** the same change regenerates `docs/api/` so the published reference
  matches the declaration

### Requirement: Input namespace API

The script API SHALL expose keyboard and mouse input as sub-namespaces of the
single `efx` object — `efx.keyboard`, `efx.mouse`, and `efx.window` — with no
new free globals. Every entry SHALL be C-implemented and SHALL have identical
names, signatures, semantics, and error behavior across the desktop and web
bindings. Input exposes **no resource types**: it adds no native-backed class,
no `destroy()`, and no slot bank, so the native-backed class list and the
fixed-limits table are unchanged.

`efx.keyboard` SHALL provide:
- `isDown(key)`, `isPressed(key)`, `isReleased(key)` — current level, press
  edge, and release edge, each returning a boolean.
- `onDown(fn)`, `onUp(fn)`, `onChar(fn)` — register a callback and return an
  unsubscribe function.

`efx.mouse` SHALL provide:
- `isDown(button)`, `isPressed(button)`, `isReleased(button)` — level, press
  edge, and release edge, each returning a boolean.
- `onDown(fn)`, `onUp(fn)`, `onMove(fn)`, `onWheel(fn)` — register a callback
  and return an unsubscribe function.
- Read-only properties `position` → `[x, y]`, `x`, `y`, `delta` → `[dx, dy]`,
  and `wheel` → `[dx, dy]`; position and deltas are reported in **frame
  pixels** (the active 2D frame's coordinate space, identity when no frame
  was ever set — the same space quad drawing uses), while `wheel` remains
  unscaled scroll ticks.

`efx.window` SHALL provide read-only properties `size` → `[width, height]`,
`width`, `height`, and `dpiScale`, reported in surface pixels.

Event callbacks SHALL receive a single plain JS object — never a host or DOM
event — holding only engine-provided primitives: `{ key, repeat, mods }` for
keyboard down, `{ key, mods }` for keyboard up, `{ char }` for character
input, `{ button, x, y, mods }` for mouse down/up, `{ x, y, dx, dy }` for
mouse move, and `{ dx, dy }` for wheel; mouse event coordinates and deltas
use the same frame-pixel space as the read-only properties. Key names and
mouse button names SHALL
be engine-owned string constants from a documented set. Registration SHALL
require a function and SHALL throw `TypeError` otherwise; each registration
SHALL return an unsubscribe function with the same idempotent semantics as the
lifecycle hooks. A query with an unknown key or button name SHALL throw
`TypeError`. The namespaces SHALL be documented in `docs/js-api.md` and typed
in the gallery type document, both updated in the same change.

#### Scenario: Query and event are both available
- **WHEN** a script calls `efx.keyboard.isDown('space')` and registers `efx.keyboard.onDown`
- **THEN** the query reflects current state and the callback fires on key-down before the next update hook

#### Scenario: Unknown key or button rejected
- **WHEN** a script calls `efx.keyboard.isDown('notakey')` or `efx.mouse.isDown('side')`
- **THEN** the call throws `TypeError`

#### Scenario: Unsubscribe removes an input callback
- **WHEN** a script registers an input callback and calls the returned unsubscribe function
- **THEN** the callback no longer fires, and calling unsubscribe again is a no-op

#### Scenario: Event objects are plain data
- **WHEN** an input callback receives its argument
- **THEN** it is a plain JS object holding only engine-provided primitives, with no host/DOM object and no methods

#### Scenario: Mouse position is a read-only property
- **WHEN** a script reads `efx.mouse.position` or `efx.mouse.x`
- **THEN** it receives the current pointer position in frame pixels (surface
  pixels when no 2D frame was ever set), and assigning to the property has no
  effect

#### Scenario: No resources added
- **WHEN** the API reference's resource classes and fixed limits are read after this change
- **THEN** they are unchanged: input adds no native-backed class, no `destroy()`, and no slot bank

### Requirement: Font and text API

The script API SHALL expose font loading, font creation, text drawing, and
text measurement as C-implemented facilities with identical names,
signatures, semantics, and error behavior across the desktop and web
bindings. Font loading and creation and text drawing are members of the
`efx.graphics` sub-namespace; measurement is a method on the `Font` it
measures with:

- `efx.graphics.loadFontData(path)` → a native-backed `FontData` resource (the parsed
  font, no GPU resource), released by `destroy()`.
- `efx.graphics.createFont(fontData, size, opts?)` → a native-backed `Font` that bakes a
  fixed glyph atlas at the requested size and optional baked outline/shadow
  effects; released by `destroy()`; read-only `size`, `lineHeight`, `ascent`,
  `descent`.
- `efx.graphics.drawText(text, font, x, y, opts?)` → lays out and draws the text as
  display-list quads and returns the laid-out bounds
  `{ width, height, lines }`.
- `Font.measure(text, opts?)` → returns the same bounds without drawing,
  with the receiver `Font` supplying the metrics.

Text drawing SHALL be a mid-level C facility (like `drawQuad`/`drawMesh`) —
not a pure-JS high-level convenience — and SHALL be 2D-only. Formatting SHALL
be limited to newlines, greedy word wrapping, horizontal alignment
(`left`/`center`/`right`/`justify`), and vertical alignment
(`top`/`middle`/`bottom`); there SHALL be no rich text (per-span styles or
markup), no 3D/world-space text, and no script-visible glyph metrics, atlas,
or shader. The font/text behavior SHALL be defined by the `font-text`
capability. `docs/js-api.md` and the gallery type document
(`gallery/src/api/efx.d.ts`) SHALL be updated in the same change, and the
provisional `loadFont` entry SHALL be removed.

#### Scenario: Font pipeline is exposed
- **WHEN** the API reference is read after this change
- **THEN** it catalogs `loadFontData`, `createFont`, and `drawText` under `efx.graphics` and `Font.measure` on the `Font` class, each tagged C-implemented and F8, and does not catalog a `loadFont` convenience

#### Scenario: Text drawing is mid-level C
- **WHEN** a reviewer checks the layer of the text entries
- **THEN** `drawText` and `Font.measure` are tagged C-implemented mid-level functions, distinct from the pure-JS high-level layer

#### Scenario: No rich text or 3D text
- **WHEN** the API reference's font/text section is read
- **THEN** it documents wrapping and the four horizontal and three vertical alignment modes, and states that rich text, 3D text, and script-visible glyph metrics are not provided

#### Scenario: Type document is updated in the same change
- **WHEN** this change updates `docs/js-api.md`
- **THEN** `gallery/src/api/efx.d.ts` (and its type-test) declare `FontData`, `Font` with `measure`, `drawText`, and no `measureText` consistently with the reference

#### Scenario: createFont takes size positionally
- **WHEN** `createFont` is called with a live `FontData`, a positive `size`, and an optional trailing bag
- **THEN** the font bakes at `size`; a missing or non-positive `size` throws, and the bag carries only optional fields (`glyphs`, `padding`, `filter`, `outline`, `shadow`)

### Requirement: Billboard, sprite-batch, and particle API

The script API SHALL expose world-space billboard drawing, batched 2D sprite
drawing, and CPU particle systems as C-implemented members of the
`efx.graphics` sub-namespace, with identical names, signatures, semantics,
and error behavior across the desktop and web bindings:

- `efx.graphics.drawBillboard(texture, pos, opts?)` → records one world-space textured
  quad with its source `texture` leading, at a 3D position. `opts` carries
  `size`, `color`, `sourceRect`, `rotation`, `facing` (`'view'` default or
  `'y'`), `normal`, and `depthTest`, per the `billboards` capability.
- `efx.graphics.drawSprites(texture, sprites)` → records one 2D textured quad per entry
  with `drawQuad` semantics, per the `2d-layer` capability.
- `efx.graphics.createParticleSystem(texture, max, lifetime, opts?)` → a native-backed
  `ParticleSystem`; the source texture, particle capacity, and lifetime are
  positional required inputs and `opts` carries the remaining optional
  configuration.
- `efx.graphics.drawParticles(sys)` → records one particle batch for a live system.

`ParticleSystem` SHALL be a native-backed class exposing a read-only `count`,
a read-write `speedScale`, an `emit(n)` burst, `start`/`stop`/`pause`/`reset`,
a `set(opts)` partial reconfiguration, and `destroy()` with a GC finalizer
backstop. `drawSprites` SHALL be 2D-only; `drawBillboard` and `drawParticles`
SHALL use the 3D camera. The `js-api` reference (`docs/js-api.md`) and the
gallery type document (`gallery/src/api/efx.d.ts`) SHALL be updated in the same
change, and the particle pool limit and the `ParticleSystem` class SHALL be
reflected in the fixed-limits table and the native-backed class list.

#### Scenario: New entries are cataloged

- **WHEN** the API reference is read after this change
- **THEN** it catalogs `drawBillboard`, `drawSprites`, `createParticleSystem`,
  and `drawParticles` under `efx.graphics`, each tagged C-implemented and F11

#### Scenario: Billboard is a 3D primitive

- **WHEN** a script calls `drawBillboard(texture, pos, { facing: 'view' })` under a 3D camera
- **THEN** the quad is placed and oriented in world space from the recorded 3D
  camera, with no camera state supplied by the script

#### Scenario: Sprite batch is 2D-only

- **WHEN** a script calls `drawSprites(tex, [{ x, y }])`
- **THEN** the sprites are recorded as 2D quads in the current 2D frame and are
  not depth-tested or 3D-oriented

#### Scenario: Particle system is exposed

- **WHEN** a script calls `createParticleSystem(texture, max, lifetime, opts?)` and reads the returned
  object
- **THEN** it is a `ParticleSystem` with a read-only `count` and the documented
  methods, and `drawParticles` accepts it

#### Scenario: Reference and type document are updated

- **WHEN** this change updates `docs/js-api.md`
- **THEN** `gallery/src/api/efx.d.ts` declares `drawBillboard`, `drawSprites`,
  `ParticleSystem`, `createParticleSystem`, and `drawParticles` consistently
  with the reference

### Requirement: Physics namespace API

The script API SHALL expose collision, character movement, and linear impulse
dynamics through a single `efx.physics` sub-namespace of the `efx` object,
adding no free globals. Every entry SHALL be C-implemented and SHALL have
identical names, signatures, semantics, and error behavior across the desktop
and web bindings. The sub-namespace SHALL provide:

- world configuration: read/write `gravity` (a `[x, y, z]` vector, default
  `[0, -9.81, 0]`) and `iterations` (a positive integer, default `8`);
- `step(dt)` — advance the dynamic simulation by `dt` seconds (script-owned;
  the engine SHALL NOT step the world itself);
- `clear()` — remove every collider;
- `createBody(shape, opts?)`, `createCharacter(radius, height, opts?)`, and
  `createStaticMesh(mesh, opts?)` — resource factories returning native-backed
  classes; the required collider shape / capsule dimensions are positional and
  the trailing bag carries only optional configuration;
- `raycast`, `overlap`, and `shapeCast` — spatial queries, defined by the
  `physics-queries` capability;
- `debugDraw(opts?)` — render-phase debug visualization of every live
  collider, defined by the `collision-physics` capability.

`Body` and `Character` SHALL be classified as native-backed classes under the
resource-classification requirement. `Body` SHALL expose `position`,
`velocity`, `contacts`, and a `transform` (a flat 16-number column-major
translation matrix, directly usable by `drawMesh`), `applyImpulse`,
`applyForce`, and `setPosition(p)` (teleport, defined by the
`collision-physics` capability); `Character` SHALL expose `position`,
`velocity`, `onFloor`, `moveAndSlide`, and `setPosition(p)` with the same
teleport semantics. Shapes SHALL be plain JS option objects (sphere, box, capsule,
mesh) accepted positionally by bodies and by queries. Validation SHALL follow
the engine's convention: unknown fields, unknown shape/body kinds, and wrong
types throw `TypeError`; out-of-range numeric values throw `RangeError`. The
physics classes SHALL be documented in `docs/js-api.md` and typed in the
gallery type document (`gallery/src/api/efx.d.ts`), both updated in the same
change, with their entries tagged with milestone F12. The `docs/js-api.md`
resource, lifecycle, and error sections SHALL cover the new sub-namespace, and
the type document SHALL reject invalid call shapes (unknown option fields,
mixing static/dynamic-only options).

#### Scenario: Physics namespace is reachable without setup

- **WHEN** a script calls `efx.physics.step(1/60)` and `efx.physics.raycast`
  without imports
- **THEN** both succeed on every target, and no additional free global exists

#### Scenario: World configuration is validated

- **WHEN** `efx.physics.gravity` is set to a non-3-number value or
  `efx.physics.iterations` to a non-positive integer
- **THEN** the assignment throws (`TypeError` for the shape, `RangeError` for
  the range) and the previous value remains in effect

#### Scenario: Factories return classified resources

- **WHEN** `createBody(shape, opts?)` and `createCharacter(radius, height, opts?)` are called with valid required inputs
- **THEN** they return `Body` and `Character` instances whose class entries in
  the reference state the native-backed classification and the documented
  read-only properties

#### Scenario: Body transform feeds drawMesh

- **WHEN** a dynamic body's `transform` is passed as the `transform` option of
  `drawMesh`
- **THEN** the mesh draws at the body's world position

#### Scenario: Reference and type document are updated

- **WHEN** this change lands
- **THEN** `docs/js-api.md` catalogs every `efx.physics` entry and the
  `Body`/`Character` classes with their signatures, layer tags, and the F12
  milestone, and `gallery/src/api/efx.d.ts` declares the same surface,
  including the new native-backed classes

#### Scenario: Invalid options are rejected

- **WHEN** `createBody` receives an unknown option field or a shape of unknown
  type
- **THEN** the call throws `TypeError` and creates nothing

### Requirement: Gamepad namespace API

The script API SHALL expose gamepad input as the sub-namespace `efx.gamepad`
of the single `efx` object, with no new free globals. Every entry SHALL be
C-implemented and SHALL have identical names, signatures, semantics, and error
behavior across the desktop and web bindings. Gamepad exposes **no resource
types**: pads are a fixed, engine-owned bank reported by index; scripts SHALL
NOT create, destroy, or own a pad, and the native-backed class list is
unchanged.

`efx.gamepad` SHALL provide:
- `count` — the number of connected pads.
- `get(index)` — the pad view for slot `index`, or `null` when none is
  connected.
- `onConnect(fn)` and `onDisconnect(fn)` — register a callback receiving the
  pad view and return an unsubscribe function.

A pad view SHALL provide:
- `connected` — whether the slot currently has a pad.
- `name` — the device name.
- `mapped` — whether a semantic mapping was found.
- `isDown(button)`, `isPressed(button)`, `isReleased(button)` — level, press
  edge, and release edge for a semantic button name, returning a boolean.
- `axis(axis)` — the normalized value of a semantic axis name.
- `rawButton(i)` and `rawAxis(i)` — the raw device values by index, for
  unmapped pads.

Semantic button names SHALL be the engine-owned set `south`, `east`, `west`,
`north`, `leftShoulder`, `rightShoulder`, `leftTrigger`, `rightTrigger`,
`back`, `start`, `guide`, `leftStick`, `rightStick`, `dpadUp`, `dpadDown`,
`dpadLeft`, `dpadRight`. Semantic axis names SHALL be `leftX`, `leftY`,
`rightX`, `rightY`, `leftTrigger`, `rightTrigger`. Axis values SHALL use one
canonical documented range on every target, and each trigger's digital button
SHALL derive from its axis using a documented threshold. A query with an
unknown button or axis name SHALL throw `TypeError`; registration SHALL
require a function and SHALL throw `TypeError` otherwise, and each
registration SHALL return an unsubscribe function with the same idempotent
semantics as the lifecycle hooks. Event callbacks SHALL receive a single
plain JS object — never a host or DOM object. The namespace SHALL be
documented in `docs/js-api.md` and typed in the gallery type document, both
updated in the same change.

#### Scenario: Pad queries and events are available
- **WHEN** a script reads `efx.gamepad.count`, calls `efx.gamepad.get(0).axis('leftX')`, and registers `efx.gamepad.onConnect`
- **THEN** the queries reflect current state and the callback fires when a pad connects

#### Scenario: Unknown semantic name is rejected
- **WHEN** a script calls `pad.isDown('notabutton')` or `pad.axis('leftZ')`
- **THEN** the call throws `TypeError`

#### Scenario: Unsubscribe removes a gamepad callback
- **WHEN** a script registers a connect or disconnect callback and calls the returned unsubscribe function
- **THEN** the callback no longer fires, and calling unsubscribe again is a no-op

#### Scenario: Event objects are plain data
- **WHEN** a gamepad callback receives its argument
- **THEN** it is a plain JS object holding only engine-provided primitives, with no host/DOM object and no methods

#### Scenario: No resources added
- **WHEN** the API reference's resource classes and fixed limits are read after this change
- **THEN** pads are a fixed engine-owned bank reported by index with no `create`, no `destroy`, and no new native-backed class

### Requirement: Audio namespace API

The script API SHALL expose audio playback as the sub-namespace `efx.audio` of
the single `efx` object, with no new free globals. Loading SHALL be separate
from playback (load first, then play). The author-facing entry points SHALL let
a script load a static or streamed source, start it through one playback verb,
and control the running playback through a handle — with no channel, bus,
buffer, or voice-allocation argument. Every entry SHALL have identical names,
signatures, semantics, and error behavior across the desktop and web bindings.

`efx.audio` SHALL provide:
- `loadAudioData(path)` — decode a WAV or MP3 resource into a fully-decoded
  `AudioData`.
- `loadAudioStream(path)` — open a WAV or MP3 resource as a streamed
  `AudioStream` that decodes incrementally.
- `playAudio(source, opts?)` — start an `AudioData` or `AudioStream` and
  return an `Audio` handle; `opts` MAY include `volume`, `pan`, `pitch`, and
  `loop` as initial values only.
- `volume` — a read-write master output gain scaling all playback.

There SHALL be no namespace-level `resume()` or unlock member: web autoplay
unlock is engine-managed on first input (see the `audio` capability). An
`AudioData` SHALL be a native-backed class holding decoded PCM with an
explicit `destroy()` and a GC-finalizer backstop, and no query properties. An
`AudioStream` SHALL be a native-backed class holding a compressed resource and
an incremental decoder with an explicit `destroy()` and no query properties;
starting it SHALL create a playhead independent of other playheads of the same
stream. An `Audio` SHALL be a native-backed playback handle with a read-only
`playing` and `paused`, read-write `volume`, `pan`, `pitch`, and `loop`, and
`stop()`, `pause()`, `resume()`, and `destroy()`. `playAudio` SHALL accept only
an `AudioData` or `AudioStream`; passing anything else SHALL throw `TypeError`.
A load of a malformed or unsupported resource SHALL throw `Error`; a bad
argument type SHALL throw `TypeError`; a negative `volume` or master gain SHALL
throw `RangeError`. The namespace SHALL be documented in `docs/js-api.md` and
typed in the gallery type document, both updated in the same change.

#### Scenario: Author plays music and effects

- **WHEN** a script calls `efx.audio.playAudio(efx.audio.loadAudioData('hit.wav'))` and `efx.audio.playAudio(efx.audio.loadAudioStream('theme.mp3'), { loop: true })`
- **THEN** the static sound and the streamed track play together, with no channel, bus, or voice argument from the script

#### Scenario: Handles control playback

- **WHEN** a script changes `volume`, `pitch`, `pan`, or `loop` on an `Audio` handle, or calls `pause()`/`resume()`/`stop()`
- **THEN** the change takes effect on that playback and the handle's read-only `playing`/`paused` reflect reality

#### Scenario: Same static source plays overlapping handles

- **WHEN** a script calls `playAudio` twice with the same `AudioData`
- **THEN** two independent `Audio` handles play simultaneously

#### Scenario: Master gain controls all playback

- **WHEN** a script sets `efx.audio.volume`
- **THEN** all playing sources scale to that gain

#### Scenario: Bad arguments are rejected

- **WHEN** a script passes a non-string path, a non-source to `playAudio`, or an invalid option type
- **THEN** the call throws `TypeError`, loading a malformed resource throws `Error`, and a negative volume or master gain throws `RangeError`

#### Scenario: Audio resource classes are native-backed

- **WHEN** the API reference's resource classes are read after this change
- **THEN** `AudioData`, `AudioStream`, and `Audio` are listed as native-backed classes with `destroy()`, and their documented read-only and read-write properties match the implementation

### Requirement: Identical argument errors on every runtime
For every engine API call that throws because an argument is invalid, or
because a requested resource cannot be read or decoded, the desktop runtime
and the web runtime SHALL throw an error of the same class with the identical
message text. A number-typed argument or option field SHALL accept only values
whose type is number. Any other type — including strings that contain digits
and booleans — SHALL throw `TypeError`. Non-finite numbers and out-of-range
values keep their documented error class.

#### Scenario: Same message on both runtimes
- **WHEN** the same script performs an invalid call (for example
  `efx.graphics.setLight(7, { … })` with a slot outside 0..3) on the desktop player and
  in the web player
- **THEN** both throw an error of the same class whose `message` is
  byte-identical

#### Scenario: Missing resource reports identically
- **WHEN** a script loads an image, glTF asset or audio file that does not
  exist in the resource root, on each runtime
- **THEN** both runtimes throw the same error class with the identical message

#### Scenario: Numeric string is rejected everywhere
- **WHEN** a script passes the string `'0.5'` where a number-typed option is
  expected (for example a physics body's `mass`)
- **THEN** both runtimes throw `TypeError` and no resource is created

#### Scenario: Error catalog has no known divergences
- **WHEN** the error-catalog script is run through both runtimes and the
  outputs are compared
- **THEN** the outputs are byte-identical and the catalog lists no known
  divergences

### Requirement: Math namespace API
The script API SHALL expose the math helpers as the sub-namespace
`efx.math` of the single `efx` object: `efx.math.mat4`, `efx.math.vec3`,
`efx.math.quat`, and the scalar helpers `clamp` and `lerp`, with no new free
globals. The pre-existing members SHALL behave identically to the former
root helpers (`efx.mat4` / `efx.vec3` / `efx.quat`): pure functions that
never mutate their arguments and return plain
JS data. `clamp(v, lo, hi)` and `lerp(a, b, t)` are `[JS]`-implemented
scalar helpers; `mat4.transform(pos, yawDeg?, pitchDeg?, rollDeg?, scale?)`
is native-backed through the standard marshal-only wire with prelude
validation (ADR 0049) and returns the same plain JS data as its
`[JS]` siblings, byte-identically on both runtimes. The names `mat4`, `vec3`,
and `quat` SHALL NOT also exist as members
of the `efx` root: the move is a hard cut with no deprecated root aliases and
no compatibility shims. `efx.math` SHALL exist with identical membership and
behavior on every runtime binding (quickjs desktop and the Emscripten web
bridge). The generated reference, the guidelines, and this capability's
sibling requirements SHALL use the `efx.math.*` paths.

#### Scenario: Math helpers are reachable through the sub-namespace
- **WHEN** a script calls `efx.math.mat4.identity()`, `efx.math.vec3.add(...)`,
  or `efx.math.quat.fromAxisAngle(...)` without imports or setup
- **THEN** the call succeeds on every target platform with the exact behavior
  it had at the root before the move

#### Scenario: No root math aliases remain
- **WHEN** a script reads `efx.mat4`, `efx.vec3`, or `efx.quat` and enumerates
  `efx.math`
- **THEN** the three names are absent from the root and `efx.math` holds
  exactly `mat4`, `vec3`, and `quat`

### Requirement: IO namespace API
The script API SHALL expose resource loading as the sub-namespace `efx.io` of
the single `efx` object, with no new free globals. `efx.io.loadText(path)`
SHALL return a resource as a UTF-8 string and `efx.io.loadData(path)` SHALL
return a resource's raw bytes as a fresh `Uint8Array` copy; both SHALL read
synchronously from the resource root by relative path and SHALL obey the
resource root's path rules. The former root member `efx.loadText` SHALL be
removed (hard cut, no alias), and `loadText` SHALL NOT remain at the root.
Both loaders SHALL be C-implemented, SHALL have identical names, signatures,
semantics, and error behavior across the desktop and web bindings, and SHALL
throw `TypeError` for a non-string path and a standard ES6 `Error` for a
missing, unreadable, or escaping path. `efx.io` SHALL add no native-backed
class, no `destroy()`, and no slot bank, so the native-backed class list and
the fixed-limits table are unchanged.

#### Scenario: loadText returns decoded text
- **WHEN** a script calls `efx.io.loadText(path)` for a text resource in the root
- **THEN** it receives the file's contents as a string

#### Scenario: loadData returns raw bytes
- **WHEN** a script calls `efx.io.loadData(path)` for a binary resource in the root
- **THEN** it receives a `Uint8Array` whose length and bytes equal the file's,
  and mutating it does not affect the engine

#### Scenario: No root loadText alias remains
- **WHEN** a script reads `efx.loadText` and enumerates `efx.io`
- **THEN** `loadText` is absent from the root and `efx.io` exposes `loadText`
  and `loadData`

#### Scenario: Loader errors are identical across runtimes
- **WHEN** a script passes a non-string path to `efx.io.loadText` or
  `efx.io.loadData`, or loads a missing resource, on each runtime
- **THEN** both runtimes throw the same error class with the identical message

### Requirement: Color namespace API
The script API SHALL expose named color constants as the namespace `efx.color`
of the single `efx` object, with no new free globals. `efx.color` SHALL contain
exactly the CSS basic-16 names — `aqua`, `black`, `blue`, `fuchsia`, `gray`,
`green`, `lime`, `maroon`, `navy`, `olive`, `purple`, `red`, `silver`, `teal`,
`white`, `yellow` — plus `transparent`, each a `Color` (`[r, g, b, a]`) tuple
of normalized floats in `0..1`. The 128 and 192 sRGB levels SHALL be expressed
as `0.5` and `0.75` respectively (so `gray` is `[0.5, 0.5, 0.5, 1]`, `silver`
is `[0.75, 0.75, 0.75, 1]`, and `green` is `[0, 0.5, 0, 1]`, distinct from
`lime` `[0, 1, 0, 1]`); `transparent` SHALL be `[0, 0, 0, 0]`. Every constant
SHALL be a frozen plain array (`Object.freeze`) so a script cannot mutate
engine state through it. `efx.color` SHALL contain no functions (no
constructors, parsers, or helpers); the constants SHALL be plain JS data
available identically on every runtime.

#### Scenario: Constants are usable wherever a Color is accepted
- **WHEN** a script passes `efx.color.white` to `efx.graphics.setClearColor`
  or a `color:` option, or `efx.color.transparent` as an alpha-zero color
- **THEN** the call behaves exactly as the equivalent inline `[r, g, b, a]`
  literal

#### Scenario: Constants are frozen
- **WHEN** a script attempts to mutate a constant (for example
  `efx.color.red[0] = 0`)
- **THEN** the write does not change the constant's value

#### Scenario: Namespace has no behavior
- **WHEN** a script enumerates `efx.color`
- **THEN** it holds exactly the 17 named `Color` tuples and no functions

### Requirement: Argument passing convention
Every public script API function SHALL follow one argument convention:
**required inputs SHALL be positional arguments and all optional inputs SHALL
be fields of a single trailing options bag**. A call with no optional inputs
SHALL omit the bag entirely. Every field of an options bag SHALL be optional;
a bag SHALL NOT carry a required input. A lone optional input MAY be passed
positionally instead of in a bag. Required fields are permitted inside a
**record/value** argument — a shape, a light descriptor, a pose sample, a
source rectangle, or a batch element — because such an argument is itself a
required positional value, not the function's options bag. Argument order
SHALL be consistent: the subject (the thing being drawn, created, or queried)
first, then required resources/selectors, then required scalars (2D `x`, `y`)
or vectors (3D position), then the options bag. `efx.log(msg?)` and
`efx.quit(code?)` are the sole lone-optional lifecycle facilities and keep
their positional optional argument. The convention SHALL be stated in
`docs/js-api.md`, and the declaration `gallery/src/api/efx.d.ts` SHALL express
it: a required input SHALL NOT appear as a field of an options bag.

#### Scenario: A required input is a positional argument
- **WHEN** a script creates a render target or a body
- **THEN** the required dimensions/`shape` are passed positionally
  (`createRenderTarget(width, height)`, `createBody(shape, opts?)`) and an
  empty options bag cannot omit them

#### Scenario: Optional inputs are bagged
- **WHEN** a function has two or more optional inputs (for example
  `createParticleSystem(texture, max, lifetime, opts?)`)
- **THEN** those inputs are fields of the trailing `opts` bag and each may be
  omitted to take its documented default

#### Scenario: A lone optional input may stay positional
- **WHEN** a function has exactly one optional input and no bag
  (`efx.quit(code?)`)
- **THEN** the call is valid with or without that positional argument

#### Scenario: Record arguments may carry required fields
- **WHEN** a shape, light descriptor, pose sample, source rectangle, or batch
  element is passed as a required positional argument
- **THEN** its required fields are permitted, because it is a value rather
  than the function's options bag

#### Scenario: The thing drawn leads the argument list
- **WHEN** a 2D or 3D draw function is called
- **THEN** the subject being drawn is the first argument
  (`drawQuad(texture, x, y, opts?)`, `drawBillboard(texture, pos, opts?)`),
  followed by required position and then the options bag

#### Scenario: Guidelines state the convention
- **WHEN** `docs/js-api.md` is read
- **THEN** it states the required-positional / optional-bag rule, the
  lone-optional allowance, the record-versus-bag boundary, and the ordering
  rule, and points to the generated reference for per-symbol detail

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

### Requirement: Color value acceptance
Wherever the script API types a value as a `Color` — draw-call tints, material
channel colors, light colors, clear colors, and the like — the engine SHALL
accept both a 4-component `[r, g, b, a]` array and a 3-component `[r, g, b]`
array; the 3-component form SHALL be treated as fully opaque (alpha `1`).
This tolerance SHALL apply uniformly at the validation layer (shared wire
validators per ADR 0049), so every color-typed argument across the API gains
it at once; all other invalid color values (wrong types, wrong lengths,
non-finite components) keep their existing error classes and messages.
The gallery type document SHALL widen the `Color` type accordingly, and the
generated reference SHALL document the accepted forms.

#### Scenario: Three-component tint is accepted

- **WHEN** a script draws `drawQuad(tex, x, y, { color: [1, 0.5, 0] })`
- **THEN** the quad renders with that tint at full opacity, identically to
  passing `[1, 0.5, 0, 1]`

#### Scenario: Tolerance is uniform across the API

- **WHEN** a 3-component color is passed to a draw-call tint, a material
  channel color, a light color, and the clear color
- **THEN** every call accepts it as opaque, with no per-call exceptions

#### Scenario: Invalid colors keep their errors

- **WHEN** a script passes `[1, 0]` (wrong length), `'red'`, or a `NaN`
  component as a color, on both runtimes
- **THEN** the calls throw their existing error classes with identical
  messages on both runtimes

### Requirement: Second UV set and ambient map options are typed

The gallery type document `gallery/src/api/efx.d.ts` SHALL type
`MeshSurfaceData.uvs1` as an optional flat number array (`number[] |
Float32Array`) describing the second texture-coordinate set, with the same
vertex-count rule as `uvs`. It SHALL type the ambient material channel's new
fields: `mapChannel?: 'rgb' | 'r'`, `strength?: number`, and
`uvSet?: 0 | 1`. Invalid literal values for `mapChannel` and `uvSet` SHALL be
compile-time errors, and the fields SHALL be documented as valid only with an
ambient `map`.

`docs/js-api.md` SHALL document the ambient-channel AO usage
(`mapChannel: 'r'`, `strength`, `uvSet`), the generic `uvs1` surface attribute,
and the fact that only the ambient map selects UV1 in this change. The
generated reference `docs/api/` SHALL be regenerated from the declaration in
the same change; the declaration and the published reference MUST agree.

#### Scenario: UV1 surface data is typed

- **WHEN** `efx.graphics.createMeshData([{ positions, uvs1 }])` is type-checked
- **THEN** it compiles with `uvs1` accepted as a flat number array or
  `Float32Array`, and a wrong `uvs1` element type is rejected

#### Scenario: Ambient map options are typed

- **WHEN** a material with
  `ambient: { map, mapChannel: 'r', strength: 0.5, uvSet: 1 }` is type-checked
- **THEN** it compiles, while `mapChannel: 'g'`, `uvSet: 2`, and
  `strength: 'half'` are rejected at compile time

#### Scenario: Reference is regenerated with the new types

- **WHEN** the API declaration and `docs/js-api.md` are updated for UV1 and
  the ambient map options
- **THEN** `docs/api/` is regenerated from the declaration in the same change
  and the documentation check reports no drift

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

### Requirement: Texture region update API

`Texture.update` SHALL expose two typed call forms: `update(imageData)` for
exact-size full replacement and `update(imageData, x, y, opts?)` for region
placement, where `x`/`y` are required positional pixels and `opts` is an
all-optional bag containing only `sourceRect`. The declaration and generated
reference SHALL document both forms, the integer-pixel rule, and identical
desktop/web error behavior.

#### Scenario: Both update call forms type-check
- **WHEN** `tex.update(img)`, `tex.update(patch, 10, 20)`, and
  `tex.update(atlas, 10, 20, { sourceRect: { x: 0, y: 0, w: 16, h: 16 } })`
  are type-checked
- **THEN** all three calls compile

#### Scenario: Region coordinates are required positional arguments
- **WHEN** `tex.update(patch, { x: 10, y: 20 })` or `tex.update(patch, 10)`
  is type-checked
- **THEN** the type document rejects the call because region coordinates may
  not be supplied through an options bag or partially omitted

#### Scenario: Update option bag only accepts sourceRect
- **WHEN** `tex.update(patch, 0, 0, {})` and the `sourceRect` call are
  type-checked, and calls with an unknown bag field or malformed
  `sourceRect` are type-checked
- **THEN** the empty bag and valid `sourceRect` compile, while the unknown
  field and malformed `sourceRect` are rejected

#### Scenario: Generated reference documents both overloads
- **WHEN** the generated API reference for `Texture` is read
- **THEN** it documents the full-replacement and region overloads, the
  optional `sourceRect` crop, integer pixel coordinates, and the documented
  `TypeError`/`RangeError` failure classes

#### Scenario: Desktop and web region validation is identical
- **WHEN** the same invalid region-update calls are run on the desktop and web
  runtimes
- **THEN** both throw the same error class with byte-identical messages,
  pinned by the cross-runtime error catalog
