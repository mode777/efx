# web-gallery

## Purpose

The public sample-gallery site: a browsable catalog of engine samples that
run in the browser, with editable source, so visitors can see and try the
shipped API.

## Requirements

### Requirement: Sample catalog and selection

The gallery SHALL present a selectable catalog of samples, each sample being
a runnable script, and SHALL run the selected sample in the application area.
The catalog SHALL include one entry per committed golden scene plus the
curated showcase samples.

#### Scenario: Catalog lists and runs a selected sample

- **WHEN** the visitor selects a sample from the catalog
- **THEN** that sample's script runs in the application area

#### Scenario: Catalog tracks the golden scenes

- **WHEN** a golden scene is added under `tests/goldens/`
- **THEN** the catalog contains an entry for it without a hand edit to the
  gallery

### Requirement: Isolated engine hosting per run

Each sample run SHALL execute in an isolated engine environment: starting a
run SHALL begin from clean engine state, and when a run is replaced the
previous run's engine resources and rendering context SHALL be released so
repeated runs do not accumulate state or exhaust rendering contexts.

#### Scenario: Switching samples starts clean

- **WHEN** a sample that mutates engine state is running and the visitor
  selects a different sample
- **THEN** the new sample starts from clean engine state with no residue from
  the previous sample

#### Scenario: Repeated runs release their context

- **WHEN** the visitor runs many samples in sequence in one visit
- **THEN** each finished run's rendering context is released and the gallery
  continues to run new samples

### Requirement: Editable source with run control

The gallery SHALL display the selected sample's authored source (JavaScript or
TypeScript) in an in-browser code editor that the visitor can edit, SHALL
provide a control that executes the editor's current content as the sample —
compiling TypeScript to CommonJS first when the sample is TypeScript-authored —
and SHALL surface a sample's script error to the visitor without breaking the
gallery shell.

#### Scenario: Edits are executed on run

- **WHEN** the visitor edits the sample source and activates the run control
- **THEN** the application area runs the edited source

#### Scenario: Reset restores the original source

- **WHEN** the visitor activates the reset control
- **THEN** the editor returns the selected sample to its original source

#### Scenario: Script error is surfaced

- **WHEN** the running sample's script throws an error
- **THEN** the gallery reports the error to the visitor and the rest of the
  gallery remains usable

### Requirement: Samples use only the public API

Sample source SHALL use only the `efx` namespace and standard ES6 after any
TypeScript authoring source is compiled to JavaScript, with no browser or
Node.js dependencies, so a sample remains runnable by the player under the
same dependency restriction as any game script.

#### Scenario: Sample is portable to the player

- **WHEN** a catalog sample's compiled source is run by the player against the
  same resource-root contract
- **THEN** it runs without referencing any browser or Node.js API

### Requirement: API type document

The gallery SHALL make a TypeScript declaration of the public `efx` API
available to the editor for completion and type checking. This declaration
SHALL describe current API behavior and SHALL be updated in the same change
as any script-facing API change, alongside `docs/js-api.md`.

#### Scenario: Editor completes against the API

- **WHEN** the visitor edits a sample in the editor
- **THEN** the editor offers completion and type information for the public
  `efx` API from the type document

#### Scenario: Type document tracks the API

- **WHEN** the public API changes
- **THEN** the type document is updated in that same change so it never
  describes removed or missing API surface

### Requirement: Presentation style

The gallery shell SHALL present a PlayStation-2-era visual style — a dark
palette, glowing accents, and beveled panels — with the running application
as the visual focus. The published API reference under `/api` SHALL use the
same PlayStation-2-era palette so the reference and the gallery read as one
site.

#### Scenario: Consistent retro presentation

- **WHEN** the gallery is displayed
- **THEN** the catalog, application area, and editor share the retro styled
  shell and the running application remains the visual focus

#### Scenario: Reference shares the palette

- **WHEN** the published API reference is displayed
- **THEN** it uses the same PlayStation-2-era palette as the gallery shell

### Requirement: Static site build

The gallery SHALL build to a static bundle that includes the Emscripten web
player, the sample catalog, the editor, and the generated API reference under
`/api`, and that is suitable for serving from GitHub Pages.

#### Scenario: Built bundle is self-contained

- **WHEN** the gallery is built for deployment
- **THEN** the output contains the web player module and data, the sample
  catalog, the editor assets, and the API reference HTML under `api/` needed
  to serve the gallery statically

#### Scenario: Reference is reachable from the gallery

- **WHEN** a visitor is viewing the gallery
- **THEN** a link to the API reference under `/api` is available, and the
  reference links back to the gallery

### Requirement: Sample asset packs

The gallery build SHALL support resources on any catalog sample, golden or
curated. A curated sample SHALL be authored as a self-contained directory
under `gallery/samples/curated/<name>/` containing its `main.js` entry plus
any resources it loads, so that directory is itself the sample's resource
root and the player runs the sample by pointing at it. For a curated sample
whose directory contains resources besides `main.js`, the gallery build
SHALL derive a mountable pack from the directory's contents at the archive
root, copy it into the built site, and the runner SHALL mount it as the
sample's resource root before the sample's script is evaluated, so the
sample's synchronous `load*` calls resolve against it. A curated sample
whose directory contains only `main.js` SHALL run with no pack. A golden
scene SHALL continue to supply a committed asset pack when it needs one.
The same pack SHALL run the sample under the player's resource-root contract
(directory or zip), so a sample stays portable between the gallery and the
player.

#### Scenario: Curated sample directory is the resource root

- **WHEN** the player is launched against a curated sample's directory
- **THEN** the sample's `main.js` runs with the directory's resources
  resolvable by its synchronous `load*` calls

