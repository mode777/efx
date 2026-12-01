# Proposal

## Why

Ambient occlusion is the cheap baked cue that grounds PS2-era geometry: it
darkens the ambient/indirect fill while the directional light keeps its own
shadow-map visibility. EFX already has the right shading term — the ambient
material map multiplies the effective ambient colour — but it samples RGB at
UV0, has no strength control, and the glTF importer explicitly ignores
`occlusionTexture`. The mesh also exposes only one UV set, so AO maps authored
on `TEXCOORD_1` cannot be used.

This change finishes the path ADR 0068 anticipated: use the existing ambient
channel for AO, add a generic second UV set, and import glTF AO maps. The
lighting model stays direct/indirect split — AO scales only the ambient term;
direct diffuse/specular and the directional shadow map are untouched. A
curated showcase with the user-supplied AO-baked GLB proves the whole path
under the engine's directional light with shadows enabled.

## What Changes

- **Ambient channel becomes the AO path.** Extend `Material.ambient` with:
  - `mapChannel?: 'rgb' | 'r'` — default `'rgb'` preserves existing ambient
    maps; `'r'` reads only the red channel as a scalar, so packed
    occlusion/roughness/metallic textures do not tint the ambient term.
  - `strength?: number` — finite, `0..1`, default `1`; applied as
    `mix(1, sample, strength)`.
  - `uvSet?: 0 | 1` — default `0`; selects the first or second surface UV set.
  - AO usage: `ambient: { map: aoTexture, mapChannel: 'r', strength, uvSet }`.
    No separate material channel, no sixth sampler, and no new map handle.
  - When `ambient.color` is omitted the surface inherits the scene ambient; an
    explicit colour still overrides it. In both cases AO scales only the
    ambient term. Direct diffuse/specular, shadows, emissive, unlit materials,
    2D quads, billboards, and particles are unaffected.
- **General second UV set.** Add `uvs1?: FlatNumbers` to `MeshSurfaceData`
  (glTF `TEXCOORD_1`) and carry it through `MeshData`/`Mesh`, the interleaved
  GPU vertex, the mesh shader, CPU skinning, and the web bridge. A surface
  without `uvs1` defaults UV1 to UV0; a surface with `uvs1` but no `uvs`
  defaults UV0 to `(0,0)`. `uvs1` is a general mesh attribute, not an AO
  field; the ambient map is its first consumer. A future lightmap
  channel (including the requested unlit + UV1 usage) can reuse the same
  attribute and `uvSet: 1` convention; the lightmap channel itself is out of
  scope for this change.
- **glTF import.** Import `TEXCOORD_1`; map `occlusionTexture` into the
  ambient channel with `mapChannel: 'r'`, `strength`, and
  `texCoord` → `uvSet`, leaving the scene ambient inherited. A primitive may
  carry UV1 without UV0 (UV0 then defaults to `(0,0)`). Normal maps remain
  ignored. `texCoord > 1` disables AO for that primitive (documented
  limitation).
- **Verification.** Extend the lighting CPU reference for ambient-map
  strength/channel selection; add unit tests and golden scene(s) for
  ambient-only AO, R-channel packed sampling, UV1 sampling (including a
  UV1-only surface), and direct-light independence. Add a glTF fixture with
  `occlusionTexture` + `TEXCOORD_1`.
- **Showcase.** Add curated `ao-showcase/` with the supplied
  `olympian-throne.glb` (about 2.3 MB, six meshes / 3,075 vertices / 1,025
  triangles, two materials, no base-color textures — vertex colours carry
  the surface colour). Both materials reference one 1472×1468 grayscale AO
  texture on `TEXCOORD_1`, and the model has no `TEXCOORD_0`, so it exercises
  the UV1-only path. The curated asset step flattens the six glTF meshes into
  one glTF mesh with six primitives (within the 16-surface cap), baking the
  node translations into the geometry while preserving each primitive's
  material. This is exactly the engine's existing one-mesh/many-surfaces
  model — it does not merge the two materials. The AO PNG is downscaled to a
  small-sample size (e.g. 512²) with the recipe recorded. The scene places it
  on a ground plane under the engine's single directional light with
  `setShadows(true)` and a non-black ambient fill so AO reads; the camera
  orbits and the ground receives the shadow. The sample ships as a resource
  root, gets a manifest entry, CREDITS provenance, and gallery smoke coverage.
  Provenance is polyfork.dev; the user confirmed binary distribution is
  permitted, and the source page/terms are recorded in `CREDITS.md`.
- **Docs/ADR.** Update `gallery/src/api/efx.d.ts`, `docs/js-api.md`, regenerate
  `docs/api/`, regenerate `src/prelude/prelude.h`; add a new ADR at
  `docs/decisions/0069-ambient-occlusion-and-uv1.md` and index it in
  `docs/decisions/README.md`. Existing `ambient.map` keeps RGB/UV0/strength-1
  behaviour, so this is additive, not breaking.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `lighting`: the ambient material channel gains channel/strength/UV-set
  options; AO ambient-only shading and CPU-reference rules.
- `3d-core`: optional second UV set on mesh surfaces, UV1 upload/skinning, and
  ambient-map UV-set selection.
- `gltf-import`: `TEXCOORD_1` and `occlusionTexture` import into the ambient
  channel.
- `js-api`: type/reference surface for `uvs1` and the ambient map options.
- `web-gallery`: an ambient-occlusion showcase sample, catalog entry, and
  smoke coverage.

## Impact

- **Code**: material struct/marshal/wire validators and mesh shader; mesh
  surface storage, GPU vertex (12 → 14 floats, 48 → 56 bytes), pipeline
  attribute, shader varying, CPU skinning, and web mesh wire; glTF importer;
  gallery catalog/manifest/CREDITS. Because AO reuses `ambient_map`, no new
  texture sampler, material map handle, retention count, or feedback-loop
  entry is needed.
- **API**: additive optional fields on `Material.ambient` and
  `MeshSurfaceData`; defaults preserve existing goldens and behaviour. No
  aliases.
- **Assets/build**: one new curated sample and user-supplied GLB; derived
  sample pack, gallery smoke, and CREDITS update. The asset's license must be
  compatible with the curated gallery (CC0 preferred, explicit credit
  otherwise), and its vertex/texture size should fit the small-sample
  convention.
- **Risk**: UV1 touches every mesh path (D3D11/Metal input layout, CPU
  skinning, web wire), so it needs byte-identical verification when unused;
  the supplied GLB has only `TEXCOORD_1` (no `TEXCOORD_0`), so the importer and
  GPU default fill must handle a UV1-only surface; the material wire and
  desktop/web validators must move together; the showcase asset must be
  flattened and its license recorded before merge.

## Non-goals

- No separate `occlusion` material channel or sixth texture sampler.
- No lightmap material channel/API in this change; `uvs1` and the `uvSet`
  convention are the reusable enablers for it.
- No `uvSet` on the diffuse/specular/emissive/alpha-mask maps in this change;
  the ambient map is the only consumer for now. Extending the selector to
  other maps is a follow-up once a map actually needs it.
- No normal mapping, SSAO, point-light shadows, PBR/IBL, or changes to alpha
  modes/blending.
- No new sample format or gallery infrastructure; the showcase follows ADR
  0044's curated directory contract.
