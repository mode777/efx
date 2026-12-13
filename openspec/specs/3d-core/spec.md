# 3d-core

## Purpose

Defines the 3D core behavior delivered by milestone F3: the perspective
camera and its separation from the 2D projection frame, multi-surface mesh
data resources (Godot-style surfaces), GPU mesh upload and lifecycle,
whole-mesh depth-tested drawing, procedural primitives with pinned defaults,
and the engine-bundled pure-JS math layer.

## Requirements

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

### Requirement: Multi-surface mesh data

`efx.graphics.createMeshData(surfaces, materials?, opts?)` SHALL build a CPU-side MeshData (native-backed
class, ADR 0011/0013) holding 1..16 **surfaces**. The first positional
argument SHALL be the surface list (`surfaces`), the optional second
positional argument SHALL be the parallel `materials` array (one entry per
surface — a material object or `null` for the engine default; see the
`lighting` capability), and the optional third positional argument SHALL be
the `opts` bag, restricted to `{ bounds? }` (see below). There SHALL be no
single-surface shorthand form: a
single-surface mesh passes a one-element surface list. A **surface** is one
Godot-style surface / glTF primitive — a set of
attribute arrays plus optional indices:

- `positions` — required, a flat array (or typed array) of finite numbers,
  length a multiple of 3 (xyz per vertex) and greater than 0;
- `normals?` — flat xyz array with exactly the same vertex count as
  `positions`;
- `uvs?` — flat uv array with exactly the same vertex count as `positions`;
- `uvs1?` — flat second uv array (glTF `TEXCOORD_1`) with exactly the same
  vertex count as `positions`; it is independent of `uvs` and may be present
  alone;
- `colors?` — flat rgba array (normalized floats, the F2 color convention)
  with exactly the same vertex count as `positions`;
- `joints?` — flat array of four joint indices per vertex, with exactly the
  same vertex count as `positions` (glTF `JOINTS_0`, four influences);
  requires `weights`;
- `weights?` — flat array of four joint weights per vertex, with exactly the
  same vertex count as `positions` (glTF `WEIGHTS_0`, four influences);
  requires `joints`;
- `indices?` — flat array of non-negative integers: a triangle list whose
  length is a multiple of 3 and whose every value is less than the surface's
  vertex count.

When `indices` is omitted, the vertex count MUST be a multiple of 3
(non-indexed triangle list). A wrong attribute count, a mismatched `uvs1`
count, a non-multiple-of-3 `positions`/`indices` length, an out-of-range index,
a mismatched or unpaired `joints`/`weights` attribute, an empty `surfaces`
array, or a surface count above 16 SHALL throw `RangeError`; wrong element
types SHALL throw `TypeError`; unknown fields SHALL throw `TypeError` (in a
surface, in `materials`, or in `opts`). The
fixed limit is **16 surfaces per mesh** (vision.md fixed limits, recorded in
the reference). When present, `materials` MUST have exactly one entry per
surface (wrong length SHALL throw `RangeError`; invalid entries SHALL throw
`TypeError`); it is bound to its surface at creation time and carried over at
`createMesh`. When present, `opts.bounds` SHALL be an object `{ min, max }`
where `min` and `max` are each a `[x, y, z]` array of finite numbers: it
SHALL replace the engine-computed mesh bounds (see the mesh bounds and
frustum culling requirement) verbatim, and it is carried onto the Mesh at
`createMesh` like the computed bounds. A non-object `opts` or `bounds`, an
unknown `opts` field, or a non-array `min`/`max` SHALL throw `TypeError`; a
wrong `min`/`max` length, a non-number element, or a non-finite value SHALL
throw `RangeError`. MeshData SHALL expose the read-only query property
`surfaceCount` (the number of surfaces; throws `TypeError` when destroyed).
`destroy()` releases the native storage deterministically and is idempotent;
using a destroyed MeshData SHALL throw.

#### Scenario: Batch construction creates multiple surfaces

- **WHEN** `createMeshData([s0, s1])` is called with two valid
  surfaces
- **THEN** the returned MeshData's `surfaceCount` is 2 and each surface
  retains its own attribute arrays and indices

#### Scenario: Single-surface shorthand

- **WHEN** `createMeshData([{ positions, colors }])` is called with valid
  arrays (a one-element surface list)
- **THEN** the result has one surface and `surfaceCount` is 1, and the former
  bare surface-bag shorthand form is rejected with `TypeError`

#### Scenario: Validation errors

- **WHEN** a surface's `normals` length does not match its vertex count, an
  `indices` value equals the vertex count, an empty `surfaces` array is
  passed, or a 17th surface is passed
- **THEN** `createMeshData` throws `RangeError` and records nothing

#### Scenario: Unknown fields and types throw

- **WHEN** a surface contains an unknown field, or an
  attribute array holds a non-number
- **THEN** the call throws `TypeError`

#### Scenario: Materials are an F4 concept

- **WHEN** `createMeshData` is called with a parallel `materials` array
- **THEN** `materials[i]` binds material `i` (or the engine default when
  `null`) to surface `i` at creation time, and a `materials` array whose
  length does not match the surface count throws `RangeError`

#### Scenario: Skinned surface attributes

- **WHEN** a surface supplies `joints` and `weights` arrays with exactly the
  vertex count of its `positions`
