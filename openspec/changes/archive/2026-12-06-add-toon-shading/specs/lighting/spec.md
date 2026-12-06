# Spec Delta

## ADDED Requirements

### Requirement: Toon material field

`Material.toon` SHALL be optional. It SHALL be `null` (explicitly off,
equivalent to absent) or a value record with optional `threshold` and
`softness` fields:

- `threshold` — a finite number in `[0, 1]`, default `0.5`: the `N·L`
  midpoint of the shadow-to-lit transition;
- `softness` — a finite number in `[0, 1]`, default `0.05`: the half-width of
  the transition. `softness: 0` SHALL select a hard step at `threshold`.

`toon: {}` SHALL be valid and use both defaults. An unknown field inside
`toon`, a non-object non-`null` `toon`, or a non-number
`threshold`/`softness` SHALL throw `TypeError`; a non-finite or out-of-range
`threshold`/`softness` SHALL throw `RangeError`. A call that throws SHALL bind
nothing and leave the surface's previous material unchanged. The `toon` values
SHALL be snapshotted at material binding like the other material fields;
later mutation of the script object SHALL NOT change the bound material. When
`unlit` is `true`, `toon` SHALL be ignored without error.

#### Scenario: Omitted or null toon is off

- **WHEN** a material omits `toon`, or sets `toon: null`
- **THEN** the surface shades exactly as the existing Phong material model,
  with no toon transfer applied

#### Scenario: Empty toon takes defaults

- **WHEN** a material sets `toon: {}`
- **THEN** the material binds with `threshold: 0.5` and `softness: 0.05`

#### Scenario: Invalid toon throws and binds nothing

- **WHEN** a material sets `toon: true`, `toon: { threshold: '0.5' }`,
  `toon: { threshold: 2 }`, `toon: { softness: -0.1 }`, or
  `toon: { unknown: 1 }`
- **THEN** the binding call throws `TypeError` or `RangeError` as appropriate
  and the surface's previous material remains in effect

#### Scenario: Toon is snapshotted

- **WHEN** a material with `toon: { threshold: 0.4, softness: 0 }` is bound,
  the script object's `toon` is later mutated, and the surface is drawn
- **THEN** the surface uses the values captured at binding time

#### Scenario: Unlit wins over toon

- **WHEN** a material sets both `unlit: true` and `toon: {}`
- **THEN** the surface uses the unlit result and the toon record has no effect

### Requirement: Toon diffuse shading

When a material's `toon` is enabled, the diffuse geometric factor of the F4a
lit-shading equation SHALL be `T(max(N·L, 0))` instead of `max(N·L, 0)`,
applied independently to every enabled light before the light color,
attenuation, and directional shadow factor are applied. With
`x = max(N·L, 0)`, `e0 = clamp(threshold - softness, 0, 1)`, and
`e1 = clamp(threshold + softness, 0, 1)`:

- `T(x) = 0` when `x <= 0`;
- `T(x) = smoothstep(e0, e1, x)` when `e1 > e0`, where
  `smoothstep(e0, e1, x)` is the standard Hermite
  `t²(3 - 2t)` with `t = clamp((x - e0) / (e1 - e0), 0, 1)`;
- otherwise `T(x) = 1` when `x >= threshold`, else `0`.

The lit tone remains the material's `diffuse.color` × its `M_diffuse` sample ×
the albedo; the shadow tone remains the effective ambient color × its
`M_ambient` sample × the albedo. `ambient`, `emissive`, and `specular` SHALL be
unaffected; specular SHALL remain Blinn-Phong. The final color clamp,
fog-after-lighting, alpha-mask/alpha-mode, and blend rules SHALL be unchanged.
When `toon` is absent or `null`, the shading result SHALL be exactly the
existing F4a equation. The CPU lighting reference SHALL implement the same
transfer and SHALL be tested for the off, hard-step, soft-band, boundary,
per-light, shadow, and unlit cases.

#### Scenario: Soft band

- **WHEN** a surface with `toon: { threshold: 0.5, softness: 0.1 }` is lit by a
  unit-color light at `N·L` values `0.4`, `0.5`, and `0.6`
- **THEN** the diffuse geometric factor is `0`, `0.5`, and `1` respectively

#### Scenario: Hard step

- **WHEN** a surface with `toon: { threshold: 0.5, softness: 0 }` is lit at
  `N·L` values below, equal to, and above `0.5`
- **THEN** the diffuse geometric factor is `0`, `1`, and `1` respectively, and
  a fragment with `N·L = 0` receives no diffuse contribution even when
  `threshold` is `0`

#### Scenario: Per-light transfer

- **WHEN** a toon surface is lit by a point light and a directional light with
  different `N·L` values
- **THEN** each light's diffuse contribution uses its own ramped `N·L` factor,
  not one ramp applied to the summed light contribution

#### Scenario: Ambient and emissive stay flat

- **WHEN** a toon surface has a non-black ambient term and an emissive term
- **THEN** the ambient contribution is flat across the surface and the
  emissive term is added unchanged, regardless of `N·L`

#### Scenario: Specular stays Phong

- **WHEN** a toon surface has a non-black specular channel and a moving camera
- **THEN** the specular highlight remains a smooth Blinn-Phong highlight and is
  not quantized by the toon transfer

#### Scenario: Off is exactly Phong

- **WHEN** the same surface is rendered with `toon` absent and with the
  pre-change Phong material
- **THEN** the two results are identical

#### Scenario: Shadow factor multiplies after the ramp

- **WHEN** a toon surface is lit by a shadowed directional light and by a point
  light with distance attenuation
- **THEN** the toon transfer shapes each light's geometric `N·L` factor before
  the shadow factor and attenuation multiply the contribution

#### Scenario: CPU reference applies the ramp

- **WHEN** the CPU lighting reference shades the same toon configurations at
  `softness: 0` and `softness > 0`
- **THEN** it returns the same ramped diffuse values as the GPU path within the
  golden tolerance, and the existing Phong reference cases remain unchanged
  when `toon` is off
