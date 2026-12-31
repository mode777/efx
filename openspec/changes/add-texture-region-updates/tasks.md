# Tasks

## 1. Render seam and platform region upload

- [x] 1.1 Add the region update descriptor to `src/render/render.h`, implement `efx_render_texture_update_region` in `src/render/render_texture.c` (handle/liveness, dynamic flag, format, positive extents, source and destination bounds), route the existing full update through the same region-aware sink hook, and adapt the mock sink and render unit tests. Verify: `cmake -B build -DEFX_HEADLESS=ON` builds and the render/unit ctest cases cover full-equivalent, region, crop, bounds, format, and non-dynamic paths.
- [x] 1.2 Extend `src/platform/pipeline.c` staging records and `pipe_flush_texture_uploads` to store destination `x/y/w/h`, padded `row_pitch`, and issue `sg_copy_buffer_to_image` with the destination rectangle; stage contiguous regions in one transient write and narrower source crops row-by-row at 4-byte-aligned pitch. Verify: `src/platform/pipeline.c` syntax-checks against the pinned Sokol header, the existing full-update path stays equivalent, and region behavior is exercised by the golden scene in task 3 and the remote build in task 5.

## 2. Script API and web bridge

- [x] 2.1 Add the native `Texture.update(imageData, x, y, opts?)` overload in `src/api/api.c` with atomic validation (integer pixel rectangles, bounds, format, dynamic/liveness, unknown-option rejection), forwarding to `efx_render_texture_update_region`; add API/script unit tests for valid region/crop/order/overlap and every error class. Verify: headless `ctest` API tests pass and existing one-argument exact-size update tests remain unchanged.
- [x] 2.2 Mirror the overload and validation in `src/web/js/core.js` and forward destination/source rectangles through `src/web/bridge_render2d.c` to the shared region core; extend `tests/scripts/s_error_catalog.js` and its expected output for every new invalid region path. Verify: the catalog expected output matches the desktop validation, and the web harness runs the region cases with byte-identical error classes/messages in task 5.

## 3. Golden coverage

- [x] 3.1 Add a `texture_region` golden scene under `tests/goldens/` (script + any needed assets) that creates a dynamic RGBA8 texture and a dynamic `indexed8` texture, applies a patch, a sourceRect crop, an odd-width indexed region, and overlapping same-frame updates, then draws them; register it in `tests/CMakeLists.txt`. Verify: local headless test discovery lists the scene and the script runs without errors in a CPU-only/harness environment.
- [x] 3.2 Capture the canonical `texture_region` golden on the verification server (llvmpipe native per ADR 0020), commit it, and verify native and web golden checks both match with the surrounding texels preserved. Verify: `verify_remote.py all` includes the new scene green and no existing goldens change.

## 4. Declaration, docs, and ADR

- [x] 4.1 Update `gallery/src/api/efx.d.ts` with the `update` overloads, a single-use hidden/inline `TextureUpdateOptions` (`sourceRect?`), integer-pixel TSDoc, and type tests in `gallery/src/api/efx.type-test.ts` for both valid forms and rejected shapes; update the Texture row in `docs/js-api.md`; regenerate `docs/api/` and `llms*.txt`. Verify: `npm --prefix gallery run check`, `npm --prefix gallery run docs:check`, and `npm --prefix gallery run check:ts-samples` pass.
- [x] 4.2 Write `docs/decisions/0086-region-texture-updates.md` per `docs/decisions/TEMPLATE.md` (direct staging/region copies, no CPU shadow, positional destination + optional sourceRect, atomic validation, call-order overlap semantics, amendments to ADR 0061) and add its row to `docs/decisions/README.md`; regenerate `llms*.txt` if the index changes. Verify: the ADR link resolves, the README row is indexed, and `docs:check` passes.

## 5. Integration verification

- [x] 5.1 Run the local headless build and full ctest suite and `npx openspec validate "add-texture-region-updates" --type change --strict`. Verify: all headless tests pass and strict validation succeeds with no warnings.
- [x] 5.2 Push the branch and run `python3 tools/verify_remote.py all <branch>`. Verify: native and web builds, tests, error catalog, docs checks, and the new `texture_region` golden all pass; fix and re-verify until green.
- [ ] 5.3 Dispatch the four-target gate (`gh workflow run ci.yml --ref <branch>`) and iterate Linux → Windows → macOS. Verify: all four targets, native/web goldens, docs job, and CLI/package jobs are green with no existing golden re-baseline.
- [ ] 5.4 Final audit: confirm no CPU shadow storage was added, the one-argument `Texture.update` contract and its tests/goldens are unchanged, all validation paths are covered by both runtimes, and `docs/js-api.md`/declaration/reference/ADR records match the shipped API. Verify: reported audit evidence and clean working tree.

## Workflow follow-up

- Merge on green with `--no-ff` and push.
- Archive `add-texture-region-updates` and push.
