# Spec Delta

## ADDED Requirements

### Requirement: 3D viewport and scissor

`efx.graphics.setViewport3D(rect)` SHALL set the single active 3D viewport to
one axis-aligned rectangle in 2D frame pixels, or restore the full active
surface when `rect` is `null`. `rect` SHALL be a `ViewportRect` value
`{ x, y, w, h }` of finite numbers, where `x`/`y` is the top-left corner and
`w`/`h` the extent in frame pixels. The viewport SHALL map to the active
rendering surface using the same frame-to-surface mapping as 2D draws — the
window, or the active RenderTarget, including render scale. The 3D projection
aspect SHALL be the mapped surface rectangle's width divided by its height,
and NDC SHALL map into that surface rectangle. A viewport that is square in
frame pixels is therefore not necessarily square on the surface; 3D content
SHALL remain undistorted when the 2D frame stretches non-uniformly.

The viewport SHALL limit all 3D scene draws: `drawMesh`, `drawBillboard`,
`drawParticles` (world-space and screen-space), and 3D physics debug lines. It
SHALL NOT affect 2D draws, including `drawQuad`, sprite batches, text, the
shape verbs, and a RenderTarget sampled as a 2D texture. 2D draws SHALL
continue to cover the full frame while a 3D viewport is active. The 3D
viewport SHALL be independent of `setClipRect`: both may be active at once,
and neither clips the other's draw types.

The viewport SHALL be persistent state, like `setCamera3D`: it SHALL NOT reset
at the start of a frame, and a game swap SHALL reset it to the full surface.
Each call SHALL replace the previous rectangle (there is exactly one active
viewport, with no nesting or stack); `null` clears it. The active viewport
SHALL be value-snapshotted into every 3D record at record time, so a later
`setViewport3D` MUST NOT change an already-recorded draw, and sequential
viewports MAY be recorded in one frame.

The frame/pass clear SHALL remain full-surface: color and depth are cleared for
the whole active surface once, exactly as without a viewport. The viewport
SHALL limit 3D rasterization and projection only; the area outside it SHALL
keep the clear color or 2D content. Depth SHALL be shared across viewports:
non-overlapping viewports do not interact, while overlapping viewports MAY
occlude each other through the shared depth buffer.

`setViewport3D` SHALL validate atomically and leave the previous viewport
unchanged when it throws. A call with no argument, `undefined`, a non-object,
or an object missing any of `x`, `y`, `w`, or `h` SHALL throw `TypeError`. A
field that is present but not a number SHALL throw `TypeError`, and an unknown
field SHALL throw `TypeError`. A non-finite field SHALL throw `RangeError`, and
a negative `w` or `h` SHALL throw `RangeError`. `w` or `h` equal to 0 SHALL be
valid: it sets an empty viewport that throws nothing and renders no 3D draws.
`x`/`y` MAY be negative or place the rect partly or wholly outside the frame.
The engine SHALL copy the rect, so mutating the caller's object after the call
MUST NOT change the active viewport.

#### Scenario: 3D stage in a sub-rectangle
- **WHEN** a viewport is set and a mesh, billboard, and particle batch are drawn
  while a 2D HUD is drawn outside the viewport
- **THEN** the 3D draws render only inside the viewport rect and the 2D HUD
  renders over the full frame, including outside the viewport

#### Scenario: Aspect comes from the mapped surface rect
- **WHEN** a 2D frame with one aspect is mapped to a surface with another
  aspect, a frame-space viewport is set, and a sphere is drawn centered in it
- **THEN** the sphere is round on the rendering surface, because the projection
  uses the mapped surface rect's aspect

#### Scenario: Viewport persists across frames
- **WHEN** `setViewport3D` is called once in setup code and a later frame draws
  3D content without calling it again
- **THEN** the later frame still uses the viewport

#### Scenario: Null restores the full surface
- **WHEN** `setViewport3D(null)` is called after a viewport was set
- **THEN** subsequent 3D draws cover the full active surface with its aspect

#### Scenario: Sequential viewports are snapshotted per record
- **WHEN** viewport A is set and a mesh is drawn, then viewport B is set and
  another mesh is drawn in the same frame
- **THEN** each mesh renders through the viewport active at its own record time

#### Scenario: Every 3D draw type follows the viewport
- **WHEN** `drawMesh`, `drawBillboard`, `drawParticles`, and
  `efx.physics.debugDraw` are recorded under a viewport
