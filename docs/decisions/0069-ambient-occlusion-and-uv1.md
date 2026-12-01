# 0069 — Ambient occlusion is an ambient-channel visibility map; UV1 is a general second mesh attribute

Status: Accepted (2026-12, change `ambient-occlusion-maps`)

Supports: ADR 0068 (ambient ownership; the ambient map "can act as an
AO-style mask"), ADR 0026/0027 (one uniform-driven mesh shader, maps with a
white fallback), ADR 0019 (value snapshots), ADR 0011/0012 (resource
discipline). Full process record: `openspec/changes/ambient-occlusion-maps/`.

## Context

Baked ambient occlusion is a scalar visibility map: it darkens the
ambient/indirect term, while direct light has its own visibility through the
directional shadow map. EFX already had an ambient map that multiplies the
effective ambient colour, but it sampled RGB at UV0, had no strength control,
and the glTF importer ignored `occlusionTexture`. The mesh format also had
only one UV set, so an AO map authored on `TEXCOORD_1` could not be sampled.
The showcase asset is a six-part Polyfork throne with a grayscale AO map on
`TEXCOORD_1` only.

## Decision

- **AO is the ambient channel, not a new channel.** `Material.ambient` gains
  `mapChannel: 'rgb' | 'r'` (default `'rgb'`), `strength` (`0..1`, default
  `1`, applied as `mix(1, sample, strength)`), and `uvSet: 0 | 1` (default
  `0`). `'r'` replicates the red channel as a scalar so packed
  occlusion/roughness/metallic textures do not tint ambient. All three fields
  require an ambient `map`. The ambient map reuses the existing slot and
  retention/feedback coverage; no sixth sampler or map handle is added.
- **AO scales only the ambient term.** Direct diffuse/specular, emissive, the
  directional shadow factor, and output alpha are untouched. Unlit materials
  and non-mesh draws ignore it. The shader computes
  `M_ambient = mix(1, sample, strength)` and uses it only in the ambient
  expression; `mapChannel` and `uvSet` are uniforms (`ambient_map_params`).
- **UV1 is a general mesh attribute.** `MeshSurfaceData.uvs1` (glTF
  `TEXCOORD_1`) is optional, independent of `uvs`, and may be present alone.
  The GPU vertex grows from 12 to 14 floats (48 → 56 bytes) with
  `uv1` between the two UV sets and the colour; CPU skinning copies it
  through. A surface without `uvs1` uses UV0 for UV1 sampling; a surface with
  `uvs1` but no `uvs` uses `(0,0)` for UV0. Only the ambient map exposes
  `uvSet` in this change; the attribute and convention are the enabler for a
  future lightmap channel (including unlit + UV1 lightmaps).
- **glTF occlusion maps are red-channel AO.** `occlusionTexture` becomes the
  ambient map with `mapChannel: 'r'`, `strength` from
  `occlusionTexture.scale`, and `texCoord` 0/1 as `uvSet`; no ambient colour
  is set, so the surface inherits the scene ambient. `texCoord > 1` disables
  the AO map for that primitive. Normal maps remain ignored.
- **The showcase asset is prepared offline.** The six glTF meshes are
  flattened into one mesh with six primitives, node translations are baked,
  and the shared AO PNG is downscaled; this uses the engine's existing
  one-mesh/many-surfaces model and does not merge the two materials.

## Consequences

- Existing ambient maps keep RGB/UV0/strength-1 behavior; existing meshes
  have no UV1 and fall back to UV0, so existing scenes and goldens are
  unchanged when the new fields are omitted.
- The material wire grows from 21 to 24 floats; every marshalling copy must
  move together. UV1 adds 8 bytes per vertex and one shader varying, and the
  mesh pipeline input layout gains one attribute. No new script resource or
  destroy lifecycle is introduced.
- AO is invisible without a non-black effective ambient colour; content must
  set the scene ambient or a material ambient colour. AO is not a substitute
  for point-light shadows and should not be applied to direct light.
- Future map consumers can use the `uvs1` attribute and the `uvSet` 0/1
  convention; extending `uvSet` to the other channel maps or adding a
  lightmap channel is additive work, not a mesh-format change.

## Rejected alternatives

- **A dedicated `occlusion` material channel/sampler.** It duplicates the
  ambient multiplier and adds a map handle, retention/feedback entry, and
  texture fetch for the same shading result; ADR 0068 already assigned AO to
  the ambient channel.
- **AO applied to all lighting.** A baked scalar has no light-direction
  information; applying it to direct terms would double-darken assets and
  break direct-light independence.
- **Always sample the ambient map as RGB.** Existing ambient colour maps
  depend on RGB modulation, and glTF AO commonly packs other data into G/B.
- **UV1 stored in the existing UV stream or a second optional vertex buffer.**
  A 4-component UV stream would break the single-UV surface contract; a second
  buffer and pipeline variants would complicate every backend for an 8-byte
  saving.
- **Runtime merging of multiple glTF meshes.** It is a generic scene-import
  feature (node transforms, multiple meshes, material sharing), much larger
  than this change; the curated asset is prepared once offline.
- **A separate `uvSet` for diffuse/specular/emissive/alpha mask now.** No
  current consumer needs it, and it would expand the wire and shader surface;
  the mesh attribute is generic and the selector can be extended later.
