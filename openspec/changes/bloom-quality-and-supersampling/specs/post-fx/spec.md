# Spec Delta

## MODIFIED Requirements

### Requirement: Effect set and mix
The engine SHALL register exactly these effects in F5b, each with pinned
defaults and documented bounds; unknown fields in an entry SHALL throw
`TypeError` and out-of-bound numbers `RangeError`:

- `colorFilter { brightness? = 1, contrast? = 1, saturation? = 1, tint? = [1, 1, 1, 1] }` — `brightness` multiplies the color, `contrast` pivots at 0.5 grey, `saturation` 0 yields fully desaturated (grey) output and 1 is unchanged, `tint` multiplies rgb (alpha ignored); all finite numbers ≥ 0, tint a 4-component normalized color. One pass.
- `blur { radius? = 1 }` — blur radius in scene pixels: a finite number > 0 and ≤ 64. The engine MAY use several internal passes and downsampling; the script-visible result is only "blurred by radius".
- `bloom { threshold? = 0.8, strength? = 0.5 }` — `threshold` the centre of a soft luminance knee in 0..1: luminance well below the knee contributes nothing and luminance at or above it contributes fully, with a monotonic transition and no hard step at the threshold. `strength` the screen-blend contribution in 0..1, applied as `1 - (1 - input) * (1 - add * strength)` so overlapping highlights never flat-clip to white. A composite multi-pass effect; the knee width and internal pass structure are engine-owned and golden-pinned.

Every entry MAY set `mix?` (a number in 0..1, default 1). The written
result of an entry SHALL be `lerp(input, output, mix)` — `mix: 0` leaves
the input unchanged. Entries apply in array order; the order is
script-authored and observable.

#### Scenario: Defaults are neutral
- **WHEN** `setPostEffects([{ effect: 'colorFilter' }])` is applied to a known scene
- **THEN** the output matches the unchained scene within the golden tolerance (all defaults are identity)

#### Scenario: Mix zero is identity
- **WHEN** the same scene is rendered with `{ effect: 'blur', radius: 8, mix: 0 }` and with no chain
- **THEN** the two outputs match within the golden tolerance

#### Scenario: Chain order is observable
- **WHEN** a scene is rendered with `[colorFilter(saturation 0), colorFilter(tint red)]` and with the two entries reversed
- **THEN** the outputs differ deterministically (grey-then-tint versus tint-then-desaturate)

#### Scenario: Option bounds throw
- **WHEN** an entry has `radius: 0`, `radius: 65`, `strength: 1.5`, or `tint: [1, 1]`
- **THEN** the call throws `RangeError` and the previous chain remains

#### Scenario: Soft knee has no threshold pop
- **WHEN** a scene contains a luminance ramp that crosses the bloom `threshold` and bloom is applied with `mix: 1`
- **THEN** the bloom contribution increases monotonically through the threshold and the output shows no step discontinuity at it

#### Scenario: Screen composite preserves headroom
- **WHEN** a mid-tone base receives a bloom contribution whose additive sum would exceed white
- **THEN** the written result follows the screen equation, stays below white, and does not flat-clip to the maximum

### Requirement: Render scale
`efx.graphics.setRenderScale(scale, opts?)` SHALL set the ratio between the scene
render resolution and the default target's size: `scale` a finite number in
(0, 2] (`RangeError` otherwise; default 1), `opts.filter` one of
`'nearest'` or `'linear'` (default `'linear'`; unknown fields or values
throw `TypeError`). The scene target's size SHALL be the surface size
multiplied by `scale`, rounded up, and clamped to the engine's maximum
render-target dimension; when the clamp engages, the chain still resolves and
the final blit scales the clamped scene to the surface with the chosen filter.
Render scale SHALL be orthogonal to the 2D camera frame: the frame maps onto
the scene target (the stretch policy's active rendering surface), which then
maps onto the output surface. Render scale is plain engine state, applies to
the default target's resolve, and with scale 1 and no chain the fast path
renders direct.

#### Scenario: Half-resolution crisp pixels
- **WHEN** a known pixel scene is rendered with `setRenderScale(0.5, { filter: 'nearest' })`
- **THEN** each scene pixel becomes a 2×2 sharp block on the surface — no interpolated gradients

#### Scenario: Linear filter interpolates
- **WHEN** the same scene is rendered with `filter: 'linear'`
- **THEN** the upscaled output is smoothly interpolated, differing from the nearest render deterministically

#### Scenario: Scale persists and validates
- **WHEN** `setRenderScale(0.5)` is called and several frames render, then `setRenderScale(0)` is called
- **THEN** the half-resolution resolve persists across frames until changed, and the zero call throws `RangeError` leaving 0.5 in effect

#### Scenario: Supersampling antialiases
- **WHEN** a known high-frequency scene is rendered with `setRenderScale(2, { filter: 'linear' })`
- **THEN** the scene renders at twice the surface dimensions and the resolve downsamples it, antialiasing edges relative to the scale-1 render

#### Scenario: Oversized scale clamps instead of dropping the chain
- **WHEN** the surface size multiplied by the scale exceeds the engine's maximum render-target dimension
- **THEN** the engine-owned scene target is clamped to that maximum, the chain still resolves to the surface, and the script-visible scale state is unchanged
