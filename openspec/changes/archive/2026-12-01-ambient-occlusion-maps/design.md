# Design

## Context

See `proposal.md` for motivation and the capability deltas for the behavioral
contract. The current constraints that shape this design:

- The ambient material channel already has a `map` that multiplies the
  effective ambient colour; ADR 0068 explicitly anticipated AO through this
  channel.
- The mesh format has one UV set (`uvs`). The GPU vertex is 12 floats /
  48 bytes (`pos3 + normal3 + uv2 + color4`), the mesh shader interpolates one
  UV varying, CPU skinning copies a fixed 12-float vertex, and the desktop/web
  mesh wire carries seven attribute streams per surface.
- The material wire is a fixed 21-float block plus five map handles. There is
  one mesh shader (ADR 0026/0027), every absent map binds the white texture,
  and the ambient map is already retained and covered by the feedback-loop
  guard. No new sampler or map handle is needed for AO.
- The glTF importer selects one mesh and maps its primitives to surfaces. It
  does not apply node transforms. The supplied Olympian Throne GLB is six
  glTF meshes, each one primitive, with two shared materials and a
  `TEXCOORD_1`-only AO texture.

## Goals / Non-Goals

**Goals:**

- Make AO a first-class use of the existing ambient map without a new material
  channel, sampler, or map handle.
- Make `uvs1` a general second UV set usable by future map consumers, not an
  AO-specific attribute.
- Keep the single-shader, white-fallback strategy and preserve all existing
  behavior when the new fields are omitted.
- Ship a real asset showcase that proves AO, UV1, per-surface materials,
  directional lighting, and shadows together.

**Non-Goals:**

- A separate `occlusion` material channel or sixth texture sampler.
- A lightmap material channel; `uvs1` is the enabler, the channel is future
  work.
- `uvSet` on diffuse/specular/emissive/alpha mask in this change.
- Runtime scene-graph import/merging of multiple glTF meshes; the showcase
  asset is prepared offline.
- Normal mapping, SSAO, point-light shadows, PBR/IBL, or alpha-mode changes.

## Decisions

### D1 — AO scales only the ambient term via the existing ambient map

AO is a visibility factor for indirect/ambient illumination. The directional
light already has shadow-map visibility; point lights currently have none.
Applying AO to direct terms would be direction-independent and would
double-darken baked assets.

The ambient channel gains a scalar mode rather than a new channel:

```text
ambient = effectiveAmbientColor × M_ambient × albedo
M_ambient = mix(1, sample, strength)
sample = mapChannel == 'r' ? texture(ambientMap, uv).r : texture(ambientMap, uv).rgb
```

Direct diffuse/specular, emissive, shadows, and output alpha are untouched.

**Rejected alternatives:**

- **Dedicated `occlusion` channel/sampler.** It duplicates the ambient
  multiplier, adds a material handle, retention/feedback entries, and another
  texture fetch, while the user chose the ambient ownership path.
- **AO applied to all lighting.** Standard deferred SSAO can do this because
  it has a screen-space visibility term; a baked AO map does not know light
  direction and would darken directly lit fragments.
- **AO as a post-process only.** It would not work with a baked material map,
  needs depth access, and does not fit the fixed-function material API.

### D2 — Ambient map gains `mapChannel`, `strength`, and `uvSet`

- `mapChannel: 'rgb' | 'r'` defaults to `'rgb'`. `'r'` replicates red across
  RGB, which is required for glTF occlusion textures — the spec defines AO in
  red, and assets often pack occlusion/roughness/metallic into one texture.
  Sampling RGB would tint the ambient term with non-AO data.
- `strength` is `0..1`, default `1`, applied as `mix(1, sample, strength)`.
  This matches glTF occlusion strength and gives a non-black floor at lower
  values.
- `uvSet: 0 | 1` defaults to `0`; only the ambient map consumes it in this
  change.

All three fields are valid only with an ambient `map`. Supplying them without
one is a typo-class error and throws `TypeError`.

**Rejected alternatives:**

- **Always sample ambient maps as RGB.** Existing ambient colour maps depend
  on RGB modulation; forcing red would break them, and packed GLB AO would
  tint.
- **A separate `occlusion` boolean inside ambient.** It would be a second
  spelling for `mapChannel: 'r'` and would not help future consumers.
- **Multiply AO directly into final colour.** It would darken direct and
  emissive terms.
- **Allow `strength > 1`.** It can push the ambient term negative or invert
  the map; glTF keeps strength in `[0,1]`.

### D3 — UV1 is a general mesh attribute with UV0 fallback

`MeshSurfaceData.uvs1` is a second flat UV array parallel to `positions`. It
is independent of `uvs` and may be present alone. GPU upload carries both into
the interleaved vertex; CPU skinning copies both through unchanged. A surface
without `uvs1` uses UV0 for UV1 sampling; a surface with `uvs1` but no `uvs`
uses `(0,0)` for UV0.

