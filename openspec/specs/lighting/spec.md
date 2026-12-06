# lighting Specification

## Purpose

Defines the F4a fixed-function lighting model: the four point-light slots and
the single directional light, the four-channel Phong material object bound per
mesh surface, the exact lit shading result for meshes, and the CPU reference
that verifies the lighting math.

## Requirements

### Requirement: Point light bank

`efx.graphics.setLight(slot, opts)` SHALL configure one of exactly **four** fixed
point-light slots (vision.md fixed limits). `slot` SHALL be an integer `0..3`;
any other value SHALL throw `RangeError` and change nothing. `opts` SHALL be
`null` (disable the slot) or a bag `{ pos, color, range? }`:

- `pos` — required `[x, y, z]` world-space position;
- `color` — required `[r, g, b, a]` normalized floats (the F2 color
  convention); the alpha component SHALL be ignored by lighting;
- `range` — optional attenuation radius: a finite number `>= 0`, default `0`
  meaning **no attenuation** (the light reaches everywhere at full strength).

A malformed bag (missing or non-array `pos`/`color`, wrong element count,
non-number elements, a negative or non-finite `range`, or an unknown field)
SHALL throw `TypeError` and change nothing. Setting a slot SHALL replace that
slot's previous value. All four slots SHALL start disabled, and lights are a
pre-allocated bank — the only slot-based resource (ADR 0011).

#### Scenario: Set and replace a slot

- **WHEN** `setLight(0, A)` is called and later `setLight(0, B)`
- **THEN** slot 0 holds B's values, slots 1–3 are unchanged, and the color
  alpha has no effect on the rendered light

#### Scenario: Lights are disabled by default and `null` disables

- **WHEN** a script sets a light and later calls `setLight(slot, null)`, or
  never sets any light
- **THEN** the slot contributes nothing to shading

#### Scenario: Invalid slot or malformed bag throws

- **WHEN** `setLight(4, opts)` or `setLight(0, { pos: [0, 0], color: [1, 1, 1, 1] })`
  is called
- **THEN** the call throws `RangeError` / `TypeError` respectively and the
  slot's previous state is unchanged

### Requirement: Directional light

`efx.graphics.setDirectionalLight(opts)` SHALL configure the engine's **single**
directional light (vision.md fixed limits). `opts` SHALL be `null` (disable
the light, the startup default) or a bag `{ dir, color }`:

- `dir` — required `[x, y, z]` **direction the light travels**, so the
  direction toward the light used in shading is `normalize(-dir)`;
- `color` — required `[r, g, b, a]` normalized floats; alpha ignored.

A malformed bag (missing or non-array/non-3-element `dir`, zero-length `dir`,
missing/wrong `color`, unknown field) SHALL throw `TypeError` and change
nothing. The directional light contributes no attenuation.

#### Scenario: Directional light illuminates one side

- **WHEN** a lit surface is drawn with `setDirectionalLight({ dir, color })`
  and the same surface is drawn with the light disabled
- **THEN** the lit frame is brighter, with the faces perpendicular to
  `-dir` brightest and faces facing away unlit

#### Scenario: Malformed directional light throws

- **WHEN** `setDirectionalLight({ color: [1, 1, 1, 1] })` or
  `setDirectionalLight({ dir: [0, 0, 0], color: [1, 1, 1, 1] })` is called
- **THEN** the call throws `TypeError` and the previous light state remains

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

### Requirement: Per-surface material binding

Materials SHALL bind to mesh **surfaces**, never to global engine state
(ADR 0024). `Mesh.setSurfaceMaterial(surfaceIndex, mat)` SHALL bind a
snapshot of `mat` to surface `surfaceIndex` of the receiver `mesh`; `mat`
SHALL be a material object or `null` (bind the engine default material). The
receiver MUST be a live Mesh (`TypeError` otherwise), `surfaceIndex` an
integer in `0..surfaceCount-1` (`RangeError` otherwise), and `mat` an object
or `null` (`TypeError` otherwise). The call changes only that surface's
binding. The former free function `efx.graphics.setMeshSurfaceMaterial` SHALL
NOT exist (hard cut, no alias).

`efx.graphics.createMeshData(surfaces, materials?)` SHALL accept an optional positional
`materials` array parallel to `surfaces`: `materials[i]` (a material object
or `null` for the default) becomes surface `i`'s initial binding. When present,
`materials` MUST have exactly one entry per surface (wrong length SHALL throw
`RangeError`; invalid entries SHALL throw `TypeError`). A surface with no
binding, or bound to `null`, SHALL render with the engine **default material**
— white diffuse Phong with no maps and no emissive — and surface bindings
SHALL carry over unchanged at `createMesh`.

#### Scenario: Bind and rebind a surface

