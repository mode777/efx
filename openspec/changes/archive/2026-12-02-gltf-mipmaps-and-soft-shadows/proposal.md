# Proposal

## Why

Two engine-owned filters still undersample the same way they did when they
shipped, and both are pure quality losses with no API or design trade-off to
protect:

- The glTF importer creates every referenced image with `mipmaps = 0`
  (`src/resource/gltf.c`), a stance ADR 0034 deferred "until a later change
  says otherwise". Real assets therefore shimmer and alias as soon as a
  textured surface is minified — the opposite of the deterministic CPU box
  chain the engine already ships for `createTexture({ mipmaps: true })`.
- The directional shadow filter is an axis-aligned 3×3 PCF grid. Nine taps on
  a regular lattice produce a nine-level, visibly banded penumbra; the lattice
  is also why the shadow edge stair-steps at the golden's capture scale.

Both fixes are small, contained, and keep the fixed-function contract: imported
textures opt into the existing mip chain, and the existing 9-tap kernel is
rotated per fragment. No script options, no new resources, no new passes.

## What Changes

- **Imported glTF textures opt into the mip chain.** `ctx_texture` creates the
  engine texture with `mipmaps = 1`, so the existing CPU 2×2 box chain
  (ADR 0034) is uploaded and the sampler becomes trilinear. The importer's
  `(image, wrap, filter)` texture cache also keys on the mipmaps flag so the
  cache cannot hand out a chainless texture if a future importer option
  changes. Imported texture memory grows by at most 4/3 of the base image;
  `createTexture` keeps its `mipmaps: false` default.
- **A deterministic minified-texture fixture and golden.** Add a generated
  glTF fixture with a 64×64 checker on a large plane (a low camera angle
  minifies the far half) plus a `gltf_mipmaps` golden. The golden pins the
  mip chain: without mips the far plane shows moiré/aliasing; with mips it
  converges to the average colour. Existing textured goldens use 2×2
  magnified textures and must stay byte-identical.
- **Rotated 3×3 PCF for directional shadows.** Keep the 9 taps, the
  `LESS_EQUAL` comparison sampler, the depth bias, the normal offset, and the
  out-of-map-fully-lit rule. Rotate the tap offsets per fragment by one of four
  **constant rotation matrices** selected by an exact screen-space integer
  index (not a float hash), so every backend applies the same tap pattern.
  This spreads the nine coverage levels off the axis-aligned lattice and
  removes the banded penumbra without adding cost or a script knob.
- **Verification.** Re-baseline the two shadow goldens
  (`shadow_directional`, `shadow_skinned`) and add `gltf_mipmaps`. Confirm
  `gltf_import`, `skin_import`, `skin_pose`, `shadow_skinned`'s untextured
  materials, and every shadow-free golden remain within the established
  tolerance; the existing `mipmaps` golden must stay byte-identical.
- **Spec and decision record.** Delta `gltf-import` (imported textures carry a
  mip chain) and `shadows` (the fixed kernel is the rotated 9-tap grid). Write
  `docs/decisions/0071-imported-mipmaps-and-rotated-pcf.md`, which records
  that ADR 0034's importer stance is superseded and ADR 0066's fixed kernel is
  refined, and index it. No `efx.d.ts`, `docs/api/`, `docs/js-api.md`, prelude,
  or web-bridge changes: no script-visible API moves.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `gltf-import`: the texture-import requirement gains the generated mip chain
  and a minification scenario.
- `shadows`: the fixed shadow-quality requirement now pins a rotated 9-tap
  percentage-closer kernel and a banding-free penumbra scenario.

## Impact

- **Code**: `src/resource/gltf.c` (texture creation flag and cache key);
  `shaders/mesh.glsl` (`efx_shadow_factor` rotation) plus regenerated
  `shaders/mesh.h`; `tools/gen_gltf_fixtures.py` (one new deterministic
  fixture); `tests/CMakeLists.txt` (new scene).
- **Goldens**: 2 re-baselined (`shadow_directional`, `shadow_skinned`), 1 new
  (`gltf_mipmaps`). All shadow-free and all non-minified glTF goldens must be
  byte-identical; the `mipmaps` golden is untouched.
- **Assets**: one small generated 64×64 PNG + `.gltf`/`.bin` under
  `tests/fixtures/resource/gltf/`; no curated gallery asset, no licensing
  work.
- **Risk**: mipmapped alpha-masked cutouts thin out at distance (standard
  mip behaviour, and the importer keeps the 0.5 discard); the texture cache
  key must move with the flag; the rotated PCF footprint widens the penumbra
  slightly (corner taps reach √2 texels) and changes the two shadow goldens by
  design; a continuous random angle would be backend-dependent at the
  2/255 golden tolerance, which is why the rotation table is constant and
  integer-selected.

## Non-goals

- No importer option, per-texture mip toggle, or change to `createTexture`'s
  default; imported textures are mipmapped unconditionally.
- No anisotropic filtering, LOD bias, or sampler-policy changes.
- No shadow resolution, bias, softness, or distance knobs; `setShadows` stays
  the only shadow API.
- No new shadow map size, cascades, point-light shadows, or blurred/VSM
  shadow passes.
- No MSAA, HDR, tonemap, normal maps, or changes to the post chain.
- No new gallery sample; the `gltf_mipmaps` golden is the demonstration.

## Assumptions

- The 64×64 checker fixture is generated deterministically by the existing
  `tools/gen_gltf_fixtures.py` helpers, so the golden has no external asset or
  licence dependency.
- The four constant rotations are enough to break the lattice; the goal is a
  smoother fixed penumbra, not temporal noise or a variable softness.
- `shadow_skinned`'s imported skinned surface has no texture map (the script
  overrides the material), so mipmaps do not affect it; only the PCF change
  moves that golden.
