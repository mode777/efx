# standalone-export Specification

## Purpose
Defines the standalone payload envelope appended to a prebuilt EFX player, the
per-platform artifact shapes, and the deterministic packager that produces
them, so a game can ship as one double-clickable native file.

## Requirements

### Requirement: Versioned payload envelope

A standalone EFX game SHALL be a prebuilt player binary followed by the game's
zip archive followed by a fixed 24-byte footer at end of file. All footer
integers SHALL be little-endian regardless of the host byte order. The footer
SHALL have exactly this layout:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 8 | `payload_size` (u64) — byte length of the game zip |
| 8 | 4 | `format_version` (u32) — `1` for this format |
| 12 | 4 | `flags` (u32) — reserved, `0` |
| 16 | 8 | magic `EFXPKG1\0` (`45 46 58 50 4b 47 31 00`) |

The payload region SHALL start at `file_size - 24 - payload_size` and SHALL
contain the game zip byte-for-byte; the envelope SHALL NOT wrap, compress,
encrypt, or rewrite the archive. The payload size SHALL be greater than zero
and SHALL NOT exceed the engine's fixed archive limit of 256 MiB
(268435456 bytes), the same cap applied to a dropped archive. The player's own
bytes SHALL precede the payload, so the payload offset SHALL be greater than
zero.

#### Scenario: Appended zip is located from the footer

- **WHEN** a player file ends with a game zip followed by a version-1 footer
- **THEN** the payload region is the exact zip bytes and its offset is
  `file_size - 24 - payload_size`

#### Scenario: Little-endian encoding

- **WHEN** a payload footer is produced or read on any supported host
- **THEN** its multi-byte fields use little-endian byte order

#### Scenario: Oversized payload is rejected

- **WHEN** a footer declares a `payload_size` above 256 MiB
- **THEN** the payload is rejected as invalid

### Requirement: Payload validation

The player SHALL validate the envelope before mounting it. Validation SHALL
reject a file that is too short to contain a footer, a damaged magic in an
otherwise plausible version-1 trailer, an unsupported `format_version`,
nonzero `flags`, a zero payload size, a payload size above the cap, a payload
offset of zero, an offset or size that overflows or does not fit the file, a
region that does not open as a zip archive, and an archive that does not
contain a readable `main.js` entry. A file whose trailing bytes do not form a
plausible version-1 trailer at all SHALL be treated as having no payload, so a
normal player binary without one keeps its usage behavior. Validation failure
SHALL be distinguishable from "no payload present" and SHALL NOT fall back to
the usage message. Validation SHALL be performed against synthetic in-memory
buffers without touching the filesystem so every rejection class is
unit-testable.

#### Scenario: Bad magic

- **WHEN** an otherwise plausible version-1 trailer does not end with
  `EFXPKG1\0`
- **THEN** validation reports a bad-magic payload error

#### Scenario: Plain player has no payload

- **WHEN** a player with no appended payload is inspected and its trailing
  bytes do not form a plausible version-1 trailer
- **THEN** it is treated as having no payload, not as corrupt

#### Scenario: Unsupported version

- **WHEN** the footer declares a `format_version` other than `1`
- **THEN** validation reports an unsupported-version payload error

#### Scenario: Reserved flags set

- **WHEN** the footer declares nonzero `flags`
- **THEN** validation rejects the payload

#### Scenario: Truncated or bogus size

- **WHEN** the file is shorter than a footer, the payload size is zero, or the
  declared region starts at offset zero or runs past the file
- **THEN** validation rejects the payload

#### Scenario: Not a zip archive

- **WHEN** the declared payload region does not open as a zip archive
- **THEN** validation rejects the payload as unreadable

#### Scenario: Zip without the entry script

- **WHEN** the declared payload region opens as a zip but has no readable
  `main.js`
- **THEN** validation rejects the payload as an unusable game archive

### Requirement: Per-platform artifact shape

The packager SHALL produce exactly one double-clickable native artifact per
platform from a prebuilt player for that platform: `MyGame.exe` on Windows (the
player bytes followed by the payload), `MyGame` on Linux (the same, with
executable permission), and `MyGame.app` on macOS. The macOS artifact SHALL be
a minimal application bundle whose `Contents/MacOS/MyGame` is the packed player
and whose `Contents/Info.plist` declares that executable, a bundle identifier
derived from the game name, the `APPL` package type, and the display name. The
artifact SHALL run without a root argument, without a separate resource root,
without a launcher script, without a working-directory assumption, and without
writing temporary files. Signing, notarization, icons, and custom bundle
version metadata are outside this format.

#### Scenario: Windows artifact

- **WHEN** the packager is given a prebuilt Windows player and a valid game zip
- **THEN** the output is a `MyGame.exe` whose bytes are the player followed by
  the zip and footer

#### Scenario: Linux artifact

- **WHEN** the packager is given a prebuilt Linux player and a valid game zip
- **THEN** the output is an executable `MyGame` file with the same byte layout

#### Scenario: macOS artifact

- **WHEN** the packager is given a prebuilt macOS player and a valid game zip
- **THEN** the output is a `MyGame.app` directory with a working
  `Contents/MacOS/MyGame` executable and a minimal `Contents/Info.plist`

#### Scenario: Application runs from its own location

- **WHEN** the artifact is moved to another directory and launched with no
  arguments and an unrelated working directory
- **THEN** the embedded game's `main.js` runs and its resource loads resolve
  inside the payload

### Requirement: Deterministic, dependency-free packager

The packager SHALL copy the prebuilt player bytes and the game zip bytes
unchanged and append the fixed footer; it SHALL NOT compile, link, sign, or
rewrite either input. Given identical input bytes and artifact name, repeated
packaging SHALL produce byte-identical output. The packager SHALL reject a
missing or unreadable player, a game input that is not a zip containing
`main.js`, a payload above the 256 MiB cap, and an invalid artifact name. It
SHALL require a player prebuilt for the selected platform and SHALL NOT
cross-compile. The packager SHALL expose no script-facing API; the envelope is
a host-level distribution format.

#### Scenario: Repeated packaging is byte-identical

- **WHEN** the same player, game zip, name, and platform are packed twice
- **THEN** both outputs are byte-identical

#### Scenario: Invalid input is rejected

- **WHEN** the game input is not a zip, lacks `main.js`, exceeds the cap, or
  the player file is missing
- **THEN** the packager prints a diagnostic and produces no artifact

#### Scenario: No script surface

- **WHEN** a game runs from a standalone artifact
- **THEN** its script observes the same `efx` namespace as a normal
  resource-root run, with no payload-specific function, property, or host
  channel
