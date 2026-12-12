# verification

## Purpose

Defines the verification harness for milestone gates: scripted smoke tests
that cross the JS/C boundary and assert exit codes, which must pass on all four
targets. This is the F1 gate and the foundation that the F2 golden-image
harness will extend.

## Requirements

### Requirement: Smoke-test suite
The repository SHALL contain a smoke-test suite consisting of scripted tests
run via the player's `--script` mode. Each test SHALL assert its outcome via
exit code and SHALL exercise the JS/C boundary (calling engine-exposed
functions from JS).

#### Scenario: Suite run on a built target
- **WHEN** the smoke-test suite is run against a player build on any supported
  target
- **THEN** every test completes with exit code 0

### Requirement: Four-target gate
The full smoke-test suite MUST pass on Windows, Linux, macOS, and Emscripten
before the next roadmap milestone starts.

#### Scenario: Gate evaluation for F1
- **WHEN** the F1 gate is evaluated
- **THEN** the build matrix succeeds on all four targets and the smoke suite
  passes on all four targets with zero failures

### Requirement: Test failure reporting
A failing smoke test SHALL produce a non-zero exit status and a diagnostic that
identifies the failing test by name.

#### Scenario: Identifying a failure
- **WHEN** a smoke test fails on any target
- **THEN** the suite reports the failing test's name and exits non-zero

