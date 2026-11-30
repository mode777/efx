# Spec Delta

## MODIFIED Requirements

### Requirement: F4a lit shading

`drawMesh` playback SHALL shade each fragment with the F4 Phong equation — the
F4a base extended by F4b per-channel maps and alpha masks — evaluated per
fragment from the surface normal interpolated across the triangle and
normalized. The surface **albedo** SHALL be the surface's vertex color
(default opaque white) multiplied component-wise by the `drawMesh` tint
(default opaque white). With `N` the unit world normal, `V` the unit direction
to the camera, `uv` the surface's interpolated texture coordinate, and
`M_c = channel.map ? texture(channel.map, uv).rgb : (1, 1, 1)` the channel's
map sample, each enabled light contributes:

- **ambient** = `material.ambient.color × M_ambient × albedo` (flat,
  independent of lights);
- **diffuse** = `material.diffuse.color × M_diffuse × albedo × Σ (lightColor.rgb × max(N·L, 0) × atten × S_light)`;
- **specular** = `material.specular.color × M_specular × Σ (lightColor.rgb × max(N·H, 0)^shininess × atten × S_light)`
  where `H = normalize(L + V)` (Blinn-Phong);
- **emissive** = `material.emissive.color × M_emissive` (added directly,
  **not** modulated by the albedo).

`S_light` SHALL be `1` for every point light. For the directional light it
SHALL be the shadow factor `S` defined by the `shadows` capability: a filtered
value in `[0, 1]` where `1` is fully lit and `0` fully shadowed. `S` SHALL be
`1` when shadow mapping is disabled, when no shadow map applies to the frame,
or when the fragment's shadow coordinates fall outside the map. When shadow
mapping is disabled, the equation SHALL reduce exactly to the pre-change
unshadowed result.

The final fragment color SHALL be `ambient + diffuse + specular + emissive`,
clamped to `[0, 1]` per channel; there is no HDR or tonemapping. For a point
light, `L` is the unit direction from the fragment to the light's world
position, `d` is the distance, and attenuation is `atten = 1` when `range` is
`0`, else `atten = clamp(1 - d / range, 0, 1)`. For the directional light, `L`
is the unit direction toward the light (`normalize(-dir)`) and `atten = 1`.
The shadow factor SHALL be applied before fog: fog still blends the shadowed
lit color toward the fog color.

The fragment's **output alpha** SHALL be selected by the material's
`alphaMode`. In `'opaque'` and `'mask'` mode the output alpha SHALL be `1`:
the fragment is fully opaque regardless of vertex, tint, or channel alpha
(glTF OPAQUE/MASK semantics — translucency requires declaring `'blend'`).
In `'blend'` mode the output alpha SHALL be the product
`material.diffuse.color.a × vertex-color alpha × tint alpha`, clamped to
`[0, 1]`, and the fragment combines with the framebuffer by the resolved blend
equation. In `'blend'` mode the `alphaMask` map, if bound, SHALL NOT discard —
the mode wins over the mask, and a material that wants cutout transparency
declares `'mask'`.

The mask-discard rule otherwise stands: when the mode is `'opaque'` or
`'mask'` and the material has an `alphaMask`, the fragment SHALL sample
`texture(alphaMask, uv).a` and be **discarded** when that value is `< 0.5`;
otherwise the fragment is written with output alpha `1` — the mask never
modulates the output alpha and no alpha blending or dithering is applied by
the mask.

When the material has `unlit: true`, the surface SHALL bypass the entire
lighting equation and the light bank: the final fragment color SHALL be the
**unlit color** `material.diffuse.color × M_diffuse × albedo`, clamped to
`[0, 1]`. The `alphaMask`, the `alphaMode` output-alpha rule, and the blend
mode SHALL behave exactly as in the lit path; `ambient`, `specular`,
`emissive`, and every point/directional light SHALL have no effect. A material
with `unlit: true` and no `diffuse.map` therefore renders its `diffuse` color
scaled by the albedo, and a material with no lights enabled but `unlit: false`
continues to render its lit result (which is black except for its emissive
term). An unlit surface SHALL NOT receive shadows.

