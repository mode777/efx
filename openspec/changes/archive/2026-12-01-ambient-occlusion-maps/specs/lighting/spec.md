# Spec Delta

## MODIFIED Requirements

### Requirement: Phong material model
A material is a **JS-managed** plain object (ADR 0011; no native class, no
`destroy()`) with four optional Phong channels plus optional `unlit` and
`alphaMode` flags.
Channel values are snapshotted by the engine when the material is bound —
later mutation of the script object MUST NOT change the bound material.
Channel maps are held by **handle** (ADR 0019) and the referenced Textures and
RenderTargets are retained by the engine while bound (see below). Omitted
channels or fields take documented defaults:

- `ambient: { color?, map?, mapChannel?, strength?, uvSet? }` — no material
  ambient colour by default, meaning the surface inherits the scene ambient
  (itself black by default), and no map. A supplied `color` replaces the scene
  ambient colour for that surface; a `map` supplies the channel sample and may
  be present with or without a colour. `mapChannel` SHALL be `'rgb'` (default)
  or `'r'`: `'rgb'` modulates all three ambient channels with the sampled
  texel, while `'r'` uses only the sampled red channel as a scalar for all
  three channels, for AO and packed occlusion textures. `strength` SHALL be a
  finite number in `[0, 1]` (default `1`) applied as
  `mix((1, 1, 1), sample, strength)`. `uvSet` SHALL be `0` (default, the
  surface's `uvs`) or `1` (the surface's `uvs1`). `mapChannel`, `strength`,
  and `uvSet` are valid only when `map` is present. An `ambient` channel
  object with neither `color` nor `map` is invalid;
- `diffuse: { color, map? }` — default color white `[1, 1, 1, 1]`, no map;
- `specular: { color, shininess?, map? }` — default color black
  `[0, 0, 0, 1]`, `shininess` default `32`, no map;
- `emissive: { color, map? }` — default color black `[0, 0, 0, 1]`, no map;
- `alphaMask?` — an optional material-level live `Texture` or live
  `RenderTarget` (F5a); default none;
- `blend?` — an optional blend mode string (`'alpha'` | `'additive'` |
  `'subtractive'`) selecting how the surfaces bound to this material combine
  with the existing frame content; absent or `null` means the surface uses the
  frame's blend render state at draw record time (see the `2d-layer` blending
  requirement). The blend equation is orthogonal to `alphaMode`: it selects
  how fragments combine inside whichever pass `alphaMode` routes the surface
  to, and never selects the pass itself.
- `unlit?` — an optional boolean (default `false`). When `true`, the surface
  is shaded without the lighting equation and without any light contribution:
  its color is the `diffuse` channel color multiplied by the `diffuse` map
  sample and the albedo (see the F4a lit shading requirement). `alphaMask`,
  `alphaMode`, and `blend` still apply; `ambient`, `specular`, `emissive`, every
  point/directional light, and the scene ambient are ignored.
- `alphaMode?` — an optional transparency-mode string selecting the render
  path the surface takes (see the `3d-core` whole-mesh drawing requirement for
  the playback routing): `'opaque'` (the default), `'mask'` (the alpha-scissor
  path — full rendering path with depth writing, fragments sampling
  `alphaMask` alpha below `0.5` discarded), or `'blend'` (the transparent
  path — drawn last in the pass, depth-sorted, no depth writing, fragment
  alpha honored). Absent or `null` means `'opaque'`.

