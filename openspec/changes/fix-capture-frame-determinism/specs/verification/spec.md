# Spec Delta

## ADDED Requirements

### Requirement: Repeated-capture determinism gate

The standard test suite SHALL capture the same text-heavy and skinned scenes at
least five times per target through the player's capture run mode. Every run
SHALL exit 0, produce a complete non-blank PNG, be byte-identical to the first
run, and — when the scene has a committed golden image — match it under the
ADR 0020 tolerance policy. The gate SHALL also capture a time-driven scene at
the same frame number repeatedly to pin the fixed capture clock.

The Emscripten capture driver SHALL apply the same repeat, byte-identity, and
non-blank checks to the same scene classes, using the pinned headless browser.

The gate SHALL be added before the fix, and its failure on unfixed `main` SHALL
be recorded in the change as evidence naming the target, scene, run, and
artifact. A blank, partial, truncated, or differing capture SHALL fail the
check and retain the offending artifact for triage. The gate SHALL NOT be made
green by retrying a capture in the player or harness, by adding a delay, or by
relaxing tolerance.

#### Scenario: Gate fails before the fix

- **WHEN** the repeated-capture test runs against unfixed `main`
- **THEN** at least one target's repeated captures differ, are blank, or are
  partial, and that failure is recorded in the change with its artifact

#### Scenario: Gate passes after the fix

- **WHEN** the repeated-capture test runs on the fixed player
- **THEN** all runs on Windows, Linux, macOS, and Emscripten exit 0 with
  byte-identical, non-blank PNGs, and golden matches where a golden exists

#### Scenario: Blank or partial capture fails

- **WHEN** any run in the repeat set is uniform, missing content, or truncated
- **THEN** the check fails, names the target, scene, and run, and retains the
  capture and any diff artifact

#### Scenario: Time-driven scene is reproducible

- **WHEN** a scene whose pixels depend on accumulated `dt` is captured
  repeatedly at the same frame number
- **THEN** every capture is byte-identical because capture mode uses the fixed
  capture frame duration

#### Scenario: Web capture shares the gate

- **WHEN** the Emscripten capture driver repeats a scene in the pinned headless
  browser
- **THEN** it applies the same byte-identity and non-blank checks as the native
  suite and fails with the offending run's bytes

#### Scenario: Retries are not the fix

- **WHEN** the repeat set is green only because the player or harness retried a
  failed capture
- **THEN** the gate is invalid; the capture must succeed on its first attempt
