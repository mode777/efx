# Spec Delta

## ADDED Requirements

### Requirement: Standalone payload boot

On desktop, when the player executable carries a standalone payload (the
`standalone-export` envelope) and no positional resource root is supplied, the
player SHALL detect the payload at end of its own executable, validate it, mount
the payload zip directly from memory as the resource root, read `main.js` from
it, and run the embedded game. The payload SHALL be validated before the
rendering surface is created; entry evaluation SHALL still happen after the
surface is ready, per the existing lifecycle contract. The payload SHALL NOT be
extracted to, or read through, a temporary file.

Root selection SHALL follow these precedence rules:

- An explicit positional resource root SHALL always win, and a payload SHALL
  NOT be inspected in that run.
- `--script <file>` SHALL never auto-mount the payload; the script's directory
  or its explicit `--root` remains the resource root.
- `--repl` without a root SHALL mount the payload when one is present; an
  explicit `--repl <root>` SHALL win.
- `--capture-frame` with no positional root MAY use the payload; an explicit
  positional root remains the capture root for golden tests.
- A player with no payload and no root SHALL keep printing usage and exiting
  non-zero.

A present-but-invalid payload SHALL produce a clear diagnostic on stderr and a
non-zero exit — never the usage message — when the run would otherwise use it.
This covers bad magic, an unsupported format version, nonzero flags, a zero or
oversized declared size, truncation, an offset that does not fit the file, a
payload region that is not a zip archive, and a zip without a readable
`main.js`. An explicit positional root or `--script` run SHALL be unaffected by
a corrupt payload because it is never inspected.

The payload buffer is session-owned and is mounted by reference: it SHALL stay
valid and unmodified for as long as the memory-backed resource provider is
open. A drag-and-drop swap or a repeated in-place swap SHALL close the embedded
provider and run the dropped root as before; the payload buffer MAY be released
only after the embedded provider is closed. The test-only `EFX_DROP_SIM_ROOT`
path SHALL keep exercising the same drop acceptance and load behavior.

The self-executable boot is desktop-only and SHALL NOT exist on Emscripten,
where there is no native executable to inspect. The memory-backed provider
itself remains available there as part of the shared core.

#### Scenario: No-argument run boots the embedded game

- **WHEN** a player binary with an appended payload is launched with no
  arguments
- **THEN** the embedded `main.js` runs and its loads resolve inside the payload

#### Scenario: Explicit root wins over a payload

- **WHEN** a player binary with a payload is launched with an explicit
  positional resource root
- **THEN** the explicit root runs and the payload is not inspected

#### Scenario: Script mode ignores the payload

- **WHEN** a player binary with a payload is launched with `--script <file>`
- **THEN** no payload is mounted and loads resolve from the script's directory
  or the explicit `--root`

#### Scenario: REPL uses the payload without a root

- **WHEN** a player binary with a payload is launched as `--repl` with no root
- **THEN** the embedded game's entry runs before console input and loads
  resolve inside the payload

#### Scenario: Capture uses the payload without a positional root

- **WHEN** a player binary with a payload is launched with `--capture-frame`
  and `--capture-output` and no positional root
- **THEN** the embedded game is rendered and the capture is written

#### Scenario: No payload and no root still shows usage

- **WHEN** a player binary with no payload is launched with no arguments
- **THEN** it prints usage and exits non-zero, as before

#### Scenario: Corrupt payload is a diagnostic, not usage

- **WHEN** a player binary carries a payload that fails footer or archive
  validation and is launched in a mode that would use it
- **THEN** it prints a diagnostic naming the payload failure and exits non-zero

#### Scenario: Drop replaces the embedded game

- **WHEN** the embedded game is running and a valid zip or directory is dropped
- **THEN** the dropped root swaps in place and the embedded game's replacement
  runs normally

#### Scenario: No self-executable boot on web

- **WHEN** the Emscripten player starts
- **THEN** it never inspects an executable for a payload and keeps its existing
  host-provided or resource-root boot behavior

## MODIFIED Requirements

### Requirement: Interactive console run mode launch

In addition to resource-root and `--script` modes, the desktop player SHALL
support `--repl [<root>]`, which opens the normal window and frame loop and
drives the REPL on stdin. When a root is supplied but is missing or unreadable,
the player SHALL print a diagnostic and exit non-zero. With no root, the player
SHALL mount the executable's embedded payload when one is present and run its
`main.js`; it SHALL start with the bare namespace only when no payload is
present. The run SHALL follow the standard exit-code contract. The mode is
desktop (embedded-runtime) only.

#### Scenario: Launch with a root
- **WHEN** the player is launched as `--repl <root>`
- **THEN** it opens the window, sets the root, and accepts console input

#### Scenario: Launch bare
- **WHEN** the player is launched as `--repl` with no root and no embedded
  payload
- **THEN** it opens the window and accepts console input with no resource root

#### Scenario: Bad root
- **WHEN** `--repl` names a missing or unreadable root
- **THEN** the player prints a diagnostic and exits non-zero

#### Scenario: Launch with an embedded payload
- **WHEN** the player is launched as `--repl` with no root but with an embedded
  payload
- **THEN** it mounts the payload, runs its `main.js`, and accepts console input
  against that root
