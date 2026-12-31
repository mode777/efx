# Tasks

## 1. quickjs-ng v0.19.0

- [x] 1.1 Confirm the `v0.19.0` snapshot (`1be9d97be830a174ac53ff64fa3d819d264c62df`, or record a newer upstream commit if it moved), replace `vendor/quickjs-ng` from the release snapshot, and update its row in `vendor/README.md`. Verify: the CMake quickjs-ng static target configures/builds on a desktop toolchain with tests/examples/CLI/install still disabled, and `quickjs-libc` is not linked.
- [x] 1.2 Run the desktop QuickJS-dependent suites (headless `ctest`, API/script suites, and the error catalog). Verify: all pass with no unexplained error-message or golden drift; note any upstream semantic fix that changes test output and resolve or record it explicitly before committing.

## 2. dr_libs

- [ ] 2.1 Refresh `vendor/dr_libs/dr_wav.h` and `dr_mp3.h` from the confirmed master pin (`113db5ac2a9c63eaef3da104b42356fba636ff66` planning snapshot; record the exact commit) plus any changed `LICENSE`, and update `vendor/README.md`. Verify: the desktop and Emscripten builds compile the existing `src/audio/dr_impl.c` with no new dependencies or warning-policy changes.
- [x] 2.2 Run the audio unit/smoke suites covering WAV and MP3 decode/streaming paths. Verify: all pass; any behavior difference is traced to an upstream fix and recorded in the change notes.

## 3. stb

- [ ] 3.1 Refresh the four used headers (`stb_image.h`, `stb_image_write.h`, `stb_truetype.h`, `stb_rect_pack.h`) from the confirmed master pin (`21866938dc8288aec83f31bb02e655a0d3847cd7` planning snapshot; record the exact commit) and update both stb rows in `vendor/README.md`. Verify: the desktop and Emscripten builds compile the existing stb implementation TUs under the current warning configuration, with any necessary call-site adjustment limited to compile compatibility.
- [x] 3.2 Run the image-load, font/text, resource-loading, capture/PNG, and relevant golden suites. Verify: all pass with no unexplained rendered-output change; if an upstream fix alters a golden, record the cause and re-baseline only with justification.

## 4. Integration verification

- [x] 4.1 Run the local headless build and test suite (`cmake -B build -DEFX_HEADLESS=ON` and the headless ctest run). Verify: every headless test passes. Also run `npx openspec validate "update-vendored-libs" --type change --strict`. Verify: validation passes and `vendor/README.md` pins match the snapshot commits actually present.
- [ ] 4.2 Push the branch and run `python3 tools/verify_remote.py all <branch>`. Verify: native and web checks/goldens pass; fix and re-verify until green.
- [ ] 4.3 Dispatch the four-target gate (`gh workflow run ci.yml --ref <branch>`) and iterate Linux → Windows → macOS. Verify: all four targets and the docs job are green.

## Workflow follow-up

- Merge on green with `--no-ff` and push.
- Archive `update-vendored-libs` and push; then start `update-sokol`.
