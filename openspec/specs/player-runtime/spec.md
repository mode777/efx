# player-runtime

## Purpose

Defines the player executable's observable behavior: loading a resource root,
picking up the `main.js` entry script and its lifecycle hooks, the window and
frame loop, the `--script` run mode, and the exit-code contract.

## Requirements

### Requirement: Resource root loading
Given a path to a resource root directory, the player SHALL treat that
directory as the root of all game resources and SHALL load `main.js` from it as
the entry script. Code at the top level of `main.js` SHALL run once, after the
rendering surface is initialized and before the frame loop starts. The
rendering surface — window, GPU context, and engine pipelines — SHALL be ready
before top-level code executes, so top-level code may create or sample
engine-owned GPU resources such as `efx.graphics.whiteTexture`.

#### Scenario: Valid resource root
- **WHEN** the player is launched with a directory containing `main.js`
- **THEN** the entry script is loaded and executed

#### Scenario: Missing entry script
- **WHEN** the player is launched with a directory that does not contain
  `main.js`
- **THEN** the player prints a diagnostic and exits with a non-zero code

#### Scenario: Top-level GPU resource access
- **WHEN** the entry script reads `efx.graphics.whiteTexture` or creates a
  texture at the top level
- **THEN** the resource is available and the script runs without error

### Requirement: Lifecycle hooks
The player SHALL drive per-frame callbacks through explicit hook registration.
`efx.registerUpdateHook(fn)` and `efx.registerRenderHook(fn)` SHALL stack hooks
in registration order; each frame SHALL run all update hooks, each receiving
`dt` (seconds since the previous frame), before all render hooks, and each
registration SHALL return an unsubscribe function that removes it and is
idempotent. The global `update` and `render` functions defined by the entry
script SHALL be registered as load-time sugar in load order once the script
finishes evaluating, after any hooks registered during evaluation; a script
that defines neither global hooks nor registrations SHALL run the frame loop
without error. An uncaught exception in any hook SHALL stop the frame loop and
exit with a non-zero code.

#### Scenario: Hooks invoked per frame
- **WHEN** the entry script registers update and render hooks (or defines
  global `update`/`render`)
- **THEN** all update hooks run before all render hooks once per frame, each
  update hook receiving `dt`

#### Scenario: Absent hook tolerated
- **WHEN** the entry script defines neither `update`/`render` nor any
  registration
- **THEN** the player runs the frame loop without error

#### Scenario: Unsubscribe removes a hook
- **WHEN** a script calls the unsubscribe function returned by a registration
- **THEN** that hook no longer runs on later frames, and calling unsubscribe
  again has no effect

#### Scenario: Global hooks remain load-time sugar
- **WHEN** the entry script defines global `update`/`render` and registers no
  explicit hooks
- **THEN** the player registers them after evaluation in load order, so F1
  scripts keep working unchanged

#### Scenario: Hook exception stops the loop
- **WHEN** any registered hook throws an uncaught exception
- **THEN** the frame loop stops, the error is printed, and the player exits
  non-zero

### Requirement: Window and frame loop
In resource-root mode the player SHALL open a platform window with a
renderer-defined clear color and SHALL run the frame loop until the window is
closed or the script requests termination.

#### Scenario: Window closed by user
- **WHEN** the user closes the window during the frame loop
- **THEN** the player shuts down cleanly and exits with code 0

#### Scenario: Script requests termination
- **WHEN** the entry script calls the engine's quit function with an exit code
- **THEN** the player stops the frame loop and exits with that code

### Requirement: Script run mode
The player SHALL support a `--script <path>` run mode that executes a single
script file without opening a window and exits as soon as the script finishes.
This mode is the vehicle for automated smoke tests.

#### Scenario: Headless script execution
- **WHEN** the player is launched with `--script` and a valid script path
- **THEN** no window is opened, the script runs to completion, and the player
  exits

### Requirement: Exit-code contract
The player SHALL exit 0 when the run completes successfully and a non-zero code
when it fails. Failure cases MUST include: missing resource root or entry
script, script file not found in `--script` mode, and an uncaught script
error. Diagnostics for failures SHALL be printed to stderr.

#### Scenario: Script exit code propagation
- **WHEN** a `--script` run ends by requesting exit code 3
- **THEN** the player process exits with code 3