#### Scenario: Curated sample asset pack is mounted before the script runs

- **WHEN** a curated sample whose directory contains resources besides
  `main.js` is selected in the gallery
- **THEN** the build-derived pack for that sample is mounted as the resource
  root before evaluating the sample, and the sample's top-level `load*` calls
  succeed

#### Scenario: Asset-less curated sample runs with no pack

- **WHEN** a curated sample's directory contains only `main.js`
- **THEN** the runner evaluates the sample with no pack mounted and no
  resource-pack fetch

#### Scenario: Asset pack is portable to the player

- **WHEN** a curated sample's directory (or its derived pack) is used as the
  player's resource root
- **THEN** the sample runs with the same loaded resources as in the gallery

#### Scenario: Missing or undecodable asset surfaces

- **WHEN** a sample's script loads a resource its directory does not provide,
  or one that cannot be decoded
- **THEN** the failure surfaces through the sample error channel without
  breaking the gallery shell

### Requirement: Particle system showcase samples

The curated gallery SHALL include at least one particle showcase sample that
demonstrates the particle system's defining features to visitors, and those
samples SHALL use only the public `efx` API and standard ES6. Together the
particle showcase(s) SHALL demonstrate:

- world-space emission and simulation (`space: 'world'`), including a burst
  (`emit`) and continuous emission;
- at least two quad render modes — camera-facing billboards (`facing: 'view'`
  or `'y'`) and fixed oriented planes (`facing: 'plane'`, e.g. a water
  surface);
- both additive and alpha (or subtractive) blending;
- lifetime-interpolated size and/or color, and at least one showcase MAY use
  atlas frames (`quads`).

A showcase SHALL use the shared radial glow texture asset (see the Shared
radial glow texture asset requirement) for its radial sprite textures rather
than building the falloff in script, and MAY generate any other texture with
`createImageData`; it SHALL ship no third-party assets beyond the curated
sample asset-pack contract. Each particle showcase SHALL be covered by the
gallery smoke run.

#### Scenario: Showcase demonstrates the render modes

- **WHEN** a visitor selects a particle showcase
- **THEN** it renders particles through the public `createParticleSystem` /
  `drawParticles` API and demonstrates camera-facing billboards and fixed
  oriented planes

#### Scenario: Showcase demonstrates blending and emission styles

- **WHEN** the particle showcase runs
- **THEN** it demonstrates an additive effect and an alpha/subtractive effect,
  and both a burst and continuously emitted particles

#### Scenario: Showcase is portable to the player

- **WHEN** a particle showcase's source is run by the `efx` player against the
  same resource-root contract
- **THEN** it runs using only the public API and standard ES6, with its radial
  texture loaded from its mounted asset pack and any other texture generated
  with `createImageData`

#### Scenario: Showcase is exercised by the smoke

- **WHEN** the gallery smoke run executes
- **THEN** at least one particle showcase is among the samples it drives, and
  the smoke fails on any console or page error from it

### Requirement: Physics showcase sample

The curated gallery catalog SHALL include at least one physics showcase sample
that demonstrates the `efx.physics` API to visitors: a character moved with
`moveAndSlide` over solid static geometry (walls, a slope, and a step),
`sensor` trigger volumes detected through `overlap` or `body.contacts`, simple
falling and pushable dynamic props, and at least one query (`raycast` or
`overlap`). The sample SHALL use only the public API and standard ES6, SHALL
use no browser or Node.js dependency, and SHALL prefer procedurally generated
geometry so it needs no third-party asset pack. The sample SHALL be runnable
by the player under the same resource-root contract as any other sample.

#### Scenario: Catalog contains a physics sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains a physics showcase sample, and selecting it runs the
  sample in the application area

#### Scenario: Sample exercises the physics surface

- **WHEN** the physics showcase sample runs
- **THEN** it moves a character with `moveAndSlide` over geometry, reports a
  floor and a wall, detects a sensor, and simulates at least one dynamic body

#### Scenario: Sample is portable

- **WHEN** the sample's source is run by the player against the same
  resource-root contract
- **THEN** it runs without referencing any browser or Node.js API

### Requirement: Interactive keyboard input is exercised by the smoke run

The gallery smoke run SHALL verify that keyboard input reaches a running
sample through the embed, not only that a sample boots. It SHALL move focus
into the application area (for example by clicking the runner canvas) and
send a key event, then assert that the running sample observed the key
through `efx.keyboard`. The smoke SHALL fail when keyboard input does not
reach the running sample.

#### Scenario: Keyboard reaches the sample after interaction

- **WHEN** the smoke run focuses the application area and sends a key-down to a sample that records `efx.keyboard` state
- **THEN** the sample reports the key as down and the smoke check passes

#### Scenario: Missing keyboard delivery fails the smoke

- **WHEN** the runner does not deliver keyboard input to the running sample after the smoke focuses and sends a key
- **THEN** the smoke reports a failure and exits non-zero

### Requirement: Dropped archive runs as a sample

The gallery runner SHALL accept a zip archive dropped onto the application
area as the active sample, loading it under the same resource-root contract as
a selected sample, and SHALL suppress the browser's default handling of the
dropped file so the page is not navigated away. A dropped file that is not a
usable sample archive SHALL surface through the sample error channel without
breaking the gallery shell.

#### Scenario: Dropped archive replaces the running sample

- **WHEN** the visitor drops a zip archive containing `main.js` onto the
  application area
- **THEN** that archive is mounted as the resource root and its entry script
  runs in place of the previously selected sample

#### Scenario: Browser default is suppressed

- **WHEN** the visitor drops a file onto the application area
- **THEN** the browser does not open or download the file, and the gallery
  shell remains displayed

#### Scenario: Unusable drop is surfaced

