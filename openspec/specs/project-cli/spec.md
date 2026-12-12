# project-cli Specification

## Purpose
Defines the optional, independent `efx-cli` developer tool: how it is
installed, how it scaffolds and runs a project natively and in the browser,
how it packs a reproducible resource archive, how it exports standalone
artifacts with the ADR 0077 envelope, and how it diagnoses the environment.
It is a development-time tool and never a dependency of the player or a game.

## Requirements

### Requirement: Independent developer tool

The CLI SHALL be distributed as the npm package `efx-cli` with the executable
name `efx`, and SHALL run on Node.js 20 or newer on Windows, Linux, and macOS.
It SHALL be usable through `npx efx-cli` and as a project `devDependency`. It
SHALL NOT be a runtime dependency of the player, the web player, or any game,
and the player SHALL remain fully usable without the CLI installed. The CLI
SHALL NOT link to or load the engine; it SHALL interact with the player only
by spawning a prebuilt binary and reading/writing files.

#### Scenario: Bootstrap through npx

- **WHEN** a user runs `npx efx-cli new my-game` in an empty directory
- **THEN** the CLI runs without a prior global install and scaffolds the
  project

#### Scenario: Project-local tool

- **WHEN** a project declares `efx-cli` as a dev dependency and runs
  `npm start`
- **THEN** the project-local CLI version is used

#### Scenario: Player without the CLI

- **WHEN** a user runs a game resource root with the player binary and never
  installs the CLI
- **THEN** the game runs with unchanged behavior

### Requirement: Project scaffolding and layout

`efx new <dir>` SHALL create a project containing `efx.json`, `package.json`,
`game/main.js`, a README, and a `.gitignore`. `efx init [dir]` SHALL add the
project metadata to an existing resource root without moving or rewriting its
game files. The `game/` directory SHALL be the resource root; npm tooling and
project metadata SHALL live outside it. `efx.json` SHALL support at least
`name`, `root`, an optional `build` command, and `exclude` patterns, and SHALL
be optional when the project directory itself contains `main.js`. The CLI
SHALL provide at least `blank`, `3d`, and TypeScript templates; the TypeScript
template SHALL include a `tsconfig.json`, a type reference to the engine's
ambient `efx` declarations, a build command that emits CommonJS into the
resource root, and the required `typescript` dev dependency.

#### Scenario: Default scaffold

- **WHEN** `efx new my-game` completes
- **THEN** `my-game/game/main.js`, `my-game/efx.json`, and
  `my-game/package.json` exist and `efx run` works from `my-game`

#### Scenario: TypeScript scaffold

- **WHEN** `efx new my-game --template ts` completes
- **THEN** the project has TypeScript sources, a `tsconfig.json` using the
  CommonJS emit settings, and an `efx` type reference, and `efx run` builds
  the project before launching it

#### Scenario: Existing root

- **WHEN** `efx init` runs in a directory containing `main.js`
- **THEN** it adds the project metadata without changing `main.js` or the
  other resource files

#### Scenario: Missing entry script

- **WHEN** `efx run` targets a project whose resolved resource root has no
  `main.js`
- **THEN** the CLI prints a diagnostic naming the root and exits non-zero
  without launching the player

### Requirement: Native run

`efx run [dir]` SHALL resolve the host platform's player executable for the
CLI's pinned engine version, resolve the project's resource root from
`efx.json` or the target directory, optionally run the declared `build`
command, and spawn the player with the resource root as its argument. The CLI
SHALL forward the player's standard streams, signals, and exit status. It
SHALL pass through `--script <file>`, `--repl`, and arguments after `--`
according to the player's existing run modes. If the player binary is missing,
not executable, built for another platform, or the environment lacks a usable
display on a windowed run, the CLI SHALL print an actionable diagnostic and
exit non-zero.

#### Scenario: Run a project

- **WHEN** a valid project is run with `efx run`
- **THEN** the native player opens the game and the CLI exits with the
  player's exit status when the game ends

#### Scenario: Script mode

- **WHEN** a user runs `efx run --script tests/boot.js`
- **THEN** the player's headless `--script` mode runs that script and the CLI
  propagates its exit code

#### Scenario: Build hook

- **WHEN** `efx.json` declares a `build` command and `efx run` is invoked
- **THEN** the command runs first and a non-zero build result stops the run
  with that diagnostic and exit status

#### Scenario: Missing runtime

- **WHEN** the host platform's player package is unavailable or the optional
  dependency was omitted
- **THEN** the CLI explains how to install or fetch it and exits non-zero

### Requirement: Web development server

`efx run --web [dir]` SHALL pack the current resource root into a zip archive,
serve a same-origin development page, the web player assets, and that archive,
and boot the game with the archive mounted through the existing host asset
channel. It SHALL watch the resource root and, on a change, rebuild the
archive and reload the page. It SHALL bind to `127.0.0.1` by default and SHALL
provide `--port`, `--host`, `--open`, and `--no-open`. It SHALL NOT attempt a
live script or engine reset; a reload is the reset. It SHALL reject `--repl`
with a clear diagnostic and SHALL surface game script errors in the terminal
or the page.

#### Scenario: Browser preview

- **WHEN** `efx run --web` starts on a project with `main.js`
- **THEN** the served page runs the game and the project's assets resolve from
  the generated archive

#### Scenario: Reload on change

