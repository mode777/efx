# Tasks

## 1. Bloom and downsample shaders

- [x] 1.1 `shaders/post.glsl`: replace the bright-pass hard cut with the quadratic knee from design decision 1 (`knee = max(threshold * 0.25, 1e-4)`, `t = clamp(lum - threshold + knee, 0, 2*knee)`, `amount = max(t*t/(4*knee), lum - threshold)`, output `src.rgb * amount / max(lum, 1e-4)`), preserving the existing early-out guards and the alpha passthrough; update the pass comment to describe the soft knee. Regenerate `shaders/post.h` with the pinned `sokol-shdc` (vendor/README.md; `cmake -B build -DEFX_SHDC=<path> && cmake --build build --target regen_shaders`). Verify: the generated header contains `post_bright_fs`, native and Emscripten builds compile, and no other shader header changes.
- [x] 1.2 `shaders/post.glsl`: change the bloom composite from additive-plus-clamp to `1 - (1 - base) * (1 - clamp(add * strength, 0, 1))`, then `mix(base, screen, mix)`; keep the source alpha passthrough. Update the comment. Regenerate `shaders/post.h`. Verify: the generated header changes only in the composite fragment and the project compiles.
- [x] 1.3 `shaders/post.glsl`: add `post_downsample_fs` (four bilinear taps at `±0.5 * src_texel`, averaged) with a `post_downsample_params` uniform block (`vec4 src_texel`), and `@program post_downsample post_vs post_downsample_fs`; document that it is the 2× downsample only and the copy pass stays single-sample. Regenerate `shaders/post.h`. Verify: `post_downsample_shader_desc` exists in the header and both builds compile.

## 2. Pipeline wiring

- [x] 2.1 `src/platform/pipeline.c`: add `POST_DOWNSAMPLE` before `POST_PROG_COUNT`, replace the fixed `post_shd[6]` / `post_pip[6]` array sizes with `POST_PROG_COUNT`, create the new shader and pipeline in `efx_pipeline_install` (same strip layout, no depth, `sample_count = 1`), and destroy it through the existing `POST_PROG_COUNT` loop. Verify: no remaining hardcoded `6` for the post program arrays, and a debug run reports no sokol validation errors.
- [x] 2.2 `src/platform/pipeline.c` (`run_post_entry`): use `POST_DOWNSAMPLE` for the bloom half-res scene copy and the `blur radius > 8` half-res copy, passing `src_texel = (1/src_w, 1/src_h)`; keep `POST_COPY` for the final blit and same-size copies. Verify: the `post_scale_nearest`/`post_scale_linear` goldens are byte-identical (final blit unchanged) while the large-blur/bloom goldens change only through the intended pass.
- [x] 2.3 `src/platform/pipeline.c` bloom case: change the blur step to `s = 2 * max(1, src_h / 480)`, `dx = s/half_w`, `dy = s/half_h`; keep the tap count and weights. Verify: at `src_h == 480` the expression evaluates to the pre-change values (compare the rendered 640×480 `post_bloom` before/after; only the intended prefilter/composite/downsample deltas remain).
- [x] 2.4 `src/platform/pipeline.c` (`efx_pipeline_play`): when `post_active`, obtain `scene_w`/`scene_h` from `efx_render_surface_size()` instead of `post_dim(vw, post_scale)`, so the scene target and the reported camera surface share the clamp; drop the now-unused `post_scale` local read if nothing else needs it. Verify: `post_scale_nearest`/`post_scale_linear` goldens are unchanged and the 2D frame still maps onto the scene target at scale 0.5 and 2.

## 3. Scene-size clamp

- [x] 3.1 `src/render/render_post.c` (`post_scene_size`): clamp the rounded-up dimension to `EFX_RENDER_MAX_TARGET_SIZE` with a floor of 1, and comment that the pipeline must use the same function through `efx_render_surface_size`. Verify: `rg` shows no second unclamped scene-dimension computation in `src/platform/pipeline.c`.
- [x] 3.2 `tests/unit/render_tests.c`: add a post-scale case that sets the viewport to 2560×1440, sets render scale 2, and asserts `efx_render_surface_size` reports 4096×2880 (clamped), plus a normal 640×480 scale-2 case reporting 1280×960; reset scale/viewport after the case. Verify: `ctest -R render_tests` passes.
- [x] 3.3 Confirm `src/render/render_target.c`'s `efx_render_surface_size` path needs no edit beyond the clamp in 3.1; verify the 2D camera/`setCamera2D` frame at scale 2 still spans the surface (the `post_scale_2x` golden in 5.4 is the end-to-end check).

## 4. Reference docs