- **WHEN** `mesh.setSurfaceMaterial(1, A)` is followed by
  `mesh.setSurfaceMaterial(1, B)`
- **THEN** surface 1 renders with B and the mesh's other surfaces are
  unchanged

#### Scenario: Materials bind at creation

- **WHEN** `createMeshData([s0, s1], [A, null])` is
  used to create a mesh
- **THEN** surface 0 renders with material A and surface 1 renders with the
  default material

#### Scenario: Out-of-range index or wrong length throws

- **WHEN** `mesh.setSurfaceMaterial(2, mat)` is called on a 2-surface
  mesh, or `materials` has fewer/more entries than `surfaces`
- **THEN** the call throws `RangeError` and changes nothing

#### Scenario: No free-function binding remains

- **WHEN** a script reads `efx.graphics.setMeshSurfaceMaterial` after this
  change
- **THEN** it is `undefined`, and binding is reachable only as the
  `Mesh.setSurfaceMaterial` method on a live `Mesh`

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

### Requirement: Fog

`efx.graphics.setFog(opts)` SHALL configure the engine's **single** fog state
(plain value state — no resource, no handle, no destroy). `opts` SHALL be
`null` (disable fog, the startup default) or a bag:

- `color` — required `[r, g, b, a]` normalized floats (the F2 color
  convention); the alpha component SHALL be ignored by fog;
- `mode` — optional `'linear'` (default), `'exp'`, or `'exp2'`;
- `near`, `far` — required when `mode` is `'linear'` (not permitted otherwise):
  finite numbers with `0 <= near < far`;
- `density` — required when `mode` is `'exp'` or `'exp2'` (not permitted
  otherwise): a finite number `> 0`.

A malformed bag (missing `color`, a non-array or wrong-length `color`,
non-number elements, an unknown mode string, a mode/option mismatch, an
out-of-range `near`/`far`/`density`, or an unknown field) SHALL throw
`TypeError` / `RangeError` following the option-bag conventions and change
nothing. A successful call SHALL replace the entire previous fog state.
`efx.graphics.setFog(null)` SHALL disable fog.

Fog SHALL affect **mesh draws only** (including skinned meshes and
heightfields, which draw through the mesh path). Billboards, particles, and
2D quads SHALL be unaffected. **Unlit materials SHALL be unaffected by fog** —
the unlit shading result is fog-free (skyboxes render unlit and must stay
crisp above a fogged scene).

Fog SHALL be distance-based and applied after lighting in the lit path:
with `d` the distance from the camera position to the fragment world
position, the fog factor SHALL be

- `linear`: `clamp((d - near) / (far - near), 0, 1)`;
- `exp`: `1 - exp(-density * d)`;
- `exp2`: `1 - exp(-(density * d)^2)`;

and the fragment color SHALL be `mix(litColor, fogColor.rgb, factor)` with
alpha unchanged. At `d <= near` the linear factor SHALL be 0 (no fog) and the
factor SHALL increase monotonically with `d` for every mode.

Fog state SHALL be value-snapshotted into each mesh record at record time
(ADR 0019): a `drawMesh` call SHALL be fogged with the fog state active when
it was recorded, and a mid-frame `setFog` SHALL affect only later records.
`efx_render_reset_state()` SHALL restore fog to disabled.

#### Scenario: Linear fog ramps near to far

- **WHEN** linear fog with `near = 10`, `far = 50` is set and a mesh is drawn
  spanning distances 0..60 from the camera
- **THEN** fragments at distance <= 10 are unfogged, fragments at distance
  >= 50 are fully fogColor, and in-between fragments blend monotonically

#### Scenario: Exp and exp2 density fog

- **WHEN** `mode: 'exp2'` with `density: 0.05` is set and a mesh is drawn
- **THEN** the fog factor at distance `d` is `1 - exp(-(0.05*d)^2)`,
  approaching fogColor asymptotically with distance

#### Scenario: Null disables and startup default is off

- **WHEN** a script never calls `setFog`, or calls `setFog(...)` then
  `setFog(null)`
- **THEN** all mesh draws render without fog

#### Scenario: Unlit surfaces ignore fog

- **WHEN** fog is enabled and a mesh surface with `unlit: true` is drawn next
  to a lit surface at the same distance
- **THEN** the lit surface blends toward fogColor and the unlit surface does
  not change

#### Scenario: Record-time snapshot

- **WHEN** a frame calls `drawMesh(A)`, then `setFog(different)`, then
  `drawMesh(B)`
- **THEN** A plays back with the earlier fog state and B with the later one

#### Scenario: Invalid bags throw and change nothing

- **WHEN** `setFog({ near: 0, far: 10 })` (missing color),
  `setFog({ color: [1,1,1,1], near: 10, far: 5 })` (inverted range),
  `setFog({ color: [1,1,1,1], density: -1 })` (mode mismatch / bad density),
  or `setFog({ color: [1,1,1,1], mode: 'linear', density: 0.1 })` (option
  not permitted in mode) is called