#### Scenario: Script not found
- **WHEN** the player is launched with `--script` and a path that does not exist
- **THEN** the player prints a diagnostic to stderr and exits with a non-zero
  code

#### Scenario: Uncaught script error
- **WHEN** a script run ends with an uncaught script exception
- **THEN** the player prints the error to stderr and exits with a non-zero code

### Requirement: Web entry script and native lifecycle
On Emscripten, in resource-root mode, the player SHALL load `main.js` from
the resource root, execute it with the browser's native JS engine, and
wire the same global `update`/`render` lifecycle hooks (and explicit hook
registration) once per frame, `update` before `render`, matching the
desktop contract. An uncaught error in the entry script or a hook SHALL
stop the frame loop and surface through the same non-zero exit-code
contract (message on the console/error channel). A missing `main.js`
SHALL produce a diagnostic and the error exit code.

#### Scenario: Browser executes the entry script
- **WHEN** the web player is launched with a resource root whose `main.js`
  defines `update` and `render`
- **THEN** the browser engine executes the entry script once before the
  frame loop and calls the hooks once per rendered frame in order

#### Scenario: Web hook error surfaces
- **WHEN** the entry script or a hook throws an uncaught exception
- **THEN** the frame loop stops, the error is reported on the error
  channel, and the run ends with the failure exit code

#### Scenario: Missing entry script on web
- **WHEN** the web player is launched with a resource root without
  `main.js`
- **THEN** a diagnostic is reported and the run ends with a non-zero exit
  code

### Requirement: Host-provided entry script on web

On Emscripten, when the embedding page supplies an entry-script source before
the player boots, the player SHALL execute that source in place of the
resource root's `main.js`; when no host source is supplied, the existing
resource-root `main.js` behavior SHALL be unchanged. The host channel SHALL be
consumed before the script is evaluated and MUST NOT be observable by the
entry script, which remains bound by the no-browser/host-dependency
restriction.

#### Scenario: Host source is preferred

- **WHEN** the embedding page supplies an entry-script source before the web
  player boots
- **THEN** the player evaluates and runs that source instead of loading
  `main.js` from the resource root

#### Scenario: Absent host source falls back to the resource root

- **WHEN** no host entry-script source is supplied
- **THEN** the player loads and executes `main.js` from the resource root as
  before

#### Scenario: Host channel is invisible to the script

- **WHEN** an entry script runs from a host-provided source
- **THEN** the script cannot observe the host channel during or after
  evaluation

#### Scenario: Missing script still fails

- **WHEN** neither a host source nor a resource-root `main.js` is available
- **THEN** the player reports a diagnostic and the run ends with a non-zero
  exit code

### Requirement: Resource root launch accepts a directory or an archive

In resource-root mode the player SHALL accept either a directory or a zip
archive as the resource root, read `main.js` from that root as the entry
script, and fail with a diagnostic and a non-zero exit when the root is
missing, unreadable, or lacks `main.js`. The engine-level behavior of reading
resources from a directory or archive is specified by the `resource-loading`
capability.

#### Scenario: Launch with a directory root
- **WHEN** the player is launched with a directory containing `main.js`
- **THEN** the entry script runs as before

#### Scenario: Launch with an archive root
- **WHEN** the player is launched with a zip archive containing `main.js`
- **THEN** the entry script runs and resource loads resolve inside the archive

#### Scenario: Bad root
- **WHEN** the player is launched with a missing root, a corrupt archive, or a
  root without `main.js`
- **THEN** it prints a diagnostic and exits non-zero

### Requirement: Script run mode resource root

In `--script <file>` mode the player SHALL use the script file's directory as
the resource root, so that `load*` calls in the script resolve relative to it.
The player SHALL also accept an explicit `--root <directory|archive>` override
for this mode; when present it takes precedence over the script's directory. A
missing or unreadable script file SHALL still fail with a diagnostic and a
non-zero exit.

#### Scenario: Script loads adjacent resources
- **WHEN** a `--script` run loads a resource that sits next to the script file
- **THEN** the load succeeds without any additional root argument

#### Scenario: Explicit root override
- **WHEN** a `--script` run passes `--root` naming a directory or archive
- **THEN** `load*` calls resolve against that root instead of the script's
  directory