Each supplied channel `color` SHALL be a `[r, g, b, a]` array of normalized
floats. The `ambient` channel MAY omit `color` when it supplies a `map`; every
other channel SHALL require `color`. The channel alphas are ignored by shading
**except** the `diffuse` alpha in `'blend'` mode, where it multiplies the
fragment alpha (see the F4a lit shading requirement). `shininess` SHALL be a
finite number `> 0`. A `map` field and the material-level `alphaMask`, when
present, MUST be a live `Texture` or a live `RenderTarget` (F5a). A non-object
material, an unknown field, a wrong-typed or wrong-length `color`, an `ambient`
channel with neither `color` nor `map`, a non-number `shininess`, a
wrongly-typed `map`/`alphaMask`, a non-boolean `unlit`, or a destroyed `Texture`
or destroyed `RenderTarget` passed as a map SHALL throw `TypeError`; a `blend`
that is present and is neither one of the three mode strings nor `null` SHALL
throw `TypeError`; an `alphaMode` that is present and is neither `'opaque'`,
`'mask'`, `'blend'`, nor `null` SHALL throw `TypeError`; a non-positive or
non-finite `shininess` SHALL throw `RangeError`; the call that was passed the
material SHALL record nothing.
An `ambient.mapChannel` that is present and is neither `'rgb'` nor `'r'`, a
non-number `strength`, a non-number `uvSet`, or any of
`mapChannel`/`strength`/`uvSet` supplied without `map` SHALL throw
`TypeError`; a `strength` that is non-finite or outside `[0, 1]`, or a `uvSet`
that is not `0` or `1`, SHALL throw `RangeError`.
The material snapshot SHALL record whether the ambient channel supplied a
colour. A supplied colour SHALL continue to replace the scene ambient for that
surface even if the scene value later changes; an omitted colour SHALL follow
the scene ambient captured with each draw record.
`map`/`alphaMask` were rejected as unknown in F4a and are now accepted.

The engine SHALL **retain** each bound map's `Texture` or `RenderTarget`:
calling `destroy()` on the bound resource releases the script's handle, and
the native storage is released only once no material binding references it —
i.e. after the surface is rebound without that map, bound to `null`, or the
owning mesh is destroyed. A bound map therefore never becomes a dangling
handle. An omitted or `null` map means no modulation.

#### Scenario: Omitted channels take defaults
- **WHEN** `mesh.setSurfaceMaterial(0, {})` is called
- **THEN** the surface uses the default white-diffuse Phong material with no maps, no alpha mask, no unlit flag, no blend override, `alphaMode` `'opaque'`, and no material ambient colour — inheriting the scene ambient, which is black by default

#### Scenario: Specular channel accepts color and shininess
- **WHEN** a material sets `specular: { color: [1, 1, 1, 1], shininess: 64 }`
- **THEN** the surface's specular highlight is sharper than with the default shininess of 32

#### Scenario: Material object is snapshotted
- **WHEN** a material is bound, its script object is then mutated (including swapping its `map`), and the frame renders
- **THEN** the surface renders with the values and map handles at binding time, including whether the ambient channel supplied a colour

#### Scenario: Channel map modulates the channel
- **WHEN** a surface is drawn first with no map and then with a per-channel map whose sampled texels are darker than white
- **THEN** that channel's contribution is multiplied by the sampled texel colors, and the no-map case is the brightest

#### Scenario: Alpha mask cuts out below the threshold
- **WHEN** a material with an `alphaMask` whose alpha is `0` over part of the surface and `1` over the rest is drawn
- **THEN** fragments sampling mask alpha below `0.5` are not written, the rest show the lit surface, and the mask RGB is ignored

#### Scenario: Material blend is snapshotted at binding
- **WHEN** a material with `blend: 'additive'` is bound to a surface and the
  script object's `blend` is later changed before the surface is drawn
- **THEN** the surface's recorded draw uses `'additive'`, the value at binding
  time, and a surface whose material omits `blend` uses the frame's blend
  render state at record time

#### Scenario: Invalid blend throws
- **WHEN** a material sets `blend: 'multiply'` or `blend: 1`
- **THEN** the binding call throws `TypeError` and the surface's previous
  binding is unchanged

#### Scenario: Unlit accepts only a boolean
- **WHEN** a material sets `unlit: 1` or `unlit: 'yes'`
- **THEN** the binding call throws `TypeError` and the surface's previous
  binding is unchanged

