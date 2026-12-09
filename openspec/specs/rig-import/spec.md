# rig-import Specification

## Purpose

Defines how glTF skin, skeleton, and animation-clip data is imported into the
engine's mesh resources — per-surface joints/weights attributes plus an opaque
rig payload carried from `MeshData` into `Mesh` — with no script-facing
playback, which is F7's concern.

## Requirements

### Requirement: Skinned surface attributes from glTF

When an imported glTF primitive carries `JOINTS_0`/`WEIGHTS_0` attributes, the
importer SHALL populate the corresponding `MeshData` surface's joints/weights
attributes with four influences per vertex, in the same vertex count as the
surface's positions. A primitive that has joints but no weights, or mismatched
counts, SHALL fail the import with an error.

#### Scenario: Skin attributes imported
- **WHEN** a script imports a glTF mesh whose primitives carry
  `JOINTS_0`/`WEIGHTS_0`
- **THEN** each surface's joints/weights attributes hold four influences per
  vertex matching the primitive's vertex count

#### Scenario: Non-skinned asset unchanged
- **WHEN** a script imports a glTF mesh with no skin attributes
- **THEN** the surfaces import as static geometry, exactly as in F6b

#### Scenario: Malformed skin attributes error
- **WHEN** a primitive's joints and weights counts do not match its vertices
- **THEN** the import fails with an error

### Requirement: Skeleton payload

When the imported mesh is bound to a glTF skin, the importer SHALL bundle the
skin's joint hierarchy, joint/node names, and inverse bind matrices into the
returned `MeshData` as an opaque rig payload, carried into the `Mesh` by
`createMesh`. A mesh without a skin SHALL carry no rig payload. Each joint's
name SHALL be copied from its glTF node `name`; an unnamed joint SHALL carry
an empty name. Names SHALL be preserved verbatim, including duplicates, and
their source order SHALL match the skin's joint order so name-based lookup and
matrix queries agree on joint identity.

#### Scenario: Skin bundled into the mesh payload

- **WHEN** a script imports a skinned asset and creates the mesh
- **THEN** the resulting `Mesh` carries the skeleton (joints, joint names, and
  inverse bind matrices) internally, with no separate script-held resource

#### Scenario: Static asset has no rig

- **WHEN** a script imports an asset with no skin
- **THEN** the mesh carries no rig payload and behaves exactly as an F6b mesh

#### Scenario: Joint names preserved

- **WHEN** an imported skin's joints have glTF node names, including duplicate
  or absent names
- **THEN** the Mesh's joint-name list preserves them in joint order, using an
  empty string for an unnamed joint

### Requirement: Animation clip payload and interpolation

The importer SHALL bundle every glTF `animations[]` entry into the mesh as an
opaque clip payload — its channels (target node path and interpolation) and
keyframe samplers. LINEAR and STEP samplers SHALL be imported exactly;
CUBICSPLINE samplers SHALL be approximated as LINEAR with tangents discarded.
An asset with no animations SHALL carry no clips. The imported clips SHALL form
the mesh's initial default animation library, addressable by bare name or by
default-library index; extracting the same animations into an external
`AnimationLibrary` SHALL use the same clip names, interpolation behavior, and
bone-name targets.

#### Scenario: Clips bundled

- **WHEN** a script imports a glTF asset with animation clips
- **THEN** the mesh carries those clips internally, referenceable by bare name
  or default-library index

#### Scenario: Cubic spline approximated

- **WHEN** a clip uses CUBICSPLINE interpolation
- **THEN** it imports and samples linearly, with tangents discarded, and the
  import does not fail

#### Scenario: Clip-less asset

- **WHEN** a script imports an asset with no animations
- **THEN** the mesh carries no clips

#### Scenario: Imported clips form the default library

- **WHEN** a script imports a mesh with animations and poses it without setting
  any animation library
- **THEN** a bare clip name or numeric index resolves in the mesh's initial
  default library exactly as in F7

### Requirement: Rig import lifetime

The rig payload SHALL be released with the mesh that owns it — `MeshData`
before upload, `Mesh` after — and SHALL NOT outlive either, so imported rigs
follow the existing native-backed resource lifecycle.

#### Scenario: Destroy releases the rig
- **WHEN** a script destroys the mesh or MeshData that carries an imported rig
- **THEN** the rig payload is released with it and later use throws

### Requirement: Rig payload stays implicit and queryable

The skeleton SHALL remain an implicit `MeshData`/`Mesh` payload carried by the
existing deep-copy and destroy lifecycle; this change SHALL NOT introduce a
separate `Skeleton` resource or a scene-graph node. Only documented read-only
queries over the implicit rig are exposed: joint count, joint names, joint
world transforms, and skin matrices. Imported animation clips SHALL remain in
the mesh's default library; external libraries SHALL be copied in as mesh
payload, so a mesh never retains a library handle.

#### Scenario: No separate skeleton resource

- **WHEN** the API reference and gallery type document are read after this
  change
- **THEN** they catalog the joint/query surface and `AnimationLibrary`, and no
  separate `Skeleton` resource or scene-graph node

#### Scenario: Mesh still owns its rig

- **WHEN** a live mesh is destroyed
- **THEN** its skeleton, joint names, imported clips, and any copied library
  slots are released with it
