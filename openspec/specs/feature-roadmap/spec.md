# feature-roadmap

## Purpose

Defines the project's ordered milestone ladder that decomposes `vision.md` into
stacked, independently verifiable feature milestones (F1–F9), so every future
OpenSpec change has a defined position, predecessor, and verification gate.

## Requirements

### Requirement: Fixed milestone order

The roadmap SHALL define the F1–F8 ordered feature ladder — F1 (player
skeleton), F2 (2D layer + display list + verification harness), F3 (3D core),
F4 (lighting + Phong, split F4a/F4b), F5 (render targets + post FX), F6
(resource packaging + glTF 2.0 asset import + REPL), F7 (skinning +
animation), F8 (high-level JS layer + text) — plus explicitly
declared **orthogonal** milestones that are not inserted into the F3–F8
dependency chain: F9 (input — keyboard + mouse query and event API), whose
only predecessors are the F1–F2 window/frame loop and dual script bindings;
F10 (script modules — CommonJS), whose only predecessors are the F1–F2
dual script bindings and the F6a dir/zip resource provider; F11 (particles
+ billboards — CPU particle systems, world-space billboards, batched 2D
sprites), whose only predecessors are the F2 2D quad/display-list contract and
the F3 3D camera/depth core (and F6a for particle textures loaded from files);
F12 (collision + character + impulse dynamics — a bespoke pure-C collision
world, a kinematic capsule character controller, linear impulse dynamics, and
spatial queries), whose only predecessors are the F3 3D camera/math/mesh core
and the F6a/F6b resource + glTF import (for collision meshes loaded from
files); F13 (gamepad input — a vendored poll backend plus a pure-C
normalized semantic button/axis surface), whose only predecessor is F9 (the
C-owned frame-staged input core it extends); F14 (audio playback — a
vendored playback backend plus a dependency-free pure-C mixer that plays static
and streamed audio sources through one fixed playback bank with an engine-owned
master gain), whose only
predecessors are the F1–F2 window/frame loop and dual script bindings plus the
F6a dir/zip resource provider; and F15 (animation libraries and rig queries —
explicit glTF container extraction, external animation libraries bound to
mesh-scoped default and named slots by bone name, and joint/skin matrix
queries for script-composed attachments), whose only predecessors are F6
(glTF import) and F7 (CPU posing), both already gated. F9, F10, F11, F12, F13,
F14, and F15 MAY be implemented once their predecessors' gates have passed,
independently of each other and of the remaining F3–F8 milestones; F10 is an
explicit enabler of F8's pure-JS high-level layer. F6 asset import
SHALL cover glTF 2.0 payloads: meshes, images (textures), skins, and
animation clips. Each milestone SHALL build only on
capabilities delivered by its predecessors (for F9–F11, the F1–F2
foundation, plus F6a for F10 and F11, plus F3 for F11; for F12, the F3 core
plus F6a/F6b; for F13, the F9 input core; for F14, the F1–F2 foundation plus
F6a; for F15, F6a–F6c plus F7), and the milestone order MUST NOT be
reordered without a change to this capability.

#### Scenario: Locating a feature in the ladder
- **WHEN** a future feature proposal is drafted
- **THEN** the roadmap assigns it exactly one milestone, and that milestone's
  predecessor list is unambiguous

#### Scenario: Out-of-order proposal
- **WHEN** a proposal implements functionality that belongs to a milestone whose
  predecessors have not passed their verification gate
- **THEN** the proposal is out of roadmap order and MUST NOT proceed to
  implementation until the predecessor's gate passes

#### Scenario: Orthogonal milestone proceeds early
- **WHEN** a proposal implements F9 (input), F10 (script modules), F11
  (particles + billboards), F12 (collision + character + impulse dynamics),
  F13 (gamepad input), or F14 (audio playback) after its predecessor gates
  have passed but before F7 or F8 complete
- **THEN** the proposal is in roadmap order, because those milestones' only
  predecessors are F1–F2 (and F6a for F10, plus F6a and F3 for F11, plus F3
  and F6a/F6b for F12, plus F9 for F13, plus F6a for F14)

