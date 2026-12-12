# Spec Delta

## ADDED Requirements

### Requirement: Deterministic headless capture

The player's capture run mode (`--capture-frame <N> --capture-output <file>`)
SHALL produce the same complete image for the same resource root on every run
on a given target. It SHALL render frames 1 through `N` and write the final
rendered frame as a PNG, with no change to the existing capture size, CLI
contract, or tolerance policy.

The captured image SHALL be read back from the completed GPU work for the
capture frame. Readback SHALL NOT begin before that frame's rendering has
completed, and the capture SHALL NOT depend on swapchain presentation,
drawable acquisition, window visibility, or window occlusion. On Emscripten,
the canvas drawing buffer SHALL retain the completed frame until the capture
is encoded.

Capture mode SHALL use a fixed, documented frame duration for all
script-visible time: the first frame reports `dt = 0` and every later frame
reports `dt = 1/60`. Update hooks, `efx.time`, engine particle stepping, and
video playhead advancement therefore SHALL NOT inherit wall-clock frame
pacing. Ordinary windowed runs SHALL keep wall-clock `dt`.

A capture run SHALL exit 0 only after a complete capture has been produced.
Failure to set up the capture source, read back the frame, encode the PNG, or
write the output SHALL print a diagnostic to stderr and exit non-zero. When
the capture is written to a filesystem path, the write SHALL be
complete-or-absent: the player writes a temporary file and atomically
replaces the output only after the PNG is complete, so a failed or terminated
run never leaves a truncated PNG. The player SHALL NOT retry a failed capture
internally.

#### Scenario: Repeated capture is byte-identical

- **WHEN** the same resource root is captured five times on the same target
- **THEN** every run exits 0, every output PNG is complete and non-blank, and
  all five files are byte-identical

#### Scenario: Capture is independent of presentation

- **WHEN** the capture runs while its window is occluded, unfocused, or not
  frontmost
- **THEN** the output PNG contains the same completed frame as a visible-window
  run, with no blank or partial image

#### Scenario: Fixed capture clock is reproducible

- **WHEN** a scene whose rendered output depends on accumulated `dt` is
  captured at the same frame number repeatedly
- **THEN** every run renders the same frame because capture mode advances time
  by the fixed capture frame duration

#### Scenario: Capture readback failure exits non-zero

- **WHEN** the capture source cannot be created or the frame cannot be read
  back
- **THEN** the player prints a diagnostic and exits non-zero without writing a
  PNG

#### Scenario: Output write failure leaves no partial file

- **WHEN** the PNG cannot be written to the requested output path
- **THEN** the player prints a diagnostic, exits non-zero, and leaves no
  truncated or partial file at the output path

#### Scenario: Successful capture produces one complete file

- **WHEN** a capture run succeeds
- **THEN** exactly one complete PNG exists at the output path and the process
  exits 0
