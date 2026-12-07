[**EFX API**](../README.md)

***

[EFX API](../README.md) / DrawShapeOptions

# Interface: DrawShapeOptions

Options for the shape verbs `drawRect`, `drawCircle`, and `drawPolygon`.

The shape is placed in 2D frame pixels, like `drawQuad`. Rotation and scale
pivot on the shape's natural anchor unless `origin` overrides it: the
rectangle's top-left, or the polygon's bounding-box center. Polygons are
simple (non-self-intersecting) and may be concave.

With `mode: 'line'` the shape strokes its closed boundary centered on the
path, so the band extends `lineWidth / 2` to either side. Miter joins are
the default; a corner sharper than `miterLimit` allows falls back to a
bevel. The shape's rotation, scale, and origin transform the whole stroke,
including its width.

## Example

```js
efx.graphics.drawRect(24, 24, 240, 14, { color: [0.9, 0.3, 0.2, 1] });
efx.graphics.drawRect(24, 24, 240, 14, {
  mode: 'line', lineWidth: 4, join: 'bevel',
});
efx.graphics.drawPolygon([[320, 80], [380, 150], [300, 150]], {
  color: [1, 0.8, 0.2, 1],
});
```

## Extended by

- [`DrawCircleOptions`](DrawCircleOptions.md)

## Properties

### blend?

> `optional` **blend?**: [`EfxBlendMode`](../type-aliases/EfxBlendMode.md)

Blend mode for this shape; overrides the frame's blend state for this draw only.

***

### color?

> `optional` **color?**: [`Color`](../type-aliases/Color.md)

Fill color, or stroke color in line mode (default opaque white).

***

### join?

> `optional` **join?**: `"miter"` \| `"bevel"`

Line-mode join style (default `'miter'`); miter falls back to bevel past `miterLimit`.

***

### lineWidth?

> `optional` **lineWidth?**: `number`

Stroke width in local frame pixels before the shape transform (default 1; ≤ 0 records nothing).

***

### miterLimit?

> `optional` **miterLimit?**: `number`

Miter-length / line-width limit in line mode (default 4, must be ≥ 1).

***

### mode?

> `optional` **mode?**: `"fill"` \| `"line"`

`'fill'` (default) or `'line'`; line mode strokes the closed boundary.

***

### origin?

> `optional` **origin?**: [`Vec2`](../type-aliases/Vec2.md)

Pivot in shape-local pixels; defaults to the shape's natural anchor.

***

### rotation?

> `optional` **rotation?**: `number`

Rotation in degrees clockwise (default 0).

***

### scale?

> `optional` **scale?**: `number`

Uniform scale factor (default 1, must be > 0).
