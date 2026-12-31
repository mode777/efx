# Proposal

## Why

Several high-priority vendored libraries are behind upstream and carry known
memory-safety, robustness, and correctness fixes that directly affect EFX's
embedded JS runtime, audio decoding, and asset parsing. Dependencies are
pinned snapshots under `vendor/` (ADR 0006) and never fetched at build time, so
refreshing them is a deliberate change. Doing this now — before returning to
feature work such as partial texture updates — restores known fixes and gives
later work a clean, verified baseline.

## What Changes

- **quickjs-ng: v0.17.0 → v0.19.0** (tag commit
  `1be9d97be830a174ac53ff64fa3d819d264c62df`). Replace the tarball snapshot;
  keeps the existing static-library CMake target with tests/examples/CLI/
  install disabled and no quickjs-libc. Includes security fixes, use-after-free
  and leak fixes, OOM/InternalError hardening, an exception-message pass, and
  the GCC 14+ performance regression fix. Public changes affecting EFX are
  source-compatible; the unused `JSInterruptHandler` signature change is out of
  scope.
- **dr_libs: refresh `dr_wav.h` and `dr_mp3.h`** to master
  `113db5ac2a9c63eaef3da104b42356fba636ff66` (planning snapshot). Picks up
  MP3 seek/LAME-tag/Xing/Info fixes and WAV overflow, large-seek, and u8→f32
  conversion fixes. Decoder API usage and licenses are unchanged.
- **stb: refresh the four used headers** (`stb_image.h`, `stb_image_write.h`,
  `stb_truetype.h`, `stb_rect_pack.h`) to master
  `21866938dc8288aec83f31bb02e655a0d3847cd7` (planning snapshot). Picks up
  image/font parsing robustness fixes (UTF16→UTF8 out-of-bounds write, buffer
  read overflow, leak/UB/BMP/GIF/JPEG handling, writer error and size checks).
  EFX keeps its existing limited call surface and warning-relaxed
  implementation TUs.
- **Record the pins** in `vendor/README.md` (version, commit, source) and note
  any configuration detail that changes.
- **Verification**: exercise the existing four-target gate — desktop unit/API
  and script suites, audio tests, resource/image/font suites, native and web
  goldens/compare, and docs checks — with no intended script-visible or
  rendered-output change.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

None. This is a behavior-preserving dependency refresh; no script-facing or
runtime requirement changes. `.openspec.yaml` sets `skip_specs: true`, and the
existing capabilities (`js-runtime`, `audio`, `resource-loading`, `font-text`,
`verification`) remain the regression contract.

## Impact

- **Vendor**: `vendor/quickjs-ng/**` (v0.19.0 snapshot),
  `vendor/dr_libs/dr_wav.h`, `vendor/dr_libs/dr_mp3.h`,
  `vendor/stb/stb_image.h`, `vendor/stb/stb_image_write.h`,
  `vendor/stb/stb_truetype.h`, `vendor/stb/stb_rect_pack.h`, and
  `vendor/README.md`.
- **Build**: unchanged target wiring — quickjs-ng remains desktop-only (ADR
  0022); the single-header implementation TUs (`src/resource/stb_image_impl.c`,
  `src/audio/dr_impl.c`, `src/render/stb_truetype_impl.c`,
  `src/render/stb_rect_pack_impl.c`, `tests/imgdiff.c`) stay as they are.
  No new external libraries or network access.
- **Script API**: none; no `js-api` delta, no `gallery/src/api/efx.d.ts`
  change, no `docs/api/` or `llms` regeneration, no `docs/js-api.md` change.
- **Docs/records**: `vendor/README.md` pin table and notes only. No new ADR —
  this is a pin refresh under ADR 0006; no `AGENTS.md` change.
- **Tests**: full four-target gate; if an upstream bugfix changes an expected
  output or error text, capture the cause in the change rather than silently
  re-baselining a golden.
- **Decisions**: existing verification policy ADR 0020/0023 unchanged.

## Non-goals

- Not updating `miniz`, `cgltf`, `glm`, `minigamepad`, FastNoiseLite, pl_mpeg,
  or `sokol-tools-bin` (moderate/low-priority or skip items; leave for a later
  refresh).
- Not updating Sokol — that is the separate `update-sokol` change.
- No new JS/engine features, no change to script semantics or error catalog
  beyond upstream bug fixes, no quickjs-libc, no host/browser/Node APIs.
- No new image/font/audio formats or API coverage; only the used header
  surfaces move.
- No partial texture update work; it is re-evaluated after this and the Sokol
  update are green.