- **THEN** the MeshData retains those attributes and `createMesh` carries
  them onto the mesh; supplying only one of the pair or a mismatched count
  throws `RangeError`

#### Scenario: Query property and destroy

- **WHEN** a script reads `surfaceCount` on a MeshData, destroys it, and
  reads `surfaceCount` again
- **THEN** the first read returns the surface number and the second throws
  `TypeError`

#### Scenario: Bounds override option

- **WHEN** `createMeshData(surfaces, materials, { bounds: { min: [0, 0, 0],
  max: [2, 2, 2] } })` is called, and separately with `bounds` holding a
  2-element `min`, a non-finite value, or `opts` holding an unknown field
- **THEN** the valid form replaces the computed mesh bounds with the given
  box, and the invalid forms throw (`RangeError` for the shape/finite-value
  cases, `TypeError` for the unknown field)

#### Scenario: Second UV set is accepted

- **WHEN** a surface supplies both `uvs` and `uvs1` arrays with exactly the
  vertex count of its `positions`
- **THEN** the MeshData retains both arrays and `createMesh` carries both onto
  the mesh

#### Scenario: UV1 without UV0 is accepted

- **WHEN** a surface supplies `uvs1` but no `uvs`
- **THEN** `createMeshData` succeeds, UV0 is defined as `(0, 0)`, and the
  surface's UV1 data is retained

#### Scenario: Mismatched UV1 count throws

- **WHEN** a surface's `uvs1` array does not have exactly one uv pair per
  position
- **THEN** `createMeshData` throws `RangeError` and records nothing

### Requirement: Mesh upload and lifecycle

`efx.graphics.createMesh(meshData)` SHALL upload a live MeshData's **every** surface
CPU → GPU into one Mesh (native-backed class, ADR 0011/0013: deterministic
`destroy()`, idempotent, GC-finalizer backstop, display-list references keep
it alive until playback completes). The Mesh SHALL expose the read-only
query property `surfaceCount` (equal to the MeshData's at upload time;
throws `TypeError` when destroyed). The Mesh SHALL also expose the read-only
query property `bounds` — the mesh bounds carried from the MeshData at
upload time (computed at ingest or overridden; see the mesh bounds and
frustum culling requirement) — as fresh plain data
`{ min, max, center, radius }` (`min`/`max`/`center` are `[x, y, z]` arrays,
`radius` is the bounding-sphere radius of the box; throws `TypeError` when
destroyed; mutating the returned arrays does not affect the engine). A Mesh is a copy: later changes to the
source MeshData object MUST NOT affect the Mesh. Passing a non-MeshData or a
destroyed MeshData SHALL throw `TypeError`. Surface material bindings
carried by the MeshData (from F4) SHALL carry over to the Mesh at upload;
from F4, `Mesh.setSurfaceMaterial(surfaceIndex, mat)` SHALL rebind
one surface's material after upload (the Godot `surface_set_material`
analog: `mat` is a JS-managed object snapshotted at call time; an index out
of range throws `RangeError`); a surface without a bound material SHALL
render with an engine default material. The former free function
`efx.graphics.setMeshSurfaceMaterial` SHALL NOT exist (hard cut, no alias).
Meshes are never slot-based; scripts
manage Mesh objects directly (ADR 0011 resource model — the roadmap's
"mesh slots" phrase is realized as resource objects, per the pinned js-api
taxonomy).

#### Scenario: All surfaces upload

- **WHEN** `createMesh` is called with a 3-surface MeshData
- **THEN** the Mesh's `surfaceCount` is 3 and drawing it renders all three
  surfaces

#### Scenario: Upload copies

- **WHEN** a Mesh is created from a MeshData and the MeshData is then
  destroyed
- **THEN** the Mesh keeps rendering identically (destroyed-use rules apply
  only to the destroyed object)

#### Scenario: Surface material is rebound through the Mesh

- **WHEN** a script calls `mesh.setSurfaceMaterial(0, material)` after upload
- **THEN** surface 0 renders with a snapshot of `material`, and the former
  `efx.graphics.setMeshSurfaceMaterial` is `undefined`

#### Scenario: Destroyed mesh is safe

- **WHEN** `destroy()` is called on a Mesh twice and a `drawMesh` references
  it after the first call
- **THEN** the second `destroy()` is a no-op and the draw throws `TypeError`

#### Scenario: Bounds query property

- **WHEN** a script reads `bounds` on a Mesh created from a MeshData spanning
  `[0, 0, 0]` to `[2, 2, 2]`, and again after destroying the Mesh
- **THEN** the first read returns `{ min: [0, 0, 0], max: [2, 2, 2],
  center: [1, 1, 1], radius: 1.7320… }` as fresh arrays, and the second read
  throws `TypeError`

### Requirement: Whole-mesh drawing with depth

