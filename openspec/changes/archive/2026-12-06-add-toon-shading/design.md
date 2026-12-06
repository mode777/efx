# Design

## Context

See `proposal.md` for motivation and the `lighting` delta for the required
behavior. The relevant current state:

- One canned mesh shader (`shaders/mesh.glsl`) drives both the per-record and
  instanced mesh paths; per-surface material values arrive as fragment
  uniforms (ADR 0021, ADR 0026, ADR 0072).
- `efx_material` is a plain JS-managed snapshot with four Phong channels, five
  map handles, `blend`, `unlit`, `alphaMode`, and ambient-map options. It is
  marshalled as a 24-float block plus a 5-double map vector.
- The material schema is replicated across five parsers/validators:
  `src/prelude/prelude.js`, `src/web/js/core.js`, `src/api/api.c` (desktop
  direct object path), `src/api/api_3d.c` (desktop wire), and
  `src/web/bridge_render3d.c` (web wire). `src/web/js/audio.js` carries the
  matching float-block strides.
- The CPU lighting reference (`efx_lighting_shade` in
  `src/render/render_mesh.c`) transcribes the same equation for GPU-free tests.
- Golden images use the settled 2/255-per-channel, 99.5%-of-pixels policy and
  render at `sample_count = 1` (ADR 0020).

The user has already settled the scope decisions: per-material, a
`threshold`/`softness` API, a softness parameter, no toon specular, and no
outlines.

## Goals / Non-Goals

**Goals:**

- Add the PS2-style two-tone diffuse transfer as a per-material option.
- Keep the one-shader, uniform-driven, fixed-function architecture intact.
- Keep `toon` off by default so existing scenes and goldens are unchanged.
- Make the GPU and CPU-reference math identical and testable.
- Cover both a soft terminator and a hard step.

**Non-Goals:**

- Outlines, ramp textures, 3+ tone quantization, toon specular, a scene-wide
  toggle, glTF toon import, or applying toon outside the lit mesh path.
- A curated gallery sample. A deterministic golden scene is the visual proof.
- Changing the golden tolerance policy or adding MSAA.
- Refactoring the five material-schema copies into one mechanism.

## Decisions

### D1 — Per-material `toon` value record, not a shading-model enum

Add `Material.toon?: ToonShading | null` with
`ToonShading = { threshold?: number; softness?: number }`. The material stays
"Phong with an optional diffuse transfer"; it does not grow a `shading`
enum or a model registry.

Why:

- It matches the existing `unlit` / `alphaMode` / `blend` style of optional
  material fields.
- It allows toon characters and Phong environments in one scene.
- It keeps the material data on the Mesh, not in every display-list record,
  so the 64 MB record budget is untouched.
- A `shading: 'toon'` enum implies future models and per-material shader
  selection, which would fight ADR 0026 and ADR 0015.

Alternatives rejected:

- **Global `setToon(...)` scene state** — cheaper API surface, but it would be
  snapshotted into every mesh record (growing the record union), could not mix
  looks, and duplicates the material model.
- **`DrawMeshOptions.toon` override** — per-draw rather than per-surface,
  inconsistent with appearance living on materials.
- **A new `toon-shading` capability** — this is an extension of the existing
  Phong lighting model, not a separate capability.

### D2 — `threshold` + `softness`, with a hard step at `softness: 0`

Defaults: `threshold: 0.5`, `softness: 0.05`. Both are finite numbers in
`[0, 1]`; `toon: {}` takes both defaults; `null`/absent is off.

The transfer, for `x = max(N·L, 0)`:

```
e0 = clamp(threshold - softness, 0, 1)
e1 = clamp(threshold + softness, 0, 1)

T(x) = 0                                      when x <= 0
T(x) = smoothstep(e0, e1, x)                 when e1 > e0
T(x) = x >= threshold ? 1 : 0                 otherwise
```

