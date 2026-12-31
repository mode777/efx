[**EFX API**](../README.md)

***

[EFX API](../README.md) / SourceRect

# Interface: SourceRect

A `{ x, y, w, h }` rectangle in texture pixels. Sampling regions accept
finite pixel values; upload regions (`TextureUpdateOptions.sourceRect`)
require integer pixel values.

## Properties

### h

> **h**: `number`

Height in texture pixels (must be > 0).

***

### w

> **w**: `number`

Width in texture pixels (must be > 0).

***

### x

> **x**: `number`

Left edge in texture pixels.

***

### y

> **y**: `number`

Top edge in texture pixels.