`efx.graphics.drawMesh(mesh, opts?)` SHALL record one draw for the whole mesh, with
`mesh` as a required first positional argument that MUST be a live Mesh
(nothing, a non-Mesh, or a destroyed Mesh throws `TypeError`). `opts?` is an
optional option bag restricted to `{ transform?, color?, skinned?, depthWrite?, cull? }`: `transform?`
is a flat array (or typed array) of exactly 16 finite numbers — a column-major
4×4 matrix, default identity (a wrong length throws `RangeError`, non-number
elements throw `TypeError`); `color?` is a `[r, g, b, a]` tint, default
opaque white; `skinned?` is a boolean, default `false` — `false`/absent draws
the mesh's bind-pose vertices and `true` draws the current CPU-posed vertices,
and `true` on a mesh without a rig throws `TypeError`; `depthWrite?` is a
boolean, default `true` (a non-boolean throws `TypeError`); `cull?` is a
boolean, default `true` — when `true` the draw MAY be skipped entirely at
record time by engine frustum culling (see the mesh bounds and frustum culling
requirement), and `false` disables that test for the draw (a non-boolean throws
`TypeError`). The option bag,
when present, MUST be an object; unknown option fields (including `mesh`,
which is no longer an option) SHALL throw `TypeError`. Playback SHALL draw
every surface in surface order under the recorded camera, with the depth test
enabled: a nearer surface occludes a farther one regardless of record order,
and equal-depth fragments resolve by record order (deterministic).

Within each render-target pass segment, playback SHALL split mesh surfaces by
the bound material's `alphaMode` (see the `lighting` Phong material model
requirement). Surfaces in `'opaque'` or `'mask'` mode SHALL take the **full
rendering path**: they draw in record order in the main sweep, depth-tested
and depth-writing, so a nearer surface occludes a farther one regardless of
record order. Surfaces in `'blend'` mode SHALL be **deferred to the pass's
transparent sub-pass**, drawn after every opaque/mask surface of that pass has
drawn, sorted **back-to-front by record origin** — the recorded draw's
transform translation transformed into the recorded camera's view space — with
ties and equal origins resolved by record order (a stable, deterministic sort;
the sort key is not affected by the D3D11/Metal depth-range remap, which is
monotonic). Blend-mode surfaces always depth-test but never depth-write: the
`depthWrite` option SHALL be ignored for them, so anything drawn later —
opaque or transparent — is never occluded by a transparent surface. Within one
transparent surface, triangle order is unchanged; sorting granularity is the
record origin, which is documented as approximate for a single stretched mesh
whose parts span very different depths.

Depth **writing** SHALL be enabled when `depthWrite` is `true` and disabled when
it is `false` for opaque/mask surfaces; with `depthWrite: false` the mesh is
depth-tested against the existing depth buffer but MUST NOT change it, so any
geometry recorded after it (near or far) is not occluded by it. The option
SHALL be value-snapshotted at record time (ADR 0019), like the other draw
state. The `alphaMode` route SHALL likewise be snapshotted per surface at
record time through the material binding: a later `setMeshSurfaceMaterial`
rebind MUST NOT change the recorded draw's routing or sort participation.

Per-surface
shading SHALL be the `lighting` capability's F4 lit result — the F4a Phong
equation **including the F4b per-channel maps and alpha mask**, or the F4a
**unlit** result when the bound material sets `unlit: true` — with albedo
equal to the tint multiplied by the surface's vertex color where the `colors`
attribute is present, or the tint alone otherwise. The surface `uvs`
attribute (validated and stored since F3) SHALL be consumed by that shading
as the map/alpha-mask texture coordinate; a surface without `uvs` uses the
`(0, 0)` default, so shading stays defined for every mesh. Each surface SHALL
blend using its bound material's `blend` override when the material specifies
one, and otherwise the frame's blend render state (see the `2d-layer` blending
requirement) in effect when the mesh draw was recorded. The blend equation
never selects the pass: an `'additive'` or `'subtractive'` surface in
`'opaque'` mode draws in the main sweep exactly as today, and the same
equation inside `'blend'` mode combines in the sorted transparent sub-pass.
Both the frame state
and the per-surface material blend SHALL be resolved and value-snapshotted at
record time (ADR 0019): a later `setBlendMode` call or a later
`setMeshSurfaceMaterial` rebind MUST NOT change the recorded draw. 2D quad
records SHALL be untouched by mesh depth and by the transparent sub-pass (F2
behavior and goldens unchanged); quads, sprite batches, text, billboards, and
particles keep their existing draw order and blend behavior. Mesh draws
participate in the per-frame record budget like any record.

#### Scenario: Multi-surface mesh draws all surfaces

- **WHEN** a 2-surface mesh is drawn where the surfaces occupy different
  screen areas
- **THEN** both surfaces appear, in surface order

#### Scenario: Depth test occludes by distance

- **WHEN** a nearer mesh is recorded before a farther mesh that occupies the
  same screen area
- **THEN** the nearer mesh's fragments win the depth test despite the later
  record

#### Scenario: Vertex colors multiply the tint

- **WHEN** a surface with per-vertex colors is drawn with
  `color: [r, g, b, a]`
- **THEN** each fragment's albedo is the vertex color multiplied
  component-wise by the tint (the tint alone where the surface has no vertex
  colors), and that albedo is what the lighting equation shades

#### Scenario: Transform positions the mesh

- **WHEN** the same mesh is drawn twice with different `transform` matrices
  (e.g. translation versus identity)
- **THEN** the two renders appear at different world positions per the
  recorded matrices

#### Scenario: Surface uvs drive bound maps

- **WHEN** two surfaces of the same mesh have different `uvs` and a bound
  `diffuse.map`
- **THEN** each surface samples the map at its own interpolated `uv`, and a
  surface with no `uvs` samples `(0, 0)`

#### Scenario: Per-surface blend resolves at record time

