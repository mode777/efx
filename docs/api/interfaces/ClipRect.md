[**EFX API**](../README.md)

***

[EFX API](../README.md) / ClipRect

# Interface: ClipRect

A `{ x, y, w, h }` rectangle in 2D frame pixels for `setClipRect`.

The rectangle is axis-aligned in the 2D frame (screen) space, so the 2D
camera's pan, zoom, and rotation move the drawn content under a fixed clip
window. `x`/`y` may be negative or place the rect outside the frame; `w`
and `h` must be finite and non-negative, and `0` is a valid empty clip.

## Properties

### h

> **h**: `number`

Height in frame pixels (finite; `0` is an empty clip).

***

### w

> **w**: `number`

Width in frame pixels (finite; `0` is an empty clip).

***

### x

> **x**: `number`

Left edge in frame pixels.

***

### y

> **y**: `number`

Top edge in frame pixels.