- **WHEN** the visitor drops a file that is not a usable sample archive
- **THEN** the gallery reports the failure through the sample error channel and
  the rest of the gallery remains usable

### Requirement: Skybox and blob-shadow showcase samples

The curated gallery catalog SHALL include a skybox showcase sample and a
blob-shadow showcase sample that demonstrate these effects to visitors using
only the public `efx` API and standard ES6, with no browser or Node.js
dependency.

The skybox showcase SHALL render an inward-facing primitive (`makeSphere` or
`makeCube` with `inverted: true`) carrying an `unlit` material whose `diffuse`
channel samples a single equirectangular sky image, drawn camera-locked and
with `depthWrite: false` before a small lit scene, so the sky reads as a
background that does not occlude the scene. The sky image SHALL be shipped as
a CC0 asset under the existing curated sample asset-pack contract, with its
provenance and downscale recipe recorded in `gallery/samples/curated/CREDITS.md`.

The blob-shadow showcase SHALL draw a radial shadow as a `facing: 'plane'`
billboard placed a small distance above a ground plane, with a dark color and
alpha blending, following a moving character mesh under an orbiting 3D camera,
and SHALL use the shared radial glow texture asset (see the Shared radial glow
texture asset requirement) as its shadow texture, shipped under the curated
sample asset-pack contract.

Each showcase SHALL be runnable by the player under the same resource-root
contract as any other sample, and each SHALL be covered by the gallery smoke
run.

#### Scenario: Catalog contains both showcases

- **WHEN** the curated gallery catalog is read
- **THEN** it contains a skybox showcase and a blob-shadow showcase, and
  selecting either runs the sample in the application area

#### Scenario: Skybox showcase draws an unlit, non-occluding sky

- **WHEN** the skybox showcase runs
- **THEN** it draws an inverted unlit mesh with a sky texture and
  `depthWrite: false`, the sky fills the background, and scene geometry is
  drawn over it

#### Scenario: Blob shadow stays flat under an orbiting camera

- **WHEN** the blob-shadow showcase runs and the camera orbits the scene
- **THEN** the shadow remains a flat decal on the ground plane and follows the
  moving character, independent of the camera's facing

#### Scenario: Showcases are portable to the player

- **WHEN** either showcase's source is run by the `efx` player against the
  same resource-root contract
- **THEN** it runs using only the public API and standard ES6, with the blob
  shadow texture and the sky image loaded from its mounted asset pack

#### Scenario: Showcases are exercised by the smoke

- **WHEN** the gallery smoke run executes
- **THEN** both showcases are among the samples it drives, and the smoke fails
  on any console or page error from them

### Requirement: Neon Pong game sample

The curated gallery catalog SHALL include a Neon Pong game sample — the first
rung of a game series that demonstrates the engine through complete games
rather than per-feature demos — and it SHALL use only the public `efx` API and
standard ES6, with no browser or Node.js dependency.

The sample SHALL implement a complete Pong game loop: two paddles and a ball
rendered as 2D quads, score rendered as text, a serve delay between rallies,
a point scored when the ball passes a paddle, and a match won at a fixed
point target with a win screen that restarts on player input. The ball SHALL
bounce with an angle derived from where it strikes the paddle and SHALL gain
speed over a rally. The player paddle SHALL be controllable by keyboard and
by mouse; an imperfect AI paddle SHALL oppose the player, and a two-player
keyboard mode SHALL be available.

The sample SHALL self-play (both paddles AI-driven) from launch until the
first player input, so the gallery embed shows live gameplay without
interaction. The sample SHALL ship its font as a CC0 asset under the existing
curated sample asset-pack contract, with provenance recorded in
`gallery/samples/curated/CREDITS.md`. The sample SHALL be runnable by the
player under the same resource-root contract as any other sample, and SHALL
be covered by the gallery smoke run.

#### Scenario: Catalog contains the game sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the Neon Pong sample under a Games category, and
  selecting it runs the sample in the application area

#### Scenario: Complete match loop

- **WHEN** the sample runs
- **THEN** it plays serve-rally-point cycles with visible score text, awards
  the match at the fixed point target, shows a win screen, and restarts a
  fresh match on player input from that screen

#### Scenario: Player controls the paddle

- **WHEN** the player moves the mouse or holds the keyboard up/down controls
  **THEN** the player paddle tracks the input, and the AI paddle opposes it
  with capped, imperfect tracking

#### Scenario: Self-play until first input

- **WHEN** the sample runs with no player input
- **THEN** both paddles are AI-driven and a live match is visible in the
  gallery embed, and the first player input hands the player paddle to the
  player

#### Scenario: Sample is portable to the player

- **WHEN** the sample's source is run by the `efx` player against its
  resource-root directory
- **THEN** it runs using only the public API and standard ES6, loading its
  font from its mounted asset pack

#### Scenario: Sample is exercised by the smoke

- **WHEN** the gallery smoke run executes
- **THEN** the Neon Pong sample is among the samples it drives, and the smoke
  fails on any console or page error from it

### Requirement: Bloom Breakout game sample

The curated gallery catalog SHALL include a Bloom Breakout game sample — the
second rung of the game series, composing the 2D layer with particles,
one-shot audio, and post effects as gameplay feedback — and it SHALL use only
the public `efx` API and standard ES6, with no browser or Node.js dependency.

The sample SHALL implement a complete Breakout loop: a player paddle
(mouse and keyboard), a ball, brick layouts with multi-hit rows, lives, and
score — all rendered as 2D quads with score and lives as text. Clearing a
layout SHALL advance to the next of at least three layouts; losing all lives
SHALL show a game-over screen; both end states SHALL restart on player input.
Brick destruction SHALL emit an additive particle burst, the frame SHALL
carry a bloom post-effect chain so glowing elements bloom, and paddle, brick,
wall, and life-loss events SHALL fire one-shot sound effects. The sample
SHALL self-play (script-driven paddle) from launch until the first player
input.

