# Proposal

## Why

Ambient is the only light term carried inside a per-surface material; the point
lights, directional light, and fog are scene state that mesh records snapshot at
draw time. That forces every content author to repeat the same environment fill
on every material, and it leaves glTF-imported and default materials with a
black ambient unless each surface is rebound. A scene-level ambient light with a
per-material override makes the environment term a first-class scene value while
preserving the existing Phong channel for content that needs its own fill.

## What Changes

- Add `efx.graphics.setAmbientLight(color | null)`: one scene ambient colour,
  plain persistent state like the light bank and fog, snapshotted into each
  `drawMesh` record at record time.
- Make scene ambient the default for every lit mesh surface. A material that
  supplies a colour in its `ambient` channel replaces the scene colour for that
  surface; omitting `ambient` (or passing `null`) inherits the scene value.
- Allow the ambient channel's `color` to be omitted when a `map` is supplied, so
  a material can apply an ambient/AO map to the scene colour without duplicating
  it. Existing colour-required forms stay valid.
- Remove the "ambient defaults to black" coupling from the engine default
  material and glTF-converted materials: they inherit the scene ambient, which
  starts black, so existing scenes keep their current output.
- Update the CPU lighting reference to resolve the same material-vs-scene
  precedence, and add unit/golden coverage for inheritance, override, and the
  record-time snapshot.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `lighting`: adds the scene ambient-light requirement and updates the Phong
  material default, the lit shading equation's ambient term, and the CPU
  reference contract.
- `js-api`: adds `setAmbientLight` to the `efx.graphics` function membership and
  requires the matching type-document/reference update.

## Impact

- **C core**: `efx_light_set` carries the scene ambient so it snapshots with the
  existing light bank; `efx_render_set_ambient_light`, record-time handling,
  per-surface resolution in the mesh pipeline, and `efx_lighting_shade` change.
- **Material wire**: `efx_material` gains an ambient-colour presence flag, so the
  marshalled float block grows from 20 to 21 floats across the shared prelude,
  the web mirror, the desktop wire reader, the web bridge, and the web
  `createMeshData` stride.
- **Script API**: new `efx.graphics.setAmbientLight` native plus prelude
  validation; no new classes or resources.
- **glTF import**: converted materials continue to leave ambient unset and
  therefore inherit the scene ambient; no importer behaviour change is planned
  beyond that default.
- **Docs**: update `docs/js-api.md` (render-state persistence and material
  override rule), `gallery/src/api/efx.d.ts`, and regenerate `docs/api/`.
- **ADR**: needed — `docs/decisions/0068-scene-ambient-light.md` records scene
  ambient as light-bank state and the material-over-scene precedence rule, and
  is indexed in `docs/decisions/README.md`.
- **Verification**: unit tests for precedence/reset/snapshot, at least one new
  golden scene with inherited and overridden ambient surfaces, and the standard
  four-target gate.

## Non-goals

- No image-based, hemisphere, or sky-derived ambient; the scene ambient is a flat
  colour, matching the fixed-function PS2-era model.
- No removal or deprecation of the material ambient channel, and no additive
  scene-plus-material model. A material ambient colour replaces the scene colour
  for that surface; a content author who wants the scene value plus an extra
  fill combines them explicitly.
- No ambient contribution to 2D quads, billboards, particles, or unlit
  materials; ambient remains unshadowed and is applied before fog.
- No automatic coupling to clear colour, fog colour, or the script-drawn skybox.
- No new `Environment` object or grouping of fog/lights/ambient into one API.