- [x] 4.1 `gallery/src/api/efx.d.ts` (`setRenderScale` TSDoc): add a 2× supersampling example (`setRenderScale(2, { filter: 'linear' })`) and a sentence that the scene target is clamped to the engine's maximum target dimension, so a very large surface renders the chain at the cap instead of dropping it; no signature or error changes. Verify: `npm --prefix gallery run check` passes.
- [x] 4.2 Regenerate the committed reference with `npm --prefix gallery run docs:markdown` and run `npm --prefix gallery run docs:check`. Verify: no drift and the new example appears in the generated `setRenderScale` reference.
- [x] 4.3 Audit `docs/js-api.md`: no API design rule changes, so it should stay untouched; record the confirmation. Verify: `git diff --stat` shows no `docs/js-api.md` change.

## 5. Goldens

- [x] 5.1 Re-baseline `post_bloom` on the verification server with the documented llvmpipe capture recipe (capture to a scratch path, SFTP back, commit; see `docs/verification-server.md`). Review the old and new PNGs side by side: the threshold transition is smooth, overlaps keep hue/headroom, and the glow radius is unchanged at 480p. Verify: `ctest -R '^golden_post_bloom$'` passes after the PNG is committed.
- [x] 5.2 Verify `post_blur_large` and `post_mix` against their committed PNGs (the large-blur path now uses the 4-tap downsample; the server capture differs by at most 1/255, so no re-baseline is needed) and confirm the blur is the same gaussian shape. Verify: both `golden_post_blur_large` and `golden_post_mix` pass.
- [x] 5.3 Add `tests/goldens/post_bloom_knee/`: a horizontal luminance ramp from 0.5 to 1.0 (e.g. a full-screen white quad multiplied by a per-column vertex/gradient or a generated 256×1 ramp texture stretched across the frame), bloom at the default threshold, `mix: 1`; the output must show a monotonic ramp with no step at 0.8. Capture the golden server-side. Verify: `golden_post_bloom_knee` passes and the PNG visibly has no threshold edge.
- [x] 5.4 Add `tests/goldens/post_scale_2x/`: a high-frequency 2D scene (rotated checker / thin diagonal lines with a base draw underneath) rendered with `setRenderScale(2, { filter: 'linear' })`; the 1280×960 scene downsamples to the 640×480 capture. Add `post_bloom_knee` and `post_scale_2x` to the `tests/CMakeLists.txt` scene list, capture both server-side, and force the web golden repack (`rm build-web-golden/player_web_golden.{js,data}`) per the stale-`.data` note. Verify: `golden_post_scale_2x` passes and a scale-1 variant of the same scene visibly aliases more.
- [x] 5.5 Run the full native and web golden suites and confirm every scene outside the five named ones is byte-identical (fast path, `post_scale_nearest/linear`, `post_order_*`, `post_colorfilter`, `post_user_rt`, all 3D/2D/lighting scenes). Verify: `python3 tools/verify_remote.py all <branch>` is green before CI dispatch.

## 6. Decision record and spec validation

- [x] 6.1 Write `docs/decisions/0070-ldr-bloom-response-and-supersampling.md` per `docs/decisions/TEMPLATE.md`: LDR bloom uses a soft knee, a screen composite, a 4-tap downsample and a resolution-relative radius; `scale: 2` SSAA is the documented quality lever; HDR/tonemap, MSAA and output dithering are rejected for this pipeline; scene sizes clamp at 4096. Add the row to `docs/decisions/README.md`. Verify: the ADR exists, is indexed, and `docs/decisions/README.md` has no numbering collision.
- [x] 6.2 Confirm `AGENTS.md` needs no change: this change adds no new invariant beyond the ADR pointer and the existing render-scale rule. Verify: `git diff --stat` shows no `AGENTS.md` change, or the change is a one-line pointer if the implementation exposes one.
- [x] 6.3 Run `npx openspec validate "bloom-quality-and-supersampling" --type change --strict`. Verify: exit code 0; the MODIFIED `post-fx` delta keeps every existing scenario name.

## 7. Verification gate

- [x] 7.1 Local headless suite: configure `cmake -B build -DEFX_HEADLESS=ON`, build `-j4`, and run `ctest --test-dir build -E golden`; confirm zero failures and the new clamp case passes.
- [x] 7.2 Server pre-filter: commit the change on a branch, push, and run `python3 tools/verify_remote.py all <branch>` (native goldens, Emscripten goldens, gallery smoke); fix and re-verify until green, and never dispatch CI before this passes.
- [x] 7.3 Four-target gate: run `gh workflow run ci.yml --ref <branch>` and iterate in order — Linux first, then Windows, then macOS. Confirm every run publishes archives and the golden jobs match the re-baselined PNGs on all four targets.