The sample's shipped assets (font and short WAV effects) SHALL follow the
existing curated sample asset-pack contract: the font SHALL be the standard
CC0 Kenney font, the effect WAVs SHALL be synthesized deterministically by a
committed generator script with a drift check, and provenance SHALL be
recorded in `gallery/samples/curated/CREDITS.md`. The sample SHALL be
runnable by the player under the same resource-root contract as any other
sample, and SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the game sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the Bloom Breakout sample under a Games category, and
  selecting it runs the sample in the application area

#### Scenario: Complete game loop

- **WHEN** the sample runs
- **THEN** it plays rally-lives-layout cycles: bricks are destroyed by the
  ball, clearing a layout advances to the next, losing all lives shows a game
  over, clearing the final layout shows a win screen, and both end states
  restart on player input

#### Scenario: Destruction feedback composes particles, post, and audio

- **WHEN** the ball destroys a brick during play
- **THEN** an additive particle burst emits at the brick, the frame's bloom
  chain glows the burst and neon bricks, and a one-shot sound effect fires

#### Scenario: Self-play until first input

- **WHEN** the sample runs with no player input
- **THEN** a script-driven paddle plays visibly in the gallery embed, and the
  first player input hands the paddle to the player

#### Scenario: Assets follow the pack and credits contract

- **WHEN** the sample's directory and credits are read
- **THEN** it ships the standard CC0 font plus deterministically generated
  effect WAVs, each with a provenance row in
  `gallery/samples/curated/CREDITS.md`, and regenerating the WAVs with the
  committed generator reproduces them byte-for-byte

#### Scenario: Sample is portable and smoke-covered

- **WHEN** the sample's source is run by the `efx` player against its
  resource-root directory, or the gallery smoke run executes
- **THEN** it runs using only the public API and standard ES6, and the smoke
  fails on any console or page error from it

### Requirement: Glow Gauntlet game sample

The curated gallery catalog SHALL include a Glow Gauntlet game sample — the
third rung of the game series, the first where gamepad input and streamed
music carry the experience — and it SHALL use only the public `efx` API and
standard ES6, with no browser or Node.js dependency.

The sample SHALL implement a complete one-button dodger: an avatar that rises
while the single control is held and sinks while it is released, scrolling
gates with gaps that must be threaded, a score of gates passed with a
session-best display, and death on gate collision that shows a game-over
screen restarting on the same button. The single control SHALL map
identically to a keyboard key, a mouse button, and a gamepad face button.
Difficulty SHALL ramp gate speed and tighten gaps as the score grows, with a
floor on gap width. Death SHALL emit an additive particle burst and a
one-shot sting, and a looping music track SHALL stream through the audio
playback bank with mute and volume controls; on the web, audio SHALL unlock
on the first input per the existing audio behavior. The sample SHALL
self-play (script-driven button) from launch until the first player input.

The sample's shipped assets (font, music loop, sting) SHALL follow the
existing curated sample asset-pack contract with provenance recorded in
`gallery/samples/curated/CREDITS.md`; the sting SHALL be synthesized
deterministically by a committed generator script with a drift check. The
sample SHALL be runnable by the player under the same resource-root contract
as any other sample, and SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the game sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the Glow Gauntlet sample under a Games category, and
  selecting it runs the sample in the application area

#### Scenario: One-button loop across input modes

- **WHEN** the player holds and releases the keyboard key, the mouse button,
  or a gamepad face button
- **THEN** the avatar rises while held and sinks while released in all three
  modes, and death on a gate shows a game-over screen that restarts on the
  same button

#### Scenario: Difficulty ramps within a run

- **WHEN** the passed-gate score grows during a run
- **THEN** gates scroll faster and gaps tighten toward a floor, and the
  session-best score is displayed as text

#### Scenario: Music streams with controls

- **WHEN** the sample runs
- **THEN** a looping track streams through the audio playback bank, the mute
  and volume controls act on it, and death fires a one-shot sting through the
  effect bank

#### Scenario: Self-play until first input

- **WHEN** the sample runs with no player input
- **THEN** a script-driven button plays visibly in the gallery embed, and the
  first player input takes control

#### Scenario: Assets, portability, and smoke

- **WHEN** the sample's directory and credits are read, its source is run by
  the `efx` player against its resource-root directory, or the gallery smoke
  run executes
- **THEN** it ships the standard CC0 font, a credited music loop, and a
  deterministically generated sting with provenance rows in
  `gallery/samples/curated/CREDITS.md`; it runs using only the public API and
  standard ES6; and the smoke fails on any console or page error from it

### Requirement: Mini Golf game sample

The curated gallery catalog SHALL include a Mini Golf game sample — the
fourth rung of the game series and the first 3D rung, built on the impulse
dynamics, sensor, and query surface — and it SHALL use only the public `efx`
API and standard ES6, with no browser or Node.js dependency.

The sample SHALL implement a complete nine-hole mini-golf loop authored as
data: each hole SHALL provide a tee, a cup detected as a sensor volume, wall
geometry, and a par rating; the ball SHALL be a dynamic body whose rolling
and bouncing come from friction and restitution; and each stroke SHALL apply
an impulse to the ball along an aim direction set by a mouse raycast onto the
course plane, with a hold-to-charge power meter whose release fires the
stroke. The stroke count SHALL be displayed as text with par, sinking the
cup SHALL advance to the next hole, and completing the ninth hole SHALL show
a scorecard comparing strokes to par that restarts on player input. Each
hole's perimeter SHALL contain the ball so it cannot leave the course. The
sample SHALL render under a 3D camera that follows the ball, with a
procedurally generated course texture (via `efx.noise`) and a blob shadow
drawn with the shared radial glow texture asset. The sample SHALL self-play
(script-driven aim and strokes) from launch until the first player input.