- **WHEN** a mesh whose surface 0 has `blend: 'additive'` and surface 1 has no
  blend override is drawn while the frame state is `'alpha'`, and the frame
  state is then changed before playback
- **THEN** surface 0 is additive and surface 1 is alpha, using the values in
  effect at record time

#### Scenario: Depth write can be disabled

- **WHEN** a mesh is drawn with `depthWrite: false` and then a farther mesh
  occupying the same screen area is recorded after it
- **THEN** the later, farther mesh renders where it is visible, because the
  first draw wrote no depth

#### Scenario: Disabled depth write still occludes against existing depth

- **WHEN** an opaque mesh is recorded first, then a mesh is drawn with
  `depthWrite: false` at a position behind it
- **THEN** the second mesh is not visible through the first, because it is
  still depth-tested against the existing depth buffer

#### Scenario: Depth write is snapshotted at record time

- **WHEN** a mesh draw is recorded with `depthWrite: false`, and then another
  draw is recorded with the default, and the frame plays back
- **THEN** only the first draw skips depth writing

#### Scenario: Blend-mode surfaces defer to the transparent pass

- **WHEN** a `'blend'`-mode mesh is recorded between two opaque meshes, all
  overlapping on screen
- **THEN** the blend mesh composites over the opaque content drawn before and
  after it in record order, because both opaque meshes draw in the main sweep
  before the transparent sub-pass

#### Scenario: Transparent surfaces sort back-to-front by origin

- **WHEN** a far `'blend'`-mode mesh is recorded before a near
  `'blend'`-mode mesh, both overlapping on screen
- **THEN** playback draws the far mesh first and the near mesh second —
  sorted by origin against the recorded camera, not by record order — so the
  near mesh's nearer fragments composite correctly over the far one

#### Scenario: Blend mode forces no depth write

- **WHEN** a `'blend'`-mode mesh is recorded, then an opaque mesh farther from
  the camera is recorded behind it, overlapping on screen
- **THEN** the farther opaque mesh renders where visible, because the
  transparent surface wrote no depth even if `depthWrite` defaulted to true

#### Scenario: Blend equations do not route

- **WHEN** the frame blend state is `'additive'` and a mesh with the default
  `alphaMode` is drawn
- **THEN** it draws in the main sweep with depth writing, exactly as with the
  `'alpha'` frame state; routing follows only the material's `alphaMode`

#### Scenario: Mesh is a required positional argument

- **WHEN** `drawMesh` is called without a mesh (no argument), with a non-Mesh
  first argument, or with a destroyed Mesh
- **THEN** the call throws `TypeError` and records nothing

#### Scenario: Option bag holds only transform and color

- **WHEN** `drawMesh(mesh, { transform, color })` is called with a valid bag,
  or `drawMesh(mesh, { mesh })` / `drawMesh(mesh, { frobnicate: 1 })` is
  called with an unknown field
- **THEN** the valid bag records the draw (transform/color applied; the
  documented `skinned`, `depthWrite`, and `cull` options are also accepted), and the
  unknown field throws `TypeError` and records nothing

#### Scenario: Skinned draw on a static mesh rejected

- **WHEN** `drawMesh(mesh, { skinned: true })` is called on a mesh with no
  imported rig
- **THEN** the call throws `TypeError` and records nothing

#### Scenario: Validation errors

- **WHEN** `drawMesh(mesh, { transform })` is called with a 15-element
  `transform`, or `drawMesh(mesh, { depthWrite: 1 })` or
  `drawMesh(mesh, { cull: 1 })` is called
- **THEN** the call throws (`RangeError` for the transform length,
  `TypeError` for the non-booleans) and records nothing

### Requirement: Procedural primitives

The engine-bundled pure-JS primitives `efx.graphics.makeCube(opts?)`,
`efx.graphics.makePlane(opts?)`, and `efx.graphics.makeSphere(opts?)` SHALL each return a
single-surface MeshData (directly usable by `createMesh`), with pinned
defaults so scenes are reproducible:

- `makeCube({ size? = 1, inverted? = false, material? })` — an axis-aligned
  cube centered on the origin with side length `size`, per-face normals,
  outward-facing (CCW) winding, and per-face uv mapping of the full 0..1
  square; when `inverted` is `true` the per-face normals point inward and the
  winding is reversed so the inside of the cube is front-facing;
- `makePlane({ size? = 1, segments? = 1, uvs? = 1, material? })` — a plane in
  the XZ plane facing `+Y`, centered on the origin with side length `size`,
  subdivided into `segments × segments` quads, uv coordinates spanning
  0..1 by default; when `uvs` is a positive number `u` the uv coordinates
  span 0..u in both axes (tiling), and when `uvs` is a `[u, v]` pair of
  positive numbers they span 0..u and 0..v respectively;
- `makeSphere({ radius? = 1, segments? = 16, inverted? = false, material? })` —
  a UV sphere centered on the origin with radius `radius` and `segments`
  latitude and longitude bands, normals equal to normalized positions,
  equirectangular uv spanning 0..1; when `inverted` is `true` the normals
  point inward and the winding is reversed so the inside of the sphere is
  front-facing.

A non-finite or non-positive `size`/`radius` SHALL throw `RangeError`;
`segments` SHALL be a positive integer (`RangeError` otherwise); a
non-positive or non-finite `uvs` value (either component of the array form)
SHALL throw `RangeError`; a non-boolean
`inverted` SHALL throw `TypeError`; unknown fields SHALL throw `TypeError`.
Missing option objects take all defaults.

