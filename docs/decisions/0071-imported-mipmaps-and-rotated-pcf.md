# 0071 — Imported glTF textures are mipmapped and the shadow PCF grid is rotated

Status: Accepted (2026-12, change `gltf-mipmaps-and-soft-shadows`)

Supports: ADR 0034 (texture mipmaps; supersedes its "importer keeps
collapsing" stance), ADR 0066/0067 (fixed directional shadow PCF; refines the
kernel shape), ADR 0020 (golden determinism), ADR 0025 (formats unchanged).

## Context

The engine already builds a deterministic CPU 2×2 box mip chain for
`createTexture({ mipmaps: true })` (ADR 0034), but the glTF importer created
every referenced image with `mipmaps = 0` and cached by `(image, wrap,
filter)`. Real glTF assets therefore aliased as soon as a textured surface
was minified, while script-created textures could opt in.

Directional shadows used a fixed, axis-aligned 3×3 percentage-closer grid
(ADR 0066/0067). Nine taps on a regular lattice produce a nine-level,
visibly banded penumbra and a staircase at the golden's capture scale.

Both are engine-owned filtering defaults with no script surface to preserve.

## Decision

- **Imported textures always opt into the existing CPU chain.**
  `ctx_texture` passes `mipmaps = 1` and the importer texture cache keys on
  `(image, wrap, filter, mipmaps)`. There is no importer or script toggle;
  `createTexture` keeps its `mipmaps: false` default. Imported texture memory
  grows by at most 4/3 of the base image, and alpha-masked cutouts inherit the
  standard mip trade (distant holes thin out; the fixed 0.5 discard and alpha
  routing are unchanged).
- **The shadow kernel is a rotated nine-tap grid.** The same 3×3 lattice,
  comparison sampler, depth bias, normal offset, out-of-map-fully-lit rule and
  `/9` normalization are kept. Each fragment selects one of four literal
  rotation matrices (0°, 22.5°, 45°, 67.5°) by exact screen-space integer
  parity: `ivec2 p = ivec2(gl_FragCoord.xy); idx = (p.x & 1) + 2*(p.y & 1)`.
  No runtime trig and no float hash: the per-pixel pattern is identical on
  every backend so the 2/255 four-target golden comparison can pin it.
  Rotating the square lattice widens the corner reach to √2 texels; the
  slightly softer penumbra is accepted rather than pre-shrinking the axis
  taps.
- **One golden proves each path.** `gltf_mipmaps` renders a generated 64×64
  checker on two primitives sharing one material: a large ground tiled 96×
  (fully minified, converges to the average) and a near swatch with UV 0..1
  (magnified, stays crisp). The checker is 1px and 2×2-periodic, so level 1
  is the uniform average and every higher level is identical; no visible
  pixel sits in a backend-sensitive LOD 0..1 blend (single-plane versions
  with 8px/32× and 1px/32× tiling failed the web golden at 99.2% and 98.9%).
  `shadow_directional` and `shadow_skinned` are re-baselined to the rotated
  penumbra; shadow-free and non-minified glTF goldens must stay
  byte-identical.

## Consequences

- Every imported glTF material now samples trilinearly when minified, with no
  API change and no extra script-visible state. The fixture generator owns the
  test asset, so there is no external licence or download in the gate.
- The shadow look changes by design; a future kernel tweak is a golden
  re-baseline, not a new option. The fixed 2048² map, bias, distance and
  `setShadows` API are untouched.
- The rotation table is a small shader constant array; adding rotations or
  changing the pattern is a golden-visible shader edit.
- Texture memory for imported assets rises at most 33%; mip generation stays
  on the CPU and deterministic (ADR 0034's recipe).

## Rejected alternatives

- **An importer `{ mipmaps }` option.** New API and test surface for no known
  caller; the importer is engine-owned and real assets want mips.
- **Changing `createTexture`'s default.** Re-baselines script-created
  textures and raises memory for scenes that never minify.
- **GPU mip generation.** Not exposed by the pinned Sokol and would break the
  deterministic CPU recipe the golden gate relies on.
- **A continuous hash-based PCF angle.** The rotation would vary with backend
  float evaluation, so the 2/255 four-target comparison could not pin the
  penumbra.
- **A 4×4/16-angle rotation table.** Smoother on paper, but a bigger constant
  table with no measurable gain at the capture scale; the 2×2 pattern is
  already screen-frequency-high.
- **An anisotropic Poisson PCF kernel.** Different cost and footprint for the
  same fixed-quality, no-knob goal.
