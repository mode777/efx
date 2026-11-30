# Proposal

## Why

EFX can light meshes with one directional light but cannot shadow them: the
directional term is unoccluded, so floating geometry has no ground contact and
the gallery resorts to a painted blob-shadow billboard. The display list already
contains everything a light-space pass needs (mesh handles, transforms,
materials, alpha routes, pose state), so directional shadow mapping can be added
as an engine-owned frame-level effect without a scene graph, without a
script-visible render target, and without a shader-shaped API. The script-facing
surface stays one toggle.

## What Changes

- **New fixed-function state: `efx.graphics.setShadows(enabled: boolean)`.**
  Shadows are a frame-global renderer effect (like the post chain), default off,
  persisted until changed, and reset off by a game swap. `false`/`true` are the
  only accepted values; a non-boolean throws `TypeError` with the same message
  on both runtimes. The call is harmless without a directional light.
- **One directional shadow map per frame.** When enabled and the frame has a
  directional light, the engine generates an engine-owned depth map before the
  scene pass and fits an orthographic light camera to the frame's 3D view
  frustum. The map is platform-private: no handle, class, `destroy()`, or new
  sink operation reaches scripts.
- **Automatic caster/receiver routing.** Opaque and alpha-mask mesh surfaces
  cast (including skinned meshes; alpha masks discard at the same `0.5`
  threshold); `'blend'` surfaces and `depthWrite: false` draws do not. Lit mesh
  surfaces receive: the shadow factor multiplies **only the directional-light
  term**, leaving ambient, emissive, point lights, and fog unchanged. Unlit
  materials neither receive shadows nor participate in the lit equation.
- **Camera-frustum fitting with backend-safe matrices.** The light-space
  view-projection and the world→shadow-uvz matrix are composed on the CPU, with
  the ADR 0025 depth-range fold and the ADR 0028 render-target y-flip folded
  into those matrices. Shaders stay one GLSL source and see only a world-space
  matrix.
- **Fixed quality budget:** one `1024²` depth map, comparison-sampler depth
  testing, and a fixed small PCF kernel. No resolution, bias, distance, or
  softness options in this change.
- **No change when disabled.** Existing goldens stay byte-identical; shadowing is
  opt-in and only affects frames that declare it.

## Capabilities

### New Capabilities
- `shadows`: the directional shadow-mapping feature — the global enable state,
  one map per frame, light-camera fitting, caster/receiver rules, depth compare
  and PCF behavior, and the guarantee that disabling shadows reproduces the
  unshadowed frame.

### Modified Capabilities
- `js-api`: `efx.graphics` gains `setShadows` as an engine-owned state setter
  (the exact graphics-member inventory changes), with the established
  cross-runtime argument-error rule.
- `lighting`: the F4 lit shading result gains a shadow factor on the
  directional-light contribution, and the CPU reference gains the matching
  shadow-factor input so GPU and reference still agree.

## Impact

- **Code:** `src/render/render.h` + `render_records.c` (global shadow state and
  defaults), a small pure-C shadow-fit/matrix module under `src/render/` (e.g.
  `render_shadow.c`) for headless tests, `src/platform/pipeline.c` (depth map,
  caster pipeline, shadow pass insertion, receiver bindings), `shaders/mesh.glsl`
  plus a new depth-only caster shader and their regenerated `shaders/*.h`,
  `src/prelude/prelude.js`, `src/api/` + `src/runtime/runtime.c` (desktop
  native), `src/web/bridge_render3d.c` + `src/web/js/audio.js` (web native).
- **Tests/samples:** headless unit tests for the fit and matrix conventions; a
  new `tests/goldens/` directional-shadow scene (and its Emscripten run); a
  curated gallery sample that enables real shadows while keeping the existing
  blob-shadow sample intact.
- **API/docs:** `gallery/src/api/efx.d.ts` + regenerated `docs/api/` for
  `setShadows`; `docs/js-api.md` gains the frame-global-effect convention;
  `js-api` and `lighting` delta specs. New **ADR `docs/decisions/0066-directional-shadow-mapping.md`**
  (number is the next free slot at authoring time) recording frame-global
  ownership, CPU-composed light matrices, and the fixed quality budget; add it
  to the ADR index. No new third-party dependency: Sokol already provides depth
  images, depth-only pipelines, and comparison samplers.
- **Milestone:** no roadmap milestone — post-roadmap feature (F1–F14 complete).
  It builds on F4 lighting and F5 render-target/post pass machinery.

## Non-goals

- Point-light or spot-light shadows, cube-shadow maps, or per-light map banks.
- Cascaded shadow maps, cached/static shadow maps, PCSS, or configurable
  softness, resolution, distance, or bias.
- Per-object `castShadow` / `receiveShadow` controls, or making shadow enable
  state snapshot per mesh record; this change owns one map per frame.
- Exposing the shadow map as a render target, texture, or script-visible
  resource.
- Shadowing 2D quads, billboards, particles, transparent `'blend'` surfaces, or
  `depthWrite: false` draws.
- Re-baselining existing goldens; a pixel diff in an existing scene is a
  regression.

## Roadmap position

This is a post-roadmap enhancement, not a new milestone. The full F1–F14 ladder
is implemented and gated on all four targets; this change extends F4's lighting
and F5's pass machinery and uses the existing golden-image gate.
