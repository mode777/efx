# gltf-document Specification

## Purpose
Provides explicit, reusable access to a parsed glTF container so scripts can
extract meshes and animation libraries from one file with independent
lifetimes, instead of reopening and reparsing the asset for each resource.

## Requirements

### Requirement: glTF document loading and enumeration

`efx.graphics.loadGltf(path)` SHALL synchronously load a glTF 2.0 asset through
the resource provider and return a live native-backed `GltfDocument`. It SHALL
accept both `.glb` and `.gltf` containers with the buffer/image reference
support already defined by `gltf-import`. The document SHALL expose read-only
`meshNames` and `animationNames` arrays in source order: a glTF name when
present, otherwise the stable generated forms `meshN` and `clipN`. Duplicate
source names SHALL be preserved in order. A non-string path SHALL throw
`TypeError`; a missing, malformed, or unreadable asset SHALL throw a standard
ES6 `Error` and return no document.

#### Scenario: Load a glTF document
- **WHEN** a script calls `efx.graphics.loadGltf('res://chars/hero.glb')`
- **THEN** it receives a live `GltfDocument` whose `meshNames` and
  `animationNames` list that asset's meshes and animations

#### Scenario: Unnamed entries get stable names
- **WHEN** an asset contains an unnamed mesh or animation
- **THEN** the corresponding enumeration entry is `meshN` or `clipN` by
  source index, and that generated name selects the same entry in an
  extraction call

#### Scenario: Malformed document errors
- **WHEN** the path is not a string, or the asset is missing or not valid
  glTF 2.0
- **THEN** the call throws (`TypeError` for the path, `Error` for the asset)
  and returns no document

### Requirement: Mesh extraction from a document

`GltfDocument.createMeshData(opts?)` SHALL extract one mesh into a new
independent `MeshData`. The optional selection object SHALL accept `mesh` as a
mesh index or name, defaulting to the first mesh, and SHALL reject unknown
fields with `TypeError` and an unknown mesh with `Error`. Geometry, materials,
textures, skin attributes, and embedded animation clips SHALL have exactly the
same import behavior and limits as `loadMeshData`, including the fixed 1..16
surface cap. Repeated extraction calls SHALL return independent resources, and
the document SHALL NOT cache a single mutable `MeshData`.

#### Scenario: Extract the default mesh
- **WHEN** a script calls `doc.createMeshData()` on a live document
- **THEN** it receives a `MeshData` built from the first mesh, with materials,
  textures, skin attributes, and embedded clips as imported by the existing
  glTF profile

#### Scenario: Select by index or name
- **WHEN** a script calls `doc.createMeshData({ mesh: 1 })` or
  `doc.createMeshData({ mesh: 'Body' })`
- **THEN** the selected mesh's primitives become the surfaces

#### Scenario: Independent repeated extraction
- **WHEN** a script extracts the same mesh twice and destroys the first
  `MeshData`
- **THEN** the second `MeshData` remains live and unchanged

#### Scenario: Invalid selection rejected
- **WHEN** the selection object names an unknown mesh or contains an unknown
  field
- **THEN** the call throws (`Error` for an unknown mesh, `TypeError` for an
  unknown field) and returns no resource

### Requirement: Animation extraction from a document

`GltfDocument.createAnimationLibrary()` SHALL extract every animation in the
container into a new independent `AnimationLibrary`. Each clip SHALL preserve
the glTF animation name (or the stable `clipN` when unnamed), its LINEAR/STEP
sampling and CUBICSPLINE-to-LINEAR approximation, and its channels keyed by
the **target node name** for later bone-name binding. Channels whose target
node has no name SHALL be skipped at extraction because they cannot be rebound
across files. An asset with no animations SHALL produce an empty library whose
`clipNames` is empty. Extraction SHALL copy all clip data so the library
outlives the document.

#### Scenario: Extract all animations
- **WHEN** a script calls `doc.createAnimationLibrary()` on a document with
  animations
- **THEN** it receives a library containing one clip per glTF animation, in
  source order, with the same names and interpolation behavior as mesh import

#### Scenario: Channels are keyed by target name
- **WHEN** a source animation channel targets a named node
- **THEN** the library channel records that node name as its binding target,
  not the source file's node index

#### Scenario: Unnamed targets are skipped
- **WHEN** an animation channel targets a node without a name
- **THEN** that channel is omitted from the extracted clip and extraction does
  not fail

#### Scenario: Animation-less document yields an empty library
- **WHEN** a document contains no animations
- **THEN** `createAnimationLibrary()` returns a live library with an empty
  `clipNames`

### Requirement: Document lifetime and resource independence

A `GltfDocument` SHALL own its parsed container and any externally referenced
data needed for later extraction. Resources returned by `createMeshData` and
`createAnimationLibrary` SHALL own deep copies and SHALL remain valid after the
document is destroyed. `destroy()` SHALL be idempotent. Any extraction or name
query on a destroyed document SHALL throw `TypeError`. A resource-root swap
SHALL invalidate every live document loaded against the previous root; later
use of an invalidated document SHALL throw rather than read stale root state.

#### Scenario: Destroy after extraction is safe
- **WHEN** a script extracts a mesh and a library, destroys the document, and
  then uses both extracted resources
- **THEN** both remain live and behave normally

#### Scenario: Destroyed document is rejected
- **WHEN** a script calls an extraction method or reads an enumeration
  property on a destroyed document
- **THEN** the call or property access throws `TypeError`

#### Scenario: Resource-root swap invalidates open documents
- **WHEN** the player swaps its resource root while a `GltfDocument` is live
- **THEN** the document is invalidated and later use throws instead of
  resolving paths against the new root

### Requirement: loadMeshData compatibility wrapper

`efx.graphics.loadMeshData(path, opts?)` SHALL remain available with its
existing signature, selection semantics, errors, and embedded-clip behavior.
It SHALL be equivalent to loading a document, extracting one mesh with `opts`,
and destroying the document, so it acquires no new lifetime obligation and no
caller must destroy a document. The document API SHALL be the canonical
multi-resource path; `loadMeshData` SHALL NOT be removed or re-signed.

#### Scenario: Existing one-shot import still works
- **WHEN** a script calls `loadMeshData(path, { mesh: 'Body' })` exactly as
  before this change
- **THEN** it receives the same `MeshData` content, including materials,
  textures, skin attributes, and embedded clips, with no document handle

#### Scenario: Wrapper has no document leak
- **WHEN** `loadMeshData` returns or throws
- **THEN** its internal document has already been destroyed and no
  script-visible document remains