`smoothstep` is the standard Hermite `t²(3 - 2t)` with
`t = clamp((x - e0) / (e1 - e0), 0, 1)`. The explicit `x <= 0` case preserves
the base equation's "a light behind the surface contributes nothing" rule even
when `threshold` is `0` and the hard step would otherwise return `1` at `0`.

Why:

- A single scalar cannot express both the terminator position and its width;
  the user explicitly wants `softness` as a parameter.
- A hard PS2 edge is `softness: 0` rather than a separate mode.
- Using `step` for the hard case avoids GLSL's undefined
  `smoothstep(edge, edge, x)`.

Alternatives rejected:

- **Only a threshold scalar, fixed softness** — no art control over the
  terminator width; the schema cost is the same.
- **A blend amount (`0 = Phong, 1 = toon`)** — another parameter and a mixed
  term that is neither the clear PS2 look nor pure Phong; not requested.
- **Requiring `softness > 0`** — would make the classic hard edge awkward.

### D3 — Apply the ramp per light to the diffuse geometric factor

The F4a equation keeps its shape:

```
diffuse = material.diffuse × Σ(
    lightColor × T(max(N·L, 0)) × atten × S_light
)
```

The transfer is applied independently to each enabled light, before light
color, attenuation, and the directional shadow factor. Ambient, emissive, and
specular are untouched; specular remains Blinn-Phong.

Why:

- It is a one-term substitution in the existing equation and in `efx_light_term`.
- Per-light colors, attenuation, and shadows keep their existing meaning.
- A ramp over the summed light contribution would require restructuring the
  sum and would lose per-light independence; a bright fill light would move
  the terminator of the key light.

Consequence: multiple lights can produce multiple bands. That is documented
as an art-direction property; one dominant light gives the classic look.
Artists can set `specular.color` to black for a pure two-tone surface.

### D4 — Add a `toon_params` uniform; do not pack into reserved components

`fs_params` gains one `vec4 toon_params` (`x = threshold`, `y = softness`,
`z = enabled`, `w` reserved). `pipeline.c` fills it in
`mesh_surface_material`, alongside the existing `mat_params` and
`ambient_map_params`.

Why:

- Clear semantics; `mat_params.w` and `ambient_map_params.w` are already
  documented as reserved, and reusing them for unrelated toon state would make
  the uniform layout harder to read.
- 16 bytes of uniform data per draw is negligible next to the existing 21
  vec4s.
- No new pipeline, sampler, binding, or shader permutation.

The shader function returns `x` unchanged when `toon_params.z < 0.5`, so the
disabled path is exactly the current arithmetic. The branch is uniform across
a surface and coherent across a draw.

Alternatives rejected:

- **Reuse `mat_params.w` / `ambient_map_params.w`** — saves one vec4 but
  obscures the schema and makes future changes to either block risky.
- **A second shader/pipeline for toon materials** — violates the single-shader
  strategy and multiplies the four-target shader surface.
- **A ramp texture sampler** — a larger change: new map handle, retention,
  feedback guard, sampler, and asset authoring. Deferred; the object-shaped
  API leaves room for `ramp` later.

### D5 — Material wire grows 24 → 28 floats

The flat block keeps the existing 24 floats and appends:

| Index | Field | Default |
|---|---|---|
| 24 | `toon_threshold` | `0.5` |
| 25 | `toon_softness` | `0.05` |
| 26 | `toon_enabled` (1/0) | `0` |
| 27 | reserved | `0` |

`efx_material` gains `float toon_threshold`, `float toon_softness`, and
`int toon_enabled`. `DEFAULT_MATERIAL` keeps toon off. The five parsers and
the two web strides listed in Context move together; the struct comment in
`render.h` and the wire comments in the prelude/core parsers are updated.

Why 28 rather than 26: keeping the block a multiple of four floats preserves
the existing "parallel float block" shape and leaves one reserved slot,
matching how the ambient-map options were added (21 → 24). The block is small
relative to the mesh data.

