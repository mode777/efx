[**EFX API**](../README.md)

***

[EFX API](../README.md) / AmbientMapOptions

# Interface: AmbientMapOptions

The ambient material channel. Its colour is optional: when omitted, the
surface inherits the scene ambient (`efx.graphics.setAmbientLight`), and a
supplied map still modulates that inherited colour. A supplied colour
replaces the scene ambient for that surface, including black as an explicit
opt-out.

At least one of `color` or `map` is required. The map options are valid
only when `map` is present: `mapChannel: 'r'` samples only the red channel
as a scalar (for baked AO or packed occlusion/roughness/metallic textures),
`strength` mixes the sample toward fully unmodulated, and `uvSet` selects
the surface's first or second UV set.

## Properties

### mapChannel?

> `optional` **mapChannel?**: `"rgb"` \| `"r"`

Map channels: `'rgb'` (default) or `'r'` for a scalar red sample.

***

### strength?

> `optional` **strength?**: `number`

Map strength `0..1` (default `1`), applied as `mix(1, sample, strength)`.

***

### uvSet?

> `optional` **uvSet?**: `0` \| `1`

UV set: `0` (default, `uvs`) or `1` (`uvs1`).
