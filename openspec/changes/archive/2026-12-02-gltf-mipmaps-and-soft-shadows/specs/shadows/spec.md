# Spec Delta

## MODIFIED Requirements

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
