# Spec Delta

## ADDED Requirements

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