- **THEN** every one of those draws is limited to the viewport, while a
  `drawQuad`, `drawSprites`, `drawText`, or shape draw recorded at the same
  time is not

#### Scenario: Viewport maps into a render target
- **WHEN** a RenderTarget is active and a frame-space viewport is set
- **THEN** the 3D draws are limited to the mapped target-pixel rect and use the
  target rect's aspect

#### Scenario: Empty viewport renders no 3D
- **WHEN** `setViewport3D({ x: 0, y: 0, w: 0, h: 10 })` or
  `{ x: 0, y: 0, w: 10, h: 0 }` is active
- **THEN** no error is thrown and no 3D draw is visible, while 2D draws are
  unchanged

#### Scenario: Invalid viewport throws and preserves the active rect
- **WHEN** `setViewport3D` receives a missing field, an unknown field, a string
  field, `NaN`, `Infinity`, or a negative `w`/`h` while a valid viewport is
  active
- **THEN** the call throws (`TypeError` or `RangeError` as appropriate) and the
  previous viewport still applies

#### Scenario: Caller mutation does not change the active viewport
- **WHEN** a script sets a viewport from an object, mutates that object's
  fields, and records a 3D draw
- **THEN** the draw uses the values captured at the `setViewport3D` call

#### Scenario: Clear and depth stay full-surface
- **WHEN** a viewport is active and the frame is cleared, and two overlapping
  viewports draw 3D geometry in one frame
- **THEN** the clear covers the whole surface, and the second viewport's depth
  test sees the first viewport's depth in the overlap

#### Scenario: 3D viewport and 2D clip coexist
- **WHEN** a 3D viewport and a `setClipRect` clip are both active
- **THEN** 3D draws are limited by the viewport only, 2D draws are limited by
  the clip only, and neither state changes the other

## MODIFIED Requirements

### Requirement: 3D camera
`efx.graphics.setCamera3D(pos, target, fov, opts?)` SHALL configure the engine's single 3D camera. `pos` and `target` are
`[x, y, z]` world points (the eye position and the looked-at point) and `fov` is
the **vertical** field of view in **degrees**; the optional trailing `opts`
bag carries `near` and `far`, the depth
range in world units with defaults 0.1 and 100. The up vector SHALL be
`[0, 1, 0]`. The 3D camera SHALL be set, never created, and there SHALL be
exactly one (vision.md fixed limits). The 3D camera SHALL be a projection
state separate from the F2 2D projection frame: `setCamera3D` SHALL affect
only 3D draws (mesh records), while 2D draws (`drawQuad`, including draws
whose texture argument is a RenderTarget) continue to render under the 2D
camera state established by the most recent `setCamera2D` (or the F2 default
when never called), leaving F2 behavior unchanged. The projection aspect
SHALL derive from the active 3D viewport's mapped surface rectangle — the
active rendering surface's extent when no viewport is set, or the viewport's
surface rectangle otherwise (the window, or the active RenderTarget while a
begin/end pair is recording). Like all recorded
state (ADR 0019), the camera SHALL be
value-snapshotted at record time: a mesh draw records the 3D camera state in
effect when the draw is recorded and MUST NOT observe later camera changes.
Calling `setCamera3D` with a missing or non-array `pos`/`target`, a
non-number `fov`/`near`/`far`, or an unknown bag field SHALL throw
`TypeError` and change nothing.

#### Scenario: Perspective projection is observable
- **WHEN** two equal meshes are drawn at different distances from the camera eye along its view axis with the same `drawMesh` parameters
- **THEN** the nearer mesh appears larger in the frame, and a wider `fov` renders a visibly larger field of the scene

#### Scenario: 2D draws are unaffected by the 3D camera
- **WHEN** `setCamera3D` is active and a `drawQuad` is recorded, including one sampling a RenderTarget
- **THEN** the quad renders under the most recent `setCamera2D` state (or the F2 default camera when `setCamera2D` was never called), and the committed F2 golden output is unchanged

#### Scenario: Aspect follows the rendering surface
- **WHEN** the same 3D scene is recorded to the window and into a RenderTarget whose extent has a different aspect ratio, and both are shown, with and without an active 3D viewport
- **THEN** each render uses its own surface or mapped-viewport aspect — neither is stretched relative to its own surface or viewport

#### Scenario: Camera is value-snapshotted per record
- **WHEN** a mesh is drawn, then `setCamera3D` moves the camera, all in one render hook
- **THEN** playback renders that mesh with the camera state at its record time

