# Spec Delta

## MODIFIED Requirements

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

### Requirement: Fixed shadow quality and ownership

The shadow map SHALL have a fixed engine-owned resolution of `2048 × 2048` and
SHALL use a depth-comparison sampler with a fixed percentage-closer filter
kernel. Scripts SHALL NOT configure resolution, bias, filter radius, distance,
or softness. The map SHALL be allocated lazily, reused across frames, and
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