The sample's shipped assets SHALL be the standard CC0 font and the shared
radial glow image under the existing curated sample asset-pack contract, with
provenance recorded in `gallery/samples/curated/CREDITS.md`. The sample SHALL
be runnable by the player under the same resource-root contract as any other
sample, and SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the game sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the Mini Golf sample under a Games category, and
  selecting it runs the sample in the application area

#### Scenario: Complete nine-hole round

- **WHEN** the sample runs
- **THEN** it plays stroke-cup-hole cycles across nine holes with stroke and
  par text, the ninth hole ends in a scorecard comparing strokes to par, and
  the scorecard restarts the round on player input

#### Scenario: Strokes exercise the physics surface

- **WHEN** the player aims with the mouse and holds to charge
- **THEN** the aim direction comes from a raycast through the cursor onto the
  course plane, the released power applies as an impulse to the dynamic
  ball, and the ball rolls and bounces off walls and slopes under friction
  and restitution until it stops for the next stroke

#### Scenario: Sinking the cup

- **WHEN** the slow-moving ball enters the cup's sensor volume
- **THEN** the hole completes and the round advances to the next hole

#### Scenario: Course is procedural and contained

- **WHEN** any hole is played
- **THEN** its geometry and grass texture are generated procedurally, its
  walls contain the ball within the course, and the only loaded assets are the
  shipped font and radial glow image

#### Scenario: Self-play, portability, and smoke

- **WHEN** the sample runs with no player input, its source is run by the
  `efx` player against its resource-root directory, or the gallery smoke run
  executes
- **THEN** script-driven strokes play visibly until the first player input;
  it runs using only the public API and standard ES6; and the smoke fails on
  any console or page error from it

### Requirement: Sky Steps game sample

The curated gallery catalog SHALL include a Sky Steps game sample — the fifth
rung of the game series, putting the character controller, sensors, and
skinned glTF animation inside a playable platformer — and it SHALL use only
the public `efx` API and standard ES6, with no browser or Node.js dependency.

The sample SHALL implement a complete collect-them-all platformer: a capsule
character moved with the character-controller API (step height, floor snap,
move-and-slide) with script-owned gravity and jump; a floating platform
course of static boxes and ramps over a void; star collectibles and
checkpoints detected as sensor volumes; a respawn at the last checkpoint when
the character falls below the course; and a finish sensor that ends the round
with a time result once every star is collected. The character SHALL be a
CC0 rigged glTF model drawn skinned with animation clips selected by speed
and airborne state, beneath a third-person follow camera controllable by
mouse drag, with a blob shadow under the character and a camera-locked unlit
skybox backdrop. Timer and collected-star text SHALL be displayed, and the
finish screen SHALL restart on player input. The sample SHALL self-play
(script-driven movement) from launch until the first player input.

The sample's shipped assets (font, rigged character, equirectangular sky
image) SHALL be CC0 under the existing curated sample asset-pack contract,
with provenance and recipes recorded in
`gallery/samples/curated/CREDITS.md`. The sample SHALL be runnable by the
player under the same resource-root contract as any other sample, and SHALL
be covered by the gallery smoke run.

#### Scenario: Catalog contains the game sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the Sky Steps sample under a Games category, and
  selecting it runs the sample in the application area

#### Scenario: Complete platformer loop

- **WHEN** the sample runs
- **THEN** the character runs and jumps across the course with keyboard (and
  gamepad) input, stars are collected and counted in text, falling respawns
  at the last checkpoint, and reaching the finish with every star ends the
  round in a time-result screen that restarts on player input

#### Scenario: Character movement uses the controller surface

- **WHEN** the character moves and jumps
- **THEN** it moves through the character-controller API with script-owned
  gravity, snaps to floors, climbs step-height ledges, and slides along walls
  and ramps

#### Scenario: Skinned character under a follow camera

- **WHEN** the character moves, idles, or is airborne
- **THEN** the rigged model is drawn skinned with a clip chosen by speed and
  airborne state, the mouse-dragged follow camera orbits it, a flat blob
  shadow stays under it, and the skybox fills the background without
  occluding the course

#### Scenario: Self-play until first input

- **WHEN** the sample runs with no player input
- **THEN** script-driven movement plays visibly in the gallery embed, and the
  first player input takes control

#### Scenario: Assets, portability, and smoke

- **WHEN** the sample's directory and credits are read, its source is run by
  the `efx` player against its resource-root directory, or the gallery smoke
  run executes
- **THEN** it ships the standard CC0 font, the CC0 rigged character with its
  material recipe, and the CC0 sky image, each with a provenance row in
  `gallery/samples/curated/CREDITS.md`; it runs using only the public API and
  standard ES6; and the smoke fails on any console or page error from it

### Requirement: Bot Arena game sample

The curated gallery catalog SHALL include a Bot Arena game sample — the
capstone of the game series, composing 3D rendering, lighting, post effects,
particles, physics queries, text, keyboard/mouse/gamepad input, and audio in
one wave-based twin-stick arena — and it SHALL use only the public `efx` API
and standard ES6, with no browser or Node.js dependency.

