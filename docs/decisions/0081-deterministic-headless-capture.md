# 0081 — Headless capture is deterministic and fails loudly

Status: Accepted (2026-12, `fix-capture-frame-determinism`)

## Context

`--capture-frame` intermittently wrote a blank or partial PNG on EFX v0.6.0
(macOS ARM64), and consumers wrapped captures in a retry loop. Two independent
sources of nondeterminism existed:

1. **Unordered Metal readback.** Sokol commits each pass's command buffer on
   its own `MTLCommandQueue`; the capture readback created a *fresh* queue and
   submitted a `synchronizeResource` blit on it. Metal only orders command
   buffers within a queue, so the blit could run before (or during) the render
   pass and copy a partially written or stale texture.
2. **Wall-clock frame pacing.** Capture frames after the first received
   `sapp_frame_duration()`, so `update(dt)`, `efx.time`, particle stepping, and
   video playhead advancement varied run to run. The harness could not demand
   byte identity while the player's own clock was host-dependent.

Capture failures were also silent: readback and PNG-write errors printed to
stderr, but the process still exited 0, and `stbi_write_png` wrote directly to
the destination, so a failed run could leave a truncated file.

## Decision

A headless capture is a deterministic artifact with a loud failure contract:

- **Completed-work readback.** Readback may not begin before the capture
  frame's rendering completes, and it may not depend on presentation, drawable
  acquisition, or window/occlusion state. On Metal the synchronizing blit is
  committed on `sg_mtl_command_queue()` — the same queue sokol renders on — and
  waited on. GL keeps `glFinish` over the just-rendered default surface, D3D11
  keeps the ordered `CopyResource` + blocking `Map`, and the web reads the
  preserved canvas drawing buffer in the capture frame. No backend retries or
  polls for a "good enough" image.
- **Fixed capture clock.** Capture mode reports `dt = 0` on frame 1 and
  `1/60` on every later frame; ordinary windowed runs keep wall-clock `dt`.
  Script-visible time is therefore reproducible in capture mode.
- **Complete-or-absent output.** The PNG is encoded in memory and written to a
  sibling temporary file, then atomically replaces the destination
  (`MoveFileEx` with replace on Windows, `rename` elsewhere). A failed run
  removes the temporary file and leaves no partial PNG.
- **Non-zero failure.** Capture setup, readback, encode, and write failures
  print a diagnostic and exit non-zero; a non-zero platform code wins over a
  clean script exit, and macOS's AppKit-loop path uses `_exit(1)` like the
  existing hook-quit path. The web capture publishes `Module.webGoldenCapture`
  only after a complete encode and sets `Module.webGoldenError` otherwise.

The gate captures text-heavy (``text_basic``), skinned (``skin_pose``),
alpha/particle (``particles``), the B1 interleaved scene
(``render_order_glyph``), and the time-driven ``capture_dt`` scene five times
per target. Every run must exit 0, be non-blank, be byte-identical to run 1,
and match its committed golden when one exists. The web driver applies the
same byte-identity + non-blank checks.

## Consequences

- Capture is reproducible per target; byte identity is deliberately not
  required *across* targets, where ADR 0020's tolerance policy still applies.
- Any future capture/offscreen work must preserve completed-work ordering and
  the fixed clock; adding a second command queue, reading a drawable, or
  reintroducing wall-clock `dt` is a contract break.
- A capture that cannot be produced fails the run. Harnesses must not retry,
  sleep, or relax tolerance to turn a red capture green.
- The time-driven scene pins the clock. Changing the capture frame duration
  requires regenerating that golden and is a user-visible behavior change.
- `efx-playground` can remove its retry wrapper only after the four-target gate
  is green; the engine never ships a "capture may fail" contract.

## Rejected alternatives

- **Retry or sleep until the capture is non-blank.** The reported workaround,
  and it cannot distinguish a synchronization race from a slow frame. Rejected;
  the roadmap forbids closing B2 on a harness workaround.
- **An `MTLSharedEvent`/fence between the render and readback queues.** Correct
  in principle but requires the render command buffer handle, which sokol does
  not expose; sharing sokol's queue gives the same ordering with less coupling.
- **Read a `Shared` capture texture without a barrier.** Shared storage does not
  imply GPU completion; the CPU read is still undefined while the render
  encoder is writing.
- **Move every backend to an injected offscreen capture target up front.** GL,
  D3D11, and web already read back over a completion barrier; adding native
  texture/FBO management on three backends without evidence of a defect there
  is churn. That remains the documented fallback if a target fails the gate.
- **Keep wall-clock `dt` and require scenes not to use it.** Silent and
  unenforceable: `efx.time`, particles, and video advance from the same value
  the player supplies, so capture would still vary for ordinary scenes.
- **Write the PNG directly and let the harness notice a missing file.** It
  preserves false success (exit 0) and can consume a truncated file. Rejected.
