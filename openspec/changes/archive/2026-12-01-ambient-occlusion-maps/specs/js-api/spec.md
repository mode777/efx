# Spec Delta

## ADDED Requirements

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
