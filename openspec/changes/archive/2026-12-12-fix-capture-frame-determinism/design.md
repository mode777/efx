# Design

## Context

See `proposal.md` for the B2 motivation and the two capability deltas.
The current capture path is split across the platform and player layers:

- `src/platform/platform.c` renders into a 640×480 engine-owned color+depth
  attachment pair only on Metal (`efx_capture_setup`); on GL, D3D11, and the
  web it renders into the default surface and the frame callback calls
  `efx_capture_read_rgba` after `efx_pipeline_play()`, `sg_commit()`, and
  `efx_render_end_frame()`.
- `src/platform/capture.c` implements per-backend readback: GL binds the
  default framebuffer and calls `glFinish`/`glReadPixels`; D3D11 copies the
  swapchain buffer to a staging texture and maps it; Metal creates a **new
  command queue**, submits a `synchronizeResource` blit, waits on that
  command buffer, then calls `getBytes`; Emscripten encodes the original
  canvas with `toDataURL`.
- `efx_frame_cb` computes `dt` from `sapp_frame_duration()` on every frame
  after the first, and readback or PNG-write failures only print to stderr.
  `stbi_write_png` writes directly to the final path, and
  `efx_platform_run()` always returns 0, so the process can exit 0 without a
  valid capture.
- `src/player/player.c` derives the process exit code from the script
  runtime, not from the platform run, and on macOS the AppKit loop terminates
  the process instead of returning from `sapp_run`.

The leading cause of the reported macOS ARM64 blank/partial capture is the
Metal readback queue: sokol commits its render command buffers on its own
queue, and the capture blit is submitted on a different queue with no shared
event or fence. Metal does not order command buffers across queues, so the
blit can execute before the captured frame's rendering has finished. The
copy is therefore a race that sometimes reads a partially written or stale
texture — exactly the intermittent blank/partial symptom. `capture.c` already
has access to `sg_mtl_command_queue()`; the queue is the fix, not a longer
wait.

## Goals / Non-Goals

**Goals:**

- Reproduce B2 with a committed repeated-capture check before changing the
  capture path.
- Make every backend's capture readback depend on completed frame work, never
  on presentation timing, drawable acquisition, or wall-clock frame pacing.
- Make capture failure observable: non-zero exit, complete-or-absent output.
- Prove repeated-run byte identity and non-blank output on all four targets,
  including the web driver.

**Non-Goals:**

- No attempt to make captures byte-identical *across* targets; L1 tolerance
  remains per target (ADR 0020).
- No change to capture size, CLI shape, golden tolerance, or committed
  goldens for existing scenes.
- No B1 draw-order/glyph fix; B2 reuses B1 scenes once they exist but does not
  depend on B1's engine change.
- No new script-visible API or native class. Capture textures and attachments
  are engine-owned and never exposed to scripts, so the unmanaged-resource
  model (ADR 0011/0012) is unchanged.
- No retry or delay inside the player or harness.

## Decisions

### D1 — Pin the failure with a repeat harness before touching capture

Add the native repeat runner and the web repeat mode first, using the existing
text-heavy (`text_basic`) and skinned (`skin_pose`) scenes, `particles` as an
alpha-blended fill case, plus a small time-driven scene. On unfixed `main`, run it on the SSH verification
server and then dispatch the gate, recording the target, scene, run, and
artifact for every failure. The macOS leg is the expected reproduction
because the report is macOS ARM64; a pre-fix pass on llvmpipe is recorded as
"target does not reproduce", not as evidence the defect is absent.

The time-driven scene accumulates `update(dt)` into a position and draws a
solid, integer-aligned quad at frame 6. Under wall-clock `dt` the accumulated
value differs per run; under the fixed capture clock it is exact. Its golden
is generated only after the fix, so the pre-fix failure can be demonstrated by
byte inequality alone.

*Alternative rejected:* fixing the suspected Metal queue first and adding
tests afterward. It cannot show the gate failing on `main` and makes a
"fix" indistinguishable from a tolerance or retry change.

