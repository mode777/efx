[**EFX API**](../README.md)

***

[EFX API](../README.md) / DrawShapeOptions

# Interface: DrawShapeOptions

Options for the filled shape verbs `drawRect` and `drawPolygon`.

The shape is placed in 2D frame pixels, like `drawQuad`. Rotation and scale
pivot on the shape's natural anchor unless `origin` overrides it: the
rectangle's top-left, or the polygon's bounding-box center. Polygons are
simple (non-self-intersecting) and may be concave.

## Example

```js
efx.graphics.drawRect(24, 24, 240, 14, { color: [0.9, 0.3, 0.2, 1] });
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

Fill color `[r, g, b, a]` (default opaque white).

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
