[**EFX API**](../README.md)

***

[EFX API](../README.md) / EfxMesh

# Interface: EfxMesh

A GPU mesh uploaded from MeshData (opaque native-backed class).

## Methods

### destroy()

> **destroy**(): `void`

Release the native storage deterministically and idempotently.

#### Returns

`void`

***

### jointMatrix()

> **jointMatrix**(`joint`): [`Mat4`](../type-aliases/Mat4.md)

Joint world transform after the last pose (or bind pose): joint-local to
mesh space, as a fresh column-major `Mat4`.

#### Parameters

##### joint

`string` \| `number`

#### Returns

[`Mat4`](../type-aliases/Mat4.md)

***

### pose()

> **pose**(`pose`): `void`

CPU-pose this skinned mesh in place. Keeps no playback state — the script
owns the clock.

#### Parameters

##### pose

[`PoseSample`](PoseSample.md) \| [`PoseSample`](PoseSample.md)[]

One pose sample, or an array of samples to blend.

#### Returns

`void`

***

### removeAnimationLibrary()

> **removeAnimationLibrary**(`name?`): `void`

Remove a library slot (`''` = the default/imported clips).

#### Parameters

##### name?

`string`

#### Returns

`void`

***

### setAnimationLibrary()

> **setAnimationLibrary**(`lib`, `name?`): `void`

Copy and bone-name-rebind an animation library into this mesh.

#### Parameters

##### lib

[`EfxAnimationLibrary`](EfxAnimationLibrary.md)

Live source library; it may be destroyed immediately after.

##### name?

`string`

Slot name (`''` = default library, bare clip names).

#### Returns

`void`

***

### setSurfaceMaterial()

> **setSurfaceMaterial**(`surfaceIndex`, `mat`): `void`

Bind a Phong material to one surface of this mesh.

#### Parameters

##### surfaceIndex

`number`

Surface to bind (`0`-based).

##### mat

[`Material`](Material.md) \| `null`

Material object, or `null` to restore the engine default.

#### Returns

`void`

***

### skinMatrix()

> **skinMatrix**(`joint`): [`Mat4`](../type-aliases/Mat4.md)

Skin matrix after the last pose (or bind pose): bind space to posed mesh
space (`jointMatrix · inverseBind`), as a fresh column-major `Mat4`.

#### Parameters

##### joint

`string` \| `number`

#### Returns

[`Mat4`](../type-aliases/Mat4.md)

## Properties

### animationLibraryNames

> `readonly` **animationLibraryNames**: `string`[]

Populated animation-library slot names, including `''` for the default slot.

***

### bounds

> `readonly` **bounds**: [`MeshBounds`](MeshBounds.md)

Axis-aligned bounds of the mesh geometry (bind pose for skinned meshes),
carried from the MeshData at upload: the box `min`/`max` and its derived
`center` and bounding-sphere `radius`. Feeds the engine's frustum
culling; read it to debug culled draws. Fresh plain data — mutating it
does not affect the engine. Throws `TypeError` when destroyed.

***

### jointCount

> `readonly` **jointCount**: `number`

Number of joints carried by the imported skeleton (0 for a static mesh).

***

### jointNames

> `readonly` **jointNames**: `string`[]

Joint names in joint order (`''` for an unnamed joint). Fresh plain data.

***

### surfaceCount

> `readonly` **surfaceCount**: `number`

Number of surfaces (1..16).
