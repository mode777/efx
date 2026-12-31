[**EFX API**](../README.md)

***

[EFX API](../README.md) / EfxTexture

# Interface: EfxTexture

A GPU texture (opaque native-backed class).

## Methods

### destroy()

> **destroy**(): `void`

Release the native storage deterministically and idempotently.

#### Returns

`void`

***

### update()

#### Call Signature

> **update**(`imageData`): `void`

Replace the full texture contents with same-size pixel data. Only
textures created with `{ dynamic: true }` support updates; every member
throws `TypeError` on a destroyed texture or a size or pixel-format
mismatch.

##### Parameters

###### imageData

[`EfxImageData`](EfxImageData.md)

##### Returns

`void`

##### Example

```js
const tex = efx.graphics.createTexture(img, { dynamic: true });
function update() {
    tex.update(efx.graphics.createImageData(tex.width, tex.height, nextFramePixels()));
}
```

#### Call Signature

> **update**(`imageData`, `x`, `y`, `opts?`): `void`

Replace one pixel region of the texture, preserving every texel outside
that rectangle. `x` and `y` are required integer pixel coordinates for
the destination top-left corner; `opts.sourceRect` optionally uploads
only an integer-pixel crop of `imageData` (default: the whole ImageData)
and the copied region must fit inside the texture. Only dynamic textures
support updates. Throws `TypeError` for invalid argument types/options,
destroyed or non-dynamic textures, or pixel-format mismatches; throws
`RangeError` for non-integer, empty, or out-of-bounds rectangles.
Updates are validated atomically, and multiple updates in one frame
apply in call order with overlapping regions resolved last-write-wins.

##### Parameters

###### imageData

[`EfxImageData`](EfxImageData.md)

###### x

`number`

###### y

`number`

###### opts?

###### sourceRect?

[`SourceRect`](SourceRect.md)

Integer-pixel crop of the source ImageData to upload (default: the whole
ImageData). The crop's width/height are the destination region's size.

##### Returns

`void`

##### Example

```js
const patch = efx.graphics.createImageData(16, 16, patchPixels);
tex.update(patch, 24, 16);
tex.update(atlas, 0, 0, { sourceRect: { x: 32, y: 0, w: 16, h: 16 } });
```

## Properties

### height

> `readonly` **height**: `number`

Texture height in pixels. Throws `TypeError` when destroyed.

***

### width

> `readonly` **width**: `number`

Texture width in pixels. Throws `TypeError` when destroyed.