- **WHEN** a resource file changes while the web server is running
- **THEN** the archive is rebuilt and the page reloads into a fresh engine
  instance

#### Scenario: Local binding by default

- **WHEN** the web server starts without `--host`
- **THEN** it listens only on `127.0.0.1`

#### Scenario: Repl unavailable on web

- **WHEN** `efx run --web --repl` is invoked
- **THEN** the CLI reports that the REPL is desktop-only and does not start
  the server

### Requirement: Deterministic pack

`efx pack [dir]` SHALL produce a zip archive whose entries are the resource
root's files, with `main.js` present at the archive root. The archive SHALL be
deterministic for identical input bytes: sorted entry names, fixed timestamps,
and no host-clock or filesystem-order dependence. Packing SHALL exclude
project metadata, npm tooling, version-control data, editor noise, and any
`exclude` patterns, and SHALL NOT include files outside the resource root. It
SHALL reject a missing `main.js`, a path that escapes the root, and an archive
above the engine's 256 MiB archive cap.

#### Scenario: Pack a project

- **WHEN** `efx pack` runs on a valid project
- **THEN** the output zip contains the game files with `main.js` at the root
  and the player can run it as a zip resource root

#### Scenario: Byte-identical repeat

- **WHEN** `efx pack` runs twice on unchanged inputs
- **THEN** both archives are byte-identical

#### Scenario: Excluded tooling

- **WHEN** the resource root or project contains `package.json`,
  `node_modules`, `.git`, or `exclude` patterns
- **THEN** those entries are absent from the archive

#### Scenario: Cap enforced

- **WHEN** the packed archive would exceed 256 MiB
- **THEN** the CLI rejects it with a diagnostic and writes no artifact

### Requirement: Standalone export

`efx export [dir] --platform <target>` SHALL pack the project, obtain a
prebuilt player for the target platform, and write the standalone envelope
defined by `standalone-export`: the player bytes, the game zip bytes, and the
version-1 footer. It SHALL support at least the host target, the platform ids
`linux-x64`, `linux-arm64`, `win32-x64`, `darwin-arm64`, `darwin-x64`, and the
`web` target, plus `all` for the available native targets. Native output SHALL
be `MyGame.exe`, an executable `MyGame`, or `MyGame.app` as appropriate. Web
output SHALL be a static directory containing the runner page, the web player
assets, and the game archive. The CLI SHALL fetch non-host runtimes instead of
compiling them, SHALL NOT sign, notarize, or icon the outputs, and SHALL
document that signing must happen after export. It SHALL reject unsupported
targets, unsafe artifact names, and inputs that are not valid games.

#### Scenario: Host export

- **WHEN** `efx export --platform <host>` runs on a valid project
- **THEN** the output artifact runs the game when launched with no arguments
  from an unrelated working directory

#### Scenario: Cross-target export

- **WHEN** `efx export --platform darwin-arm64` runs on a Linux host with
  access to the published runtimes
- **THEN** the CLI fetches the macOS runtime and produces a `MyGame.app`
  without compiling the engine

#### Scenario: Web export

- **WHEN** `efx export --platform web` runs
- **THEN** the CLI writes a static directory that runs the game when served
  by any static web host

#### Scenario: Unsupported target

- **WHEN** the requested platform is not published for the pinned version
- **THEN** the CLI lists the supported targets and exits non-zero without
  producing a partial artifact

### Requirement: Environment diagnostics

`efx doctor [dir]` SHALL report the Node version, host platform and
architecture, CLI version, pinned engine version, host player package and
binary path/executable status, runtime cache location, resolved resource root
and `main.js` presence, display availability on Linux, and dev-server port
availability. It SHALL exit non-zero when a condition required by the
requested operation is missing, and zero otherwise.

#### Scenario: Healthy environment

- **WHEN** `efx doctor` runs with a valid project and host runtime
- **THEN** it reports each check and exits zero

#### Scenario: Missing runtime is fatal

- **WHEN** the host player package is absent
- **THEN** `efx doctor` reports the missing runtime and exits non-zero

### Requirement: Cross-platform behavior

The CLI SHALL handle paths containing spaces and non-ASCII characters, SHALL
spawn the player without relying on a POSIX shell, SHALL set the executable
permission on POSIX artifacts, and SHALL use each platform's standard
cache/config locations. It SHALL forward termination signals to the running
player and exit with the player's status or the conventional signal status.

#### Scenario: Path with spaces

- **WHEN** a project lives in a directory whose path contains spaces
- **THEN** `efx run` and `efx export` operate on the correct root and outputs

#### Scenario: Windows launch

- **WHEN** `efx run` executes on Windows
- **THEN** it launches the `.exe` player directly and preserves the exit code

### Requirement: No script surface

The CLI SHALL NOT add functions, properties, or globals to the script-facing
`efx` namespace, SHALL NOT provide Node or browser APIs to game scripts, and
SHALL NOT change the payload, resource-loading, or player contracts. A game run
through the CLI SHALL observe the same `efx` API as one run directly through
the player.

#### Scenario: Unchanged script surface

- **WHEN** a game is launched through `efx run`
- **THEN** its script sees the same `efx` namespace and no CLI-specific host
  objects

#### Scenario: Unsupported envelope version

- **WHEN** the CLI is asked to export for a pinned runtime whose payload
  format version it does not implement
- **THEN** it refuses with a version diagnostic rather than writing an
  incompatible artifact
