# Proposal

## Why

The roadmap records B2 as a P0 release blocker: the player's
`--capture-frame` can intermittently write a blank or partial PNG even when
the render hooks complete and a later run renders the scene correctly.
Evidence comes from the `efx-playground` consumer on EFX v0.6.0 (macOS
ARM64), where a retry wrapper hides the defect. A retry wrapper is a
consumer-side workaround, not a fix; capture must be reliable and
byte-reproducible before F17–F20 may proceed (ADR 0079).

## What Changes

- **Make capture readback independent of presentation.** The captured frame
  comes from the same completed GPU work that produced it, not from a race
  against the swapchain/drawable or a second command submission. On Metal the
  readback is ordered on the command queue that rendered the frame instead of
  an unordered fresh queue; the other backends keep their existing completion
  barriers (`glFinish`, ordered `CopyResource` + blocking `Map`, same-frame
  canvas readback) and are held to the same contract.
- **Give capture mode a fixed frame clock.** `--capture-frame` renders with a
  fixed, documented frame duration (frame 1 `dt = 0`, later frames `dt =
  1/60`) so `update(dt)`, `efx.time`, particle stepping, and video playhead
  advancement do not inherit wall-clock frame pacing. Ordinary windowed runs
  keep wall-clock `dt`.
- **Make capture failure visible and output complete-or-absent.** Capture
  surface setup, readback, and PNG write failures SHALL produce a diagnostic
  and a non-zero player exit instead of today's silent success. The PNG is
  written to a temporary path and atomically renamed, so a failed or killed
  run never leaves a truncated file that a retry wrapper could consume.
- **Add a repeated-capture gate on all four targets.** The standard suite
  captures the same text-heavy and skinned scenes N times per target and
  requires every run to exit 0, be byte-identical to the first run, be
  non-blank, and match the committed golden within the ADR 0020 tolerance. A
  time-driven scene pins the fixed capture clock. The web driver gets the same
  repeat/byte-equality/non-blank check. The test is added before the fix and
  its failure on unfixed `main` is recorded as evidence.
- **Record the durable capture contract in a new ADR** so future capture,
  offscreen, and harness work cannot reintroduce harness retries,
  presentation-dependent readback, or wall-clock capture timing.
- **Keep the consumer workaround** in `efx-playground` until the four-target
  gate passes; the fix does not accept the retry wrapper as the resolution.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `player-runtime`: adds a deterministic headless capture requirement — an
  engine-owned capture source and completed-work readback, a fixed capture
  frame clock, complete-or-absent output, and a non-zero exit on capture
  failure.
- `verification`: strengthens the golden-image harness's capture determinism
  to repeated-run byte identity plus non-blank and golden checks, and requires
  the check on all four targets, including the web capture driver.

## Impact

- **Player/platform**: `src/platform/platform.c` (capture frame clock,
  capture pass lifetime, exit-code propagation) and
  `src/platform/capture.c` (per-backend readback ordering, Metal command
  queue, atomic PNG write, error returns).
- **Player**: `src/player/player.c` (capture failure reaches the process exit
  code; no new CLI flag).
- **Tests**: a native repeated-capture CMake test and ctest registration for
  text-heavy, skinned, and time-driven scenes; non-blank checking in
  `tests/imgdiff.c` or a sibling tool; `tools/run_web_goldens.mjs` (or a
  shared web-capture helper) gains the repeat/byte-equality/non-blank mode.
- **Docs**: new ADR `docs/decisions/0081-deterministic-headless-capture.md`
  and its index row. No script-facing API change, so no
  `gallery/src/api/efx.d.ts`, `docs/api/`, or `docs/js-api.md` change is
  expected. `AGENTS.md` needs no change beyond the roadmap pointer that
  already names B2.
- **Verification**: the N-run repeat capture test, byte-identical output
  assertions, non-blank assertions, and the full four-target gate.
- **No BREAKING changes**: no public API, file-format, or payload change.
  Capture mode's fixed `dt` is a correction of an unspecified, host-dependent
  value; goldens are not expected to move because committed golden scenes do
  not read `dt` or wall-clock time.

## Non-goals

- No fix for B1 (`2d-layer`/`3d-core` draw-order and glyph corruption); B1
  owns interleaved 2D/3D correctness. B2 reuses B1's scenes only after they
  are committed, and this change does not require B1's engine fix.
- No new script-facing API, type-document, generated-reference, gallery
  sample, or CLI flag.
- No change to the capture image size (640×480), the tolerance policy, the
  committed goldens, or the `--capture-frame`/`--capture-output` CLI contract.
- No retry, delay, or tolerance relaxation in the player or harness as the
  fix.
- No F17–F20 feature work, and no editing of the roadmap or its ordering.

## ADR

New ADR `docs/decisions/0081-deterministic-headless-capture.md`: headless
capture is a deterministic, presentation-independent contract (fixed frame
clock, completed-work readback, complete-or-absent output, non-zero failure)
that constrains future capture, offscreen, and harness work. B1 reserves
ADR 0080, so B2 takes the next number; the ADR is written and indexed before
archive.