The sample SHALL implement a complete twin-stick loop: a player moved with
the character-controller API and aimed with the mouse or the gamepad's second
stick; enemy waves spawned by an escalating wave state machine; enemy bots as
dynamic bodies that seek the player and take knockback impulses when hit;
visible projectiles with hit feedback; player health with a game-over screen
that restarts on input; and score, wave, and health displayed as text. Enemy
shots SHALL respect wall cover through a physics line-of-sight query. The
fixed bank of point lights SHALL be spent on the loudest recent muzzle flashes
and explosions within the engine's fixed light budget, the frame SHALL carry
a bloom post-effect chain, and enemy deaths and hits SHALL emit particle
bursts with hit flashes and screen shake. Sound effects SHALL fire through
the one-shot effect bank and a looping music track SHALL stream through the
playback bank with mute and volume controls; on the web, audio SHALL unlock
on the first input. The arena, its walls and cover, and all actors SHALL be
procedural primitives; glow and particle decals SHALL use the shared radial
glow texture asset. The sample SHALL self-play (script-driven twin-stick
input) from launch until the first player input.

The sample's shipped assets (font, the shared radial glow image, and a
synthesized SFX/music pack) SHALL follow the existing curated sample
asset-pack contract with provenance recorded in
`gallery/samples/curated/CREDITS.md`; effect WAVs SHALL be synthesized
deterministically by a committed generator script with a drift check. The
sample SHALL be runnable by the player under the same resource-root contract
as any other sample, and SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the game sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the Bot Arena sample under a Games category, and
  selecting it runs the sample in the application area

#### Scenario: Complete wave loop

- **WHEN** the sample runs
- **THEN** waves of enemies spawn, escalate, and attack; the player's health
  depletes on hits; losing all health shows a game-over screen that restarts
  on player input; and score and wave are displayed as text

#### Scenario: Twin-stick input across keyboard/mouse and gamepad

- **WHEN** the player uses WASD with mouse aim and fire, or both gamepad
  sticks
- **THEN** movement and aiming behave equivalently across both control
  schemes

#### Scenario: Enemies are physical and knock back

- **WHEN** a shot hits an enemy bot
- **THEN** the bot — a dynamic body — visibly recoils from an applied
  impulse, and enemy shots respect wall cover through a line-of-sight query

#### Scenario: Light budget spent on combat

- **WHEN** shots are fired and enemies explode
- **THEN** the loudest recent muzzle flashes and explosions hold the
  available point-light slots within the engine's fixed budget, and the
  bloom chain glows them

#### Scenario: Self-play until first input

- **WHEN** the sample runs with no player input
- **THEN** script-driven twin-stick input plays visibly in the gallery embed,
  and the first player input takes control

#### Scenario: Assets, portability, and smoke

- **WHEN** the sample's directory and credits are read, its source is run by
  the `efx` player against its resource-root directory, or the gallery smoke
  run executes
- **THEN** it ships the standard CC0 font plus the shared radial glow image
  and deterministically generated effect WAVs and a credited music loop with
  provenance rows in `gallery/samples/curated/CREDITS.md`; it runs using only
  the public API and standard ES6; and the smoke fails on any console or page
  error from it

### Requirement: Shared radial glow texture asset

Curated samples that need a radial glow or shadow texture SHALL load one
canonical pre-built image instead of building the falloff in script: a CC0
`radial.png` — white RGB with an alpha falloff over a normalized disc —
generated deterministically by a committed script under `gallery/scripts/`,
shipped at each consuming sample's resource root, loaded with `loadImage` +
`createTexture`, and tinted at draw time. Every consuming sample's directory
SHALL contain the file, and `gallery/samples/curated/CREDITS.md` SHALL record
it for that sample with its generator and license. No curated sample SHALL
hand-roll a radial-falloff pixel loop.

#### Scenario: Sample loads the shared radial image

- **WHEN** a curated sample that draws a radial glow or shadow is run by the
  player against its resource-root directory
- **THEN** it loads `radial.png` from its root and draws with it, with no
  script-side falloff loop

#### Scenario: Asset is recorded with provenance

- **WHEN** `gallery/samples/curated/CREDITS.md` is read
- **THEN** every sample directory that ships `radial.png` has a row naming the
  file, its in-repo generator script, and its CC0 license

#### Scenario: Generated bytes are reproducible

- **WHEN** the committed generator script is run
- **THEN** it regenerates the shipped `radial.png` byte-for-byte (a drift
  check), so the asset's provenance is reproducible from the repository

### Requirement: Ambient occlusion showcase sample

The curated gallery catalog SHALL include an ambient-occlusion showcase
sample at `gallery/samples/curated/ao-showcase/`, using the Polyfork
"Olympian Throne" GLB with baked AO. The asset SHALL be prepared as one glTF
mesh with six primitives — one per authored part — preserving each primitive's
material and baking the node translations into the geometry; the shared AO
texture SHALL be downscaled with the recipe recorded in
`gallery/samples/curated/CREDITS.md`. The asset's provenance and distribution
terms SHALL be recorded there; the source is Polyfork (polyfork.dev), and
binary distribution is permitted.

The sample SHALL set a non-black scene ambient fill and the engine's single
directional light, call `setShadows(true)`, draw a ground plane that receives
the model's directional shadow, and orbit the camera around the model so the
AO in crevices and the directional shadow are both visible. The sample SHALL
use only the public `efx` API and standard ES6, SHALL run as a resource root
under the player and gallery runner, SHALL appear in the curated manifest, and
SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the ambient-occlusion showcase

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the `ao-showcase` entry and selecting it runs the
  Olympian Throne scene in the application area

#### Scenario: AO is visible under directional light and shadows

- **WHEN** the ambient-occlusion showcase runs
- **THEN** the throne renders with a non-black ambient fill, its baked AO map
  darkens the ambient term in crevices, the directional light and
  `setShadows(true)` are active, and the ground plane receives the directional
  shadow

#### Scenario: Showcase is portable to the player

