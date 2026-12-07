[**EFX API**](../README.md)

***

[EFX API](../README.md) / DrawLineOptions

# Interface: DrawLineOptions

Options for `drawLine`.

`drawLine` records one open polyline in frame pixels: interior vertices use
the selected join, and only the two ends receive caps. It never closes the
path; use `drawPolygon` with `mode: 'line'` for a closed outline. Strokes
are centered on the path, and there is no shape transform: the points and
width are already in frame space.

## Example

```js
efx.graphics.drawLine([[32, 120], [180, 120], [180, 220]], {
  color: [0.2, 0.9, 0.6, 1], lineWidth: 6, cap: 'square',
});
```

## Properties

### blend?

> `optional` **blend?**: [`EfxBlendMode`](../type-aliases/EfxBlendMode.md)

Blend mode for this line; overrides the frame's blend state for this draw only.

***

### cap?

> `optional` **cap?**: `"butt"` \| `"square"`

End cap style (default `'butt'`); square extends half the width past each end.

***

### color?

> `optional` **color?**: [`Color`](../type-aliases/Color.md)

Stroke color `[r, g, b, a]` (default opaque white).

***

### join?

> `optional` **join?**: `"miter"` \| `"bevel"`

Join style at interior vertices (default `'miter'`).

***

### lineWidth?

> `optional` **lineWidth?**: `number`

Stroke width in frame pixels (default 1; ≤ 0 records nothing).

***

### miterLimit?

> `optional` **miterLimit?**: `number`

Miter-length / line-width limit (default 4, must be ≥ 1).
