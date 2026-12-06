# 0073 — Toon shading is a per-material diffuse transfer on the one mesh shader

Status: Accepted (2026-12, change `add-toon-shading`)

Supports: `vision.md` — PS2-era graphics; ADR 0015 (fixed-function consumer
contract); ADR 0021 (one sokol-shdc shader source); ADR 0026 (one
uniform-driven mesh shader, no permutations); ADR 0068 (ambient as the
shadow tone); ADR 0072 (instanced playback shares `mesh_fs`). Full process
record: `openspec/changes/add-toon-shading/`.

## Context

EFX's lit mesh path is smooth Blinn-Phong. The classic PS2 cel look — a flat
lit side, a flat shadow side, and a controllable terminator — previously
required baking lighting into vertex colours or textures, because the
fixed-function contract forbids script-authored shaders. The engine already
has the two tones artists need: `diffuse` is the lit tone and the effective
ambient (scene or material, with the ambient map/AO) is the shadow tone. What
was missing was a way to shape the `N·L` response between them.

## Decision

- **Toon is a per-material diffuse transfer, not a shading-model enum.**
  `Material.toon` is an optional `{ threshold?, softness? } | null` record.
  Defaults are `threshold: 0.5`, `softness: 0.05`; `softness: 0` is a hard
  step; `null`/absent is exactly the existing Phong result. The material stays
  "Phong with an optional diffuse ramp"; there is no `shading` enum, no model
  registry, and no per-material shader selection.
- **The transfer is applied per light.** For
  `x = max(N·L, 0)`, `e0 = clamp(threshold - softness, 0, 1)`, and
  `e1 = clamp(threshold + softness, 0, 1)`:
  `T(x) = 0` when `x <= 0`; `T(x) = smoothstep(e0, e1, x)` when `e1 > e0`;
  otherwise `T(x) = 1` when `x >= threshold`, else `0`. The F4a diffuse term
  uses `T(x)` in place of `x`, before light colour, attenuation, and the
  directional shadow factor. The `x <= 0` rule preserves the base
  equation's "a light behind the surface contributes nothing" behaviour even
  at `threshold: 0`.
- **Only the diffuse geometric factor changes.** `ambient` remains flat and
  supplies the shadow tone; `emissive` stays flat; `specular` remains
  Blinn-Phong and is not quantized. `alphaMask`, `alphaMode`, `blend`, fog,
  and the final clamp are untouched. `unlit: true` returns before the ramp and
  wins without error.
- **The one-shader strategy is preserved.** `fs_params` gains one
  `toon_params` vec4 (threshold, softness, enabled, reserved); the shader
  branch returns the original `N·L` factor when disabled. No sampler,
  pipeline, shader permutation, record state, or draw call is added. The
  instanced mesh path shares the same fragment shader.
- **The material wire grows 24 → 28 floats.** The flat block appends
  threshold, softness, enabled, and a reserved slot. The five material
  parsers (`prelude.js`, web `core.js`, desktop `api.c`, desktop `api_3d.c`,
  web `bridge_render3d.c`) and the web `createMeshData`/heightfield strides
  move together; `DEFAULT_MATERIAL` keeps toon off.
- **The CPU reference mirrors the same transfer.** `efx_lighting_shade`
  applies `toon_ramp` inside `lighting_term`, so the analytic tests and the
  GPU path use the same formula and boundary rules.

## Consequences

- Existing scenes, materials, glTF imports, and goldens are unchanged when
  `toon` is omitted; the disabled branch is the current arithmetic.
- The lit/shadow tones come from existing fields. A pure two-tone surface is
  `diffuse` for the lit side, a non-black `ambient` for the shadow side, and
  `specular: { color: [0, 0, 0, 1] }` to remove the smooth highlight.
- Multiple lights produce multiple bands because the ramp is per light. One
  dominant directional light gives the classic look; this is an art-direction
  property, not a renderer bug.
- Outline rendering, 1D ramp textures, 3+ tone quantization, toon specular,
  a scene-wide toggle, and glTF toon import remain separate features.
- The material wire is a replicated schema; this ADR accepts the recurring
  cost of adding a field to five parsers plus the web strides, mitigated by
  error-catalog parity tests and a grep sweep.

## Rejected alternatives

- **A global `setToon(...)` scene state.** It would be snapshotted into every
  mesh record, growing the record union and reducing the documented capacity;
  it could not mix toon and Phong surfaces, and it duplicates the material
  model.
- **A `shading: 'phong' | 'toon'` enum or per-material shader permutation.**
  This implies a model registry and per-feature pipeline selection, against
  ADR 0026's one uniform-driven shader and ADR 0015's fixed-function surface.
- **A 1D ramp texture sampled by `N·L`.** It is the period-authentic
  mechanism and more art-directable, but adds a sixth map handle, sampler,
  retention/feedback coverage, filtering/wrap rules, asset authoring, and a
  larger wire. The object-shaped `toon` record leaves room for a future
  `ramp` field; it is not needed for the first two-tone step.
- **Only a scalar threshold with a fixed softness.** The schema cost is the
  same, and the user explicitly wants the terminator width as a parameter.
- **A blend amount (`0 = Phong, 1 = toon`).** It adds a third parameter and a
  mixed term that is neither the clear PS2 look nor pure Phong; not requested.
- **Toon specular / hard highlights.** The user explicitly excluded specular
  changes; leaving Blinn-Phong keeps the specular map and `shininess` meaning
  intact, and black specular is the documented pure-two-tone escape hatch.
- **Outlines (inverted hull or post-process edge detection).** A separate,
  larger feature: extra draws/pipeline or a depth/normal prepass, plus new
  material/draw state. Bundling it would turn a small diffuse transfer into a
  full cartoon-rendering project.
- **Post-process posterize.** It cannot recover per-material `N·L` and would
  quantize UI, text, and 2D as well; it is not the same feature.
- **New shadow/lit colour fields.** `diffuse` and the effective ambient
  already provide the two tones; adding duplicate colour fields would expand
  the wire and create ambiguous precedence with maps and AO.