#### Scenario: Missing script still fails
- **WHEN** `--script` names a path that does not exist
- **THEN** the player prints a diagnostic and exits non-zero

### Requirement: Web resource boot before the entry script

On Emscripten the player SHALL complete any host-provided asset-root mount
before evaluating the entry script, so that top-level and hook `load*` calls
are synchronous. When no asset root is supplied the existing preloaded-root
behavior SHALL be unchanged, and the Node harness paths SHALL continue to use
a filesystem root without fetching. The host asset channel and its
invisibility to scripts are defined by the `resource-loading` capability.

#### Scenario: Web boots after mount
- **WHEN** the web player has a host-provided asset root
- **THEN** `main.js` is evaluated only after the asset root is available

#### Scenario: Node harness unchanged
- **WHEN** the web player runs under Node with a filesystem resource root and
  no asset-root URL
- **THEN** no fetch occurs and resource loads read the filesystem as before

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

### Requirement: Dropped resource root loads the game

The player SHALL treat a resource root dropped onto its window (desktop) or
canvas (web) as a request to load and run that game, with the same entry-script
and resource-resolution semantics as a root supplied on the command line. On
desktop the dropped root SHALL be accepted whether it is a zip archive or a
directory; on web the dropped root SHALL be a zip archive, because browsers do
not expose a dropped directory as a filesystem root. The dropped game's
`main.js` SHALL be read from the dropped root and its `load*` calls SHALL
resolve inside it. Dropping is a host-level action: it SHALL expose no
script-facing API, no loading hook, and no asynchronous `load*`, and game
scripts SHALL remain bound by the no-browser/host-dependency restriction. A
drop that is not a usable resource root SHALL surface a diagnostic and SHALL
NOT replace a game that is currently running.

#### Scenario: Dropped archive on desktop

- **WHEN** the user drops a zip archive containing `main.js` onto the desktop
  player window
- **THEN** the archive's entry script is loaded and run, and its resource loads
  resolve inside the archive

#### Scenario: Dropped directory on desktop

- **WHEN** the user drops a directory containing `main.js` onto the desktop
  player window
- **THEN** the directory's entry script is loaded and run, and its resource
  loads resolve inside the directory

#### Scenario: Dropped archive on web

- **WHEN** the user drops a zip archive containing `main.js` onto the web
  player's canvas
- **THEN** the archive is mounted as the resource root before the entry script
  runs, and the entry script's top-level `load*` calls succeed synchronously

#### Scenario: Unusable drop is rejected

- **WHEN** the user drops a root that is not a readable zip archive or
  directory, or one without `main.js`
- **THEN** the player reports a diagnostic and a game that was already running
  continues to run

#### Scenario: No script-visible drop API

- **WHEN** a game runs and a root is dropped onto the player
- **THEN** the running or newly loaded script observes no drop callback, no
  host channel, and no asynchronous resource API

### Requirement: In-place game swap

On desktop, the player SHALL be able to replace the active game with a newly
supplied resource root in place, without restarting the process or recreating
the platform window and rendering context. A swap SHALL release the previous
game's script session and engine state — script context and registered hooks,
GPU resources, input, physics, particles, and audio — before the new game
loads, so the new game starts from clean engine state, and SHALL then read the
new root's `main.js` and run its entry. Repeated swaps SHALL NOT accumulate
state or exhaust rendering resources. A swap to a root that is missing,
unreadable, or lacks `main.js` SHALL surface a diagnostic and SHALL leave the
current game running.

#### Scenario: Swap keeps the window and context

- **WHEN** a game is running and a new valid resource root is supplied
- **THEN** the platform window and rendering context are not recreated, and
  the new game's entry script runs in the same window

#### Scenario: Swap starts clean

- **WHEN** a game that mutated engine state is swapped for another game
- **THEN** the new game starts from clean engine state with no residue from the
  previous game

#### Scenario: Repeated swaps release resources

- **WHEN** many games are swapped in sequence in one run
- **THEN** each replaced game's resources are released and later games continue
  to run without accumulating state or exhausting rendering resources

#### Scenario: Unusable swap leaves the current game running

- **WHEN** a swap is requested with a root that is missing, unreadable, or
  lacks `main.js`
- **THEN** the player reports a diagnostic and the game that was running
  continues to run

