[**EFX API**](../README.md)

***

[EFX API](../README.md) / ToonShading

# Interface: ToonShading

A two-tone diffuse ramp for a lit material. When `Material.toon` is present,
each light's geometric `max(N·L, 0)` factor is replaced by a smoothstep
between `threshold - softness` and `threshold + softness` (clamped to
`0..1`), or a hard step when `softness` is `0`. The lit tone remains the
`diffuse` channel and the shadow tone remains the effective ambient;
`specular` stays smooth Blinn-Phong.

## Properties

### softness?

> `optional` **softness?**: `number`

Half-width of the transition, in `0..1` (default `0.05`). `0` selects a
hard two-tone edge at `threshold`.

***

### threshold?

> `optional` **threshold?**: `number`

N·L midpoint of the shadow-to-lit transition, in `0..1` (default `0.5`).
