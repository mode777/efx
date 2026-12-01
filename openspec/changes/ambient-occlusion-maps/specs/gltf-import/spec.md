# Spec Delta

## MODIFIED Requirements

### Requirement: Mesh selection and primitive-to-surface mapping

`loadMeshData(path, opts?)` SHALL import exactly one glTF mesh, selected by
`opts.mesh` as an index or a name, defaulting to the first mesh. Each of the
selected mesh's primitives SHALL become one `MeshData` surface, in primitive
order, subject to the fixed 1..16 surface cap. A selection that names no mesh,
or a mesh whose primitive count exceeds the surface cap, SHALL fail with an
error. Geometry attributes (positions, normals, the first and second
texture-coordinate sets `TEXCOORD_0`/`TEXCOORD_1`, colors) and indices SHALL be
imported per primitive where present. A primitive MAY provide `TEXCOORD_0`,
`TEXCOORD_1`, or both; an absent set remains absent, and the engine's documented
UV fallback applies at sampling time.

#### Scenario: Default mesh
- **WHEN** a script imports an asset without `opts.mesh`
- **THEN** the first mesh's primitives become the surfaces

#### Scenario: Select by index or name
- **WHEN** a script passes `opts.mesh` as a mesh index or mesh name
- **THEN** that mesh's primitives are imported

#### Scenario: Unknown mesh errors
- **WHEN** `opts.mesh` names an index or name that does not exist
- **THEN** the import fails with an error

#### Scenario: Surface cap enforced
- **WHEN** the selected mesh has more primitives than the fixed surface cap
- **THEN** the import fails with an error rather than truncating

#### Scenario: Second UV set imported
- **WHEN** a selected primitive provides `TEXCOORD_0` and `TEXCOORD_1`
- **THEN** both coordinate sets are retained on the corresponding surface

#### Scenario: UV1-only primitive imported
- **WHEN** a selected primitive provides `TEXCOORD_1` but no `TEXCOORD_0`
- **THEN** the surface's UV1 data is imported and UV0 is left absent for the
  engine's `(0, 0)` default

### Requirement: PBR-to-Phong material conversion

Each imported primitive's glTF material SHALL be converted to the engine's
Phong material and bound to the corresponding surface. The conversion SHALL
map base color to diffuse, emissive to emissive, metallic to the specular
color, and roughness to shininess. The glTF material's `alphaMode` SHALL map
onto the engine material's `alphaMode`: `OPAQUE` and absent map to `'opaque'`,
`MASK` maps to `'mask'` and produces an alpha mask, and `BLEND` maps to
`'blend'`. A converted `'blend'` material SHALL carry the base color's alpha
factor in the diffuse channel alpha, so the imported surface composites in the
transparent pass; `'opaque'` and `'mask'` conversions ignore the base color
alpha, matching the engine's output-alpha rule. The fixed `0.5` discard
threshold stands: a glTF `alphaCutoff` other than `0.5` is approximated by
`0.5` (documented limitation). Normal textures SHALL be ignored.

An `occlusionTexture` SHALL be imported into the material's ambient channel as
the AO map: the texture's red channel is the scalar sample, `strength`
(default `1`) becomes the ambient map `strength`, and `texCoord` `0` or `1`
becomes the ambient map `uvSet`. The converted material SHALL NOT set an
ambient colour for the occlusion map, so the surface inherits the scene
ambient. A `texCoord` outside `0..1` SHALL disable the occlusion map for that
primitive (documented limitation). If the referenced UV set is absent from the
primitive, the engine's UV fallback applies at sampling time.

A primitive with no material SHALL use the engine default material.

#### Scenario: Base color and emissive
- **WHEN** a glTF material defines base color and emissive factors or textures
- **THEN** the bound Phong material's diffuse and emissive channels carry them

#### Scenario: Metallic and roughness
- **WHEN** a glTF material defines metallic and roughness factors
- **THEN** the bound Phong material's specular color and shininess are derived
  from them respectively

#### Scenario: Alpha-mask material
- **WHEN** a glTF material uses `alphaMode: MASK`
- **THEN** the bound material carries an alpha mask and `alphaMode: 'mask'`,
  discarding fragments below the mask threshold on the full rendering path

#### Scenario: Alpha-blend material
- **WHEN** a glTF material uses `alphaMode: BLEND` with a base color alpha
  below `1`
- **THEN** the bound material maps to `alphaMode: 'blend'`, the base color
  alpha lands in the diffuse channel alpha, and the surface composites in the
  transparent pass with depth writing suppressed

#### Scenario: Unlit or absent material
- **WHEN** a primitive has no glTF material
- **THEN** its surface renders with the engine default material

#### Scenario: Occlusion texture becomes the ambient AO map
- **WHEN** a glTF material references an `occlusionTexture`
- **THEN** the bound material's ambient channel carries that texture, samples
  its red channel as a scalar AO map, and leaves the ambient colour unset so
  the surface inherits the scene ambient

#### Scenario: Occlusion strength and texCoord are imported
- **WHEN** an `occlusionTexture` declares `strength: 0.4` and `texCoord: 1`
- **THEN** the bound ambient channel uses `strength: 0.4` and `uvSet: 1`, and
  the imported surface carries UV1 when the primitive provides `TEXCOORD_1`

#### Scenario: Unsupported occlusion texCoord is ignored
- **WHEN** an `occlusionTexture` declares a `texCoord` other than `0` or `1`
- **THEN** the import succeeds without an AO map on that primitive, and the
  rest of the material conversion is unchanged