- **WHEN** the `ao-showcase` directory or its derived pack is used as the
  player's resource root
- **THEN** the sample loads the prepared GLB and runs using only the public API
  and standard ES6

#### Scenario: Showcase is exercised by the smoke

- **WHEN** the gallery smoke run executes
- **THEN** the `ao-showcase` sample is among the samples it drives, and the
  smoke fails on any console or page error from it

### Requirement: Instanced mesh showcase sample

The curated gallery catalog SHALL include an instanced-mesh showcase sample at
`gallery/samples/curated/mesh-swarm/`. The sample SHALL draw a visually dense
field of at least 256 copies of one procedural mesh with consecutive
`drawMesh` calls, varying per-copy transforms and tints while leaving the
camera, lights, fog, blend, depth, and Mesh state unchanged between those
calls, so the renderer's mesh playback coalescing is exercised. The sample
SHALL use only the public `efx` API and standard ES6, SHALL contain only
`main.js` (no asset pack or third-party assets), SHALL be listed in
`gallery/samples/curated/manifest.json` with a title and description, and
SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the instanced mesh showcase

- **WHEN** the curated gallery catalog is read and the `mesh-swarm` entry is
  selected
- **THEN** the swarm scene runs in the application area and animates its
  copies

#### Scenario: Showcase uses per-copy transforms and tints

- **WHEN** the showcase renders a frame
- **THEN** its copies occupy different positions and orientations and show
  per-copy color variation, all from the same Mesh

#### Scenario: Showcase uses the coalescing-friendly draw pattern

- **WHEN** the showcase's render hook records its far-field copies
- **THEN** those copies are the same Mesh drawn in consecutive `drawMesh`
  calls with no camera, light, fog, blend, depth, or Mesh change between
  them

#### Scenario: Showcase is portable to the player

- **WHEN** the `mesh-swarm` directory is used as the player's resource root
- **THEN** its `main.js` runs using only the public `efx` API and standard
  ES6, with no asset loads and no browser or Node.js dependencies

#### Scenario: Showcase needs no asset pack

- **WHEN** the gallery runner selects `mesh-swarm` and its directory contains
  only `main.js`
- **THEN** the sample runs with no pack mounted and no resource-pack fetch

#### Scenario: Showcase is exercised by the gallery smoke

- **WHEN** the gallery smoke run executes
- **THEN** `mesh-swarm` is among the samples it drives, and the smoke fails on
  any console or page error from it

### Requirement: Existing samples use the 2D shape API

Every curated sample that draws a standalone solid 2D rectangle, circle,
polygon, or line SHALL use `drawRect`, `drawCircle`, `drawPolygon`, or
`drawLine` instead of a sample-local solid-shape helper or a raw `drawQuad`
with the white texture. Textured, gradient, glow, full-screen, particle, and
effect draws SHALL remain unchanged. Migrated samples SHALL preserve gameplay,
controls, assets, public-API-only compliance, and smoke coverage.

#### Scenario: Solid rectangle helpers are replaced

- **WHEN** a curated sample contains a local helper that only wraps
  `drawQuad(whiteTexture, ...)` to draw a solid rectangle
- **THEN** the sample calls `drawRect` directly and the helper is removed

#### Scenario: Discs and rings use circles

- **WHEN** a sample draws a disc or ring by stacking rectangles or composing
  multiple fills
- **THEN** it uses `drawCircle`, or `drawCircle` with `mode: 'line'` for an
  outline, and the stacked-rectangle helper is removed

#### Scenario: Outlines and polylines use line mode

- **WHEN** a sample assembles a stroke, outline, or multi-point path from
  separate solid quads
- **THEN** it uses `drawPolygon` with `mode: 'line'` for a closed path or
  `drawLine` for an open path, with the documented width/join/cap options

#### Scenario: Textured and effect draws stay quads

- **WHEN** a sample draw uses a real texture, gradient, glow, post-effect, or
  full-screen fade
- **THEN** it remains on `drawQuad` or its existing effect path and is not
  converted to a solid shape verb

#### Scenario: Migrated samples still run

- **WHEN** the gallery is built and the affected samples are exercised by their
  player smoke cases or the gallery smoke run
- **THEN** each sample loads and runs without console/page errors and keeps its
  original gameplay, controls, and public-API-only constraint

#### Scenario: Catalog matches the migrated sources

- **WHEN** the curated sample sources are migrated and the catalog is
  regenerated
- **THEN** `gallery/src/samples/generated.json` embeds the new sources, the
  sample set and assets are unchanged, and the gallery build/type check passes

### Requirement: TypeScript authoring sample

The curated gallery catalog SHALL include a TypeScript-authored sample at
`gallery/samples/curated/typescript-showcase/`. The authored source SHALL be
TypeScript that demonstrates `import`/`export` across multiple files and a JSON
module, and the shipped entry point SHALL be CommonJS JavaScript compiled from
that source. After compilation the sample SHALL use only the public `efx` API
and standard ES6, with no browser or Node.js dependency.

The sample directory SHALL remain a self-contained player resource root: the
compiled `main.js` and module JavaScript SHALL be committed and runnable
without a Node.js toolchain or a build step. The TypeScript authoring inputs
SHALL NOT be required at runtime and SHALL NOT be included in the sample's
derived asset pack. The sample SHALL type-check against the canonical
`gallery/src/api/efx.d.ts`, and its committed JavaScript SHALL be
reproducible from the TypeScript source by a committed deterministic build
check that fails on drift.

#### Scenario: Catalog contains the TypeScript sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the `typescript-showcase` entry and selecting it runs the
  sample in the application area

#### Scenario: Compiled CommonJS is what runs

