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

Fill color `[r, g, b, a]` (default opaque white).

#### Inherited from

[`DrawShapeOptions`](DrawShapeOptions.md).[`color`](DrawShapeOptions.md#color)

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
