# animation-library Specification

## Purpose
Defines external animation libraries that are independent of a mesh's
skeleton, bound to a mesh by bone name, and addressed Godot-style through a
mesh-scoped default library and named library slots.

## Requirements

### Requirement: AnimationLibrary resource

`AnimationLibrary` SHALL be a native-backed class with an idempotent
`destroy()`, GC-finalizer backstop, and a read-only `clipNames` array. It
SHALL be created by `GltfDocument.createAnimationLibrary()` or the
`efx.graphics.loadAnimationLibrary(path)` convenience loader. A library SHALL
contain one clip per source glTF animation, in source order, using the glTF
name or the stable `clipN` when unnamed; duplicate names SHALL be preserved
and name lookup SHALL resolve the first occurrence. Clips SHALL preserve
LINEAR/STEP sampling and the CUBICSPLINE-to-LINEAR approximation, and channels
SHALL target **bone names**, not file-local node indices. A library SHALL NOT
carry a skeleton or reference a mesh. An empty library SHALL be valid.
Extracting a library SHALL deep-copy its clip data so it is independent of the
source document.

#### Scenario: Library exposes clip names
- **WHEN** a script reads `lib.clipNames` on a library extracted from a glTF
  asset
- **THEN** it receives the source animation names, or `clipN` for unnamed
  animations, in source order

#### Scenario: Library outlives its document
- **WHEN** a library is extracted from a document and the document is then
  destroyed
- **THEN** the library remains live and its clip names and samples are
  unchanged

#### Scenario: Empty library is valid
- **WHEN** a document with no animations is extracted into a library
- **THEN** the library is live, `clipNames` is empty, and destroying it
  succeeds

#### Scenario: Destroyed library is rejected
- **WHEN** a destroyed library is passed to a mesh or queried
- **THEN** the operation throws `TypeError`

### Requirement: Mesh-scoped animation library slots

`Mesh.setAnimationLibrary(lib, name?)` SHALL copy and rebind a live
`AnimationLibrary` into the receiver mesh under the slot `name`, defaulting to
the empty string. The empty name SHALL be the **default library**, whose clips
are addressed by bare name; non-empty names SHALL be named libraries. `set`
SHALL add a slot or replace an existing slot with the same name. The mesh's
glTF-imported clips SHALL form its initial default library; setting the empty
name SHALL replace that entire default set. Setting a named library SHALL leave
the default library and all other named slots unchanged. The library name
SHALL be a string and SHALL NOT contain `/`; empty is allowed. The mesh MUST
have a live rig; a static or destroyed mesh SHALL throw `TypeError`.

Binding SHALL resolve each source channel to the mesh joint with the exact
same name. Channels whose target name has no matching joint SHALL be dropped;
a clip with no matching channels SHALL remain addressable and pose to the bind
pose. Clip data SHALL be deep-copied at `set`, so the library may be destroyed
immediately afterwards and later library mutation cannot affect the mesh.
`Mesh.removeAnimationLibrary(name?)` SHALL remove the named slot, defaulting to
the empty/default slot; removing an absent slot SHALL be a no-op.
`Mesh.animationLibraryNames` SHALL be a read-only array of the currently
populated slot names, including `''` for the default library.

#### Scenario: Set the default library
- **WHEN** a script calls `mesh.setAnimationLibrary(lib)` on a rigged mesh
- **THEN** the mesh's default clips are replaced by a bone-name-rebound copy
  of the library's clips, and the library can be destroyed immediately

#### Scenario: Set and replace a named library
- **WHEN** a script calls `mesh.setAnimationLibrary(libA, 'loco')` and later
  `mesh.setAnimationLibrary(libB, 'loco')`
- **THEN** the `loco` slot holds only `libB`'s copied clips, the default
  library still holds the mesh's own clips, and `libA` is unaffected

#### Scenario: Remove a slot
- **WHEN** a script calls `mesh.removeAnimationLibrary('combat')` and then
  `mesh.removeAnimationLibrary('combat')`
