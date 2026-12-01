# Tasks

## 1. Bounded fit

- [ ] 1.1 Add `EFX_SHADOW_DISTANCE` (`30.0f`) and a `max_distance` parameter to `efx_shadow_fit_camera`; build the x/y corners at `min(cam->far_z, max_distance)` while keeping the caster-AABB z union. Verify: unit tests compare a 30-unit fit with a longer fit and assert the bounded extent is smaller and a far receiver falls outside the map.
- [ ] 1.2 Pass `EFX_SHADOW_DISTANCE` from `shadow_play` and update the fit call sites/tests. Verify: `efx_render_tests shadow_fit` and all render unit tests pass headless.
- [ ] 1.3 Raise `EFX_SHADOW_MAP_SIZE` to `2048` and update the pipeline's fixed-size assumptions/tests. Verify: a shadows-enabled smoke run builds the 2048 depth map without sokol validation errors and the existing mesh goldens remain unchanged with shadows off.

## 2. Goldens and docs

- [ ] 2.1 Re-capture `tests/goldens/shadow_directional` and `tests/goldens/shadow_skinned` with the server-side llvmpipe recipe; commit the sharper PNGs. Verify: both native golden tests pass twice (capture determinism) within the ±2/255, 99.5% policy.
- [ ] 2.2 Update `gallery/src/api/efx.d.ts` and `docs/js-api.md` to state that shadowing covers a fixed near range and distant receivers stay lit; regenerate `docs/api/`. Verify: `npm --prefix gallery run docs:check` and `npm --prefix gallery run check` pass.
- [ ] 2.3 Write `docs/decisions/0067-bounded-directional-shadow-fit.md` amending ADR 0066's full-frustum/1024 budget; add it to `docs/decisions/README.md`. Verify: the index links 0067 and the record matches design.md.

## 3. Verification and landing

- [ ] 3.1 Run `npx openspec validate "sharpen-directional-shadows" --type change --strict`, regenerate the prelude if touched, and run the headless ctest suite. Verify: all commands exit 0.
- [ ] 3.2 Run the web shadow goldens and the gallery smoke. Verify: both `golden_web/shadow_*` scenes pass and the gallery catalog/smoke includes the updated scenes.
- [ ] 3.3 Commit/push the branch, run `python3 tools/verify_remote.py all <branch>`, then dispatch the four-target CI gate and iterate until green. Verify: the remote suites and the Linux/Windows/macOS/Emscripten jobs pass.
- [ ] 3.4 Merge with `git merge --no-ff`, push `main`, archive the change, and confirm ADR 0067 is indexed. Verify: `main` contains the merge, the archive move is pushed, and the archived change validates.