#### Scenario: Defaults for near and far
- **WHEN** `setCamera3D(pos, target, fov)` is called without a trailing bag (or with `near`/`far` omitted)
- **THEN** the depth range is 0.1 to 100 and the draw succeeds

#### Scenario: Malformed camera options throw
- **WHEN** `setCamera3D` is called with a missing `pos`, a non-number `fov`, or an unknown bag field
- **THEN** the call throws `TypeError` and the previously set camera state remains in effect

### Requirement: Screen-to-world ray
`efx.graphics.screenRay(x, y)` SHALL return a plain JS object
`{ origin, direction }` describing the world-space ray through the given
screen point under the current 3D camera state: `origin` is the camera eye
position and `direction` is the normalized direction through the point, as
if the point were placed on the near plane. `x` and `y` SHALL be interpreted
in the same coordinate space mouse input reports — frame pixels under the
active 2D frame (scale-only mapping), falling back to surface pixels when no
2D frame was ever set — so `screenRay(...efx.mouse.position)` is the
canonical picking call. The point SHALL be mapped through the active 3D
viewport when one is set, using the same frame-to-surface mapping and
surface-derived aspect as the 3D projection; a point outside the viewport
produces a ray outside the viewport's frustum, not a full-surface ray. When
no viewport is set, the point maps through the full active surface. An empty
viewport (zero width or height) has no visible 3D region, so `screenRay`
SHALL throw `Error` (no visible 3D viewport). The ray SHALL be a pure query
over the live camera and live viewport state — the most recently set 3D
camera and viewport apply, not any per-record snapshot — and it SHALL record
nothing into the display list. `screenRay`
SHALL be
C-implemented and SHALL have identical names, signatures, semantics, and
error behavior across the desktop and web bindings. Calling `screenRay`
before any `setCamera3D` SHALL throw `Error` (no 3D camera); a non-finite or
wrongly-typed `x`/`y` SHALL throw `TypeError`/`RangeError` per the engine's
argument convention; the returned object SHALL be plain data (fresh arrays,
no aliases into engine state).

#### Scenario: Ray through a frame point matches drawn geometry
- **WHEN** a 3D camera looks at a known world point and a script computes the
  ray through the frame position where that point projects (the frame
  center, when the camera targets it), with and without an active viewport
- **THEN** the ray's direction passes through the world point (the point lies
  on the ray's line within a small tolerance)

#### Scenario: Frame-space default composes with mouse input
- **WHEN** a 2D frame `[640, 360]` is active and a script calls
  `screenRay(...efx.mouse.position)`
- **THEN** the ray is computed for the same screen point the pointer occupies,
  and `screenRay(320, 180)` with a centered camera yields the camera's
  forward direction

#### Scenario: Viewport-relative picking
- **WHEN** a viewport is set and `screenRay` is called at the viewport center
  and at a point inside the viewport but away from its center
- **THEN** the center ray is the camera forward ray and the off-center ray
  matches geometry drawn at that viewport position; a point outside the
  viewport yields the corresponding out-of-frustum ray

#### Scenario: Empty viewport has no pick
- **WHEN** `setViewport3D({ x: 0, y: 0, w: 0, h: 10 })` is active and
  `screenRay` is called
- **THEN** the call throws `Error` (no visible 3D viewport) and no ray is
  returned

#### Scenario: Origin and normalized direction
- **WHEN** `screenRay(x, y)` is called for any valid point
- **THEN** `origin` equals the current 3D camera eye position and
  `direction` has unit length, and mutating the returned arrays does not
  affect the engine

#### Scenario: Errors
- **WHEN** `screenRay` is called before any `setCamera3D`, or with a
  non-number or non-finite coordinate
- **THEN** the call throws (`Error` for the missing camera,
  `TypeError`/`RangeError` for the bad coordinate), identically on both
  runtimes

### Requirement: Mesh bounds and frustum culling

The engine SHALL compute bounds for every MeshData at creation: the
axis-aligned bounding box of all surface vertex `positions` across all
surfaces, stored as `min` and `max`. A `bounds` override supplied to
`createMeshData` SHALL replace the computed box verbatim. The glTF import
path (`loadMeshData`) SHALL compute bounds for its MeshData results the same
way (bind-pose positions). Bounds are value data on the existing
native-backed classes; they add no new resource kind.