#### Scenario: Post-ladder milestone proceeds
- **WHEN** a proposal implements F15 (animation libraries and rig queries)
  after F6 and F7 have passed their gates
- **THEN** the proposal is in roadmap order even though it follows F14,
  because F15's only predecessors are F6 and F7

### Requirement: Verification gate per milestone

Every milestone SHALL define a verification strategy that must pass on all four
target platforms (Windows, Linux, macOS, Emscripten) before the next milestone
starts. F1 verification SHALL be based on the build matrix plus script-mode
smoke tests with exit-code checks. From F2 onward, rendering milestones SHALL
be verified with a golden-image pixel-diff harness introduced as a first-class
F2 deliverable, complemented by unit tests for non-visual logic; F4 lighting
math and F7 skinning math SHALL additionally be verified against CPU reference
implementations. Non-rendering milestones SHALL NOT require a golden-image
gate: F9 (input) SHALL be verified by headless unit tests over the C input
core driven through a deterministic simulation seam plus a script-level
simulation harness, F10 (script modules) SHALL be verified by portable
module smoke scripts run through both the desktop and web runtimes
(ctest + the cross-runtime comparison), covering resolution, caching, cycles,
interop, JSON modules, and error behavior, and F12 (collision + character +
impulse dynamics) SHALL be verified by headless unit tests over the
dependency-free C collision, dynamics, and character core (direct narrowphase
cases, invariants, scenarios, determinism, and stress) plus a portable
script-level simulation harness run through both the desktop and web runtimes,
with no golden-image test required. F11 (particles + billboards) is a
rendering milestone: it SHALL be verified by headless unit tests over the
deterministic CPU particle simulation (against a CPU reference) and the
billboard math, a portable script smoke case on the desktop and web runtimes,
and a golden-image scene for the billboard and particle render paths. F13
(gamepad input) SHALL be verified by headless unit tests over the pure-C
normalized gamepad model and the mapping evaluator using synthetic device
descriptors, plus a portable script-level simulation harness run through both
the desktop and web runtimes, with no golden-image test required. F14 (audio
playback) SHALL be verified by headless unit tests over the dependency-free
pure-C mixing, playback-bank, source, and decoding core driven through a
deterministic seam (using small committed WAV and MP3 fixtures) plus a portable
script-level harness run through both the desktop and web runtimes, with no
golden-image test required.

#### Scenario: F1 gate
- **WHEN** F1 completes
- **THEN** the player binary builds on all four targets and a scripted smoke
  test that crosses the JS/C boundary passes with a zero exit code on each

#### Scenario: Rendering milestone gate
- **WHEN** a rendering milestone (F2 or later) completes
- **THEN** its golden-image comparisons pass within the defined pixel tolerance
  on all four targets, and its unit tests pass

#### Scenario: Input milestone gate
- **WHEN** F9 (input) completes
- **THEN** its headless unit tests and script-level simulation harness pass on
  all four targets, and no golden-image test is required

#### Scenario: Script modules milestone gate
- **WHEN** F10 (script modules) completes
- **THEN** its portable module smoke scripts pass through both runtimes on all
  four targets, the cross-runtime comparison shows identical results, and no
  golden-image test is required

#### Scenario: Particles and billboards milestone gate
- **WHEN** F11 (particles + billboards) completes
- **THEN** its headless simulation and billboard unit tests pass, its platform
  script smoke case passes on all four targets, and its golden-image scene
  passes within tolerance on all four targets

#### Scenario: Physics milestone gate
- **WHEN** F12 (collision + character + impulse dynamics) completes
- **THEN** its headless unit tests over the dependency-free C core pass, its
  portable script-level simulation harness passes through both runtimes on all
  four targets with identical results, and no golden-image test is required

#### Scenario: Gamepad milestone gate
- **WHEN** F13 (gamepad input) completes
- **THEN** its headless unit tests over the pure-C normalized model and mapping
  evaluator pass on all four targets, its portable script-level simulation
  harness passes through both runtimes with identical results, and no
  golden-image test is required