### Requirement: Golden-image harness
The repository SHALL contain a golden-image harness as a first-class
deliverable alongside the smoke suite. The harness SHALL render scripted
frames at a fixed, documented virtual frame size, capture the rendered
frame into an image file, and compare it against a committed golden image
under a settled tolerance policy. The player SHALL provide a
non-interactive capture run mode that renders a resource root's `main.js`
for a given number of frames, writes the final rendered frame to a PNG, and
exits with status 0 — no user interaction, no window shown when the platform
allows. Tolerance policy (settled per the roadmap's F2 assignment): a pixel
passes when every channel differs from the golden by at most 2 of 255; a
frame passes when at least 99.5% of its pixels pass. A failing comparison
SHALL exit non-zero and produce a diagnostic naming the test plus a diff
artifact (the captured frame and a visual diff image) for triage.

#### Scenario: Golden test passes within tolerance
- **WHEN** a golden-image test runs against a build on any supported target
- **THEN** the captured frame matches its committed golden under the
  tolerance policy and the test exits 0

#### Scenario: Mismatch beyond tolerance fails with artifacts
- **WHEN** a rendering change alters the output so that more than the
  allowed fraction of pixels exceeds the channel tolerance
- **THEN** the comparison exits non-zero, names the failing test, and writes
  the captured and diff images

#### Scenario: Capture run mode is deterministic
- **WHEN** the same resource root is rendered twice through the capture run
  mode on the same target
- **THEN** both captured frames are identical

### Requirement: CI rendering determinism
Golden-image comparisons MUST run in continuous integration on all four
targets under pinned rendering conditions: software rasterization for
desktop targets, an exact pinned Emscripten version, and a pinned browser
for the Emscripten job. Runner or toolchain upgrades MUST NOT require
regenerating committed goldens; goldens change only when intended output
changes, via an explicit regeneration step.

#### Scenario: Runner upgrade does not churn goldens
- **WHEN** CI runners or pinned toolchains are updated to newer versions
- **THEN** the golden-image suite still passes without regenerating any
  golden image

### Requirement: Display-list unit tests
The display list's record and playback behavior SHALL be unit-testable
without a window or GPU — a headless test SHALL be able to record a frame's
draw commands and assert on the recorded set (order, keys, values) per the
frame-transient record semantics (ADR 0019). These tests SHALL run on all
four targets as part of the standard test suite.

#### Scenario: Headless record-and-assert
- **WHEN** a unit test records a known sequence of 2D draw commands and
  asserts on the recorded commands without initializing any graphics device
- **THEN** the test passes with exit code 0 on all four targets

### Requirement: Rendering milestone gate
From F2 onward, a rendering milestone's verification gate SHALL be: every
golden-image comparison for that milestone within tolerance AND every unit
test (including display-list tests) passing — on Windows, Linux, macOS, and
Emscripten — before the next milestone starts, complementing the existing
smoke-suite gate.

#### Scenario: F2 gate evaluation
- **WHEN** the F2 gate is evaluated
- **THEN** the 2D golden images match on all four targets, the display-list
  and unit tests pass on all four targets, and the F1 smoke suite still
  passes

### Requirement: Version-tag and manual CI triggers
The continuous-integration gate workflow SHALL run when a version tag
matching `v*` is pushed, and when a run is requested manually through the
`workflow_dispatch` event (e.g. `gh workflow run ci.yml`). It MUST NOT
run automatically on ordinary branch pushes or on pull requests. A manual
run SHALL execute the same full gate — native build matrix, Emscripten
build, and golden-image jobs — as a tag run, against the selected ref. The
gate workflow SHALL NOT contain the GitHub Pages deployment job, so a gate
run completes on the selected ref without attempting a protected
deployment; Pages deployment is owned by a separate workflow (see the
Separate Pages deployment workflow requirement).

#### Scenario: Version tag starts the gate
- **WHEN** a tag matching `v*` is pushed
- **THEN** the full gate workflow starts for that tag

#### Scenario: Manual run via the GitHub CLI
- **WHEN** a user invokes `gh workflow run ci.yml` against a ref
- **THEN** the full gate workflow starts for that ref and runs every job
  the tag run would run

#### Scenario: Branch push does not start the gate
- **WHEN** a commit is pushed to a normal branch or a pull request is
  opened
- **THEN** the gate workflow does not start automatically

#### Scenario: Manual gate run does not attempt deployment
- **WHEN** a user manually dispatches the gate workflow against a
  non-default ref
- **THEN** the run contains no Pages deployment job and completes without a
  protected-environment failure

### Requirement: Separate Pages deployment workflow
The public web player's GitHub Pages build and deployment SHALL be a
separate workflow (`.github/workflows/pages.yml`), not a job inside the gate
workflow. That workflow SHALL run on pushes to the default branch and on
`workflow_dispatch`, and its deployment job SHALL be gated to the default
branch so a manual dispatch from another ref is a no-op rather than a
protected-environment failure. It SHALL build the Emscripten web-player
target the gate builds, SHALL build the web gallery's static site bundle,
and SHALL deploy the gallery's built output with the GitHub Pages actions,
and its Emscripten toolchain SHALL be pinned consistently with the rest of CI
(ADR 0020). The deployed content SHALL include the complete static gallery
bundle — the site shell, the sample catalog, the editor assets, and the
Emscripten web-player output (JS glue, wasm module, and the preloaded data
file the JS glue fetches at startup) — so the deployed gallery loads and runs
samples without missing-resource errors. The workflow SHALL check that every
expected build output exists before publishing and SHALL fail when one is
absent rather than deploy an incomplete set.

#### Scenario: Default-branch push deploys the web player
- **WHEN** a commit is pushed to the default branch
- **THEN** the Pages workflow builds the web player and the gallery bundle
  and deploys the gallery to GitHub Pages

#### Scenario: Manual dispatch from the default branch deploys
- **WHEN** a user manually dispatches the Pages workflow from the default
  branch
- **THEN** the web player and gallery are built and the gallery is deployed
  to GitHub Pages

#### Scenario: Manual dispatch from another ref is a no-op
- **WHEN** the Pages workflow is manually dispatched from a non-default ref
- **THEN** the deployment job is skipped (no protected-environment failure)
  and the workflow does not deploy

#### Scenario: Pages deployment is not part of the gate
- **WHEN** a gate run completes, whether triggered by a tag or manually
- **THEN** the gate workflow contains no Pages deployment job, so the run's
  status reflects only the verification (and tag-release) jobs

#### Scenario: Deployed site serves the complete web player
- **WHEN** the Pages workflow deploys from the default branch
- **THEN** every file of the gallery bundle is reachable at the deployed
  URL — in particular the web player's preloaded data file returns 200, not
  404 — and the gallery starts and runs samples without resource-load errors

#### Scenario: Missing output file fails the deploy
- **WHEN** a file expected by the Pages collect step is absent from the build
  output
- **THEN** the collect step fails and the workflow publishes no deployment,
  instead of silently deploying an incomplete gallery

### Requirement: Downloadable per-target build artifacts

Every gate run SHALL package the built player for each supported target
into a named archive and publish it as a downloadable workflow artifact:
a native executable archive for Windows, Linux, and macOS, and a bundle
archive containing the Emscripten web player (HTML loader, JS glue, wasm,
and data) for Emscripten. Every gate run SHALL also build a curated-samples
archive from the curated sample directories — one `<name>/` folder per
curated sample containing that sample's `main.js` and resources — and
publish it as a downloadable workflow artifact. On a tag run, the same
archives SHALL additionally be attached as downloadable assets of the
GitHub Release for that tag.

#### Scenario: Every run publishes downloadable archives

- **WHEN** a gate run completes, whether triggered by a tag or manually
- **THEN** a downloadable workflow artifact exists for each of the four
  targets and for the curated samples

#### Scenario: Tag run attaches archives to the release

- **WHEN** the gate runs for a version tag
- **THEN** the four target archives and the curated-samples archive are
  attached as assets of the GitHub Release for that tag

#### Scenario: Curated-samples archive is player-runnable

- **WHEN** the curated-samples archive is extracted
- **THEN** each top-level `<name>/` folder contains a `main.js` and that
  sample's resources, and the player runs the sample from the folder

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

### Requirement: Interleaved 2D/3D regression gate

The test suite SHALL contain a committed minimal regression scene that records
a skinned-mesh draw followed by a substantial text batch, where the font is
baked before the 3D draw. The scene SHALL have a committed golden image and
SHALL be registered in the golden-image harness on all four targets.

The regression test SHALL be added before the fix and its failure on unfixed
`main` SHALL be recorded as evidence in the change. After the fix, the scene
SHALL pass golden-image comparison under the ADR 0020 tolerance policy on
Windows, Linux, macOS, and Emscripten, with no tolerance relaxation specific to
this scene.

A repeated-run stability check SHALL capture the same scene at least five times
per target. Every capture SHALL match the committed golden within tolerance and
SHALL show the expected text; a blank, partial, garbled, or frame-dropped
capture SHALL fail the check. The repeat check SHALL run as part of the
standard test suite, and any failure SHALL name the run and retain its capture
artifact for triage.

#### Scenario: Regression scene fails before the fix
- **WHEN** the committed interleaved scene is run against unfixed `main`
- **THEN** at least one target's frame shows corrupted or missing glyphs, a
  dropped frame, or a capture that fails the golden comparison, and that
  failure is recorded in the change

#### Scenario: Regression scene passes after the fix
- **WHEN** the interleaved scene runs on the fixed engine
- **THEN** the captured frame matches the committed golden within tolerance on
  all four targets and the test exits 0

#### Scenario: Repeated runs stay stable
- **WHEN** the scene is captured five or more times on the same target
- **THEN** every capture shows the expected text and matches the golden within
  tolerance, and no run is blank, partial, or garbled

#### Scenario: Interleaving variants share one gate
- **WHEN** the scene records the text before, after, and between skinned-mesh
  draws
- **THEN** every ordering passes the same golden-image and repeated-run checks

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