A surface without `normals` SHALL use the F3 default normal `(0, 0, 1)` in
object space. A surface without `uvs` SHALL sample every map at the F3 default
`(0, 0)`. Absent maps contribute the neutral factor `1`, so a material that
binds no maps shades exactly as in F4a.

2D quad records SHALL be unaffected and the committed F2 goldens SHALL remain
valid. Because absent maps are neutral, `unlit` defaults to `false`, and shadow
mapping defaults to disabled, the committed F3 and F4a goldens SHALL remain
byte-identical for fully opaque materials. With every light disabled, a
default-material surface renders black except for its emissive term.

#### Scenario: Ambient alone is flat

- **WHEN** a surface with `ambient: { color: [0.5, 0.5, 0.5, 1] }` is drawn
  with every light disabled
- **THEN** every fragment is a flat half-grey scaled by the albedo

#### Scenario: Diffuse depends on the normal

- **WHEN** a cube is lit by one point light and drawn
- **THEN** the face most facing the light is brightest and faces facing away
  are unlit

#### Scenario: Specular highlight follows the camera

- **WHEN** a sphere with a specular material is lit by a point light and the
  camera moves so the reflection direction aligns with a surface point
- **THEN** a highlight appears on that surface point

#### Scenario: Point light attenuation falls to zero at range

- **WHEN** equal-distance fragments are lit by a point light with a finite
  `range`
- **THEN** a fragment at distance `>= range` receives no light from it and a
  fragment at distance `0` receives full strength

#### Scenario: Emissive is not modulated

- **WHEN** a surface with an emissive color and a black albedo is drawn with a
  tint
- **THEN** the emissive contribution is unchanged by the albedo and tint

#### Scenario: Default material with no lights is black

- **WHEN** an unbound surface is drawn with all lights disabled
- **THEN** it renders black (no ambient, diffuse, specular, or emissive term)

#### Scenario: Diffuse map is sampled by uv

- **WHEN** a surface carrying known `uvs` and a `diffuse.map` with distinct
  texels is lit normally and drawn
- **THEN** each fragment's diffuse contribution is the channel color scaled by
  its sampled texel color

#### Scenario: Absent map is neutral

- **WHEN** the same lit scene is rendered once with no maps and once with all
  channels explicitly mapped to the engine white texture
- **THEN** the two renders match within the golden tolerance

#### Scenario: A surface without uvs samples at zero

- **WHEN** a surface with no `uvs` attribute and a `diffuse.map` is drawn
- **THEN** every fragment samples the map at `(0, 0)` and shading is defined

#### Scenario: Alpha mask does not change surviving alpha

- **WHEN** a masked surface is drawn in `'opaque'` or `'mask'` mode with a
  tint alpha below `1`
- **THEN** fragments that survive the mask render fully opaque (output alpha
  `1`), and the mask's own alpha and the tint alpha do not alter that

#### Scenario: Blend mode honors material, vertex, and tint alpha

- **WHEN** a surface is drawn with `alphaMode: 'blend'`, a `diffuse` color
  alpha of `0.5`, vertex-color alpha `0.8`, and tint alpha `1`
- **THEN** the output alpha is `0.4` and the fragment alpha-blends over the
  existing frame content

#### Scenario: Opaque mode saturates fragment alpha

- **WHEN** the same surface with a `diffuse` alpha of `0.5` and vertex alpha
  `0.8` is drawn with the default mode
- **THEN** every surviving fragment renders fully opaque, with no in-place
  blending

#### Scenario: Blend mode ignores the alpha-mask discard

- **WHEN** a material with an `alphaMask` sampling alpha `0` over part of the
  surface is drawn with `alphaMode: 'blend'`
- **THEN** no fragment is discarded by the mask; all fragments alpha-blend per
  the blend equation

#### Scenario: Unlit ignores lights and the lit channels

- **WHEN** a surface with `unlit: true`, a `diffuse` color and map, and a
  non-black ambient is drawn with lights enabled and again with every light
  disabled