#### Scenario: Alpha mode validates and defaults to opaque
- **WHEN** a material sets `alphaMode: 'blend'`, `alphaMode: 'mask'`, or omits
  it, and another material sets `alphaMode: 'multiply'` or `alphaMode: 1`
- **THEN** the valid materials bind with the named mode (`'opaque'` when
  omitted or `null`), and the invalid ones throw `TypeError` leaving the
  surface's previous binding unchanged

#### Scenario: Alpha mode is snapshotted at binding
- **WHEN** a material with `alphaMode: 'blend'` is bound to a surface and the
  script object's `alphaMode` is later changed before the surface is drawn
- **THEN** the surface's recorded draw routes by `'blend'`, the value at
  binding time

#### Scenario: Bound map texture is retained
- **WHEN** a live `Texture` is bound as a map and the script then calls `Texture.destroy()` while the binding is in effect, and later re-binds the surface without that map
- **THEN** drawing before the rebind still shades with the map and does not throw, and the native storage is released only after the rebind

#### Scenario: Bound map render target is retained
- **WHEN** a live `RenderTarget` is bound as a map, `destroy()` is called on it while the binding is in effect, and the surface is later rebound without that map
- **THEN** drawing before the rebind still shades with the target's contents and does not throw, and the native storage is released only after the rebind

#### Scenario: Invalid material throws
- **WHEN** a material has a `map` that is not a live `Texture` or live `RenderTarget` (a number, a destroyed texture, a destroyed render target), a channel color with three elements, an empty `ambient` channel, or `specular: { shininess: 0 }`
- **THEN** the binding call throws `TypeError` / `RangeError` and the surface's previous binding is unchanged

#### Scenario: Ambient colour is optional when a map is supplied
- **WHEN** a material binds `ambient: { map }` without a colour
- **THEN** the binding succeeds, and the surface's ambient term uses the scene ambient colour multiplied by the map sample; a material that also supplies `ambient.color` uses that colour instead

#### Scenario: Explicit ambient colour overrides the scene
- **WHEN** the scene ambient is non-black and a surface binds
  `ambient: { color: [0, 0, 0, 1] }`
- **THEN** that surface contributes no ambient term, while a surface that omits
  the ambient colour continues to use the scene ambient

#### Scenario: Empty ambient channel throws
- **WHEN** a material binds `ambient: {}`
- **THEN** the binding call throws `TypeError` and the surface's previous
  binding is unchanged

#### Scenario: Ambient map options validate
- **WHEN** a material binds `ambient: { map, mapChannel: 'r', strength: 0.5, uvSet: 1 }`, or binds an ambient map with `mapChannel: 'g'`, `strength: 2`, `strength: 'half'`, or `uvSet: 2`
- **THEN** the first binding succeeds, and the invalid option forms throw
  `TypeError` or `RangeError` respectively and leave the surface's previous
  binding unchanged

#### Scenario: Ambient map options require a map
- **WHEN** a material binds `ambient: { color: [0.2, 0.2, 0.2, 1], mapChannel: 'r' }`, `strength: 0.5`, or `uvSet: 1` without an ambient `map`
- **THEN** the binding call throws `TypeError` and the surface's previous
  binding is unchanged

### Requirement: F4a lit shading

`drawMesh` playback SHALL shade each fragment with the F4 Phong equation — the
F4a base extended by F4b per-channel maps and alpha masks — evaluated per
fragment from the surface normal interpolated across the triangle and
normalized. The surface **albedo** SHALL be the surface's vertex color
(default opaque white) multiplied component-wise by the `drawMesh` tint
(default opaque white). With `N` the unit world normal, `V` the unit direction
to the camera, `uv0` the surface's interpolated `uvs` coordinate (`(0, 0)`
when absent), and `uv1` the surface's interpolated `uvs1` coordinate (falling
back to `uv0` when absent), the channel map samples are defined as:

- `uv_ambient = material.ambient.uvSet == 1 ? uv1 : uv0`;
- `S_ambient = material.ambient.map ? texture(material.ambient.map,
  uv_ambient) : (1, 1, 1)`;
