# Proposal

## Why

The gallery now demonstrates directional shadows with static golden scenes and
a mostly stationary “Directional Shadows” sample. It has no sample that shows
the shadow map following a fast moving camera, which is the case where the
bounded near fit and per-frame re-fit matter most. A Star Fox-style low flight
through a stylized wood is a natural showcase: tree and ship shadows sweep
across the forest floor as the camera banks through the trees.

## What Changes

- Add a curated gallery sample `gallery/samples/curated/shadow-flight/`
  (single `main.js`, all geometry and textures procedural).
- The scene is an endless low flight along a winding forest corridor: a
  low-poly starfighter ahead of the camera, recycled trees/rocks/path tiles,
  a following ground plane, warm directional sun + cool point fill, and fog.
- `efx.graphics.setShadows(true)` is enabled; the camera moves every frame so
  the engine regenerates the near shadow map from the new view. The ship and
  the nearest trees cast moving shadows across the ground.
- Register the sample in `gallery/samples/curated/manifest.json` and add a
  portable `smoke_showcase_shadow_flight` player test.
- No engine/API change, no new assets, no ADR, no golden (the scene is
  time-animated; the existing shadow goldens already pin the renderer).

`skip_specs` is set: this is sample content authored entirely on the public
API, so no capability spec is created or modified.

## Capabilities

### New Capabilities
- None (`skip_specs: true` — no spec-level behavior changes).

### Modified Capabilities
- None.

## Impact

- **New files:** `gallery/samples/curated/shadow-flight/main.js`.
- **Modified:** `gallery/samples/curated/manifest.json` (catalog entry,
  category “Showcase”), `tests/CMakeLists.txt` (one
  `smoke_showcase_shadow_flight` test).
- **Docs:** no ADR (sample-only), no `js-api.md`/`docs/api/` change, no
  `CREDITS.md` change (all geometry/textures procedural).
- **Milestone:** no roadmap milestone — post-roadmap gallery content
  (F1–F14 complete).

## Non-goals

- New rendering features, shadow-map options, or script API changes.
- A golden-image baseline (the animation advances with `dt`; the renderer is
  already covered by the shadow goldens).
- Collision, gameplay, audio, or input.
- A player boot-screen promotion.
