# Tasks

## 1. Preflight and state foundation

- [x] 1.1 Run a throwaway comparison-sampler/depth-only probe through the pinned sokol-shdc for `glsl410:glsl300es:hlsl4:metal_macos`; confirm `sampler2DShadow` with `@sampler_type … comparison` and a `color_count == 0` pipeline are accepted, and record the outcome in design.md if the R32F fallback becomes necessary. Verify: shdc exits 0 for all four slang targets and the generated shader struct exposes the comparison sampler/depth view.
- [x] 1.2 Add the global shadow enable flag to `render_state` with `efx_render_set_shadows` / `efx_render_shadows`, default off, and reset in `apply_default_state`; add a headless unit test for the default, toggle, and game-swap reset. Verify: the new unit test passes and existing render-state tests still pass.
- [x] 1.3 Add a pure-C shadow fit/matrix helper (new `src/render/render_shadow.c` + header, or an equivalent render-side module) that reconstructs frustum corners, builds the light basis with a safe up-vector fallback, fits the square x/y box, computes the z range from caster AABBs, snaps the center to texels, and composes the GL-convention light view-projection. Verify: unit tests cover known points, a degenerate near-vertical light, no-caster fallback, and texel snapping.
- [x] 1.4 Add the backend-convention composition to the helper: depth fold on `origin_top_left`, RT y-flip on GL-family, and the world→shadow-uvz lookup matrix for both families. Verify: unit tests assert known world points map into the expected `uvz` for both convention sets, and a mismatch would place a test point outside `[0,1]`.

## 2. Script API and bindings

- [ ] 2.1 Add `efx.graphics.setShadows(enabled)` to `src/prelude/prelude.js` with shared boolean validation and a `natives.setShadows` wire call. Verify: the prelude regeneration check (`python3 tools/gen_prelude.py --check`) passes after regenerating `src/prelude/prelude.h`.
- [ ] 2.2 Add the desktop native wire function and register it in `src/runtime/runtime.c`, forwarding to `efx_render_set_shadows`. Verify: a headless script test calls `setShadows(true/false)` and observes the state without a GPU; invalid arguments throw the documented `TypeError`.
- [ ] 2.3 Add `efx_bridge_set_shadows(int)` to the web bridge and expose `setShadows` in `src/web/js/audio.js`'s `natives` object. Verify: the shared prelude installs the function on the web runtime and the cross-runtime error catalog produces byte-identical invalid-argument messages.
- [ ] 2.4 Add `setShadows(enabled: boolean): void` to `gallery/src/api/efx.d.ts` with the frame-global-state documentation and regenerate `docs/api/`. Verify: `npm --prefix gallery run docs:markdown` produces no hand-edit drift and `npm --prefix gallery run docs:check` passes.
- [ ] 2.5 Add the `setShadows` member to the gallery type test/API checks and the cross-runtime error catalog (`tests/scripts` or equivalent). Verify: `npm --prefix gallery run check` passes and the desktop/web error outputs match byte-for-byte.

## 3. GPU shadow pass

- [ ] 3.1 Add `shaders/shadow.glsl`: a depth-only caster vertex shader using `light_vp × model`, the consumed `a_pos`/`a_uv` subset of the mesh vertex layout, and an alpha-mask fragment path that discards below `0.5`; regenerate `shaders/shadow.h` with the pinned sokol-shdc. Verify: shader regeneration exits 0 for all four targets and the generated header is committed.
- [ ] 3.2 Add the platform-private `pipe_shadow` block in `src/platform/pipeline.c`: 1024² D32F depth image, depth-attachment and texture views, comparison sampler, caster pipeline (`color_count == 0`, `LESS_EQUAL`, depth writes, no face culling), and a 1×1 dummy depth view for the shadows-off binding. Verify: a build/run with shadows disabled still draws all existing mesh goldens, and a shadows-enabled smoke run does not trigger sokol validation errors.
- [ ] 3.3 Implement `shadow_play(records, count)` and call it from `efx_pipeline_play` before `play_records` opens the default/scene pass. It must find the canonical first lit mesh record, fit the map once, begin/clear/end the depth pass, and skip non-mesh records, `'blend'` surfaces, and `depthWrite: false` draws. Verify: a debug capture shows the depth pass is issued once per enabled frame and is absent when disabled or when no lit mesh exists.
- [ ] 3.4 Handle caster surfaces in `shadow_play`: bind the bind-pose or posed vertex buffer (uploading a new pose revision once), the index buffer, and the alpha mask or white fallback; compose `light_mvp = light_vp × model` per record; use the caster pipeline for every eligible surface. Verify: a skinned shadow golden shows the posed silhouette and the main pass does not upload the same pose twice.
- [ ] 3.5 Integrate the fit inputs from the display list: collect world AABBs for eligible casters using mesh bounds and record transforms, include the canonical frustum corners, and pass the resulting fit/lookup matrices to the caster and receiver paths. Verify: unit tests for caster-AABB gather and a golden where a caster behind the camera still shadows a visible receiver when kept with `cull: false`.
- [ ] 3.6 Release the shadow image, views, sampler, shader, and pipeline in `efx_pipeline_shutdown`, and keep the map reusable across `efx_pipeline_rebind` after a game swap. Verify: shutdown/rebind smoke tests run without sokol validation errors and shadows are off after a game swap.

