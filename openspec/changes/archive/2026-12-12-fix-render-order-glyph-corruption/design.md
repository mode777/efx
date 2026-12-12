# Design

## Context

See `proposal.md` for the B1 motivation and the four capability deltas for the
required behavior. The engine already records 2D and 3D draws into one
frame-transient display list in call order (`src/render/render_records.c`,
ADR 0019). Playback (`src/platform/pipeline.c`) batches consecutive 2D records
into runs, coalesces compatible mesh records into instanced runs, and plays
both in record order. Text adds one quad record per glyph against a baked
`Font` atlas texture (`src/render/text.c`). A skinned mesh records the
`skinned` flag and uploads its CPU-posed vertices through the sink during
playback (`mesh_record_surface`).

The defect is therefore somewhere on the path from "records exist in the
right order" to "the right texture is sampled with the right vertices at the
right time". Candidate seams are:

1. **2D run construction** — `efx_render_runs` / `emit_2d_runs` batch adjacent
   2D records and emit one strip buffer; a run that spans or is split by a 3D
   record, or a vertex/offset miscount, can drop or misplace glyph quads.
2. **Texture slot and atlas lifetime** — deferred native release and slot
   reuse (`render_texture.c`) must keep the atlas view stable through playback,
   including create/destroy churn around 3D draws.
3. **Shared playback buffers** — the dynamic 2D vertex buffer and skinned
   posed-vertex uploads share playback with 2D emission; growth or update
   ordering must not overwrite frame data.
4. **Pipeline/pass state** — switching between the quad, instanced-mesh, and
   transparent pipelines must not leave state that changes 2D sampling.
5. **Backend timing** — a Metal-specific resource or command-ordering issue
   may explain why v0.6.0 reproduced on macOS ARM64.

The fix must address the cause in the shared playback path, not a consumer
ordering rule: the contract is that interleaving is free.

### Confirmed root cause (apply)

The pose path corrupted memory before playback ever reached the 2D batch.
`src/render/skin.c` builds a node -> joint map sized by the **largest joint
node index**, but `sample_clip` indexed that map with any clip channel's
`target_node` without checking it against the map bound (and without checking
the resulting joint index against `joint_count`). A glTF animation may
legitimately target a non-joint node, including one above the highest joint
node. The read then ran past the allocation; on unfixed `main` the regression
scene's clip channel targeting node 9 (joint nodes are 1 and 2) read garbage,
used it as a joint index, and wrote outside the pose arrays — a SIGSEGV that
is heap-layout dependent, which matches the consumer's intermittent
"glyph atlas corrupted / frame dropped" symptom.

Evidence collected during apply:

- Unfixed `main`, Linux + llvmpipe: the committed
  `tests/goldens/render_order_glyph` scene exits 139 (SIGSEGV) on five
  consecutive runs; ASAN reports a heap-buffer-overflow read in
  `sample_clip` (`skin.c`), allocated by `build_joint_of_node`.
- Fixed build: the same scene completes five consecutive captures with one
  identical image md5, and the new `skin_invalid_target` unit case passes.
- Fixed pose output is byte-identical to the pre-change asset when the bad
  channel is ignored, proving the fix only rejects out-of-set channels.

The correction is D3-adjacent but lives in the shared skinning evaluation used
by every mesh pose: bound the map, reject out-of-range targets, and guard the
joint index. The regression scene keeps the out-of-set channel so the path is
exercised on every target.

## Goals / Non-Goals

**Goals:**

- Reproduce B1 with one committed upstream scene before changing engine code.
- Isolate the failure to a record, run, texture-lifetime, buffer, or
  backend-state seam with evidence.
- Fix the shared seam so arbitrary 2D/3D interleaving and font-bake order work
  on all four targets.
- Add a repeatable golden and repeated-run guard that fails on unfixed `main`.
- Record the durable order-independence invariant in ADR 0080.

**Non-Goals:**

- No consumer change, no script API change, no new sort key or flush verb.
- No strict capture byte-equality work; that is B2's gate.
- No changes to the mesh instancing contract beyond making it invisible to 2D
  playback.
- No new capability; the behavior belongs to the four existing specs.

## Decisions

### D1 — Reproduce and pin the failure before touching the fix

Write the minimal scene first: bake a font, draw a skinned mesh, then draw a
substantial text batch (enough glyph records to cross buffer/run growth
boundaries), plus variants with text before and between mesh draws. Commit it
under `tests/goldens/` with a golden generated only after the fix is proven,
and record the unfixed failure (target, symptom, artifact) in the change.
Without this step a "fix" cannot be distinguished from a tolerance change.

*Alternative rejected:* fixing the first suspected line and regenerating
goldens. That hides the failure mode and cannot prove the gate fails on
`main`.

### D2 — Diagnose by seam with deterministic assertions, not timing

Add temporary, test-only instrumentation at the record, run, binding, and
readback boundaries, and prefer headless unit assertions where the seam is
CPU-observable:

- compare the recorded sequence with the expected sequence (no loss or
  reordering across a mesh record);
- compare `efx_render_runs` output with the equivalent 2D-only sequence
  (start/count/texture/blend must match, with the mesh record as a hard run
  break);
- assert 2D strip vertex ranges and emitted vertex counts against the record
  budget;
- assert the atlas handle/view resolves to the same texture before and after
  interleaved mesh playback and that no deferred release fires while a text
  record is pending;
- compare posed-vertex upload sizes and frame-buffer sizes for overlap.

Only when the CPU-side seams are proven clean do we treat it as a GPU-state or
backend-timing defect and instrument the pass/pipeline sequence. This keeps
"intermittent" from becoming guesswork.