This is deliberately not an AO-specific field. Future lightmaps, detail maps,
or other consumers can use the same attribute; the material option shape
(`uvSet: 0 | 1`) is reusable.

**Rejected alternatives:**

- **`aoUV`/`occlusionUV` on the mesh.** Not reusable and conflates mesh data
  with one material feature.
- **A second optional vertex buffer and pipeline variants.** It would avoid
  8 bytes/vertex when unused but introduces pipeline/layout variants across
  GL, D3D11, Metal, and WebGL2 for a small memory saving.
- **UV transform on UV0.** It cannot represent independent UV1 islands or
  lightmap charts.
- **Runtime merging of all glTF meshes.** It would be a generic scene-import
  feature (node transforms, material sharing, multiple meshes) and is much
  larger than this change; the showcase asset is prepared offline instead.

### D4 — Material wire layout: 21 → 24 floats, five map handles unchanged

Add three floats at the end of the existing fixed block:

| Index | Field |
|---:|---|
| 21 | `ambient_map_channel` (`0` = RGB, `1` = red) |
| 22 | `ambient_map_strength` (default `1`) |
| 23 | `ambient_map_uv` (`0` or `1`) |

The map-handle vector stays five entries: AO reuses `ambient_map`. This means
no new sampler binding, no new `MAP_OFFSETS` entry, no new feedback-loop map,
and no new retention path. Every existing material marshalling copy must move
to 24 floats: prelude `__efxMaterialWire`, web `core.js` `__efxMaterial`,
`api.c` object parsing, `api_3d.c` `wire_mat_from_block`, web
`bridge_render3d.c` `bridge_mat_from_wire`, and the web `createMeshData` /
heightfield strides in `src/web/js/audio.js`.

**Rejected alternatives:**

- **Pack all three values into one float/bit field.** It saves 8 bytes per
  material but makes validation and the CPU reference harder to read for no
  measurable benefit.
- **Store a map-channel mask for all channels.** Only ambient needs it now;
  a generic selector is future work.

### D5 — Shader and vertex changes

- `pipe_mesh_vertex` grows from 12 to 14 floats / 48 to 56 bytes:
  `pos3(0) normal3(12) uv0(24) uv1(32) color4(40)`.
- Add `ATTR_mesh_a_uv1` (`FLOAT2`, offset 32) and a `vec2 efx_uv1` varying.
  The shadow pipeline keeps its pos/uv subset and uses the same stride.
- Add `ambient_map_params` to `fs_params`: `x = strength`, `y = uvSet`,
  `z = mapChannel` (`0` RGB, `1` red), `w` reserved.
- The same single mesh shader computes `uv_ambient` from `efx_uv`/`efx_uv1`,
  samples the ambient map, selects RGB or red, applies `strength`, and uses
  that sample only in the ambient term. Absent maps bind white, so no flag or
  permutation is needed.
- Upload fills absent UV1 with UV0. CPU skinning copies the full 14-float
  vertex; the pose buffer size changes with the stride.
- Audit all hardcoded 12-float assumptions: `pending_build`, interleaved
  allocation, posed buffer bytes, `efx_render_mesh_geometry`, skinning memcpy
  and offsets, and the resource-layout unit test.

**Rejected alternatives:**

- **A second shader permutation for UV1.** ADR 0026/0027 keep one shader; a
  branch/selection on a uniform is enough and avoids pipeline variants.
- **Pack UV1 into half floats.** The engine uses float attributes everywhere;
  the 8-byte saving is not worth a format special case.

### D6 — CPU reference and tests

`efx_lighting_shade` already receives an ambient map sample. It applies
`mix(1, sample, strength)` using the material field; channel/UV selection is a
sampling concern handled by the caller. Add unit tests for ambient-only AO,
strength `0`/`0.5`/`1`, direct/emissive independence, packed red-channel
behavior via the caller's sample, and UV1 sampling via a golden scene. Extend
`efx_map_samples` only if a test needs explicit channel metadata; the existing
ambient RGB sample is sufficient when the caller replicates red.

### D7 — glTF import

- Generalize the UV import helper to read `TEXCOORD_0` and `TEXCOORD_1`,
  validating the vertex count for each.
- Map `occlusionTexture` to `ambient.map`, set `ambient.mapChannel = 'r'`,
  `ambient.strength = occlusionTexture.scale` (default `1`), and
  `ambient.uvSet = occlusionTexture.texcoord` when it is `0` or `1`.
- Do not set `ambient.color`; the surface inherits the scene ambient.
- `texCoord > 1` disables the AO map for that primitive. Normal maps remain
  ignored.
- The shared texture is decoded once per import context and bound to both
  materials; the existing texture cache handles reuse.

**Rejected alternatives:**

- **Fail the whole import for an unsupported `texCoord`.** It would regress
  assets that currently import with AO ignored; dropping only the AO map is
  the established permissive profile.
