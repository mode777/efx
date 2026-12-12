# Tasks

## 1. Pin the failure before the fix

- [x] 1.1 Add a `--nonblank <png>` mode to `tests/imgdiff.c` that decodes with stb and exits non-zero on a uniform image; verify a uniform test PNG fails and a real golden passes
- [x] 1.2 Add `tests/run_capture_determinism.cmake` (N=5 captures, exit-code, file-presence, byte-identity via `cmake -E compare_files`, non-blank, optional golden diff) and register it in `tests/CMakeLists.txt` for `text_basic`, `skin_pose`, and `particles`; verify with `ctest -R capture_determinism` on a display build
- [x] 1.3 Add the time-driven `tests/goldens/capture_dt/main.js` scene (accumulate `update(dt)`, draw a solid integer-aligned quad at frame 6) with no golden yet; verify the determinism runner detects differing captures on unfixed `main`
- [x] 1.4 Add the web repeat mode to `tools/run_web_goldens.mjs` (reload and capture each determinism scene five times, compare base64 PNG bytes, run the non-blank check) and skip scenes without a committed `golden.png`; verify with the pinned headless Chrome build
- [x] 1.5 Run the new checks on unfixed `main` through `python3 tools/verify_remote.py all fix-capture-frame-determinism` and a macOS gate dispatch; record target, scene, run, and artifact for every failure, noting any target that does not reproduce

## 2. Fix capture readback and timing

- [ ] 2.1 In `src/platform/capture.c`, submit the Metal `synchronizeResource` blit on `sg_mtl_command_queue()` after the frame's passes and keep `waitUntilCompleted`; verify repeated captures on macOS are complete
- [x] 2.2 In `src/platform/platform.c`, use a fixed capture frame clock (frame 1 `dt = 0`, later frames `1/60`) while ordinary runs keep `sapp_frame_duration()`; verify the time-driven scene is byte-identical across runs
- [x] 2.3 Replace the direct `stbi_write_png` call with an encode-to-memory, sibling-temp-file, atomic-replace write (`MoveFileEx` with replace on `_WIN32`, `rename` elsewhere) and remove the temp file on failure; verify a failed write leaves no partial file
- [x] 2.4 Propagate capture setup/readback/encode/write failures to a non-zero exit (`efx_platform_run` returns the platform code, `run_root_session` lets a non-zero platform code win, macOS failure path uses `_exit(1)`); verify an unwritable output path exits non-zero with a diagnostic
- [x] 2.5 On the web capture path, publish `Module.webGoldenCapture` only after `toDataURL` succeeds and expose a failure sentinel the driver checks; verify a forced encode failure fails the web run instead of timing out silently

## 3. Re-establish the gate after the fix

- [x] 3.1 Generate and commit `tests/goldens/capture_dt/golden.png` with the pinned capture workflow (and record the server-side recipe used); verify the scene passes the golden and repeat checks on all four targets
- [x] 3.2 Include the B1 `render_order_glyph` scene in the determinism runner conditionally on its files existing; verify the registration activates after B1 lands without further edits
- [x] 3.3 Re-run the full native and web determinism suites on the fixed branch and confirm zero blank, partial, or differing captures; retain the pre-fix evidence next to the change

## 4. Documentation and durable decisions

- [x] 4.1 Write `docs/decisions/0081-deterministic-headless-capture.md` from `TEMPLATE.md` (completed-work readback, fixed capture clock, complete-or-absent output, non-zero failure, no harness retries) and add its row to `docs/decisions/README.md`; verify the index link resolves
- [x] 4.2 Confirm no script-facing surface changed: `git diff --exit-code gallery/src/api/efx.d.ts docs/api docs/js-api.md` and no `AGENTS.md` history entry is needed; verify `npm --prefix gallery run docs:check` passes
- [x] 4.3 Validate the change and its deltas with `npx openspec validate "fix-capture-frame-determinism" --type change --strict`

## 5. Verification

- [x] 5.1 Build and run the non-golden suite (`cmake --build build-h --target test` or the headless ctest build) and confirm unit, smoke, and display-list tests pass with zero regressions
- [x] 5.2 Run the golden and determinism suites locally on Linux/llvmpipe and confirm byte-identical, non-blank captures plus golden matches
- [x] 5.3 Push the branch and run `python3 tools/verify_remote.py all fix-capture-frame-determinism`; confirm both native and web jobs are green before dispatching CI
- [ ] 5.4 Dispatch `gh workflow run ci.yml --ref fix-capture-frame-determinism` and iterate in order Linux → Windows → macOS (plus the Emscripten/web job) until the full four-target gate is green
- [ ] 5.5 After the gate, append the gate result and the consumer follow-up (remove the `efx-playground` retry wrapper) to the change, then archive it with the ADR in place
