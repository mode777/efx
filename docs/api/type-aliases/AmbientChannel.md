[**EFX API**](../README.md)

***

[EFX API](../README.md) / AmbientChannel

# Type Alias: AmbientChannel

> **AmbientChannel** = \{ `color`: [`Color`](Color.md); `map?`: [`EfxSample`](EfxSample.md) \| `null`; \} \| \{ `color?`: [`Color`](Color.md); `map`: [`EfxSample`](EfxSample.md); \}

The ambient material channel. Its colour is optional: when omitted, the
surface inherits the scene ambient (`efx.graphics.setAmbientLight`), and a
supplied map still modulates that inherited colour. A supplied colour
replaces the scene ambient for that surface, including black as an explicit
opt-out.

At least one of `color` or `map` is required.