- **Bake AO into vertex colours.** It would lose texel resolution and conflict
  with authored vertex colour.
- **Map occlusion into `ambient.map` as RGB.** It would tint packed textures.

### D8 — Showcase asset preparation

The supplied Olympian Throne GLB is six glTF meshes, one primitive each, with
two shared materials, no animations, vertex colours, and a UV1-only AO map.
The engine imports one glTF mesh per `loadMeshData` call and does not apply
node transforms. The curated asset is therefore prepared once, offline:

- flatten the six meshes into one glTF mesh with six primitives, preserving
  each primitive's material assignment;
- bake the drape/tassel node translations into the geometry;
- downscale the 1472×1468 grayscale AO PNG to 512×512 (LANCZOS) and re-encode
  PNG for the sample;
- keep the source recipe and Polyfork provenance in
  `gallery/samples/curated/CREDITS.md`.

This is asset preparation, not a runtime scene-graph feature. The prepared
asset is `gallery/samples/curated/ao-showcase/olympian-throne.glb`.

### D9 — Showcase scene and verification

`ao-showcase/main.js` loads the prepared GLB, draws it on a ground plane, sets a
non-black ambient fill and the single directional light, calls
`setShadows(true)`, and orbits the camera around the model. The ground plane
receives the directional shadow; the AO map darkens the ambient term in the
model's crevices. The sample uses only the public API and standard ES6.

Verification layers:

- CPU-reference unit tests for ambient-map strength and AO/direct separation.
- A golden scene with a UV1-only surface and a small AO texture, plus a
  directional-light scene proving direct terms are unchanged.
- A glTF fixture with `occlusionTexture` and `TEXCOORD_1`.
- Gallery build/manifest and `tools/run_gallery_smoke.mjs` coverage for
  `ao-showcase`.
- Existing `map_ambient`, `light_scene_ambient`, and all UV0 goldens remain
  valid because defaults are neutral and UV1 is not sampled unless requested.

**Rejected alternatives:**

- **Load the six original meshes separately at runtime.** It would require six
  parses, six Mesh resources, duplicated texture imports, manual node
  transforms, and would not exercise the engine's one-mesh/many-surfaces model.
- **Add scene-graph import to this change.** It is a separate, much larger
  capability.

### D10 — Docs and ADR

A new ADR, `docs/decisions/0069-ambient-occlusion-and-uv1.md`, records the
durable decisions: AO is ambient-only through the ambient channel, `mapChannel`
exists for packed textures, and UV1 is a generic second mesh attribute with UV0
fallback. Update `docs/decisions/README.md`, `docs/js-api.md`,
`gallery/src/api/efx.d.ts`, regenerate `docs/api/`, and regenerate
`src/prelude/prelude.h`.

No new unmanaged resource is exposed to scripts: materials remain JS-managed
plain objects, UV1 is mesh data, and the AO map reuses the existing retained
`ambient_map` handle (ADR 0011/0012, ADR 0027).

## Risks / Trade-offs

- **UV1 touches every mesh path** → keep the attribute optional at the API
  level, fill it from UV0 at upload, and verify existing goldens are
  byte-identical when unused.
- **Vertex memory grows 48 → 56 bytes (+17%)** → accepted for one shared
  vertex layout; a second-buffer variant would buy little and complicate every
  backend.
- **Material wire drift across desktop/web** → update every copy listed in D4
  together and add parity/error-catalog tests.
- **The supplied asset is UV1-only** → the importer and GPU fill must handle
  no `TEXCOORD_0`; add a fixture and the showcase itself as coverage.
- **AO is invisible with a black ambient** → document it, and make the
  showcase set an ambient fill; the material can also supply an ambient colour.
- **Packed AO textures** → `mapChannel: 'r'` avoids G/B tinting; the showcase
  uses a grayscale map.
- **glTF `texCoord > 1`** → AO is dropped for that primitive by policy and
  recorded as a limitation.
- **Showcase provenance** → record Polyfork (polyfork.dev) and the confirmed
  binary-distribution permission in `CREDITS.md` before merge.
- **Flattening changes the binary** → keep the preparation recipe in CREDITS,
  preserve per-primitive materials, and verify the six authored parts render.

## Migration Plan

The API change is additive: existing ambient maps keep `'rgb'`, strength `1`,
and UV0; existing meshes have no UV1 and fall back to UV0. No script migration
is required. The implementation lands in one change with the four-target gate;
if the UV1/vertex change needs isolation during review, it can be split into a
`mesh-second-uv-set` prerequisite without changing these specs.

Rollback is a revert of the additive fields and the prepared asset; because
omitted fields are neutral, scenes that do not use AO/UV1 are unaffected.

## Open Questions

None. The asset title/source page is a task-time metadata detail, not a design
decision; the sample directory and scene shape are fixed here.