- **THEN** both renders are identical and equal the diffuse color × map ×
  albedo, with no ambient/specular/emissive contribution

#### Scenario: Unlit still honors alpha mask and blend

- **WHEN** an unlit surface with an `alphaMask`, `blend: 'additive'`, and the
  default `alphaMode` is drawn
- **THEN** fragments below the mask threshold are discarded and the survivors
  blend additively, exactly as in the lit path

#### Scenario: Directional contribution is shadowed

- **WHEN** a shadowed fragment is lit by a directional light, a point light,
  and a non-black ambient term
- **THEN** only the directional diffuse and specular contributions are reduced
  by `S`; the ambient and point-light contributions are unchanged

#### Scenario: Shadowing off matches the unshadowed equation

- **WHEN** the same lit scene is rendered with shadow mapping disabled and
  with the pre-change lighting equation
- **THEN** both results are identical within the golden tolerance

### Requirement: Lighting CPU reference

The repository SHALL contain a CPU implementation of the F4 lighting equation
independent of the GPU path. It SHALL accept, per shaded fragment, the
material, the material's `alphaMode`, the light set, the world position and
normal, the camera position, the albedo, the per-channel map samples `(rgb)`,
the alpha-mask sample, and the directional-light shadow factor `S` (default
`1`), so that map modulation, the cutout threshold, the alpha-mode
output-alpha rule, and directional shadowing are testable without a GPU. It
SHALL apply the same output-alpha rule as the GPU path: alpha `1` in
`'opaque'` and `'mask'` mode, and the clamped product of `diffuse` alpha ×
albedo alpha × tint alpha in `'blend'` mode. It SHALL apply `S` to the
directional light's diffuse and specular terms exactly as the GPU path does,
and SHALL leave ambient, emissive, and every point-light term unchanged. Unit
tests SHALL assert its values for analytic configurations — ambient-only, a
surface perpendicular to a light (diffuse maximum), the specular peak,
attenuation at exactly `range`, directional-only lighting, emissive-only, a
channel map scaling exactly one channel, the `0.5` alpha-mask cutout
boundary, both alpha-mode outputs, and the directional shadow factor at
`0`, `0.5`, and `1`. These tests SHALL run headless on all four targets as part
of the standard suite, and at least one committed golden scene SHALL confirm
the rendered GPU result agrees with the reference.

#### Scenario: CPU reference is analytically correct

- **WHEN** the CPU reference shades a surface with a normal directly facing a
  unit-color light and a white diffuse material
- **THEN** the diffuse term equals the light contribution and a surface
  facing away yields zero diffuse

#### Scenario: CPU reference applies channel maps

- **WHEN** the CPU reference is given a diffuse map sample of `(0.25, 0.5,
  0.75)` and neutral samples elsewhere
- **THEN** only the diffuse contribution is scaled by that sample and the
  other channels are unchanged

#### Scenario: CPU reference cutout boundary

- **WHEN** the CPU reference is given an alpha-mask sample below `0.5`
- **THEN** it reports the fragment discarded, and at `0.5` or above it reports
  the shaded color with the mode's output alpha

#### Scenario: CPU reference applies the alpha mode

- **WHEN** the CPU reference shades the same fragment once in `'opaque'` mode
  and once in `'blend'` mode with a `diffuse` alpha of `0.5` and an albedo
  alpha of `0.8`
- **THEN** the opaque result carries alpha `1` and the blend result carries
  alpha `0.4`

#### Scenario: CPU reference applies the shadow factor

- **WHEN** the CPU reference shades the same fragment with `S = 0`, `S = 0.5`,
  and `S = 1`, with a directional light and a point light enabled
- **THEN** the directional diffuse/specular terms scale by `S` while the
  ambient, emissive, and point-light terms are unchanged

#### Scenario: GPU agrees with the reference

- **WHEN** a golden scene renders a surface under a known light, material,
  map, alpha-mask, and alpha-mode configuration
- **THEN** the captured pixels match the value computed by the CPU reference
  within the golden tolerance