When `material` is present it SHALL be bound to the primitive's single
surface at MeshData creation, exactly as `createMeshData`'s parallel
`materials` array binds a material to its surface: the material is a
JS-managed object snapshotted at call time, the binding carries onto the
Mesh at `createMesh`, and an omitted or `null` `material` selects the engine
default material. Material validation SHALL reuse the existing binding
rules (unknown material/channel fields and non-`null`/`undefined` values
that are not material objects throw `TypeError`).

#### Scenario: Defaults produce a usable mesh
- **WHEN** `efx.graphics.makeCube()` is called with no arguments
- **THEN** the result is a single-surface MeshData with `surfaceCount` 1
  that uploads and draws like any other MeshData

#### Scenario: Parameter overrides
- **WHEN** `makeSphere({ radius: 2, segments: 24 })` is called
- **THEN** the surface's positions lie on a radius-2 sphere and the vertex
  count follows the 24-band layout deterministically

#### Scenario: Inverted primitive faces inward
- **WHEN** `makeCube({ inverted: true })` or `makeSphere({ inverted: true })`
  is created and drawn with the camera inside it
- **THEN** the inside surface renders (the winding is reversed and the normals
  point inward), where the non-inverted primitive would be back-face culled

#### Scenario: Invalid parameters throw
- **WHEN** `makeCube({ size: 0 })`, `makePlane({ segments: 1.5 })`, or
  `makeCube({ inverted: 1 })` is called
- **THEN** the call throws (`RangeError` for the numeric bounds,
  `TypeError` for the non-boolean)

#### Scenario: Primitive binds its material at creation
- **WHEN** `makeCube({ size: 1, material })` is called and the result is
  passed to `createMesh`
- **THEN** the primitive's single surface carries `material` (snapshotted at
  call time) and the Mesh renders it, while an omitted or `null` `material`
  renders with the engine default material

#### Scenario: Invalid material throws
- **WHEN** `makePlane({ material: 42 })` is called with a value that is not
  a material object
- **THEN** the call throws `TypeError`

#### Scenario: Plane uvs tile the unit square
- **WHEN** `makePlane({ uvs: 6 })` (or `makePlane({ uvs: [6, 3] })`) is
  created and drawn with a tiled texture
- **THEN** the uv coordinates span 0..6 in both axes (0..6 and 0..3 for the
  array form), repeating the texture 6×6 (6×3) across the plane, and the
  default call still spans 0..1

### Requirement: Image heightfield primitive

The engine SHALL provide `efx.graphics.makeHeightfield(image, opts?)` as a
member of the `make*` primitive family. `image` SHALL be a required
positional `EfxImageData`; the result SHALL be a single-surface MeshData
(directly usable by `createMesh`) built from the image's decoded RGBA8
pixels, with pinned defaults so scenes are reproducible:

- Each grid vertex's height SHALL be the source pixel's **luminance**
  (Rec. 709: `0.2126·R + 0.7152·G + 0.0722·B` on 0..1-normalized channels,
  alpha ignored) multiplied by `opts.height` (default `1`): luminance 0 maps
  to y = 0, luminance 1 maps to y = `height`.
- The source area SHALL be `opts.region` — a `[x, y, w, h]` pixel sub-rect
  (default: the whole image). The region SHALL be clamped to the image
  bounds before sampling; a region that is empty or degenerate after
  clamping SHALL throw `RangeError`.
- `opts.step` (default `1`) SHALL be a positive integer decimation stride:
  the grid samples every `step`-th pixel in x and y starting at the region
  origin, giving `cols = floor((regionW − 1) / step) + 1` columns and rows
  analogously. Fewer than 2 columns or 2 rows SHALL throw `RangeError`.
- The field SHALL lie in the XZ plane facing `+Y` (like `makePlane`),
  centered on the origin, with outward-facing (CCW seen from `+Y`) winding.
  The x extent SHALL be `opts.size` (default: the region's pixel width, i.e.
  1 world unit per pixel); the z extent SHALL follow the region's aspect
  ratio (`size · regionH / regionW`) so texels stay square.
- uv coordinates SHALL map each vertex's source pixel position normalized
  over the **full image** (`px / (imgW − 1)`, `py / (imgH − 1)`), so a
  full-image default call spans exactly 0..1 and a region call keeps the
  world-texture alignment of the un-cropped image.
- Vertex normals SHALL follow the sampled surface: interior vertices use
  central differences over the neighboring sampled heights (scaled by the
  world grid spacing), boundary vertices use one-sided differences, all
  normalized. A locally flat area SHALL produce an exactly upward
  `(0, 1, 0)` normal.

Identical image bytes, region, step, `height`, and `size` SHALL produce
byte-identical MeshData vertex streams on every target platform.

Option validation SHALL follow the primitive family rules: a non-`EfxImageData`
or destroyed `image` SHALL throw `TypeError`; non-object `opts` SHALL throw
`TypeError`; a non-integer or negative `region` component (with the possible
exception that `w`/`h` must be positive), a non-positive or non-integer
`step`, a non-positive or non-finite `size`, or a non-finite `height` SHALL
throw `RangeError`; a non-boolean-free unknown field SHALL throw `TypeError`;
a non-material `material` SHALL throw `TypeError`. When `material` is
present it SHALL be bound to the primitive's single surface at MeshData
creation exactly as in the procedural-primitives family (snapshot at call
time; omitted/`null` selects the engine default).