- **WHEN** the sample's committed `main.js` and module files are inspected and
  run under the player's resource-root contract
- **THEN** they are CommonJS modules produced from the TypeScript source, and
  the sample runs without loading a `.ts` file or invoking a compiler

#### Scenario: Type check and drift check are enforced

- **WHEN** the gallery check runs with stale compiled output or a type error
- **THEN** it fails and identifies the sample and the mismatching output

#### Scenario: Authoring inputs are not shipped

- **WHEN** the gallery derives the sample's mountable asset pack
- **THEN** the pack contains the compiled JavaScript and runtime resources but
  no `.ts` source, declaration, `tsconfig.json`, or build metadata files

#### Scenario: Sample is portable and smoke-covered

- **WHEN** the sample directory is used as the player's resource root, or the
  gallery smoke run executes
- **THEN** the sample runs using only the public API and standard ES6, and the
  player smoke and gallery smoke fail on any error from it

### Requirement: TypeScript authoring in the gallery

The gallery catalog SHALL carry a TypeScript-authored sample's authored source
(`main.ts`, typed modules, and JSON modules) alongside its committed CommonJS
runtime source (`main.js`). When a TypeScript sample is selected, the code
editor SHALL display the authored TypeScript in TypeScript mode with the
canonical `gallery/src/api/efx.d.ts` type document available, and SHALL register
the sample's sibling TypeScript and JSON files as read-only editor models so
relative imports resolve for completion and diagnostics. Activating Run SHALL
compile the editor's current TypeScript content to CommonJS in the browser and
execute the result. The committed JavaScript and the sample's player asset pack
SHALL remain the runtime source for the player and SHALL NOT require a
compiler. If in-browser compilation is unavailable, Run SHALL report an error
through the sample error channel rather than executing TypeScript as
JavaScript. The gallery smoke run SHALL verify that the TypeScript sample opens
as TypeScript and that an edited TypeScript marker reaches the running sample.

#### Scenario: TypeScript sample opens as TypeScript

- **WHEN** the visitor selects the TypeScript showcase
- **THEN** the code editor shows `main.ts` in TypeScript mode, not the compiled
  `main.js`

#### Scenario: Edited TypeScript is compiled and runs

- **WHEN** the visitor edits the TypeScript source and activates Run
- **THEN** the edited TypeScript is compiled to CommonJS and the application
  area runs the compiled result

#### Scenario: Sibling files and API types are available

- **WHEN** the TypeScript editor resolves imports or checks `efx` calls
- **THEN** the sample's typed modules and JSON data are available as read-only
  models and the canonical API declaration provides `efx` types

#### Scenario: Player still runs committed JavaScript

- **WHEN** the sample directory or its derived pack is used as the player's
  resource root
- **THEN** the player runs the committed `main.js` and module JavaScript
  without a TypeScript compiler

#### Scenario: Compiler unavailable surfaces an error

- **WHEN** the in-browser TypeScript compiler is unavailable and the visitor
  activates Run for a TypeScript sample
- **THEN** the gallery reports an error through the sample error channel and
  does not evaluate the TypeScript source as JavaScript

#### Scenario: Smoke covers TypeScript authoring

- **WHEN** the gallery smoke run selects the TypeScript showcase and runs an
  edited TypeScript marker
- **THEN** the sample opens in TypeScript mode and the marker is observed in
  the running sample with no console or page errors

### Requirement: Palette animation showcase sample

The curated gallery catalog SHALL include a palette showcase sample at
`gallery/samples/curated/palette-showcase/` using only the public `efx` API
and standard ES6 with no browser or Node.js dependency. The sample SHALL run
from its directory as a player resource root, appear in the native player
smoke tests, and be covered by the gallery smoke run.

#### Scenario: Catalog contains the palette showcase

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the `palette-showcase` entry and selecting it runs the
  sample in the application area

#### Scenario: Sample is portable and smoke-covered

- **WHEN** the sample directory is used as the player's resource root, or the
  native and gallery smoke runs execute
- **THEN** the sample runs using only the public API and standard ES6, loading
  its indexed PNG and font from its pack, and the smoke fails on any error from
  it

### Requirement: Showcase indexed PNG asset

The palette showcase SHALL ship a real indexed PNG file, `palette.png`,
decoded with `efx.graphics.loadIndexedImage` and uploaded with
`createTexture`. The PNG SHALL be 8-bit, non-interlaced, color type 3 with a
PLTE palette. A committed deterministic generator SHALL reproduce it
byte-for-byte, and its provenance and generation/check recipe SHALL be
recorded in `gallery/samples/curated/CREDITS.md`.

#### Scenario: Real indexed PNG asset decodes and regenerates

- **WHEN** the sample runs and the asset-generator check is executed
- **THEN** `palette.png` decodes through `loadIndexedImage` as an `indexed8`
  image with its palette, and the committed generator reproduces the committed
  PNG byte-for-byte

### Requirement: Showcase palette swaps and animation

The palette showcase SHALL configure palette rows with `setPalette` and draw
the same indexed texture through the PNG's embedded palette, at least four
alternate static palette rows, and a live animated palette row. Its update
hook SHALL modify the live row with `setPalette` while the sample runs so the
rendered colors cycle without rewriting indexed texels, and the frame SHALL
show both the live row and static rows.

#### Scenario: One texture renders through multiple palette rows

- **WHEN** the sample renders a frame
- **THEN** the same indexed texture is drawn with the embedded palette row,
  the live palette row, and at least four static alternate palette rows

#### Scenario: Palette row animates while the sample runs

- **WHEN** the sample's update/render cycle advances over time
- **THEN** `setPalette` updates the live palette row with interpolated colors
  and the rendered output using that row changes color without changing the
  indexed texture data