### Requirement: Resources without a rendering surface
In run modes that have no rendering surface — the desktop `--script` mode and
the web Node harness — the player SHALL still allow scripts to create and query
engine resources. Texture, mesh, render-target, font, and particle-system
creation SHALL succeed; a created resource SHALL report its size and SHALL be
accepted by recorded draws, while nothing is uploaded to a GPU or rendered.
Engine-owned resources, including `efx.graphics.whiteTexture`, SHALL be
available in these modes exactly as in surface-bearing modes. No rendering
surface SHALL be initialized in these modes.

#### Scenario: Create and query a texture without a surface
- **WHEN** a `--script` run creates a texture from an ImageData and reads its
  `width` and `height`
- **THEN** the call succeeds and the values match the ImageData

#### Scenario: Engine-owned resource is available without a surface
- **WHEN** a `--script` run reads `efx.graphics.whiteTexture`
- **THEN** it receives a valid 1×1 Texture usable in a recorded draw

#### Scenario: Draws are recorded but not rendered
- **WHEN** a `--script` run draws a quad or mesh
- **THEN** the draw is accepted and recorded with no rendering surface present

#### Scenario: No surface is created
- **WHEN** the `--script` mode or the web Node harness runs
- **THEN** no window, GPU context, or engine pipelines are initialized

### Requirement: Rendering surface initialized before the entry script
In every run mode that has a rendering surface, the player SHALL initialize
that surface before evaluating the entry script's top-level code. This covers
desktop resource-root and capture modes, the optional entry script of
`--repl <root>`, and the DOM web player. The `--script` mode and the web Node
harness have no rendering surface by design; their top-level code SHALL run
without one, and this change SHALL NOT alter their behavior. In surface-bearing
modes, an uncaught top-level exception or a top-level `efx.quit` SHALL still
surface through the standard error/exit contract, even though the window has
already been created.

#### Scenario: Desktop surface before top-level code
- **WHEN** a resource-root or capture run's top-level code accesses a GPU
  resource
- **THEN** the window, GPU context, and engine pipelines already exist

#### Scenario: REPL root entry after surface init
- **WHEN** `--repl <root>` is given a root with `main.js`
- **THEN** that entry script runs after the window and GPU context exist, before
  console input is accepted

#### Scenario: DOM web surface before top-level code
- **WHEN** the DOM web player evaluates its entry script
- **THEN** WebGL is initialized and the engine pipelines are installed first

#### Scenario: Surface-less modes unchanged
- **WHEN** a `--script` run or the web Node harness evaluates its script
- **THEN** no rendering surface is created and the run behaves as before

#### Scenario: Top-level failure still exits non-zero
- **WHEN** a surface-bearing run's top-level code throws an uncaught exception
  or calls `efx.quit(3)`
- **THEN** the frame loop stops and the player exits with the contract's code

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

### Requirement: High-DPI windowed surfaces
Windowed runs (resource-root and REPL) SHALL request a full-resolution
framebuffer when the platform supports HiDPI, so the rendering surface and
canvas backing store match the device pixel ratio. `efx.window.width` and
`height` SHALL report surface pixels and `efx.window.dpiScale` SHALL report the
surface-to-logical ratio. Fixed-size capture runs (`--capture-frame`) SHALL
stay at 1x, 640x480, with `dpiScale` 1, so deterministic capture output and
golden dimensions do not change.

#### Scenario: Windowed run reports the device pixel ratio
- **WHEN** a windowed run starts on a display or browser page whose device pixel ratio is greater than 1
- **THEN** the rendering surface and canvas backing store are sized to the device pixel ratio, `efx.window.dpiScale` reports that ratio, and `efx.window.width` and `height` report the scaled surface dimensions

#### Scenario: Web canvas backing matches the device pixel ratio
- **WHEN** the web player runs in a page with `devicePixelRatio` 2 and a 640x480 CSS canvas
- **THEN** the canvas backing store is 1280x960, `efx.window.dpiScale` is 2, and the 2D frame and input mapping remain in frame pixels

#### Scenario: Capture stays at 1x
- **WHEN** `--capture-frame` runs on the same high-DPI display or page
- **THEN** the capture surface stays 640x480 with `dpiScale` 1 and produces the same golden-image dimensions as before
