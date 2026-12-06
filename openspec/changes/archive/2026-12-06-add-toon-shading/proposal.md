# Proposal

## Why

EFX targets PS2-era graphics, but its only lit material is smooth
Blinn-Phong. The classic PS2 cel look — a flat lit side, a flat shadow side,
and a controllable terminator — currently requires baking lighting into vertex
colors or textures, because the fixed-function contract forbids script-authored
shaders (ADR 0015). A small per-material diffuse transfer adds the core look
without a new shader surface, sampler, pipeline, or draw call.

Roadmap position: this is a post-ladder extension of F4's lighting capability,
not a new milestone. All F1–F14 gates are complete.

## What Changes

- Add an optional `Material.toon` value record:
  `{ threshold?: number; softness?: number } | null`, with defaults
  `threshold: 0.5`, `softness: 0.05`, and `null`/absent meaning off. The
  fields are finite numbers in `[0, 1]`; `softness: 0` is a hard two-tone
  step. `toon: {}` is valid and takes the defaults.
- When enabled, the diffuse geometric factor in the existing lit equation
  becomes `T(max(N·L, 0))`, applied **per light**:
  `T(x) = smoothstep(e0, e1, x)` with
  `e0 = clamp(threshold - softness, 0, 1)` and
  `e1 = clamp(threshold + softness, 0, 1)`; when `e1 <= e0`, `T(x)` is a hard
  `step(threshold, x)`. Light color, attenuation, and the directional shadow
  factor still multiply the ramped term.
- The lit tone remains the material's `diffuse` channel × map × albedo; the
  shadow tone remains the effective ambient (material ambient or scene
  ambient) × ambient map × albedo. `emissive` stays flat, `specular` stays
  Blinn-Phong, and `unlit` wins over `toon`.
- Keep one uniform-driven mesh shader: add a `toon_params` uniform and a
  uniform branch, no new sampler, pipeline, shader permutation, or record
  state. The instanced mesh path shares the same fragment shader.
- Grow the material wire from 24 to 28 floats (threshold, softness, enabled,
  reserved) and update every marshalling copy: `src/prelude/prelude.js`,
  `src/web/js/core.js`, `src/api/api.c` (desktop direct parser),
  `src/api/api_3d.c` (desktop wire), and `src/web/bridge_render3d.c` (web
  wire), plus the web `createMeshData`/heightfield strides in
  `src/web/js/audio.js`. Default material state keeps toon off, so existing
  scenes and goldens remain byte-identical.
- Extend the CPU lighting reference with the same ramp and add unit/API/
  error-parity tests. Add a deterministic golden scene with a sphere (curved
  terminator) and a cube or plane (flat faces) covering both a soft band and
  a hard step.
- Update the script API source of truth (`gallery/src/api/efx.d.ts`), the API
  design guidelines (`docs/js-api.md`), the generated `docs/api/` reference,
  and the regenerated `src/prelude/prelude.h`. Add ADR
  `docs/decisions/0073-toon-diffuse-ramp.md` recording the per-material
  transfer-function decision and index it in `docs/decisions/README.md`.

No breaking changes: every new field is optional, absent `toon` preserves the
current Phong result, and no existing resource lifecycle changes.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `lighting`: the material model gains the optional `toon` record and its
  validation/snapshot rules; the F4a lit-shading requirement gains the
  per-light toon diffuse transfer and its precedence against `unlit`; the
  lighting CPU-reference requirement gains the same ramp and analytic cases.
  No new capability is introduced: this is the existing Phong lighting model
  with an optional diffuse transfer.

## Impact

- **Code**: `src/render/render.h` (`efx_material` + wire comment),
  `src/render/render_records.c` (`DEFAULT_MATERIAL`),
  `src/render/render_mesh.c` (`efx_lighting_shade` / `lighting_term`),
  `src/platform/pipeline.c` (`toon_params` upload), `shaders/mesh.glsl` and
  the regenerated `shaders/mesh.h`, the material parsers/validators
  (`src/api/api.c`, `src/api/api_3d.c`, `src/web/bridge_render3d.c`,
  `src/prelude/prelude.js`, `src/web/js/core.js`,
  `src/web/js/audio.js`), and the regenerated `src/prelude/prelude.h`.
- **Script API**: `Material.toon` and a `ToonShading` value record in
  `gallery/src/api/efx.d.ts`; regenerated `docs/api/`; updated
  `docs/js-api.md` material guidance. No new class, resource, or destroy
  lifecycle.
- **Decision record**: new ADR `docs/decisions/0073-toon-diffuse-ramp.md`,
  indexed in `docs/decisions/README.md`. The ADR records why this stays a
  per-material diffuse transfer on the single mesh shader rather than a
  shading-model enum, shader permutation, global toggle, or ramp texture.
- **Verification**: CPU-reference unit tests, API validation tests, desktop/
  web error-catalog parity, a new committed golden scene captured server-side
  under llvmpipe, and the standard four-target gate. No new dependency or
  harness.
- **Out of scope (non-goals)**: outlines (inverted-hull or post-process edge
  detection); 1D ramp textures; toon specular/hard highlights; multi-band
  (3+ tone) quantization; a scene-wide toon toggle; glTF toon-material import;
  applying toon to 2D quads, billboards, or particles; a curated gallery
  showcase (a golden scene only); changing the golden tolerance policy.