- **THEN** the call throws and the previous fog state is unchanged

#### Scenario: Fog stays on the mesh path only

- **WHEN** fog is enabled and a scene draws a mesh, a billboard, a particle
  system, and a 2D quad
- **THEN** only the mesh is attenuated toward fogColor

#### Scenario: CPU reference matches the shader contract

- **WHEN** the fog factor math is applied by the CPU reference for a given
  fog state and view distance
- **THEN** the result equals the shader-side formula above (unit-test parity,
  mirroring the lighting CPU reference)

### Requirement: Scene ambient light

`efx.graphics.setAmbientLight(color)` SHALL configure the engine's single scene
ambient light. `color` SHALL be a `Color` (`[r, g, b, a]` normalized floats, or
the accepted 3-component opaque form; alpha is ignored by lighting) or `null`
(disable the scene ambient, the startup default). A colour of the wrong type
SHALL throw `TypeError`; a wrong-length or out-of-range colour SHALL throw
`RangeError`; the call SHALL change nothing. A successful call SHALL replace the
entire previous scene ambient.

Scene ambient SHALL be plain persistent state like the light bank and fog: it
SHALL persist across frames until changed, and `efx_render_reset_state()` SHALL
restore it to disabled (black). It SHALL NOT occupy a point- or
directional-light slot, so the fixed 4-point + 1-directional limits are
unchanged.

Scene ambient SHALL be value-snapshotted into each mesh record at record time
(ADR 0019): a `drawMesh` call SHALL use the scene ambient active when it was
recorded, and a mid-frame `setAmbientLight` SHALL affect only later records.

For a lit mesh surface, the **effective ambient colour** SHALL be the bound
material's ambient colour when the material supplies one, and otherwise the
scene ambient captured in the draw record. The material's ambient map, when
present, SHALL multiply the effective colour, so the ambient term is
`effectiveColor × M_ambient × albedo`. An omitted ambient colour therefore
inherits the scene ambient; an explicit ambient colour — including black —
replaces it for that surface. The material's supplied-colour decision SHALL be
fixed at binding time; the scene ambient SHALL be fixed per draw record.

Scene ambient SHALL affect lit mesh surfaces only. It SHALL NOT affect 2D
quads, billboards, or particles, and unlit materials SHALL ignore it exactly as
they ignore every other light. It SHALL be unshadowed — the directional shadow
factor SHALL NOT scale it — and SHALL be applied before fog.

#### Scenario: Scene ambient lights a surface that omits material ambient

- **WHEN** `setAmbientLight([0.1, 0.2, 0.3, 1])` is called and a default-material
  lit surface is drawn with every point and directional light disabled
- **THEN** every fragment is the flat scene colour × the albedo, and the same
  surface with the scene ambient disabled is black

#### Scenario: Material ambient overrides the scene ambient

- **WHEN** the scene ambient is set and two otherwise identical lit surfaces
  are drawn, one with `ambient: { color: [0.05, 0.05, 0.05, 1] }` and one
  without an ambient colour
- **THEN** the first renders with its own ambient colour and the second with
  the scene colour

#### Scenario: Ambient map modulates the effective colour

- **WHEN** a material supplies an ambient map but no ambient colour and the
  scene ambient is set
- **THEN** the surface's ambient term is scene colour × map sample × albedo,
  while `ambient: { color, map }` uses the material colour instead

#### Scenario: Null disables and startup default is black

- **WHEN** a script never calls `setAmbientLight`, or calls it and later passes
  `null`
- **THEN** lit surfaces without a material ambient colour receive no ambient
  contribution

#### Scenario: Invalid scene ambient throws

- **WHEN** `setAmbientLight([0.1, 0.2])` or `setAmbientLight('blue')` is called
- **THEN** the call throws `RangeError` / `TypeError` respectively and the
  previous scene ambient is unchanged

#### Scenario: Record-time snapshot

- **WHEN** a frame draws mesh A, changes the scene ambient, then draws mesh B
- **THEN** A plays back with the earlier scene ambient and B with the later one,
  including when their surfaces are replayed from the transparent pass

#### Scenario: Unlit and non-mesh draws ignore scene ambient

- **WHEN** scene ambient is enabled and a frame draws an unlit mesh, a 2D quad,
  a billboard, and a particle system
- **THEN** none of them differs from the same frame with scene ambient disabled

#### Scenario: Ambient is unshadowed and fogged

- **WHEN** a directional shadow covers a lit surface with scene ambient and fog
  enabled
- **THEN** the ambient term is not scaled by the shadow factor, and the
  resulting colour is still blended toward the fog colour by distance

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
