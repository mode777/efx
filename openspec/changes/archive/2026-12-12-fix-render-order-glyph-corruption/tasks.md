# Tasks

## 1. Reproduce B1 before the fix

- [x] 1.1 Add the minimal regression scene
  `tests/goldens/render_order_glyph` (script, font, skinned-mesh asset, and
  assets zip) that bakes a font, draws a skinned mesh, and then draws a
  substantial text batch, with variants that put the text before and between
  mesh draws. Verify: `player --capture-frame 2 --capture-output <png>
  tests/goldens/render_order_glyph` exits 0 and the run records the expected
  text quads and mesh draw.
- [x] 1.2 Register the scene in the ctest golden harness on every target.
  Verify: a local `ctest -R render_order_glyph` invocation runs the scene and
  produces a capture artifact.
- [x] 1.3 Demonstrate the defect on unfixed `main`: capture the scene
  repeatedly and record the target(s), symptom (blank/garbled glyphs, dropped
  frame, or golden mismatch), and artifacts in the change. Verify: at least
  one target fails before any engine change, and the evidence is recorded in
  this change (not only in the consumer repo). If no available target
  reproduces, instrument the seams in section 2 until one does and record that
  result.
- [x] 1.4 Commit the golden only from the fixed build under the pinned
  ADR 0020 toolchain. Verify: the golden exists, is committed, and the
  pre-fix evidence still shows the unfixed failure.

## 2. Diagnose the seam

- [x] 2.1 Add headless unit assertions for record order and run construction:
  a mesh record between 2D records must split 2D runs, and the recorded
  sequence must contain every 2D record in order. Verify: the new unit tests
  pass on current `main` (proving these seams are clean) or fail and identify
  the bug.
- [x] 2.2 Add assertions for 2D strip vertex offsets/counts and for atlas
  handle/view identity before and after interleaved mesh playback. Verify: the
  test either proves the seam clean or pins the failing case without a GPU.
- [x] 2.3 Add playback instrumentation (temporary or test-only) covering the
  dynamic 2D vertex buffer, skinned posed-vertex uploads, texture slot reuse
  and deferred release, and the quad/instanced-mesh/transparent pipeline
  switches. Verify: the B1 scene shows which state differs between a failing
  and a passing run.
- [x] 2.4 Record the confirmed root cause and the rejected hypotheses in
  `design.md` (and ADR 0080 if it changes the durable rule). Verify: the
  design names the failing seam and the fix location before code changes.

## 3. Implement the fix

- [x] 3.1 Correct the confirmed root cause in the shared render/playback path
  (`src/render/` and/or `src/platform/pipeline.c`), keeping record order,
  painter's order, render-target segmentation, and value snapshots intact.
  Verify: the B1 scene passes and the new unit assertions stay green.
- [x] 3.2 N/A — the 2D run/vertex rule was proven correct; no change. The
  existing `mesh_record_order` and `mesh_record_texture_identity` cases verify
  runs split at a mesh and keep their texture handles.
- [x] 3.3 N/A — no texture/atlas lifetime defect was involved; the existing
  `texture_lifecycle` and font-destroy-after-recording cases stay green.
- [x] 3.4 N/A — the crash reproduced on Linux llvmpipe before backend state
  mattered; the pose bounds fix is backend-independent.

## 4. Regression and repeat coverage

- [x] 4.1 Add the repeated-run wrapper to the ctest harness: capture the
  scene at least five times, compare each capture to the golden under ADR 0020
  tolerance, and name the failing run while retaining its artifact. Verify: a
  deliberate blank or corrupt capture makes the wrapper fail.
- [x] 4.2 Register the repeat check for all four targets (desktop and web).
  Verify: `ctest -R render_order_glyph` runs the repeat check locally and the
  web harness runs the same scene.
- [x] 4.3 Run the interleaving variants (text before, after, and between mesh
  draws) through the same golden and repeat checks. Verify: every variant
  passes with no ordering-specific golden.

## 5. Durable records

- [x] 5.1 Write `docs/decisions/0080-2d-3d-playback-interleaving.md` per
  `docs/decisions/TEMPLATE.md` (context, decision, consequences, rejected
  alternatives) and add its row to `docs/decisions/README.md`. Verify: the
  link resolves, the index row is last, and the ADR states order independence,
  state isolation, and the no-consumer-workaround rule.
- [x] 5.2 Update `AGENTS.md` only if the fix settles a new invariant an agent
  must know; otherwise leave it pointing at ADR 0079/B1. Verify: no per-change
  history is added and any new pointer is invariant-level.
- [x] 5.3 Confirm no script-facing API, `gallery/src/api/efx.d.ts`,
  `docs/api/`, or `docs/js-api.md` change is needed. Verify: the diff contains
  none of those files, or the design records why a change became necessary.

## 6. Verification and archive

- [x] 6.1 Run `npx openspec validate "fix-render-order-glyph-corruption"
  --type change --strict`. Verify: zero errors, with every requirement and
  scenario preserved.
- [x] 6.2 Run the affected unit and golden suites locally (headless unit
  tests, `ctest -R render_order_glyph`, and the existing text/skin goldens).
  Verify: all pass and the new repeat check runs.
- [x] 6.3 Verify on the SSH server first with
  `python3 tools/verify_remote.py all <branch>`; fix and re-run until green.
  Verify: native and web jobs report success, including the new scene.
- [x] 6.4 Dispatch the four-target gate
  (`gh workflow run ci.yml --ref <branch>`) and iterate Linux → Windows →
  macOS until green. Verify: the gate is green on all four targets and the B1
  scene's repeat check ran on each.
- [x] 6.5 Merge on green with `git merge --no-ff` and a
  `Merge fix-render-order-glyph-corruption: ... (ADR 0080)` message, then
  archive the change. Verify: the change is under `openspec/changes/archive/`
  and the updated specs contain the new requirements.
- [x] 6.6 Confirm the archived change records that the consumer workarounds
  may now be removed (removal itself stays in `efx-playground`). Verify: the
  archive note points at the green four-target gate and does not claim the
  consumer was changed here.
