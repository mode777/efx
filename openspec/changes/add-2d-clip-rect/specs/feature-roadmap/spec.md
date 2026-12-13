# Spec Delta

## MODIFIED Requirements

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
