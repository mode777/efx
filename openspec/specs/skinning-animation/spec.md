# skinning-animation Specification

## Purpose
Turns an imported glTF rig (joints/weights, skeleton, animation clips) into
visible motion: the script samples clips with `poseMesh` and draws the
CPU-skinned result, with no engine-side playback state.

## Requirements

### Requirement: CPU skinning of imported rigs

A `Mesh` carrying an imported rig SHALL support CPU linear-blend skinning: each
posed vertex position/normal SHALL be the weighted sum of the surface's
joint-influence transforms applied to the retained bind-pose vertex, where the
joint transforms are derived from the skeleton's joint hierarchy, inverse bind
matrices, and the currently sampled clip pose. Posing SHALL NOT alter the
retained bind-pose data. A mesh whose surfaces carry joints/weights but whose
rig resolves no usable joint transform SHALL fall back to the bind pose rather
than fail.

#### Scenario: Posing changes vertices

- **WHEN** a script poses a skinned mesh at two different clip times and draws
  each with `skinned: true`
- **THEN** the two renders differ according to the skinned joint transforms

#### Scenario: Bind-pose data is retained

- **WHEN** a skinned mesh has been posed and is then drawn without
  `skinned: true`
- **THEN** it renders exactly as its unposed bind pose

### Requirement: Script-driven posing with poseMesh

`Mesh.pose(pose)` SHALL CPU-pose a live skinned `Mesh` in place, with the
receiver `Mesh` as the subject. `pose` SHALL be either a single sample
`{ clip, time, weight? }` or an array of such samples (a weighted blend).
`clip` SHALL be a clip identifier: a string without `/` addresses the mesh's
default animation library by name; a string containing `/` addresses
`<library>/<clip>` in a named library slot set by `Mesh.setAnimationLibrary`,
with the default library checked for an exact whole-string match first; a
number addresses the default library by index. A named library's clips SHALL
be resolved to the receiver's joints by bone name before sampling. `time`
SHALL be in seconds and wrapped modulo the clip's length. When samples carry
`weight`, the weights SHALL be normalized engine-side before blending; a
negative weight SHALL throw. A mesh with no rig, a non-Mesh or destroyed Mesh,
an unknown library or clip, or an unknown/mistyped sample field SHALL throw
(`TypeError` for types and unknown fields, `RangeError` for indices/slot
ranges, and a standard `Error` for an unknown name). Posing SHALL keep no
engine playback state — the script owns the clock. The former free function
`efx.graphics.poseMesh` SHALL NOT exist (hard cut, no alias).

#### Scenario: Single-clip sample

- **WHEN** a script calls `mesh.pose({ clip: 'Walk', time: t })`
- **THEN** the mesh's posed buffer reflects the clip sampled at `t`

#### Scenario: Clip lookup by name or index

- **WHEN** a script references a default-library clip by its name and by its
  index
- **THEN** both resolve to the same clip and pose identically

#### Scenario: Weighted blend

- **WHEN** a script passes `[{ clip: 'Walk', time: t, weight: 1 - k },
  { clip: 'Run', time: t, weight: k }]`
- **THEN** the posed result blends the two clips by the normalized weights

#### Scenario: Time wraps

- **WHEN** a script passes a `time` beyond the clip's length
- **THEN** the sample wraps modulo the clip length and posing succeeds

#### Scenario: Negative weight rejected

- **WHEN** a pose sample supplies a negative weight
- **THEN** the call throws and the posed buffer is unchanged

#### Scenario: Rig-less or unknown clip rejected

- **WHEN** `Mesh.pose` is called on a mesh with no rig, on a destroyed/non-Mesh
  value, or with a clip name/index that does not exist
- **THEN** the call throws (`TypeError` for mesh/type problems, the appropriate
  error for the unknown clip) and records no pose

#### Scenario: Library-qualified sample

- **WHEN** a script calls `mesh.pose({ clip: 'loco/Run', time: t })` after
  setting a `loco` library slot
- **THEN** the `Run` clip in that slot is rebound to the mesh by bone name and
  sampled

#### Scenario: Cross-library weighted blend

- **WHEN** a script passes samples from two different library slots in one
  pose array
- **THEN** both clips are resolved against the same mesh skeleton and blended
  by their normalized weights

### Requirement: Posed and bind-pose vertex buffers