At `drawMesh` record time, when the `cull` option is enabled (its default)
and the draw will not use posed buffers (`skinned` is not `true`), the
engine SHALL frustum-cull the draw against the currently active 3D camera —
the same camera state the record snapshots, with the active 3D viewport's
mapped surface aspect, or the full active rendering surface's aspect when no
viewport is set (window, or active RenderTarget inside a begin/end pair):
transform the mesh's local bounds box by the draw's model matrix to a
world-space box, and test it against the camera frustum's six planes. The
draw SHALL be skipped — no record pushed — if and only if the world box lies
entirely outside at least one plane; a box that intersects every plane
(straddles any plane) SHALL be recorded. Culling SHALL be fail-open: a
degenerate camera (eye coincident with target) or degenerate bounds
(`min` greater than `max`, as an override may supply) SHALL record the draw,
and any non-finite intermediate value reached inside the engine's test SHALL
likewise fail open (record the draw) rather than cull on undefined math.
JS-reachable non-finite inputs (bounds override values, `transform`
elements) are already rejected by validation before the test — the fail-open
clause governs the engine's decision, not input validation. Culled draws
SHALL consume no
display-list budget and SHALL NOT throw — a culled `drawMesh` call succeeds.

Skinned draws (`skinned: true` on a rig mesh) SHALL never be frustum-culled:
bind-pose bounds do not describe posed geometry, so the test is bypassed
rather than applied to the wrong box. Bounds on skinned meshes describe the
bind pose.

The cull decision SHALL be identical on every runtime binding (quickjs
desktop and the Emscripten web bridge): the same mesh, transform, camera,
viewport, and surface must cull or draw identically. Golden output for visible
scenes is unchanged by this requirement — culling only skips draws whose
geometry lies entirely outside the view.

#### Scenario: Bounds are computed at ingest

- **WHEN** MeshData is created from positions spanning a known box (via
  `createMeshData` and, identically, via `loadMeshData`)
- **THEN** the Mesh's `bounds` getter returns that box as `min`/`max` with
  `center` and `radius` derived from it

#### Scenario: Bounds override replaces computed bounds

- **WHEN** MeshData is created with a `bounds` override larger than the
  vertex extents, and the mesh is drawn positioned between the two boxes'
  cull outcomes
- **THEN** culling follows the override box, and the `bounds` getter returns
  the override-derived values

#### Scenario: Fully-outside draw is culled

- **WHEN** a mesh whose world box lies entirely behind the camera plane (or
  fully outside any frustum plane) is drawn with the default `cull`
- **THEN** nothing renders for that draw and the display list holds no
  record for it

#### Scenario: Straddling draw is rendered

- **WHEN** a mesh's world box intersects the frustum boundary — parts
  potentially visible — even when every vertex is outside the view
- **THEN** the draw is recorded and the visible fragments render

#### Scenario: Culled draws do not consume budget

- **WHEN** a scene draws meshes fully outside the view up to and beyond the
  per-frame record budget, with no in-view draws
- **THEN** no budget error is raised for the culled draws, and an in-view
  draw added afterwards still records

#### Scenario: cull false disables the test

- **WHEN** a fully-outside mesh is drawn with `cull: false`
- **THEN** the draw records normally (consuming budget) despite being
  outside the view

#### Scenario: Skinned draws are never culled

- **WHEN** a skinned mesh's bind-pose bounds lie fully outside the view, the
  mesh is posed (`Mesh.pose`) so the posed geometry lands inside the view,
  and the mesh is drawn with `skinned: true`
- **THEN** the posed geometry renders — the draw was not culled by the
  bind-pose box

#### Scenario: Culling fails open

- **WHEN** `drawMesh` is called under a degenerate camera (eye equal to
  target), or with a mesh whose overridden bounds are inverted
  (`min` greater than `max`)
- **THEN** the engine does not cull on the ambiguous state: the draw records
  exactly as it would with culling disabled, and culling never silently
  drops a draw it could not prove fully outside

#### Scenario: Viewport changes the cull frustum

- **WHEN** the same mesh and camera are drawn with no viewport and with a
  narrow viewport, where the mesh is outside the viewport frustum but inside
  the full-surface frustum
- **THEN** the narrow-viewport draw is culled and the full-surface draw is
  recorded

#### Scenario: Identical culling on every runtime

- **WHEN** the same scene (same meshes, transforms, camera, viewport, surface)
  is run through the desktop player and the web player, including
  fully-outside, straddling, and `cull: false` draws
- **THEN** both runtimes record the same draws — the cross-runtime web
  comparison shows no culling-driven differences
