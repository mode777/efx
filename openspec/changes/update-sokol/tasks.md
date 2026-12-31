# Tasks

## 1. Pin and audit the Sokol snapshot

- [ ] 1.1 Confirm and record the target Sokol commit (`3cfdd911c21bec5cdbc7d404bb46df07415c0605` planning snapshot, 2026-12-29; record the exact commit used), replace `vendor/sokol/sokol_gfx.h`, `sokol_app.h`, `sokol_glue.h`, and `sokol_audio.h` in lockstep, and update `vendor/README.md`. Verify: `git diff --stat` touches only those headers and the README, and a desktop configure/build reports the expected removed-API errors (no value changes yet).
- [ ] 1.2 Audit all Sokol usage in `src/platform/` against the new headers/docs and record the per-resource mapping (frame-local buffers → `write_transient`; persistent textures → staging + `copy_buffer_to_image`; creation data/mips → packed range; dropped `dynamic_update`/`immutable`; app/audio deltas). Verify: a grep for `sg_update_buffer`, `sg_update_image`, `sg_append_buffer`, `dynamic_update`, `sg_image_data`, and `immutable` accounts for every platform occurrence, with no unlisted call sites.

## 2. Streaming buffers

- [ ] 2.1 Migrate frame-local streaming buffers (`P.vbuf`, `P.inst_vbuf`, posed/skinned vertex buffers, and any other per-frame buffer) to `.usage.write_transient` + `sg_write_buffer_transient`, preserving allocation/growth/reuse and writing before first bind in each frame. Verify: native and Emscripten builds compile, and the mesh/skinning/instancing/particle smoke and golden suites pass with no validation errors.
- [ ] 2.2 Audit playback passes for buffers that need cross-frame persistence or are written after binding; route any such case through a staging buffer + `sg_copy_buffer_to_buffer` and document why. Verify: no write-after-bind or missing-write validation errors appear in captures/tests, and the full platform API grep from 1.2 shows only the intended new calls.

## 3. Textures, mip data, and passes

- [ ] 3.1 Implement the platform-owned growable per-frame staging arena (4-byte aligned chunks, write all transient chunks before any copy) and migrate `efx_render_texture_update`/dynamic texture creation to `copy_dst` images with `sg_write_buffer_transient` + `sg_copy_buffer_to_image`, preserving exact full-replacement and coalesced-per-frame behavior. Verify: the `texture_update` golden, dynamic-texture/script tests, and mock-sink unit tests pass with no API/semantics changes.
- [ ] 3.2 Adapt mipmapped image creation to the single packed `sg_image_desc.data` range (or `write_unsealed` per level if required), keeping the deterministic CPU 2×2 box-filter chain and mip ordering byte-identical. Verify: mipmap resource/unit tests and mip-related goldens pass on the verification server with no unexpected pixel changes.
- [ ] 3.3 Update image creation flags (remove `immutable`, add `copy_dst`/staging usage where needed), render-target/shadow-pass attachment usage, and any sampled content against the new defined-content/store-action validation. Verify: render-target, shadow, depth, post-fx, and scene goldens plus unit tests pass with validation enabled and no new warnings/errors.

## 4. Platform app and audio adaptations

- [ ] 4.1 Keep the Linux audio backend on ALSA (`SAUDIO_USE_ALSA (1)` before the `sokol_audio.h` implementation and existing `asound` link), with no PulseAudio headers/links. Verify: Linux configure/build/link succeeds in an environment without `libpulse-dev`, and audio unit/smoke tests pass.
- [ ] 4.2 Adapt `src/platform/platform.c` / `capture.c` to the re-pinned `sokol_app.h` where required (removed/renamed fields, validity asserts, event changes) without adopting new app features. Verify: window/run-mode/input/capture/repl smoke tests and script input tests pass, with any intentional key-event behavior fix recorded.

## 5. Records and integration verification

- [ ] 5.1 Add apply-phase amendments to ADR 0061 (platform upload path is now staging/copy, not `sg_update_image`) and its `docs/decisions/README.md` summary row, plus ADR 0035's `sg_update_buffer` pose-upload note; no new ADR. Verify: links/rows are coherent, and `docs/js-api.md`, `docs/api/`, `efx.d.ts`, and `AGENTS.md` are intentionally unchanged (or updated only if a real invariant changed).
- [ ] 5.2 Run the local headless build and test suite (`cmake -B build -DEFX_HEADLESS=ON` and ctest), and `npx openspec validate "update-sokol" --type change --strict`. Verify: all pass and the change validates strictly.
- [ ] 5.3 Push the branch and run `python3 tools/verify_remote.py all <branch>`. Verify: native and web builds/goldens pass; fix and re-verify until green.
- [ ] 5.4 Dispatch the four-target gate (`gh workflow run ci.yml --ref <branch>`) and iterate Linux → Windows → macOS. Verify: all four targets (including web compare and docs) are green with no golden re-baseline.
- [ ] 5.5 Final audit: re-grep for removed Sokol APIs and confirm `vendor/README.md` matches the headers; record in the change that partial texture updates remain unimplemented and will be re-evaluated on top of the new copy primitives after this lands. Verify: no old API usage remains except intentional documentation/history, and no texture-update scope leaked in.

## Workflow follow-up

- Merge on green with `--no-ff` and push.
- Archive `update-sokol` and push; then re-open exploration of partial texture updates.
