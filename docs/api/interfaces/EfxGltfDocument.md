[**EFX API**](../README.md)

***

[EFX API](../README.md) / EfxGltfDocument

# Interface: EfxGltfDocument

A parsed glTF container for extracting multiple independent resources
(opaque native-backed class). See [EfxGraphics.loadGltf](EfxGraphics.md#loadgltf).

## Methods

### createAnimationLibrary()

> **createAnimationLibrary**(): [`EfxAnimationLibrary`](EfxAnimationLibrary.md)

Extract every animation into an independent library.

#### Returns

[`EfxAnimationLibrary`](EfxAnimationLibrary.md)

***

### createMeshData()

> **createMeshData**(`opts?`): [`EfxMeshData`](EfxMeshData.md)

Extract one mesh into an independent MeshData.

#### Parameters

##### opts?

###### mesh?

`string` \| `number`

Mesh selector: a non-negative index or a mesh name; defaults to the first mesh.

#### Returns

[`EfxMeshData`](EfxMeshData.md)

***

### destroy()

> **destroy**(): `void`

Release the parsed container deterministically and idempotently.

#### Returns

`void`

## Properties

### animationNames

> `readonly` **animationNames**: `string`[]

Animation names in source order (`clipN` for unnamed animations).

***

### meshNames

> `readonly` **meshNames**: `string`[]

Mesh names in source order (`meshN` for unnamed meshes).