#### Scenario: Audio milestone gate
- **WHEN** F14 (audio playback) completes
- **THEN** its headless unit tests over the dependency-free pure-C mixer,
  playback bank, source kinds, and decoders pass on all four targets, its
  portable script-level harness passes through both runtimes with identical
  results, and no golden-image test is required

### Requirement: Early risk retirement
The roadmap SHALL order work so that the highest-risk foundations are delivered
first: the four-platform build matrix and the JS/C runtime boundary in F1, the
display-list architecture and golden-image verification harness in F2, and the
fixed-function canned-shader strategy (single mega-shader vs build-time shader
permutations) settled no later than F4. The glTF 2.0 import
format SHALL be pinned by this roadmap (F6 scope), with only the glTF profile
— container (.glb vs .gltf), allowed extensions, and image embedding —
deferred to the F6 change.

#### Scenario: Platform build failure halts the ladder
- **WHEN** any milestone cannot build on one of the four targets
- **THEN** subsequent milestones MUST NOT start until the gap is closed

### Requirement: Roadmap documented in AGENTS.md
The roadmap (milestone order, scope, and verification gates) SHALL be documented
in the repository's `AGENTS.md` so any session can determine where a feature
belongs without reading this change.

#### Scenario: New session needs placement
- **WHEN** an agent reads `AGENTS.md` only
- **THEN** it can determine the milestone order, each milestone's scope summary,
  and which milestones are still open

### Requirement: Proposals declare roadmap position
Every future feature proposal SHALL state which roadmap milestone it implements
and SHALL be rejected or deferred if that milestone's predecessor gate has not
passed.

#### Scenario: Proposal with missing position
- **WHEN** a feature proposal does not name its roadmap milestone
- **THEN** the proposal is incomplete and cannot be approved for apply

### Requirement: Third-party dependency evaluation at proposal time
Any proposal that introduces a new third-party dependency (library, codec, or
data-format implementation) SHALL name the candidate libraries and settle the
selection in the proposal, before implementation starts. The evaluation SHALL
record, for the chosen library at minimum: its license, its fit with the
vendoring policy (pinned source snapshots), its coverage of all four targets
including Emscripten, and its compatibility with the C11 core. A third-party
dependency MUST NOT be vendored or linked before its evaluation is recorded
in an approved proposal (or an approved update to one).

#### Scenario: Proposal introduces a dependency
- **WHEN** a feature proposal names a new third-party dependency
- **THEN** the proposal lists the candidate libraries and the selection
  rationale (license, vendoring fit, four-target coverage, C11 fit), and
  implementation tasks for that dependency start only after approval

#### Scenario: Dependency need discovered during implementation
- **WHEN** implementation work uncovers the need for a dependency that the
  proposal did not evaluate
- **THEN** the dependency is not vendored or linked until the proposal (or
  design doc of the change) is updated with the evaluation and re-approved

#### Scenario: First evaluation customers
- **WHEN** the F2 verification-harness change (image read/write for golden
  images) and the F6 import change (glTF loader, image decoder, zip reader)
  are drafted
- **THEN** each proposal contains the required dependency evaluation for the
  libraries it introduces

### Requirement: F15 animation libraries and rig queries milestone

The roadmap SHALL define F15 (animation libraries and rig queries) as the
first post-ladder orthogonal milestone. F15 SHALL cover explicit glTF
container extraction, external animation libraries copied into mesh-scoped
default and named slots and rebound by exact bone name, Godot-style clip
addressing, and read-only joint/skin matrix queries for script-composed bone
attachments. F15 SHALL NOT add engine playback state, a separate skeleton
resource, retargeting, or a scene graph. Its only predecessors SHALL be F6
(glTF import) and F7 (CPU posing), both already gated.

F15's verification SHALL include headless unit tests for document extraction,
bone-name binding, default/named addressing, slot replacement/removal, and
joint/skin matrix values; a golden scene proving that two geometry-different
meshes share one library and that a rigid attachment follows a posed joint;
cross-runtime parity for the new resource classes and errors; and the full
four-target gate.

#### Scenario: F15 proposal position
- **WHEN** a proposal names F15 and its F6/F7 predecessors
- **THEN** the proposal is in roadmap order and may proceed to implementation

