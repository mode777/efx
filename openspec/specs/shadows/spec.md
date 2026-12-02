# shadows Specification

## Purpose
Defines optional directional-light shadow mapping as an engine-owned,
frame-global fixed-function effect: one automatically fitted shadow map per
frame, automatic caster and receiver routing, and a filtered depth comparison
that multiplies only the directional-light contribution.

## Requirements

### Requirement: Shadow enable state

`efx.graphics.setShadows(enabled)` SHALL configure one engine-wide shadow
state. `enabled` SHALL be a required boolean; a missing argument or any other
type SHALL throw `TypeError` and change nothing. Shadow mapping SHALL default
to disabled, SHALL persist across frames until changed (like the camera and
light state), and SHALL be reset to disabled by a game swap. The state SHALL be
plain value state: no resource handle, no native-backed class, and no
`destroy()` operation.

When shadow mapping is disabled, the frame SHALL be identical to the
pre-shadow-mapping unshadowed result. Enabling shadows while no directional
light is enabled SHALL be accepted and SHALL have no visual effect; it SHALL
NOT throw.

#### Scenario: Toggle shadows on and off

- **WHEN** a script calls `efx.graphics.setShadows(true)`, renders a lit scene
  with the directional light enabled, then calls `efx.graphics.setShadows(false)`
  and renders the same scene again
- **THEN** the first frame contains directional shadows and the second frame is
  identical to the same scene rendered with shadows never enabled

#### Scenario: Shadow state persists until changed

- **WHEN** `efx.graphics.setShadows(true)` is called at load time and the scene
  is rendered over multiple frames without calling it again
- **THEN** every subsequent frame uses shadow mapping until the state is changed
  or a game swap resets it

#### Scenario: Invalid shadow argument throws

- **WHEN** `efx.graphics.setShadows(1)`, `efx.graphics.setShadows('true')`, or
  `efx.graphics.setShadows()` is called
- **THEN** `TypeError` is thrown on both runtimes with the identical message and
  the previous shadow state is unchanged

#### Scenario: Disable is a no-op visual switch

- **WHEN** a frame is captured with shadows disabled, and the same resource root
  is captured with shadows explicitly disabled after having been enabled
- **THEN** both frames match within the golden tolerance and existing
  shadow-free goldens are unaffected

### Requirement: Per-frame shadow map