- `M_ambient = mix((1, 1, 1), material.ambient.mapChannel == 'r' ?
  (S_ambient.r, S_ambient.r, S_ambient.r) : S_ambient.rgb,
  material.ambient.strength)`;
- `M_c = channel.map ? texture(channel.map, uv0).rgb : (1, 1, 1)` for
  `diffuse`, `specular`, and `emissive`.

`strength` defaults to `1`, so an absent ambient map or an omitted strength
leaves `M_ambient = (1, 1, 1)`. `mapChannel` defaults to `'rgb'`, so existing
ambient maps are unchanged. Each enabled light contributes:

- **ambient** = `effectiveAmbientColor × M_ambient × albedo` (flat,
  independent of lights), where `effectiveAmbientColor` is the bound material's
  ambient colour when the material supplies one and otherwise the scene ambient
  captured in the draw record (see the Scene ambient light requirement);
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
`texture(alphaMask, uv0).a` and be **discarded** when that value is `< 0.5`;
otherwise the fragment is written with output alpha `1` — the mask never
modulates the output alpha and no alpha blending or dithering is applied by
the mask.

When the material has `unlit: true`, the surface SHALL bypass the entire
lighting equation and the light bank: the final fragment color SHALL be the
**unlit color** `material.diffuse.color × M_diffuse × albedo`, clamped to
`[0, 1]`. The `alphaMask`, the `alphaMode` output-alpha rule, and the blend
mode SHALL behave exactly as in the lit path; `ambient`, `specular`,
`emissive`, every point/directional light, and the scene ambient SHALL have no
effect. A material with `unlit: true` and no `diffuse.map` therefore renders
its `diffuse` color scaled by the albedo, and a material with no lights enabled
but `unlit: false` continues to render its lit result (which is black except
for its emissive term when the scene ambient is black). An unlit surface SHALL
NOT receive shadows.

A surface without `normals` SHALL use the F3 default normal `(0, 0, 1)` in
object space. A surface without `uvs` SHALL use `(0, 0)` for `uv0`; a surface
without `uvs1` SHALL use `uv0` for `uv1`. Therefore a surface with neither set
samples every map at `(0, 0)`. Absent maps contribute the neutral factor `1`,
so a material that binds no maps shades exactly as in F4a.

2D quad records SHALL be unaffected and the committed F2 goldens SHALL remain
valid. Because absent maps are neutral, `unlit` defaults to `false`, the scene
ambient defaults to black, and shadow mapping defaults to disabled, the
committed F3 and F4a goldens SHALL remain byte-identical for fully opaque
materials. With every light disabled and the scene ambient black, a
default-material surface renders black except for its emissive term; with a
non-black scene ambient it renders that ambient term instead.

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
- **THEN** the highlight appears at the expected surface location

#### Scenario: Point light attenuation falls to zero at range

- **WHEN** a point light with `range` is moved from the surface to beyond it
- **THEN** its contribution decreases linearly and reaches zero at the range

#### Scenario: Emissive is not modulated

- **WHEN** an emissive material is drawn with a non-white albedo
- **THEN** the emissive color is added unchanged by the albedo

#### Scenario: Default material with no lights is black

- **WHEN** a default-material surface is drawn with every light disabled and
  the scene ambient black
- **THEN** it renders black except for its emissive term, and a non-black scene
  ambient makes it render that ambient × albedo instead

#### Scenario: Diffuse map is sampled by uv

- **WHEN** a surface with a `diffuse.map` is drawn
- **THEN** the map is sampled at the interpolated uv and scales the diffuse
  color

#### Scenario: Absent map is neutral

- **WHEN** a material binds no maps
- **THEN** every `M_c` is `(1, 1, 1)` and the result matches the F4a equation

#### Scenario: A surface without uvs samples at zero

- **WHEN** a textured surface has no `uvs`
- **THEN** every map samples at `(0, 0)`