#### Scenario: F15 verification gate
- **WHEN** F15 is declared complete
- **THEN** the document/library/binding/query unit tests, the shared-library
  and attachment golden scene, cross-runtime parity, and the four-target gate
  have all passed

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

### Requirement: Post-F14 bug-first backlog

The roadmap SHALL define a post-F14 priority ladder in which correctness bugs
precede all feature gaps. B1 (2D/3D draw-order and glyph-atlas corruption) and
B2 (non-deterministic headless capture) SHALL be release blockers and SHALL be
fixed and verified on all four targets before any post-F14 feature work beyond
the already-completed and gated F15/F16 milestones is proposed, approved,
scheduled, or started. F15 (animation libraries and rig queries) and F16
(standalone export) are already implemented and gated, so this policy binds the
remaining feature items F17–F20 and any future feature item; it SHALL NOT
retroactively reorder completed milestones.

Every backlog entry SHALL name its type, priority, predecessors, reproducible
evidence, acceptance test, affected capability spec(s), and required
verification. The priority order SHALL be B1, then B2, then F17–F20; no feature
entry may be proposed, approved, scheduled, or started before its listed
predecessors have passed their gates. A bug SHALL NOT be closed by documenting
a consumer-side workaround: the upstream engine, player, or tooling MUST work
without that workaround, and the consumer keeps its workaround until the
upstream fix lands.

| ID | Type | Priority | Item | Must depend on |
| --- | --- | --- | --- | --- |
| B1 | Bug | P0 | 2D/3D draw-order and glyph-atlas corruption | - |
| B2 | Bug | P0 | Deterministic headless capture | - |
| F17 | Feature | P1 | 2D clipping/scissor | B1, B2 |
| F18 | Feature | P1 | 3D viewport/scissor | B1, B2 |
| F19 | Feature | P1 | Animation clip metadata | B1, B2 |
| F20 | Feature | P1 | Async/incremental resource loading | B1, B2 |

**B1 — 2D/3D draw-order and glyph-atlas corruption.** A large 2D text batch
drawn after a skinned-mesh 3D draw intermittently corrupts glyph atlases or
drops a frame. Evidence: EFX v0.6.0 on macOS ARM64 with the `efx-playground`
consumer; the render hook completes, but glyphs are corrupted or blank, and
the workarounds (drawing heavy UI before 3D, keeping only a compact HUD after
3D, avoiding custom 3D floor/grid/ring meshes, and baking fonts after a
3D-only warm-up frame) are documented in `efx-playground/docs/feasibility.md`.
Desired upstream behaviour: arbitrary interleaving of 2D and 3D draw records
renders correctly and deterministically with no ordering constraints.
Acceptance gate: a minimal upstream regression scene with a skinned mesh
followed by a substantial text batch passes golden/image comparison and
repeated-run checks on all four targets; the consumer no longer needs its
ordering or warm-up workarounds. The regression test SHALL be added before the
fix and SHALL be demonstrated failing on unfixed `main`. Affected capability
specs: `2d-layer`, `3d-core`, `font-text`, and `verification`. Follow-up
change: `fix-render-order-glyph-corruption`. Required verification: the
regression scene, repeated-run determinism, golden-image comparison, and the
full four-target gate.

**B2 — Deterministic headless capture.** The player's `--capture-frame` can
intermittently write a blank or partial PNG even when the render hooks
complete and a later run renders correctly. Evidence: the `efx-playground`
consumer observes the intermittent blank/partial capture with EFX v0.6.0 and
uses a retry wrapper, which is only a workaround. Desired upstream behaviour:
repeated capture of the same text-heavy or skinned scene writes the expected
image every time. Acceptance gate: the same capture run N times produces
identical, non-blank output on all four targets; the underlying
synchronization, readback, or presentation issue is fixed, not retried in the
harness. The test SHALL be added before the fix and SHALL demonstrate the
failure before the fix. Affected capability specs: `player-runtime` and
`verification`. Follow-up change: `fix-capture-frame-determinism`. Required
verification: the N-run repeat capture test, byte-identical output assertions,
non-blank assertions, and the full four-target gate.

