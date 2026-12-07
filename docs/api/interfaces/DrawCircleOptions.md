[**EFX API**](../README.md)

***

[EFX API](../README.md) / DrawCircleOptions

# Interface: DrawCircleOptions

Options for `drawCircle`.

## Example

```js
efx.graphics.drawCircle(320, 240, 48, { color: [0.2, 0.8, 1, 1] });
efx.graphics.drawCircle(320, 240, 48, { segments: 64, color: [1, 1, 1, 0.5] });
```

## Extends

- [`DrawShapeOptions`](DrawShapeOptions.md)

## Properties

### blend?

> `optional` **blend?**: [`EfxBlendMode`](../type-aliases/EfxBlendMode.md)

Blend mode for this shape; overrides the frame's blend state for this draw only.

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`blend`](DrawShapeOptions.md#blend)

***

### color?

> `optional` **color?**: [`Color`](../type-aliases/Color.md)

Fill color, or stroke color in line mode (default opaque white).

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`color`](DrawShapeOptions.md#color)

***

### join?

> `optional` **join?**: `"miter"` \| `"bevel"`

Line-mode join style (default `'miter'`); miter falls back to bevel past `miterLimit`.

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`join`](DrawShapeOptions.md#join)

***

### lineWidth?

> `optional` **lineWidth?**: `number`

Stroke width in local frame pixels before the shape transform (default 1; ≤ 0 records nothing).

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`lineWidth`](DrawShapeOptions.md#linewidth)

***

### miterLimit?

> `optional` **miterLimit?**: `number`

Miter-length / line-width limit in line mode (default 4, must be ≥ 1).

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`miterLimit`](DrawShapeOptions.md#miterlimit)

***

### mode?

> `optional` **mode?**: `"fill"` \| `"line"`

`'fill'` (default) or `'line'`; line mode strokes the closed boundary.

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`mode`](DrawShapeOptions.md#mode)

***

### origin?

> `optional` **origin?**: [`Vec2`](../type-aliases/Vec2.md)

Pivot in shape-local pixels; defaults to the shape's natural anchor.

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`origin`](DrawShapeOptions.md#origin)

***

### rotation?

> `optional` **rotation?**: `number`

Rotation in degrees clockwise (default 0).

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`rotation`](DrawShapeOptions.md#rotation)

***

### scale?

> `optional` **scale?**: `number`

Uniform scale factor (default 1, must be > 0).

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`scale`](DrawShapeOptions.md#scale)

***

### segments?

> `optional` **segments?**: `number`

Rim subdivision count (integer 3..4096, default 32).
