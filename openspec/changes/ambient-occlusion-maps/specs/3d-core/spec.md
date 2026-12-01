# Spec Delta

## MODIFIED Requirements

### Requirement: Multi-surface mesh data

`efx.graphics.createMeshData(surfaces, materials?, opts?)` SHALL build a CPU-side MeshData (native-backed
class, ADR 0011/0013) holding 1..16 **surfaces**. The first positional
argument SHALL be the surface list (`surfaces`), the optional second
positional argument SHALL be the parallel `materials` array (one entry per
surface — a material object or `null` for the engine default; see the
`lighting` capability), and the optional third positional argument SHALL be
the `opts` bag, restricted to `{ bounds? }` (see below). There SHALL be no
single-surface shorthand form: a
single-surface mesh passes a one-element surface list. A **surface** is one
Godot-style surface / glTF primitive — a set of
attribute arrays plus optional indices:

- `positions` — required, a flat array (or typed array) of finite numbers,
  length a multiple of 3 (xyz per vertex) and greater than 0;
- `normals?` — flat xyz array with exactly the same vertex count as
  `positions`;
- `uvs?` — flat uv array with exactly the same vertex count as `positions`;
- `uvs1?` — flat second uv array (glTF `TEXCOORD_1`) with exactly the same
  vertex count as `positions`; it is independent of `uvs` and may be present
  alone;
- `colors?` — flat rgba array (normalized floats, the F2 color convention)
  with exactly the same vertex count as `positions`;
- `joints?` — flat array of four joint indices per vertex, with exactly the
  same vertex count as `positions` (glTF `JOINTS_0`, four influences);
  requires `weights`;
- `weights?` — flat array of four joint weights per vertex, with exactly the
  same vertex count as `positions` (glTF `WEIGHTS_0`, four influences);
  requires `joints`;
- `indices?` — flat array of non-negative integers: a triangle list whose
  length is a multiple of 3 and whose every value is less than the surface's
  vertex count.

When `indices` is omitted, the vertex count MUST be a multiple of 3
(non-indexed triangle list). A wrong attribute count, a mismatched `uvs1`
count, a non-multiple-of-3 `positions`/`indices` length, an out-of-range index,
a mismatched or unpaired `joints`/`weights` attribute, an empty `surfaces`
array, or a surface count above 16 SHALL throw `RangeError`; wrong element
types SHALL throw `TypeError`; unknown fields SHALL throw `TypeError` (in a
surface, in `materials`, or in `opts`). The
fixed limit is **16 surfaces per mesh** (vision.md fixed limits, recorded in
the reference). When present, `materials` MUST have exactly one entry per
surface (wrong length SHALL throw `RangeError`; invalid entries SHALL throw
`TypeError`); it is bound to its surface at creation time and carried over at
`createMesh`. When present, `opts.bounds` SHALL be an object `{ min, max }`
where `min` and `max` are each a `[x, y, z]` array of finite numbers: it
SHALL replace the engine-computed mesh bounds (see the mesh bounds and
frustum culling requirement) verbatim, and it is carried onto the Mesh at
`createMesh` like the computed bounds. A non-object `opts` or `bounds`, an
unknown `opts` field, or a non-array `min`/`max` SHALL throw `TypeError`; a
wrong `min`/`max` length, a non-number element, or a non-finite value SHALL
throw `RangeError`. MeshData SHALL expose the read-only query property
`surfaceCount` (the number of surfaces; throws `TypeError` when destroyed).
`destroy()` releases the native storage deterministically and is idempotent;
using a destroyed MeshData SHALL throw.

#### Scenario: Batch construction creates multiple surfaces

- **WHEN** `createMeshData([s0, s1])` is called with two valid
  surfaces
- **THEN** the returned MeshData's `surfaceCount` is 2 and each surface
  retains its own attribute arrays and indices

#### Scenario: Single-surface shorthand

- **WHEN** `createMeshData([{ positions, colors }])` is called with valid
  arrays (a one-element surface list)
- **THEN** the result has one surface and `surfaceCount` is 1, and the former
  bare surface-bag shorthand form is rejected with `TypeError`

#### Scenario: Validation errors

- **WHEN** a surface's `normals` length does not match its vertex count, an
  `indices` value equals the vertex count, an empty `surfaces` array is
  passed, or a 17th surface is passed
