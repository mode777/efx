# Tasks

## 1. Core scene ambient state

- [x] 1.1 Add `ambient[4]` to `efx_light_set` in `src/render/render.h`, declare `efx_render_set_ambient_light(const float color[4])` (null/zero disables), store it on `R.lights.ambient`, and keep `efx_render_reset_state()` zeroing it through the existing light-bank reset. Verify: a unit test sets the scene ambient, checks the getter/record snapshot, calls `efx_render_reset_state()`, and sees black.
- [x] 1.2 Add `int has_ambient_color` to `efx_material`, leave it clear in `efx_material_default()`, and update the struct comment that lists the marshalling copies. Verify: the default material reports no ambient colour; a manually flagged material preserves its colour through a surface-binding snapshot.
- [x] 1.3 Resolve the effective ambient per surface in `src/platform/pipeline.c` (`mesh_record_surface`): use `mat.ambient` when `has_ambient_color` is set, otherwise `mr->lights.ambient`. Leave `shaders/mesh.glsl` and `shaders/mesh.h` untouched. Verify: a scene with a scene ambient and one override surface renders the two expected colours, and `git diff -- shaders/` is empty.
- [x] 1.4 Update `efx_lighting_shade()` in `src/render/render_mesh.c` to take the scene ambient from the light set and apply the same material-override precedence, including the ambient map multiplying the effective colour. Verify: analytic CPU tests for scene inheritance, explicit override (including black), and map-only ambient pass.

## 2. Material wire and validation

- [x] 2.1 Extend `__efxMaterialWire` in `src/prelude/prelude.js` to emit a 21st float carrying `has_ambient_color`, allow `ambient: { map? }` without a colour when a map is present, and throw on `ambient: {}`. Verify: prelude/binding unit tests cover omitted, colour-only, map-only, colour+map, explicit black, and empty ambient forms.
- [x] 2.2 Mirror the 21-float material layout and ambient validation in `src/web/js/core.js` and update the web `createMeshData` material stride in `src/web/js/audio.js` from 20 to 21. Verify: a web-bridge material with an ambient map and an inherited colour produces the same block/flags as the desktop wire.
- [x] 2.3 Update `wire_mat_from_block` in `src/api/api_3d.c` and `bridge_mat_from_wire` in `src/web/bridge_render3d.c` to read the 21st float and set `has_ambient_color`; keep the map handles at their existing offsets. Verify: the cross-runtime material-wire test reports identical channel, map, and ambient-presence values on desktop and web.
- [x] 2.4 Confirm glTF-converted materials and the engine default material leave `has_ambient_color` clear, so they inherit the scene ambient, and verify an imported/default material renders the scene ambient with every point/directional light disabled. No ambient map is newly imported; occlusion and normal textures remain ignored.

## 3. Script API

- [x] 3.1 Register `efx.graphics.setAmbientLight(color | null)` in the prelude with shared validation, add the desktop wire in `src/api/api_lighting.c` / `src/api/api.h`, and mirror the entry on the web bridge (`src/web/js/core.js` / bridge registration). Verify: the same valid/invalid calls throw the same `TypeError` and leave the previous state unchanged on both runtimes, and `null` disables it.
- [x] 3.2 Add `setAmbientLight` to the type document and exercise it in `gallery/src/api/efx.type-test.ts`; confirm the root has no `efx.setAmbientLight` alias. Verify: `npm --prefix gallery run check` passes and the type test covers `Color`, the 3-component form, and `null`.

## 4. Tests and goldens

- [x] 4.1 Add headless unit tests for: startup/default black, `null` disable, invalid colour atomicity, material inheritance, explicit override including black, map-only ambient, record-time snapshot across two `drawMesh` calls, unlit/2D/billboard/particle unaffected, and ambient being unshadowed. Verify: `ctest --test-dir build -E golden` passes with the new cases.
- [x] 4.2 Add a golden scene under `tests/goldens/` with one default-material surface inheriting a non-black scene ambient, one explicit override, and one unlit surface, plus a second frame or scene that changes `setAmbientLight` between draws to pin the record snapshot. Verify: capture the canonical baseline on the verification server, then the new golden passes.
- [x] 4.3 Re-run the existing `light_ambient`, `map_ambient`, and F3/F4a goldens and confirm they remain byte-identical because the scene ambient defaults to black and those materials set ambient explicitly. Verify: the full golden suite passes with no baseline changes to existing scenes.
- [x] 4.4 Add or extend the record-budget test to account for the 16-byte `efx_light_set` growth and confirm the documented quad capacity still holds. Verify: the record-budget unit test passes.

## 5. Documentation and ADR

- [x] 5.1 Update `docs/js-api.md`: add scene ambient to the persistent plain-state list, document the material-override rule and the map-only ambient form, and state that unlit/2D/billboard/particle draws ignore it. Verify: `rg` shows the rules in the render-state and material sections and no stale "ambient defaults to black" claim remains.
- [x] 5.2 Update `gallery/src/api/efx.d.ts` with `setAmbientLight`, the ambient-channel shape, and the changed `Material.ambient` documentation; regenerate `docs/api/` with `npm --prefix gallery run docs:markdown`. Verify: `npm --prefix gallery run docs:check` passes and the generated reference lists the new member.
- [x] 5.3 Write `docs/decisions/0068-scene-ambient-light.md` from `docs/decisions/TEMPLATE.md` recording light-bank ownership, replacement precedence, and map-only ambient, and add it to `docs/decisions/README.md`. Verify: the ADR is indexed with the correct status and the design's D1/D2/D4 decisions match it.
- [x] 5.4 Regenerate the committed prelude header after the prelude edit: `python3 tools/gen_prelude.py`, then `python3 tools/gen_prelude.py --check`. Verify: the check exits 0 and the Linux gate's drift check would pass.

## 6. Verification

- [x] 6.1 Run `npx openspec validate "scene-ambient-light" --type change --strict` and confirm the change validates after the artifacts and implementation are complete.
- [x] 6.2 Run the local headless suite (`cmake -B build -DEFX_HEADLESS=ON` as needed, then `ctest --test-dir build -E golden`) and the gallery type/docs checks; fix any failures.
- [x] 6.3 Commit and push a branch, run `python3 tools/verify_remote.py all <branch>` on the verification server, and confirm both golden-bearing jobs are green.
- [ ] 6.4 Dispatch the four-target gate with `gh workflow run ci.yml --ref <branch>` and iterate Linux → Windows → macOS until every target is green.