#### Scenario: Whole-image heightfield defaults

- **WHEN** `efx.graphics.makeHeightfield(img)` is called on a 4×4 grayscale
  ramp image with no options
- **THEN** the result is a single-surface MeshData with a 4×4 vertex grid
  (16 vertices, 18 triangles), vertex heights equal to each pixel's
  luminance, the field centered on the origin spanning
  `(w − 1) × (h − 1)` world units, uv spanning 0..1, and the upload/draw
  path identical to any other MeshData

#### Scenario: Region and step sample a subarea

- **WHEN** `makeHeightfield(img, { region: [4, 2, 10, 6], step: 2 })` is
  called on a 16×12 image
- **THEN** the grid samples pixels (4,2), (6,2), … in x and (4,2),
  (4,4), … in y — 5 columns × 3 rows — with heights taken from those
  pixels, and uv coordinates mapping that sub-rect of the full image, not
  a 0..1 wrap of the region

#### Scenario: Height and size scale the field

- **WHEN** `makeHeightfield(img, { height: 5, size: 20 })` is called on a
  64×32 image
- **THEN** vertex y spans exactly 0..5 following luminance, the x extent is
  20 world units, and the z extent is 10 (20 · 32/64)

#### Scenario: Normals follow the surface

- **WHEN** the field is drawn lit, and separately a flat-luminance image is
  used
- **THEN** slopes tilt normals consistently with their sampled height
  differences and every vertex of the flat image carries the exact normal
  `(0, 1, 0)`

#### Scenario: Invalid arguments throw

- **WHEN** `makeHeightfield` is called with a non-image first argument, a
  destroyed image, `region: [0, 0, 4]`, `region: [0.5, 0, 4, 4]`,
  `step: 0`, `step: 1.5`, `size: 0`, `height: Infinity`, an unknown option
  field, or a non-material `material`
- **THEN** the call throws (`TypeError` for the image/type/unknown-field
  cases, `RangeError` for the numeric bounds and the post-clamp degenerate
  region)

#### Scenario: Heightfield binds its material at creation

- **WHEN** `makeHeightfield(img, { material })` is called and the result is
  passed to `createMesh`
- **THEN** the single surface carries `material` (snapshotted at call time)
  and the Mesh renders it, while an omitted or `null` `material` renders
  with the engine default material

#### Scenario: Heightfield generation is deterministic

- **WHEN** the same image bytes are converted twice with the same options
  (including across target platforms)
- **THEN** the resulting vertex position, normal, and uv streams are
  byte-identical

### Requirement: Script math layer
The engine SHALL bundle math helpers on the `efx` object — `efx.math.mat4`
(`identity`, `perspective(fovY, aspect, near, far)`, `ortho(width, height,
near, far)`, `translate(m, v)`, `rotate(m, deg, axis)`, `scale(m, v)`,
`multiply(a, b)`, `transform(pos, yawDeg?, pitchDeg?, rollDeg?, scale?)`),
`efx.math.vec3` (`add`, `sub`, `scale(v, s)`, `normalize`, `cross`, `dot`),
`efx.math.quat` (`identity`, `fromAxisAngle(deg, axis)`, `multiply(a, b)`,
`toMat4(q)`), and the scalar helpers `efx.math.clamp(v, lo, hi)` and
`efx.math.lerp(a, b, t)`. The scalar helpers and every pre-existing member
SHALL be implemented entirely in the `[JS]` layer on standard ES6 (zero
browser/Node dependencies, per the two-layer rule); `mat4.transform` SHALL be
native-backed through the standard marshal-only wire with its option
validation in the shared prelude (ADR 0049). Every helper SHALL be pure from
the script's perspective: none SHALL mutate its arguments, and each SHALL
return plain JS data — matrices are flat 16-number column-major arrays,
vectors are 3-number arrays, angles are **degrees** (ADR 0010: script math is
plain JS data; the API never uses radians). `mat4.transform` SHALL compose
`T(pos) · Ry(yaw) · Rx(pitch) · Rz(roll) · S(scale)` — yaw about `+Y`, pitch
about `+X`, roll about `+Z`, applied to the vector in that order — with
`yawDeg`/`pitchDeg`/`rollDeg` defaulting to `0` and `scale` accepting a
positive number (uniform) or a `[x, y, z]` array of positive numbers
(default `1`); a non-finite angle or position component SHALL throw
`TypeError`/`RangeError` as for the other composition helpers. The three
sub-namespaces SHALL live in the `efx.math` sub-namespace and SHALL NOT also
exist as root members of `efx` (hard cut, no aliases). Matrix composition
SHALL follow the column-major convention `multiply(a, b)` computes `a·b` (b
applies to the vector first), and `rotate(m, deg, axis)` computes
`m·R(deg, axis)` — a right-handed rotation, counter-clockwise about `axis`
looking down the axis toward the origin, matching the F2 degree convention's
3D counterpart. The helpers MUST produce values consistent with the engine's
own camera math so script-built transforms and `setCamera3D` compose
predictably; `mat4.transform` SHALL produce byte-identical results on the
desktop and web runtimes.