## 4. Receiver shading and CPU reference

- [ ] 4.1 Extend `shaders/mesh.glsl`: add the VS light-space matrix and normal-offset path, the FS shadow params, depth texture, comparison sampler, and fixed 3×3 PCF lookup; multiply only the directional diffuse/specular term and leave ambient, emissive, point lights, fog, and the unlit path unchanged. Regenerate `shaders/mesh.h`. Verify: shader regeneration exits 0 and the existing mesh goldens pass with shadows disabled.
- [ ] 4.2 Bind the real shadow view/sampler (or the dummy depth view and comparison sampler) for every mesh draw, and pass the lookup matrix plus enabled/bias/texel uniforms from `mesh_record_setup`. Verify: shadows-enabled draws use the map, shadows-disabled draws use the dummy view, and sokol validation reports no missing bindings.
- [ ] 4.3 Add the directional shadow factor to `efx_lighting_shade` (default `1`) and apply it to the directional diffuse/specular terms only; update all call sites and add CPU-reference tests at `0`, `0.5`, and `1`. Verify: the new CPU tests pass and all existing lighting-reference tests pass unchanged with `shadow = 1`.
- [ ] 4.4 Verify the receiver rules end-to-end: only the directional term darkens, point lights/ambient/emissive survive in shadow, unlit surfaces are unchanged, `'blend'` surfaces receive but do not cast, and out-of-map fragments are lit. Verify: unit tests where applicable plus the shadow golden's expected lit/shadowed regions.

## 5. Verification fixtures, samples, and docs

- [ ] 5.1 Add `tests/goldens/shadow_directional` (static camera, ground, opaque cube/sphere, alpha-masked panel) and `tests/goldens/shadow_skinned` (posed `skin.gltf` quad on a ground plane), both with `setDirectionalLight` and `setShadows(true)`. Use the server-side llvmpipe capture recipe to produce and commit each `golden.png`. Verify: both native golden tests pass within the ±2/255, 99.5% policy.
- [ ] 5.2 Run the full existing golden suite with shadows never enabled and confirm every committed golden is unchanged within tolerance. Verify: the suite passes with no golden regeneration.
- [ ] 5.3 Run both shadow goldens through the Emscripten golden job and the web compare harness. Verify: each web capture matches its committed golden within the established tolerance and the job exits 0.
- [ ] 5.4 Add a curated gallery sample that enables real directional shadows (keeping the existing `blob-shadow-showcase` intact) and any required manifest/catalog entry. Verify: `npm --prefix gallery run build` succeeds and the gallery smoke/catalog check includes the new sample.
- [ ] 5.5 Update `docs/js-api.md` with the frame-global render-state convention for `setShadows` (persists until changed, not a per-draw option) and refresh any affected API prose. Verify: `docs:check` passes and the generated reference reflects the declaration.
- [ ] 5.6 Write `docs/decisions/0066-directional-shadow-mapping.md` from the ADR template, recording frame-global ownership, the CPU-composed light matrices, the fixed map/PCF budget, and rejected alternatives; add it to `docs/decisions/README.md`. Verify: the ADR index links the new record and the decision matches design.md.

## 6. Full verification and landing

- [ ] 6.1 Run `npx openspec validate "directional-shadow-mapping" --type change --strict` and fix any delta/spec formatting issues. Verify: the command exits 0.
- [ ] 6.2 Regenerate the prelude and shader headers and run their drift checks. Verify: `python3 tools/gen_prelude.py --check` and the shader regeneration check both pass with no uncommitted generated drift.
- [ ] 6.3 Build headless (`cmake -B build -DEFX_HEADLESS=ON`) and run the unit suite; build the golden configuration and run the shadow and existing golden scenes. Verify: ctest passes on the host and the new golden passes.
- [ ] 6.4 Run `npm --prefix gallery run check`, `npm --prefix gallery run docs:check`, and `npm --prefix gallery run build`. Verify: all three commands exit 0.
- [ ] 6.5 Commit and push the branch, then run `python3 tools/verify_remote.py all <branch>` and fix any Linux/web failures. Verify: the remote native and web verification jobs are green before dispatching CI.
- [ ] 6.6 Dispatch the four-target gate (`gh workflow run ci.yml --ref <branch>`) and iterate Linux → Windows → macOS until green; confirm the full matrix and the new golden pass on every target. Verify: the CI run for the branch is green.
- [ ] 6.7 Merge the branch with `git merge --no-ff` using the `Merge directional-shadow-mapping: …` message, push `main`, archive the change, and confirm the ADR is indexed and the archived record is complete. Verify: `main` contains the merge, the archive move is pushed, and the ADR index entry exists.