The desktop heightfield path currently checks `nb >= 21u` while
`wire_mat_from_block` reads 24 floats; the change corrects that check to the
new stride while sweeping the material block lengths.

### D6 — Leave specular, ambient, emissive, and alpha behavior alone

The user explicitly excludes toon specular. The specular term remains
Blinn-Phong and is not multiplied by the toon factor. `ambient` remains flat
and is the shadow tone; `emissive` remains flat; `alphaMode`, `alphaMask`,
`blend`, fog, and the final clamp are unchanged. `unlit: true` returns before
the ramp, so it wins without an error.

This keeps the change small and gives artists a clear escape hatch for a pure
two-tone look: set the specular color to black. A future `specular.toon` or a
hard-highlight option can be added independently.

### D7 — Prove with a CPU reference plus a two-part golden scene

The CPU reference gains the same `toon_ramp` helper and applies it inside
`lighting_term`. Unit tests cover off identity, hard step, soft band
(`0.4 / 0.5 / 0.6 → 0 / 0.5 / 1` at threshold 0.5, softness 0.1), the
`x = 0` case, per-light application, shadow-after-ramp, unlit precedence, and
unchanged ambient/emissive/specular.

The golden scene (`tests/goldens/toon_shading/`) uses a static camera,
procedural primitives, one directional light, a non-black ambient, and black
specular. It shows a soft-band sphere, a hard-step sphere, and a Phong control
sphere or cube. It is captured server-side under llvmpipe per the documented
recipe. The soft band is the primary golden because it is more stable across
llvmpipe, D3D11, Metal, and SwiftShader; the hard-step surface is included to
prove `softness: 0` and to make the two-tone look visible.

Alternatives rejected:

- **Only a hard-step golden** — a hard terminator amplifies tiny cross-backend
  normal/interpolation differences into binary edge shifts; the goldens use a
  99.5%-of-pixels tolerance and no MSAA. A soft band plus a hard-step sibling
  is the safer proof.
- **A post-process posterize** — cannot recover per-material `N·L`, and would
  affect UI, text, and 2D. Not the same feature.
- **No new golden** — the CPU reference alone would not prove the four-target
  shader path or the wire plumbing.

## Risks / Trade-offs

- **Five schema copies drift** (`prelude.js`, `core.js`, `api.c`,
  `api_3d.c`, `bridge_render3d.c`) → Add the field to all five in one task,
  update the `audio.js` strides, grep for `24` material strides, fix the
  heightfield length check, and add desktop/web error-catalog parity cases
  with byte-identical messages.
- **Existing goldens drift because the shader changed** → Keep the disabled
  branch a direct `return x` and the ramp parameters defaulted off; run the
  existing golden suite before adding the new scene. If a disabled-path golden
  moves, treat it as a bug in the branch or uniform fill, not a re-baseline.
- **Cross-backend golden edge shift** → Use a soft default and a soft-band
  golden as the primary proof; capture under llvmpipe first; run the web
  golden compare; if the hard-step sibling is unstable on a backend, keep the
  soft band as the committed gate and cover the hard step in the CPU/unit
  tests instead of weakening the tolerance policy.
- **`T(0)` lights the back side at `threshold: 0`** → Define `T(x) = 0` for
  `x <= 0` and test it explicitly.
- **Validation/error-message divergence** → The prelude and web core
  validators plus the desktop direct parser must produce the same classes and
  messages; the existing error catalog is the referee.
- **Shading-model creep** → The ADR scopes this as a diffuse transfer
  function, not a model enum; ramp textures, outlines, and toon specular are
  explicitly deferred.

## Migration Plan

No migration. `toon` is optional and defaults off; existing materials,
scripts, goldens, and glTF imports keep their current behavior. Rollback is
reverting the change; no persistent data or resource format changes.

## Open Questions

None. The user settled the scope decisions (per-material, `threshold` and
`softness`, no toon specular, no outlines). The remaining values are defaults
recorded in D2 and are covered by tests.
