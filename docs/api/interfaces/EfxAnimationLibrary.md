[**EFX API**](../README.md)

***

[EFX API](../README.md) / EfxAnimationLibrary

# Interface: EfxAnimationLibrary

Skeleton-free animation clips keyed by target bone name (opaque
native-backed class). Copy it into a mesh with `Mesh.setAnimationLibrary`.

## Methods

### destroy()

> **destroy**(): `void`

Release the native storage deterministically and idempotently.

#### Returns

`void`

## Properties

### clipInfo

> `readonly` **clipInfo**: [`AnimationClipInfo`](AnimationClipInfo.md)[]

Per-clip metadata in source order, parallel to `clipNames`.

***

### clipNames

> `readonly` **clipNames**: `string`[]

Clip names in source order (`clipN` for unnamed animations).