#### Scenario: Alpha mask does not change surviving alpha

- **WHEN** a mask cuts out part of a surface in `'mask'` mode
- **THEN** surviving fragments still carry output alpha `1`

#### Scenario: Blend mode honors material, vertex, and tint alpha

- **WHEN** a `'blend'` material with diffuse alpha `0.5`, vertex alpha `0.8`,
  and tint alpha `0.5` is drawn
- **THEN** the fragment output alpha is `0.2`

#### Scenario: Opaque mode saturates fragment alpha

- **WHEN** the same alphas are used in `'opaque'` mode
- **THEN** the output alpha is `1`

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

#### Scenario: Ambient map samples the selected uv set

- **WHEN** a material binds an ambient map with `uvSet: 1` and the surface has
  different `uvs` and `uvs1` coordinates for the same fragment
- **THEN** the ambient map is sampled at the interpolated `uvs1` coordinate,
  while the diffuse, specular, emissive, and alpha-mask maps continue to sample
  `uvs`

#### Scenario: Ambient map red channel is scalar

- **WHEN** an ambient map with `mapChannel: 'r'` samples a texel whose red
  channel is `0.2` and whose green and blue channels are `1`
- **THEN** the ambient term treats the sample as `(0.2, 0.2, 0.2)`, not
  `(0.2, 1, 1)`

#### Scenario: Ambient map strength scales only ambient

- **WHEN** the same surface is drawn with an ambient map at `strength: 1` and
  again at `strength: 0.5`, with a directional light and an emissive term
  enabled
- **THEN** the ambient contribution moves toward neutral by half while the
  directional and emissive contributions are unchanged

### Requirement: Lighting CPU reference

The repository SHALL contain a CPU implementation of the F4 lighting equation
independent of the GPU path. It SHALL accept, per shaded fragment, the
material, the material's `alphaMode`, the light set (including the scene
ambient), the world position and normal, the camera position, the albedo, the
per-channel map samples `(rgb)` with the ambient sample already resolved for
the ambient map's channel and UV-set selection, the alpha-mask sample, and the
directional-light shadow factor `S` (default `1`), so that map modulation, the
cutout threshold, the alpha-mode output-alpha rule, and directional shadowing
are testable without a GPU. It SHALL apply the material's ambient map
`strength` as `mix((1, 1, 1), ambientSample, strength)`. It SHALL resolve the
ambient term with the same precedence as the GPU path: the material's ambient
colour when supplied, otherwise the light set's scene ambient, multiplied by
the effective ambient map sample and the albedo. It SHALL apply the same
output-alpha rule as the GPU path: alpha `1` in `'opaque'` and `'mask'` mode,
and the clamped product of `diffuse` alpha × albedo alpha × tint alpha in
`'blend'` mode. It SHALL apply `S` to the directional light's diffuse and
specular terms exactly as the GPU path does, and SHALL leave ambient, emissive,
and every point-light term unchanged. Unit tests SHALL assert its values for
analytic configurations — ambient-only, scene-ambient inheritance, material
ambient override, a map-only ambient channel, ambient map strength, a surface
perpendicular to a light (diffuse maximum), the specular peak, attenuation at
exactly `range`, directional-only lighting, emissive-only, a channel map
scaling exactly one channel, the `0.5` alpha-mask cutout boundary, both
alpha-mode outputs, and the directional shadow factor at `0`, `0.5`, and `1`.
These tests SHALL run headless on all four targets as part of the standard
suite, and at least one committed golden scene SHALL confirm the rendered GPU
result agrees with the reference.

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

#### Scenario: CPU reference resolves ambient precedence

- **WHEN** the CPU reference shades a surface with no material ambient colour
  and a non-black scene ambient, and again with an explicit material ambient
  colour
- **THEN** the first uses the scene value and the second uses the material
  value, each multiplied by the effective ambient map sample and the albedo

#### Scenario: CPU reference applies ambient map strength