#### Scenario: Perspective matrix is correct
- **WHEN** a math unit test computes `efx.math.mat4.perspective(60, 4/3, 0.1, 100)`
  and checks selected entries against the expected perspective values
- **THEN** the entries match (degrees-to-tan conversion, aspect on the x
  axis, near/far depth mapping)

#### Scenario: Multiplication order
- **WHEN** `multiply(translate(m, t), rotate(m2, deg, axis))` transforms a
  point
- **THEN** the rotation applies to the point first, then the translation —
  `v' = T · R · v`

#### Scenario: Pure functions
- **WHEN** a helper such as `translate(m, v)` is called
- **THEN** the input matrix `m` is unchanged and the result is a new plain
  array

#### Scenario: Degrees everywhere
- **WHEN** `efx.math.mat4.rotate(identity, 90, [0, 1, 0])` is applied to
  `[1, 0, 0]` (w = 1)
- **THEN** the result is approximately `[0, 0, -1]` — a quarter turn taken
  as 90 degrees, not radians

#### Scenario: No root math aliases
- **WHEN** the math helpers are read after the move
- **THEN** `efx.math.mat4`, `efx.math.vec3`, and `efx.math.quat` expose the
  same functions with the same behavior as the former root helpers, and
  `efx.mat4`, `efx.vec3`, and `efx.quat` no longer exist

#### Scenario: Transform composes in fixed order
- **WHEN** `mat4.transform([0, 0, 1], 90)` is applied to the local origin
- **THEN** the result translates by `[0, 0, 1]`, and with the yaw applied
  before pitch before roll a point transformed by the matrix matches the
  hand-composed `multiply(translate(identity, pos), multiply(rotate(identity,
  yaw, [0,1,0]), multiply(rotate(identity, pitch, [1,0,0]),
  multiply(rotate(identity, roll, [0,0,1]), scale(identity, s)))))`

#### Scenario: Transform validates like the other composition helpers
- **WHEN** `mat4.transform` is called with a non-array position, a
  non-finite angle, a non-positive scale, or an unknown-shaped scale array
- **THEN** the call throws (`TypeError` for wrong types, `RangeError` for
  out-of-range numbers) on both runtimes with identical messages

#### Scenario: Scalar helpers
- **WHEN** `efx.math.clamp(5, 0, 3)` and `efx.math.lerp(0, 10, 0.25)` are
  called
- **THEN** the results are `3` and `2.5`, arguments are never mutated, and
  `clamp`/`lerp` exist only under `efx.math`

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

### Requirement: Second UV set map sampling

A surface's optional `uvs1` SHALL be a general second texture-coordinate set,
independent of any particular material feature. A material map's `uvSet`
option SHALL select `0` for the surface's `uvs` coordinate or `1` for its
`uvs1` coordinate. When `uvs1` is absent, UV1 SHALL fall back to the
interpolated UV0; when `uvs` is absent, UV0 SHALL be `(0, 0)`. The selected
coordinate SHALL be interpolated per fragment and carried through MeshData →
Mesh → GPU upload and CPU skinning; UV1 SHALL NOT introduce a new resource
class, handle, or destroy lifecycle.

In this change only the ambient map exposes `uvSet` (see the `lighting`
capability); the diffuse, specular, and emissive maps and the alpha mask
continue to sample UV0. The second set is the enabler for later consumers such
as a lightmap channel, which is outside this change.

#### Scenario: Ambient map samples UV1

- **WHEN** a mesh has `uvs` and `uvs1` describing different coordinates for
  the same fragment and its ambient map is bound with `uvSet: 1`
- **THEN** the ambient map samples the interpolated `uvs1` coordinate

#### Scenario: UV1 absent falls back to UV0

- **WHEN** a mesh has `uvs` but no `uvs1` and a map requests `uvSet: 1`
- **THEN** the map samples the interpolated UV0 coordinate

#### Scenario: UV1-only surface uses zero for UV0

- **WHEN** a mesh has `uvs1` but no `uvs` and a map uses `uvSet: 0`
- **THEN** that map samples `(0, 0)` while a map using `uvSet: 1` samples the
  UV1 data

#### Scenario: Other maps remain on UV0

- **WHEN** a mesh has both UV sets and a material binds diffuse, specular, or
  emissive maps
- **THEN** those maps sample UV0 regardless of the ambient map's `uvSet`

#### Scenario: Mesh upload preserves UV1

- **WHEN** a MeshData with `uvs1` is uploaded with `createMesh` and then the
  MeshData is destroyed
- **THEN** drawing the Mesh still samples the original UV1 data

### Requirement: Mesh playback instancing

Playback SHALL coalesce consecutive mesh draw records that reference the same
Mesh and share the same playback state into one instanced draw call per
surface. The shared state is the recorded 3D camera, light set, fog, resolved
per-surface blend modes, resolved per-surface alpha modes, `skinned` flag,
`depthWrite` flag, and render target. Per-record model matrices and tints
SHALL NOT prevent coalescing: they become per-instance data, and instance
order SHALL equal record order. A run SHALL break at any intervening record of
another kind (quad, sprite, text, billboard, particle, or render-target
switch) and at any difference in the shared state above.

Coalescing SHALL be an optimization only. A coalesced run's rendered output
SHALL be identical to the same records played back individually within the
settled golden-image tolerance, because every instance uses the camera,
lights, fog, materials, blend, and depth state resolved at its own record
time. The engine SHALL fall back to per-record draws whenever the grouped path
cannot reproduce the per-record result.