*Alternative rejected:* adding retries or a frame delay to make the scene
pass. That is the consumer workaround the roadmap forbids.

### D3 — Fix the shared seam and keep batching invisible

The confirmed cause is the skinning pose evaluation, which runs while
recording a skinned mesh and is shared by every mesh pose. The correction
bounds the node -> joint map and rejects channel targets outside it; the 2D
run/playback path is left as is because it already keeps record order and
splits runs at mesh records. Regardless of the exact line, the fix must
preserve:

- record order as the playback order and painter's order inside equal keys;
- render-target segmentation as a hard run/pass boundary;
- value snapshots for camera, blend, texture region, and lights;
- one dynamic-buffer update per frame (the existing Metal/D3D11 constraint);
- instanced mesh coalescing and frustum culling for 3D-only sequences.

Any optimization that would change 2D output is out of scope; if a batching
rule is the cause, the rule is narrowed (for example, runs never span a
non-2D record), not the contract.

*Alternative rejected:* a script-visible flush or "draw UI last" rule. It
contradicts the immediate-mode contract and B1's acceptance criterion.

### D4 — Atlas lifetime stays inside the existing unmanaged-resource model

Fonts are native-backed classes with `destroy()` plus a GC-finalizer backstop
(ADR 0011/0012); the atlas is an engine-owned texture slot and recorded text
holds its handle (ADR 0019). No new script-visible resource or owner is
introduced. The fix must keep the atlas view valid until playback finishes and
must not let slot reuse or deferred release bind a different image to a pending
text record. If a lifetime bug is found, it is corrected in the shared texture
release path so every sampled resource (not just fonts) benefits.

*Alternative rejected:* keeping a second permanent copy of every font atlas.
It wastes GPU memory and leaves the underlying slot bug in place for other
textures.

### D5 — Gate with the scene, a fifth-run repeat check, and the full matrix

The ctest harness gains a repeated-run wrapper around the existing
`--capture-frame` path: capture the regression scene at least five times,
compare each capture to the committed golden with the ADR 0020 tolerance, and
fail with the offending run and artifact. The check is part of the standard
suite, so Linux, Windows, macOS, and Emscripten all exercise it. B2 keeps
ownership of strict byte-identical capture; B1's repeat check is scoped to
"no garbled text, no dropped frame, golden match" and must not be made green
by loosening tolerance.

*Alternative rejected:* one capture per target. It cannot catch the reported
intermittent behavior.

### D6 — The durable rule gets an ADR

The order-independence rule constrains future batching, instancing, culling,
and pass work, so it is recorded as
`docs/decisions/0080-2d-3d-playback-interleaving.md` and indexed. The spec
deltas are the normative behavior; the ADR records why consumer workarounds
and ordering constraints were rejected and what state isolation playback must
preserve.

## Risks / Trade-offs

- **Root cause is backend-specific** (Metal resource hazard or command
  ordering) and may not reproduce under llvmpipe → Mitigate by running the
  regression scene on the SSH verification server's web/native paths, then the
  four-target gate, and by instrumenting the pass sequence rather than relying
  only on image diffs.
- **B1 and B2 share a capture seam** → Keep B1's check scoped to text
  integrity and golden match; if a blank capture is the B1 symptom, fix the
  render/drop cause and let B2 own capture retry/byte determinism. Do not
  close B1 on a retry wrapper.
- **The scene is sensitive to batching thresholds** → Make the text batch
  large enough to cross the 2D run, vertex-buffer, and record-pool growth
  boundaries, and keep the scene deterministic (fixed frame, fixed font,
  fixed camera).
- **A batching fix could regress 3D-only performance** → Preserve run
  adjacency rules for 2D-only sequences and keep the existing mesh-run and
  instancing paths; add a 3D-only golden or unit assertion if the fix touches
  run construction.
- **New golden churns on backend upgrades** → Generate it once from the fixed
  build under the pinned ADR 0020 toolchains and do not regenerate on runner
  upgrades.

## Migration Plan

No data, format, or script migration. The engine fix ships in place; the
`efx-playground` consumer keeps its ordering and font warm-up workarounds until
the four-target gate is green, then removes them. Rollback is a revert of the
engine/test commit; the committed failure evidence and ADR remain the record of
why the gate exists.

## Verification log (apply)

- Local headless suite: 299/299 pass, including the new
  `skin_invalid_target` and `mesh_record_texture_identity` cases.
- SSH verification server, full native suite (llvmpipe + Xvfb): 462/462 pass;
  `golden_render_order_glyph` runs its five captures (10.9 s) and passes.
- SSH verification server, web goldens (SwiftShader): all pass, including
  `golden_web/render_order_glyph` runs 1/5 through 5/5 at 99.9189% pixel
  agreement with the committed native golden.
- Gallery smoke: pass with the scene in the generated catalog (75 goldens,
  106 samples).
- `python3 tools/verify_remote.py all fix-render-order-glyph-corruption`
  reports ALL PASSED on commit 991e882 (native 462/462, web goldens with
  the scene 5/5, gallery smoke).
- GitHub Actions gate run 49030115956 is green: Linux, Windows, macOS,
  Emscripten build+test, docs, web goldens, curated samples, and CLI units;
  the interleaved scene ran on every target.
- Unfixed evidence: before the pose-bound fix, the same scene exits 139
  (SIGSEGV) on five consecutive Linux runs; ASAN reports a heap-buffer-overflow
  read in `sample_clip` allocated by `build_joint_of_node`.

Archive note: with B1's four-target gate green, the `efx-playground`
ordering/avoidance/font-warm-up workarounds may be removed on the consumer
side (not in this repository). B2 (`fix-capture-frame-determinism`) remains the
other P0 blocker under ADR 0079.
