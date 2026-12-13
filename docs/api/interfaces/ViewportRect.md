[**EFX API**](../README.md)

***

[EFX API](../README.md) / ViewportRect

# Interface: ViewportRect

A `{ x, y, w, h }` rectangle in 2D frame pixels for `setViewport3D`.

The rectangle is the 3D stage window: it maps to the active surface and its
mapped surface aspect drives the 3D projection. `x`/`y` may be negative or
place the rect outside the frame; `w` and `h` must be finite and
non-negative, and `0` is a valid empty viewport.

## Properties

### h

> **h**: `number`

Height in frame pixels (finite; `0` is an empty viewport).

***

### w

> **w**: `number`

Width in frame pixels (finite; `0` is an empty viewport).

***

### x

> **x**: `number`

Left edge in frame pixels.

***

### y

> **y**: `number`

Top edge in frame pixels.
