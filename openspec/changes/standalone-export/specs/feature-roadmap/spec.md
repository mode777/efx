# Spec Delta

## ADDED Requirements

### Requirement: F16 standalone export milestone

The roadmap SHALL define F16 (standalone export) as an orthogonal post-ladder
milestone. F16 SHALL cover the versioned payload envelope appended to a
prebuilt player, the memory-backed zip resource root, no-argument boot and root
precedence, the deterministic packager, and the single-file Windows, Linux,
and macOS artifact shapes. F16 SHALL NOT add web standalone export, signing or
notarization, payload compression or encryption, a script-facing API, or the
full `efx-cli`. Its only predecessors SHALL be F1 (player run modes and
lifecycle) and F6a (the directory/zip resource provider), both already gated.

F16's verification SHALL include headless unit tests for the payload decoder
and memory root on all four targets, native end-to-end ctest artifacts on
Windows, Linux, and macOS covering no-argument boot, root precedence,
`--script` isolation, and corrupt-payload diagnostics, preservation of the
existing `smoke_no_args` behavior, and a green Emscripten build and suite. No
golden-image test is required.

#### Scenario: F16 proposal position
- **WHEN** a proposal names F16 and its F1/F6a predecessors, both already
  gated
- **THEN** the proposal is in roadmap order and may proceed to implementation

#### Scenario: F16 verification gate
- **WHEN** F16 is declared complete
- **THEN** the decoder and memory-root unit tests pass on all four targets, the
  native end-to-end standalone artifact tests pass on the three desktop
  targets, `smoke_no_args` still passes, the Emscripten build and suite are
  green, and no golden-image test was introduced