- **THEN** `createMeshData` throws `RangeError` and records nothing

#### Scenario: Unknown fields and types throw

- **WHEN** a surface contains an unknown field, or an
  attribute array holds a non-number
- **THEN** the call throws `TypeError`

#### Scenario: Materials are an F4 concept

- **WHEN** `createMeshData` is called with a parallel `materials` array
- **THEN** `materials[i]` binds material `i` (or the engine default when
  `null`) to surface `i` at creation time, and a `materials` array whose
  length does not match the surface count throws `RangeError`

#### Scenario: Skinned surface attributes

- **WHEN** a surface supplies `joints` and `weights` arrays with exactly the
  vertex count of its `positions`
- **THEN** the MeshData retains those attributes and `createMesh` carries
  them onto the mesh; supplying only one of the pair or a mismatched count
  throws `RangeError`

#### Scenario: Query property and destroy

- **WHEN** a script reads `surfaceCount` on a MeshData, destroys it, and
  reads `surfaceCount` again
- **THEN** the first read returns the surface number and the second throws
  `TypeError`

#### Scenario: Bounds override option

- **WHEN** `createMeshData(surfaces, materials, { bounds: { min: [0, 0, 0],
  max: [2, 2, 2] } })` is called, and separately with `bounds` holding a
  2-element `min`, a non-finite value, or `opts` holding an unknown field
- **THEN** the valid form replaces the computed mesh bounds with the given
  box, and the invalid forms throw (`RangeError` for the shape/finite-value
  cases, `TypeError` for the unknown field)

#### Scenario: Second UV set is accepted

- **WHEN** a surface supplies both `uvs` and `uvs1` arrays with exactly the
  vertex count of its `positions`
- **THEN** the MeshData retains both arrays and `createMesh` carries both onto
  the mesh

#### Scenario: UV1 without UV0 is accepted

- **WHEN** a surface supplies `uvs1` but no `uvs`
- **THEN** `createMeshData` succeeds, UV0 is defined as `(0, 0)`, and the
  surface's UV1 data is retained

#### Scenario: Mismatched UV1 count throws

- **WHEN** a surface's `uvs1` array does not have exactly one uv pair per
  position
- **THEN** `createMeshData` throws `RangeError` and records nothing

## ADDED Requirements

### Requirement: Second UV set map sampling

A surface's optional `uvs1` SHALL be a general second texture-coordinate set,
independent of any particular material feature. A material map's `uvSet`
option SHALL select `0` for the surface's `uvs` coordinate or `1` for its
`uvs1` coordinate. When `uvs1` is absent, UV1 SHALL fall back to the
interpolated UV0; when `uvs` is absent, UV0 SHALL be `(0, 0)`. The selected
coordinate SHALL be interpolated per fragment and carried through MeshData →
Mesh → GPU upload and CPU skinning; UV1 SHALL NOT introduce a new resource
class, handle, or destroy lifecycle.

In this change only the ambient map exposes `uvSet` (see the `lighting`
capability); the diffuse, specular, and emissive maps and the alpha mask
continue to sample UV0. The second set is the enabler for later consumers such
as a lightmap channel, which is outside this change.

#### Scenario: Ambient map samples UV1

- **WHEN** a mesh has `uvs` and `uvs1` describing different coordinates for
  the same fragment and its ambient map is bound with `uvSet: 1`
- **THEN** the ambient map samples the interpolated `uvs1` coordinate

#### Scenario: UV1 absent falls back to UV0

- **WHEN** a mesh has `uvs` but no `uvs1` and a map requests `uvSet: 1`
- **THEN** the map samples the interpolated UV0 coordinate

#### Scenario: UV1-only surface uses zero for UV0

- **WHEN** a mesh has `uvs1` but no `uvs` and a map uses `uvSet: 0`
- **THEN** that map samples `(0, 0)` while a map using `uvSet: 1` samples the
  UV1 data

#### Scenario: Other maps remain on UV0

- **WHEN** a mesh has both UV sets and a material binds diffuse, specular, or
  emissive maps
- **THEN** those maps sample UV0 regardless of the ambient map's `uvSet`

#### Scenario: Mesh upload preserves UV1

- **WHEN** a MeshData with `uvs1` is uploaded with `createMesh` and then the
  MeshData is destroyed
- **THEN** drawing the Mesh still samples the original UV1 data
