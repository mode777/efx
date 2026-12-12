# Spec Delta

## ADDED Requirements

### Requirement: Standalone payload verification

The test suite SHALL verify the standalone payload format without requiring a
display or a GPU. A headless unit suite SHALL exercise the decoder over
synthetic in-memory buffers covering a valid envelope and every rejection class
(bad magic, unsupported version, nonzero flags, zero size, oversized size,
truncation, offset overflow or misfit, invalid zip, and a zip without
`main.js`), and SHALL exercise the memory-backed resource root over an embedded
fixture zip, including caller ownership and path safety. These unit tests SHALL
run on all four targets, with Emscripten running them under its existing Node
harness.

The native desktop test suite SHALL additionally build a real standalone
artifact from the freshly built player and a fixture game zip in the build
directory, launch it with no arguments, and assert the embedded game's output;
it SHALL assert that an explicit positional root wins, that `--script` ignores
the payload, that `--repl` and capture without a root use the payload, and that
a present-but-corrupt payload produces a payload diagnostic and a non-zero
exit rather than the usage message. The existing `smoke_no_args` case on a
player without a payload SHALL keep passing. The Emscripten build and its
existing suite SHALL stay green; no self-executable boot test is required
there, but the memory root SHALL be covered. No golden-image scene is required
for this capability.

#### Scenario: Decoder rejection matrix passes headlessly

- **WHEN** the payload unit suite runs on any supported target
- **THEN** every envelope and archive rejection class is reported as the
  expected error and the valid envelope is accepted

#### Scenario: Packed artifact boots without arguments

- **WHEN** the end-to-end test packs the built native player with a fixture
  game and launches the artifact with no arguments
- **THEN** the embedded entry script runs and the test observes its expected
  output

#### Scenario: Boot precedence is covered

- **WHEN** the end-to-end suite runs the packed artifact with an explicit root
  and with `--script`
- **THEN** the explicit root wins in the first case and the payload is not
  mounted in the second

#### Scenario: Corrupt artifact fails with a diagnostic

- **WHEN** the end-to-end suite launches an artifact whose payload is corrupt
- **THEN** the run exits non-zero with a payload diagnostic and does not print
  usage

#### Scenario: Four-target build stays green

- **WHEN** the full gate runs on Windows, Linux, macOS, and Emscripten
- **THEN** the payload and memory-root unit tests pass on every target, the
  native end-to-end artifact tests pass on the three desktop targets, and no
  golden-image test is introduced