- **WHEN** the CPU reference shades a fragment with an ambient map sample of
  `(0.2, 0.2, 0.2)` at `strength: 1`, `strength: 0.5`, and `strength: 0`, with
  a directional light and an emissive term enabled
- **THEN** the ambient term is multiplied by `0.2`, `0.6`, and `1`
  respectively, while the directional and emissive terms are unchanged

#### Scenario: GPU agrees with the reference

- **WHEN** a golden scene renders a surface under a known light, material,
  map, alpha-mask, and alpha-mode configuration
- **THEN** the captured pixels match the value computed by the CPU reference
  within the golden tolerance

## ADDED Requirements

### Requirement: Ambient occlusion via the ambient channel

Ambient occlusion SHALL be expressed through the existing ambient material
channel, not through a separate material channel. A material SHALL bind an AO
map as `ambient: { map: aoTexture, mapChannel: 'r', strength?, uvSet? }`.
`mapChannel: 'r'` SHALL sample the map's red channel as a scalar visibility
value; `strength` (default `1`) SHALL blend the sample toward fully unoccluded
as `mix(1, sample, strength)`; `uvSet` (default `0`) SHALL select the surface's
`uvs` or `uvs1` coordinate. The resulting factor SHALL multiply only the
ambient term defined by the F4a lit shading requirement. It SHALL NOT multiply
direct diffuse, direct specular, emissive, the directional shadow factor, or
the output alpha.

AO SHALL require a non-black effective ambient colour — the scene ambient or
an explicit material ambient colour — to be visible. A missing ambient map or
a `strength` of `0` SHALL leave the ambient term unchanged. AO SHALL be
applied before fog. Unlit materials SHALL ignore AO, and 2D quads, billboards,
and particles SHALL be unaffected.

#### Scenario: Ambient-only surface shows AO

- **WHEN** a lit surface with a non-black ambient colour, every point and
  directional light disabled, and an ambient map with `mapChannel: 'r'` and
  `strength: 1` is drawn
- **THEN** the texel's red value scales the ambient term, so dark map texels
  render darker than the flat ambient colour and white texels render at the
  flat colour

#### Scenario: AO leaves direct and emissive terms unchanged

- **WHEN** the same surface is drawn once without an ambient map and once with
  an AO ambient map, with a directional light, a point light, and an emissive
  term enabled
- **THEN** only the ambient contribution differs; the directional, point-light,
  and emissive contributions are identical

#### Scenario: AO strength floors the darkening

- **WHEN** an AO map samples red `0` and the material uses `strength: 0.5`
- **THEN** the effective ambient factor is `0.5`, so the ambient term is half
  the unoccluded value rather than black; `strength: 0` leaves it fully
  unoccluded

#### Scenario: AO red channel ignores packed green and blue

- **WHEN** an AO texture has red `0.2`, green `1`, and blue `1` at a texel and
  is bound with `mapChannel: 'r'`
- **THEN** the ambient term is `0.2 ×` the effective ambient colour, not a
  color-tinted `(0.2, 1, 1)` result

#### Scenario: AO samples UV1 when requested

- **WHEN** a surface has different `uvs` and `uvs1` patterns and its ambient
  map uses `uvSet: 1`
- **THEN** the AO pattern follows `uvs1`, while the same material with
  `uvSet: 0` follows `uvs`

#### Scenario: AO is neutral when absent or strength zero

- **WHEN** a material has no ambient map, or has an AO map with `strength: 0`
- **THEN** the rendered result matches the same material without AO

#### Scenario: Unlit ignores AO

- **WHEN** a material with `unlit: true` and an ambient AO map is drawn, and
  the same unlit material without the AO map is drawn
- **THEN** both renders are identical and show only the unlit diffuse result

#### Scenario: AO is unshadowed

- **WHEN** a directional shadow covers a lit surface whose ambient term has an
  AO map
- **THEN** the shadow factor does not scale the ambient term, and AO still
  applies to the ambient contribution