When shadow mapping is enabled and the frame contains at least one mesh record
whose snapshotted directional light is enabled, the engine SHALL generate
exactly one directional shadow map for that frame before the main scene pass.
The shadow view SHALL be derived from the 3D camera and directional light
snapshotted in the **first such mesh record** of the frame. The map SHALL be
fitted automatically to a **bounded near range of that camera's view frustum**
(the engine's fixed `30`-world-unit shadow range) and to the recorded
shadow-casting geometry; scripts SHALL NOT provide bounds, a light position, a
resolution, or a shadow camera.

The engine SHALL NOT generate a second shadow map for a frame that changes
camera or directional-light state mid-frame. Such a frame receives a
best-effort single-map result; the canonical first lit mesh record still defines
the shadow view.

A receiver outside the fitted range SHALL be treated as fully lit. When shadow
mapping is enabled but the frame has no mesh record with an enabled directional
light, no shadow map SHALL be generated and no fragment SHALL be shadowed. The
map is engine-owned and SHALL NOT be exposed as a render target, texture, or
other script-visible resource.

#### Scenario: One map is generated from the first lit mesh record

- **WHEN** a frame records several lit mesh draws under one camera and one
  directional light, with shadows enabled
- **THEN** the frame contains one directional shadow map generated before the
  scene pass, and every world-space receiver samples that same map

#### Scenario: No directional light means no shadow map

- **WHEN** `efx.graphics.setShadows(true)` is active and the frame draws lit
  meshes with the directional light disabled
- **THEN** the frame renders exactly as if shadows were disabled, and no shadow
  map is needed

#### Scenario: Mid-frame light change is best effort

- **WHEN** a script records a lit mesh, changes the directional light, and
  records another lit mesh in the same frame with shadows enabled
- **THEN** both records render, the shadow view follows the first lit mesh
  record's snapshot, and the engine does not allocate a second map

#### Scenario: Beyond the shadow range is lit

- **WHEN** a lit receiver lies farther from the canonical camera than the
  engine's fixed shadow range
- **THEN** its directional-light term is unshadowed (the receiver is treated as
  fully lit)

### Requirement: Shadow casters

Shadow casting SHALL come from the frame's recorded display list. A mesh
surface SHALL cast when its snapshotted state is opaque or alpha-mask, its draw
has depth writing enabled, and the draw is present in the display list
(record-time frustum culling applies: a culled draw does not cast, and
`cull: false` keeps it eligible). Skinned draws SHALL cast from the same
CPU-posed vertices used by the main pass. Unlit opaque geometry MAY cast;
casting is geometric and is not disabled by the material's shading mode.

A surface in `'blend'` alpha mode SHALL NOT cast. A draw with
`depthWrite: false` SHALL NOT cast. 2D quads, sprite batches, billboards, and
particles SHALL NOT cast. Mesh draws recorded inside a render-target segment
SHALL follow the same caster rules; the frame still has one map.

When an alpha-mask surface casts, its mask SHALL be sampled at the surface's
texture coordinate and fragments with mask alpha below `0.5` SHALL be discarded
from the shadow map. An absent mask SHALL be neutral and SHALL NOT discard.

#### Scenario: Opaque and mask cast, blend and depth-write-off do not

- **WHEN** a frame contains an opaque mesh, an alpha-mask mesh, a `'blend'`
  mesh, and a `depthWrite: false` sky mesh, with shadows enabled
- **THEN** the opaque and alpha-mask meshes cast, while the `'blend'` and sky
  meshes leave no depth in the shadow map

#### Scenario: Alpha-mask cutout shapes the shadow

- **WHEN** a masked surface with holes is drawn between the light and a ground
  plane
- **THEN** the shadow contains the same holes, using the `0.5` mask threshold

#### Scenario: Skinned pose casts

- **WHEN** a skinned mesh is posed and drawn with shadows enabled
- **THEN** its shadow follows the current posed vertices, not the bind pose

#### Scenario: Culled draws do not cast

- **WHEN** a mesh is fully outside the main camera frustum and is drawn with
  the default `cull: true`, then drawn again with `cull: false`
- **THEN** the culled draw leaves no shadow-map depth, and the `cull: false`
  draw is eligible to cast

### Requirement: Shadow receivers and shading

Lit mesh surfaces SHALL receive shadows. The PCF-filtered shadow factor
`S` SHALL be in `[0, 1]`, with `1` fully lit and `0` fully shadowed, and SHALL
multiply **only the directional light's diffuse and specular contributions**.
The ambient and emissive terms, every point-light contribution, the unlit
material path, the alpha-mask discard, the alpha-mode output-alpha rule, and
fog application SHALL remain unchanged. A fragment whose shadow coordinates
fall outside the map SHALL be treated as fully lit (`S = 1`).

A `'blend'` mesh surface SHALL receive shadows like any other lit surface, but
SHALL NOT cast. An unlit material SHALL neither receive shadows nor sample the
shadow map. The shadow factor SHALL be applied before fog.

The engine SHALL apply self-shadowing mitigation so a closed lit surface does
not shadow its own front-facing fragments.

#### Scenario: Shadow removes only the directional term

- **WHEN** a ground plane is lit by a directional light and a point light, and
  part of the plane is shadowed from the directional light by a cube
- **THEN** the shadowed fragments lose the directional diffuse/specular
  contribution but retain ambient, point-light illumination, emissive, and fog

#### Scenario: Unlit surfaces are unaffected

- **WHEN** an unlit sky surface and an unlit prop are drawn with shadows enabled
- **THEN** their rendered color is unchanged and they do not sample the shadow
  map

#### Scenario: Outside the map is lit

- **WHEN** a lit fragment's shadow coordinates fall outside the fitted map
- **THEN** the directional term is not darkened by shadowing

#### Scenario: A lit surface does not shadow itself

- **WHEN** a closed lit sphere is rendered under a directional light with
  shadows enabled
- **THEN** its front-facing fragments are not covered by shadow acne from their
  own depth

### Requirement: Fixed shadow quality and ownership

The shadow map SHALL have a fixed engine-owned resolution of `2048 × 2048` and
SHALL use a depth-comparison sampler with a fixed nine-tap percentage-closer
filter kernel whose tap grid is rotated per fragment by one of a small set of
engine-owned constant rotations selected by an exact screen-space index.
Scripts SHALL NOT configure resolution, bias, filter radius, distance, or
softness. The map SHALL be allocated lazily, reused across frames, and
released with the renderer. No shadow-map handle, class, method, property, or
`destroy()` operation SHALL appear in the script API.

The shadow pass SHALL be depth-only: it SHALL NOT write color, and disabling
shadow mapping SHALL leave the existing shadow-free goldens byte-identical.

#### Scenario: Fixed budget with no script knobs

- **WHEN** a script enables shadows and enumerates the graphics API
- **THEN** no shadow-map resource, resolution option, bias option, or shadow
  camera is reachable; only `efx.graphics.setShadows` exists

#### Scenario: Existing shadow-free output is unchanged

- **WHEN** the existing golden suite is run with shadow mapping never enabled
- **THEN** every committed golden still matches byte-for-byte within the
  established tolerance

#### Scenario: Filtered edge

- **WHEN** a cube casts a shadow onto a plane under the directional light
- **THEN** the shadow boundary is filtered rather than a single hard comparison
  tap, and no depth-map texel aliasing appears at the golden's capture scale

#### Scenario: Rotated taps suppress lattice banding

- **WHEN** a cast shadow falls on a plane under the directional light
- **THEN** the penumbra is produced by the rotated nine-tap kernel and shows no
  axis-aligned 3×3 coverage staircase