- **THEN** the first call removes the slot, the second is a no-op, and
  `animationLibraryNames` reflects the change

#### Scenario: Unmatched bone names are dropped
- **WHEN** a library clip targets a bone name absent from the receiver mesh
- **THEN** that channel is not applied, and channels with matching names still
  animate normally

#### Scenario: Static mesh rejects a library
- **WHEN** `setAnimationLibrary` is called on a mesh with no rig
- **THEN** the call throws `TypeError` and no slot is created

#### Scenario: Invalid slot name rejected
- **WHEN** the slot name is not a string or contains `/`
- **THEN** the call throws `TypeError` and no slot is created

### Requirement: Godot-style clip addressing in pose samples

`PoseSample.clip` SHALL be a string or a number. A string without a slash SHALL
address a clip in the default library; a number SHALL address the default
library by index. A string containing `/` SHALL be resolved as
`<library>/<clip>`, splitting at the first slash, where `<library>` is a
non-empty slot name set by `setAnimationLibrary`. The default library SHALL be
checked for an exact whole-string match before the slash split, so default
clips whose names contain `/` remain addressable. Library names SHALL NOT
contain `/`; the clip portion after the first slash MAY. An unknown default or
named clip name SHALL throw a standard ES6 `Error`; a default-library index
outside the valid range SHALL throw `RangeError`; a non-string/non-number clip
value SHALL throw `TypeError`.

Samples from different libraries SHALL be blendable in one `Mesh.pose` call,
each resolved against the same mesh skeleton before the weighted blend.

#### Scenario: Bare clip addresses the default library
- **WHEN** a script calls `mesh.pose({ clip: 'Run', time: t })`
- **THEN** `Run` is resolved in the mesh's default library

#### Scenario: Numeric clip addresses the default library
- **WHEN** a script calls `mesh.pose({ clip: 0, time: t })`
- **THEN** the first clip of the default library is sampled

#### Scenario: Named library addressing
- **WHEN** a script calls `mesh.pose({ clip: 'loco/Run', time: t })`
- **THEN** the `Run` clip in the `loco` slot is sampled

#### Scenario: Exact default name wins over a library split
- **WHEN** the default library contains a clip literally named `loco/Run` and
  a `loco` slot also exists
- **THEN** the bare string `loco/Run` resolves to the default-library clip

#### Scenario: Cross-library blend
- **WHEN** a script passes samples from `loco` and `combat` in one pose array
- **THEN** both are resolved to the same mesh skeleton and blended by their
  normalized weights

### Requirement: loadAnimationLibrary convenience loader

`efx.graphics.loadAnimationLibrary(path)` SHALL synchronously load a glTF
document, extract all of its animations into an `AnimationLibrary`, destroy
the internal document, and return the library. It SHALL have the same path and
asset error behavior as `loadGltf`, and SHALL acquire no document lifetime
obligation for the caller.

#### Scenario: One-shot library load
- **WHEN** a script calls `efx.graphics.loadAnimationLibrary(path)` for an
  animation-bearing glTF asset
- **THEN** it receives a live library with the asset's clip names and no
  script-visible document

#### Scenario: Missing asset throws
- **WHEN** `loadAnimationLibrary` is called with a non-string or missing path
- **THEN** it throws (`TypeError` for a non-string, `Error` for a missing or
  invalid asset) and returns no library

### Requirement: Library resource lifetime

An `AnimationLibrary` SHALL release its clips when destroyed and SHALL follow
the existing native-backed lifecycle: explicit `destroy()` is idempotent, an
unreferenced library is reclaimed by its GC finalizer, and runtime teardown
releases anything still live. Because mesh slots own deep copies, destroying a
library SHALL NOT affect any mesh that previously consumed it.

#### Scenario: Destroy releases clips
- **WHEN** a script destroys a library that was already copied into one or
  more meshes
- **THEN** the meshes keep their copies and continue to pose normally