A skinned `Mesh` SHALL retain its immutable bind-pose vertex buffer and SHALL
own a separate posed vertex buffer that `Mesh.pose` writes. `efx.graphics.drawMesh(mesh,
{ skinned: true })` SHALL draw the posed buffer; a draw without `skinned` (or
with `skinned: false`) SHALL draw the bind-pose buffer. `skinned: true` on a
mesh without a rig SHALL throw `TypeError`. The extra posed buffer's CPU memory
SHALL follow the existing native-backed resource lifecycle and count toward GC
pressure.

#### Scenario: Skinned draw selects the posed buffer

- **WHEN** a mesh has been posed and is drawn once with `skinned: true` and
  once without it
- **THEN** the `skinned: true` draw uses the posed vertices and the other uses
  the bind-pose vertices

#### Scenario: Skinned flag on a static mesh rejected

- **WHEN** `drawMesh(mesh, { skinned: true })` is called on a mesh with no rig
- **THEN** the call throws `TypeError` and records nothing

#### Scenario: Posed buffer released with the mesh

- **WHEN** a script destroys a skinned mesh
- **THEN** both the bind-pose and posed buffers are released and later use
  throws

### Requirement: Joint and skin matrix queries

A live skinned `Mesh` SHALL expose read-only rig queries:

- `jointCount` — the number of joints (zero for a mesh without a rig).
- `jointNames` — a fresh `string[]` in joint order, with `''` for unnamed
  joints.
- `jointMatrix(nameOrIndex)` — the joint's world transform after the last
  `pose`, or its bind-pose world transform if the mesh has never been posed.
  The matrix maps joint-local space to mesh space (the space of the mesh's
  geometry before the draw transform).
- `skinMatrix(nameOrIndex)` — `jointMatrix × inverseBind` for that joint,
  mapping the mesh's bind space into the posed mesh space; it is identity for
  an unposed bind pose.

Each matrix SHALL be returned as a fresh column-major plain `Mat4` array, so
mutating it cannot affect engine state. String lookup SHALL resolve the first
joint with that exact name; a number SHALL be a zero-based joint index. An
unknown name SHALL throw a standard `Error`; an out-of-range or negative index
SHALL throw `RangeError`; a wrong-typed argument, a non-Mesh/destroyed
receiver, or a mesh without a usable rig SHALL throw `TypeError`. Queries SHALL
NOT add playback state or mutate the pose.

#### Scenario: Query a joint after posing

- **WHEN** a script poses a skinned mesh and calls
  `mesh.jointMatrix('Hand.R')`
- **THEN** it receives that joint's current mesh-space world transform,
  suitable for composing a rigid attachment with the mesh's draw transform

#### Scenario: Skin matrix drives a rigid attachment

- **WHEN** a script calls `mesh.skinMatrix('Head')` on a posed mesh
- **THEN** the returned matrix maps a bind-space vertex fully weighted to
  `Head` to its posed mesh-space position

#### Scenario: Bind pose before the first pose

- **WHEN** a script queries a skinned mesh that has never been posed
- **THEN** `jointMatrix` returns the joint's bind world transform and
  `skinMatrix` returns identity

#### Scenario: Joint list is plain data
- **WHEN** a script reads `jointNames` or a matrix and mutates the returned
  value
- **THEN** the engine's stored joint names and transforms are unchanged

#### Scenario: Invalid rig query rejected
- **WHEN** a query is called with an unknown joint name, an out-of-range index,
  a wrong type, a destroyed mesh, or a mesh without a rig
- **THEN** it throws the documented `Error`/`RangeError`/`TypeError` and does
  not change the pose

### Requirement: Skeleton stays implicit and posing stays stateless

Posing SHALL keep no engine playback state: no `play`/`pause`/`stop`/clock,
layering, or state-machine state SHALL be added. The skeleton SHALL remain an
implicit `Mesh` payload — no separate `Skeleton` resource SHALL exist. Joint
names and matrices SHALL be read-only queries, and external clips SHALL be
copied into the mesh's library slots by `setAnimationLibrary`; a mesh SHALL NOT
retain a live library handle. Any play/pause/blend convenience remains a
pure-JS layer above `Mesh.pose`.

#### Scenario: No separate skeleton resource

- **WHEN** the API reference and gallery type document are read after this
  change
- **THEN** they catalog joint queries and `AnimationLibrary`, and no separate
  skeleton resource, scene graph, or playback object

#### Scenario: Posing stays stateless after a library is set

- **WHEN** a script sets a library and poses at two different times
- **THEN** only the two explicit poses affect the posed buffer; no hidden
  playback time advances between calls

#### Scenario: No retained library handle
- **WHEN** a script destroys an `AnimationLibrary` after setting it on a mesh
- **THEN** the mesh keeps its copied clips and later poses still succeed