**F17 — 2D clipping/scissor.** There is no 2D clip or scissor rectangle;
consumers use painter-order clipping and text ellipsis for scrolling lists.
The feature SHALL provide a script-facing single-active-rectangle 2D clip API
(`setClipRect(rect | null)` in 2D frame pixels, with `null` clearing it) that
clips quads, text, shapes, sprites, and render-target draws, with defined
interaction with the 2D camera and defined error and reset semantics.
Nested/push-pop clipping is explicitly out of scope; callers compose or
restore clips with their own saved values. F18's 3D viewport/scissor remains a
separate state slot and API, sharing only the rectangle value shape. Affected
capability specs: `2d-layer` and `js-api`. Follow-up change:
`add-2d-clip-rect`. Required verification: script and type tests, generated
`gallery/src/api/efx.d.ts` and `docs/api/` updates, `docs/js-api.md` updates
where a design rule changes, and golden coverage on all four targets.

**F18 — 3D viewport/scissor.** 3D always renders the full surface; consumers
approximate a stage with a full-window pass plus an off-axis camera and opaque
panels. The feature SHALL provide a 3D viewport/scissor API (or an equivalent
supported mechanism) that limits 3D rendering to a sub-rectangle with correct
aspect/projection and defined clear/depth semantics. Affected capability
specs: `3d-core` and `js-api`. Follow-up change: `add-3d-viewport-scissor`.
Required verification: type and script tests, generated reference updates, and
golden coverage on all four targets.

**F19 — Animation clip metadata.** `EfxAnimationLibrary` exposes clip names
only; consumers read durations and track counts from their own manifest. The
feature SHALL provide upstream APIs to query at least clip duration and track
count, plus any minimal clip metadata the design justifies (for example loop
information), for imported animation libraries without external manifests.
Affected capability specs: `animation-library`, `gltf-document`, and `js-api`.
Follow-up change: `add-animation-clip-metadata`. Required verification: unit
tests over imported libraries, type and script tests, generated reference
updates, cross-runtime parity, and the four-target gate.

**F20 — Async/incremental resource loading.** `loadGltf` and
`loadAnimationLibrary` are synchronous and block the frame. The feature SHALL
provide a non-blocking or incremental loading API with progress and error
reporting that preserves the existing synchronous APIs and has no browser or
Node dependencies. The design SHALL define scheduling, cancellation, and
four-target behavior. Affected capability specs: `resource-loading`,
`gltf-import`, and `js-api`. Follow-up change: `add-async-resource-loading`.
Required verification: scheduling and cancellation unit tests, script and
type tests, generated reference updates, cross-runtime parity, and the
four-target gate.

#### Scenario: Feature proposal before blockers are verified

- **WHEN** a proposal for F17, F18, F19, or F20 is drafted before B1 and B2
  have passed their four-target regression gates
- **THEN** the proposal is out of roadmap order and MUST NOT proceed to
  implementation until both blockers' gates pass

#### Scenario: New correctness bug is reported

- **WHEN** a new correctness bug is reported against shipped engine, player, or
  tooling behavior
- **THEN** the roadmap inserts it ahead of all feature items as a bug entry with
  its own reproducible evidence, acceptance test, affected capability spec(s),
  and follow-up change name

#### Scenario: Bug marked complete

- **WHEN** a bug is marked complete
- **THEN** its regression test passes on all four targets, and the consumer
  workaround may be removed only after that gate passes

#### Scenario: Bug cannot be closed by a consumer workaround

- **WHEN** a bug's proposed disposition is to document or rely on a
  consumer-side workaround
- **THEN** the bug remains open, because the upstream engine, player, or
  tooling must work without the workaround

#### Scenario: Backlog entry is incomplete

- **WHEN** a backlog entry omits its type, priority, predecessors, evidence,
  acceptance test, affected capability spec(s), or required verification
- **THEN** the entry is incomplete and MUST NOT be scheduled or turned into a
  proposal

#### Scenario: Completed milestones are not retroactively reordered

- **WHEN** the backlog is read after F15 (animation libraries and rig queries)
  and F16 (standalone export) completed and passed their gates
- **THEN** F15 and F16 remain complete, and only F17–F20 and future feature
  items are gated on B1 and B2