### D2 — Order the Metal readback on the rendering queue

Replace the fresh command queue in `efx_capture_read_rgba` with
`sg_mtl_command_queue()` and submit the `synchronizeResource` blit after
`sg_commit()`. A `MTLCommandQueue` executes committed command buffers in
submission order, so the blit cannot begin before every render pass already
committed for the capture frame. Keeping `waitUntilCompleted` on that command
buffer also guarantees `getBytes` sees the synchronized contents.

This keeps the existing injected-texture design (which already avoids the
framebuffer-only drawable on Metal) and requires no renderer changes.

*Alternatives rejected:*

- A short sleep or repeated readback until the image is non-blank. That is
  the retry wrapper the roadmap forbids and does not establish ordering.
- `MTLSharedEvent`/fence between queues. Correct in principle but requires
  the render command buffer handle, which sokol does not expose; the shared
  queue achieves the same ordering with less coupling.
- Switching the capture texture to `Shared` and reading without a barrier.
  Shared memory does not imply GPU completion; the read is still undefined
  while the render encoder is running.

### D3 — Keep GL/D3D11/web readback but hold it to the same contract

GL already calls `glFinish()` before `glReadPixels`; D3D11 already issues an
ordered `CopyResource` on the immediate context and a blocking `Map`; the web
path already reads the canvas before the browser composites the frame and
enables `preserveDrawingBuffer` in capture mode. These are completion
barriers over the work that produced the frame, so they stay.

The change hardens them rather than replacing them:

- bind the capture source explicitly and assert a non-zero size before readback;
- treat a readback or encode failure as a capture failure (D4);
- on the web, publish `Module.webGoldenCapture` only after `toDataURL`
  succeeds, and expose a failure sentinel so the driver cannot mistake a
  timeout or exception for a slow capture.

If a target still fails the repeat gate after these changes, the fallback is
to extend the injected 640×480 color+depth target to GL/D3D11 and read the
injected texture, matching Metal. That is larger and is not done up front
because the existing barriers are already correct on all three paths.

*Alternative rejected:* moving every backend to injected offscreen textures
immediately. It adds native texture/FBO management on three backends without
evidence that their readback boundary is the defect.

### D4 — Fixed capture clock, complete-or-absent output, and a real exit code

`efx_frame_cb` keeps `dt = 0` on frame 1 and uses `1/60` on later frames when
capture mode is active; ordinary runs keep `sapp_frame_duration()`. Because
the player feeds the same value to `efx_clock_begin_frame`, update/render
hooks, engine particle stepping, and the runtime's video tick, all
script-visible time becomes reproducible in capture mode.

The capture writer changes from "PNG straight to the output path" to:
`stbi_write_png_to_mem` → write a sibling temporary file → flush/close →
atomically replace the output (`rename` on POSIX, `MoveFileEx` with replace on
Windows) → remove the temporary file on any failure. A failed run leaves the
previous output untouched or absent, never a truncated PNG.

Capture setup, readback, encode, and write failures set the platform exit
code to 1 and stop the loop. On macOS, where the AppKit loop terminates the
process instead of returning from `sapp_run`, the failure path calls
`_exit(1)` for the same reason the hook-quit path does. On the other targets,
`efx_platform_run` returns the platform exit code and
`run_root_session` combines it with the script runtime code with a non-zero
platform code winning, so a capture failure cannot be masked by a clean
script exit.

*Alternatives rejected:*

- Keep printing only to stderr and rely on the harness to notice a missing
  file. That preserves the current false-success behavior and lets a retry
  wrapper hide the failure.
- Write to a fixed temp name. Concurrent captures would collide; a
  per-process/per-run sibling name is used instead.

### D5 — Gate with a native repeat runner and a web repeat mode

