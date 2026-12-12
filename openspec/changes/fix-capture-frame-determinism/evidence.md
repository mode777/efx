# B2 verification evidence

## Pre-fix failure (unfixed source, harness commit `6a96e69`)

The harness and the time-driven scene were added before any capture fix. The
pre-fix runs used `b2-prefix-evidence` at `6a96e69`.

### Linux / llvmpipe — `python3 tools/verify_remote.py native`

- `capture_determinism_text_basic` — passed (5/5 byte-identical, non-blank,
  golden match).
- `capture_determinism_skin_pose` — passed.
- `capture_determinism_particles` — passed.
- `capture_determinism_render_order_glyph` — passed.
- `capture_determinism_capture_dt` — **failed**: `run 2/5: capture differs
  from run 1`.
  - Artifacts on the server: `build/goldens/capture_dt-det-run1.png`,
    `build/goldens/capture_dt-det-run2.png`.
  - Cause: frame 6 received wall-clock `sapp_frame_duration()` values, so the
    accumulated `dt` (and the quad's position) differed between runs.

This proves the gate fails before the fix. The GL readback path already used
`glFinish`, so the reported Metal-specific blank/partial race is not expected
to reproduce on llvmpipe; the time-driven scene is the reproducible pre-fix
failure on this target.

### Emscripten / pinned headless Chrome — `python3 tools/verify_remote.py web`

- `golden_web/capture_dt run 2/5` — **failed**: capture differs from run 1.
  - Artifacts: `build-web-golden/goldens/capture_dt-run1.png`,
    `build-web-golden/goldens/capture_dt-run2.png`.
- `text_basic`, `skin_pose`, `particles`, and `render_order_glyph` repeated
  runs were non-blank and byte-identical.
- Note: the first pre-fix web run applied `--nonblank` to every scene and
  flagged the intentionally uniform goldens (`clear`, `light_reference`,
  `map_*`). The driver now applies the non-blank check only to the determinism
  scene set; the capture failure above is independent of that fix.

### Windows

`build+test (windows-latest)` job `150825878878` failed the same way:
`capture_determinism_capture_dt run 2/5: capture differs from run 1`.

### macOS

The four-target gate was dispatched on `b2-prefix-evidence` (`6a96e69`) as run
`49034453748` (build+test (macos-latest) job `150825878889`). Result:
**failed** — `capture_determinism_capture_dt run 2/5: capture differs from
run 1`, artifacts `build/goldens/capture_dt-det-run{1,2}.png`. The other four
determinism scenes passed in that sample; the Metal blank/partial race did not
reproduce in five runs, as expected for an intermittent race. The queue
ordering fix in task 2.1 is justified by the unordered-queue analysis and is
verified by the post-fix macOS gate (below).

## Post-fix verification

- `python3 tools/verify_remote.py native` — 468/468 ctest tests passed,
  including `golden_capture_dt` and all five `capture_determinism_*` tests.
- `python3 tools/verify_remote.py web` — all web goldens pass, including
  `capture_dt` 5/5 byte-identical, non-blank, golden-matching.
- `python3 tools/verify_remote.py all` — native, web/gallery, and gallery smoke
  all green.
- `capture_dt/golden.png` was captured at frame 6 on the llvmpipe verification
  server with
  `xvfb-run -a env LIBGL_ALWAYS_SOFTWARE=1 ./build/player --capture-frame 6
  --capture-output /tmp/capture_dt.png tests/goldens/capture_dt`.

## Post-fix gate

`gh workflow run ci.yml --ref fix-capture-frame-determinism` run `49035299506`
(all jobs success):

- `build+test (ubuntu-latest)` — green, including `golden_capture_dt` and all
  five `capture_determinism_*` tests.
- `build+test (windows-latest)` — green.
- `build+test (macos-latest)` — green (the Metal queue/readback path).
- `build+test (emscripten)` — green.
- `golden tests (emscripten / headless chrome)` — green, including
  `capture_dt` five byte-identical, non-blank, golden-matching runs.
- `docs (generated reference + agent views)` — green.
- `cli unit` on all three desktop targets and `cli e2e (linux)` — green.

## Consumer follow-up

The `efx-playground` retry wrapper around its capture calls can be removed now
that the four-target gate is green. That repository is not modified by this
change; the engine no longer accepts the wrapper as the resolution (ADR 0079).

