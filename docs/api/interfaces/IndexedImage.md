[**EFX API**](../README.md)

***

[EFX API](../README.md) / IndexedImage

# Interface: IndexedImage

Result of `graphics.loadIndexedImage`: the decoded palette-index bitmap
plus the PNG's palette colors.

## Properties

### image

> **image**: [`EfxImageData`](EfxImageData.md)

Live `indexed8` ImageData (one palette-index byte per pixel).

***

### palette

> **palette**: [`Color`](../type-aliases/Color.md)[]

256 RGBA `Color` entries from PLTE/tRNS (unused entries transparent).