- **Native:** `tests/run_capture_determinism.cmake` captures a scene N=5
  times, requires exit 0 and a complete file for each run, checks every run
  is byte-identical to run 1 (`cmake -E compare_files`), runs a non-blank
  check, and compares to the committed golden when one exists. It is
  registered in `tests/CMakeLists.txt` under `EFX_BUILD_GOLDEN_TESTS` for
  `text_basic`, `skin_pose`, `particles`, and the time-driven scene; the B1
  scene is added conditionally when its files exist. The golden runner and
  registration gain an optional per-scene capture frame (default 2,
  `capture_dt` 6), and the web bridge exposes the same choice through a
  `?frame=` query so both suites capture the identical frame.
- **Non-blank:** `tests/imgdiff.c` gains a two-argument
  `--nonblank <png>` mode that fails on a uniform image (the blank/cleared
  frame) while keeping the existing three-argument tolerance comparison. This
  avoids a new binary and reuses the same stb decode. Only the determinism
  scene set runs it: some committed goldens (`clear`, the flat lighting/map
  reference scenes) are intentionally uniform.
- **Web:** the per-scene loop in `tools/run_web_goldens.mjs` is factored so a
  scene can be reloaded and captured repeatedly. The determinism list runs
  five times per scene, compares the base64 PNG bytes exactly, runs the
  non-blank check through `efx_imgdiff`, and fails with the offending run.
  The driver also skips a scene whose `golden.png` is not committed yet, so
  the time-driven scene can exist before its post-fix golden without breaking
  the web gate (the native `foreach` already defers such scenes). The pre-CI
  web suite rebuilds `efx_imgdiff` unconditionally so a warm verification
  server cannot run a stale comparator that lacks `--nonblank`.

Partial content is caught by the golden comparison; a blank frame is caught
by the non-blank check; run-to-run flakiness is caught by byte identity.

*Alternative rejected:* repeating every golden scene five times. It multiplies
gate time without covering a materially different render path.

### D6 — Record the durable contract in ADR 0081

The rules "capture reads completed work, uses a fixed clock, writes
complete-or-absent output, and fails loudly" constrain future capture,
offscreen, and harness work (including the F2x golden work), so they belong in
`docs/decisions/0081-deterministic-headless-capture.md`, indexed in
`docs/decisions/README.md`. B1 reserves ADR 0080, so B2 takes 0081.

## Risks / Trade-offs

- **The Metal race does not reproduce on llvmpipe/Linux** → Treat Linux as a
  non-reproducing target, record it honestly, and require the macOS gate leg
  for the before/after evidence; the fix is justified by the queue-ordering
  proof and the spec contract, not only by a local failure.
- **`sg_mtl_command_queue()` is part of sokol's backend API** → It is the
  public way to reach the queue sokol itself uses; pin the vendor version and
  add a note in the ADR that a future sokol upgrade must preserve queue
  ordering or revisit this seam.
- **Blocking `waitUntilCompleted` stalls the capture frame** → Capture runs
  are non-interactive and already synchronous; the stall is bounded by one
  frame and is preferable to a racy read.
- **GL/D3D11 default-surface readback could fail on an unusual driver** → The
  per-target repeat gate catches it; the documented fallback is the injected
  offscreen target used by Metal.
- **Fixed `dt` may change output of a time-driven scene** → It only applies to
  capture mode and only makes the value deterministic; committed golden
  scenes do not read `dt` or wall-clock time, and the new time-driven scene's
  golden is generated after the fix.
- **Atomic replace differs on Windows** → Use `MoveFileEx` with
  `MOVEFILE_REPLACE_EXISTING` on `_WIN32` and `rename` elsewhere; both are in
  the same directory, so no cross-volume copy is involved.
- **Web `toDataURL` can return a cleared canvas on some browser builds** →
  The web repeat/non-blank check detects it; the documented fallback is an
  offscreen framebuffer plus `readPixels` in capture mode.

## Migration Plan

No data, format, or script migration. The fix ships in place; the
`efx-playground` consumer keeps its retry wrapper until the four-target gate
is green, then removes it. Rollback is a revert of the player/platform and
test commit; the recorded pre-fix failure and ADR 0081 remain the record of
why the gate exists.