Coalescing SHALL NOT change record-time frustum culling or the per-frame
record budget: culled draws still record nothing and consume no budget, every
recorded copy is still charged once, and a budget failure still behaves as it
does for individual `drawMesh` calls. Shadow caster collection and shadow
playback remain per record; this requirement does not make the shadow pass
instanced.

No script-facing API SHALL change: no new `efx` member, option, resource, or
lifecycle operation is introduced. A script uses coalescing by writing
consecutive `drawMesh` calls for the same Mesh without changing shared state
between them.

#### Scenario: Consecutive compatible draws coalesce

- **WHEN** a frame calls `drawMesh` several times in a row for the same Mesh
  with only `transform` and `color` differing and no camera, light, fog,
  material-routing, `skinned`, `depthWrite`, or target change between the
  calls
- **THEN** playback draws the copies with one instanced draw call per surface
  and the rendered frame matches per-record playback

#### Scenario: Per-copy transform and tint apply

- **WHEN** a coalesced run's copies use different model matrices and colors
- **THEN** every copy appears at its own transform and carries its own tint,
  with no copy inheriting a neighbour's transform or color

#### Scenario: Shared state difference splits the run

- **WHEN** a sequence of `drawMesh` calls changes the 3D camera, a light, the
  fog, the frame blend state, a surface's material routing, `skinned`, or
  `depthWrite` between copies, or switches to a different Mesh
- **THEN** a run boundary is inserted at the change and each side renders with
  the state snapshotted at its own records

#### Scenario: Intervening record splits the run

- **WHEN** two otherwise compatible mesh draws have a quad, sprite, text,
  billboard, particle, or render-target-switch record between them
- **THEN** no coalescing crosses the intervening record, and the frame matches
  per-record playback

#### Scenario: Transparent surfaces keep per-record sorting

- **WHEN** a coalesced run's Mesh has an alpha-blend surface and its copies
  overlap at different depths
- **THEN** the blend surfaces are deferred to the existing transparent
  sub-pass and sorted per record origin exactly as individual draws, while
  only the run's opaque and alpha-mask surfaces use the instanced path

#### Scenario: Skinned copies share the current pose

- **WHEN** a skinned Mesh is posed and then drawn several times in a row with
  different transforms
- **THEN** every copy uses the same current CPU-posed vertices, each at its
  own transform, matching per-record playback of the same sequence

#### Scenario: Culling and budget stay per record

- **WHEN** some copies in a would-be run are fully outside the frustum, or a
  frame approaches the per-frame record budget
- **THEN** culled copies record nothing and consume no budget, each recorded
  copy is charged once, and coalescing introduces no new limit or error

#### Scenario: Shadows stay per record

- **WHEN** directional shadows are enabled and a coalesced run casts a shadow
- **THEN** every copy remains a shadow caster and the shadow map and rendered
  output match per-record playback, without requiring an instanced shadow pass

#### Scenario: No script API change

- **WHEN** a script enumerates the public graphics surface or calls an
  existing sample and `drawMesh` script
- **THEN** no new member or option exists, `drawMesh` signatures, defaults,
  errors, and culling behavior are unchanged, and existing scripts run
  unchanged

#### Scenario: Identical coalescing on every runtime

- **WHEN** the same coalescing-friendly scene runs on the desktop player and
  the web player
- **THEN** both runtimes select the same runs and render matching frames within
  the golden-image tolerance

### Requirement: 3D playback is isolated from 2D playback

A 3D mesh record, including a skinned-mesh draw and its posed-vertex upload,
SHALL NOT alter any state a later or interleaved 2D record depends on. It MUST
NOT drop or reorder 2D records, invalidate 2D texture bindings, overwrite the
glyph-atlas contents sampled by text records, or change the per-record camera
and blend snapshots.

Consecutive compatible mesh records MAY still coalesce into one instanced
draw, but coalescing SHALL be invisible to 2D records: a coalesced run MUST
NOT consume, skip, or reorder an adjacent 2D record, and a 3D record between
two 2D records MUST NOT merge those 2D records across it. Mesh surfaces
routed to the documented transparent sub-pass keep that sub-pass's
per-segment ordering; the regression gate's interleaved scene uses opaque
mesh surfaces.

#### Scenario: Skinned mesh does not disturb following text
- **WHEN** a frame records a skinned-mesh draw followed by a large text batch
- **THEN** the mesh renders posed, every text record renders, and no glyph is
  blank or sampled from another texture

#### Scenario: Mesh-run coalescing preserves adjacent 2D draws
- **WHEN** two compatible mesh records coalesce and a text batch is recorded
  immediately before and after the run
- **THEN** the earlier text stays behind the run, the later text stays after
  it, and both text batches render correctly

#### Scenario: A mesh record between 2D records keeps the split
- **WHEN** a 3D mesh record is recorded between two 2D records that share a
  texture and blend mode
- **THEN** the two 2D records are not merged across the mesh record and play
  back on their own sides of it

#### Scenario: Skinned pose upload does not corrupt frame data
- **WHEN** a skinned mesh poses and uploads its vertices in a frame that also
  records 2D text
- **THEN** all recorded 2D text plays back unchanged and no other frame
  resource is overwritten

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
