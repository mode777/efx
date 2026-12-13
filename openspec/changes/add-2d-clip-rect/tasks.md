# Tasks

## 1. API contract and type document

- [x] 1.1 Add the `ClipRect` value interface (`x`, `y`, `w`, `h`, frame
  pixels, tagged with a `@group` such as `Values`) and the
  `EfxGraphics.setClipRect(rect: ClipRect | null): void` declaration with
  TSDoc under `gallery/src/api/efx.d.ts`; verify
  `npm --prefix gallery run check` type-checks the declaration and
  `npm --prefix gallery run docs:markdown` renders `setClipRect` and `ClipRect`
- [x] 1.2 Add positive and negative cases to
  `gallery/src/api/efx.type-test.ts` (valid rect, `null`, missing/extra fields,
  wrong field types) and verify `npm --prefix gallery run check` passes with
  the new errors expected

## 2. Validation and runtime bindings

- [x] 2.1 Add the shared-prelude `setClipRect` validator behind the private
  `natives` object in `src/prelude/prelude.js`: `null` clears; objects require
  exactly `x`/`y`/`w`/`h`; wrong/missing/unknown fields throw `TypeError`;
  non-finite values and negative `w`/`h` throw `RangeError`; `w`/`h` of 0 are
  accepted and copied; verify the portable validation script and the
  `gen_prelude.py --check` drift check pass after regenerating
  `src/prelude/prelude.h`
- [x] 2.2 Add the desktop marshal-only wire
  `efx_js_set_clip_rect_wire` in `src/api/api_2d.c` and register it on
  `build_prelude_natives` in `src/runtime/runtime.c`; verify a headless script
  call reaches the render state and returns no JS exception
- [x] 2.3 Add the web `natives.setClipRect` entry and
  `_efx_bridge_set_clip_rect` in `src/web/bridge_render2d.c`; verify the
  Emscripten build and the cross-runtime script comparison produce the same
  results and errors as desktop

## 3. Render state, records, and playback

- [x] 3.1 Add the frame-local clip state and `efx_render_set_clip_rect` to
  `src/render/render_records.c`, reset it in `efx_render_begin_frame`, and
  expose the declaration in `src/render/render.h`; verify unit tests cover set,
  replace, clear, copy, and per-frame reset
- [x] 3.2 Resolve the active rect to integer surface-pixel bounds in
  `efx_render_quad` and `efx_render_shape_triangles` using the documented
  `ceil(coord * scale - 0.5)` pixel-center rule, store the bounds in
  `efx_quad_record` and `efx_triangles_record`, and make empty clips skip
  playback; verify unit tests cover 1:1, fractional scaling, negative/outside
  rects, zero extents, and an explicit-frame or target-size change between
  records
- [x] 3.3 Add the resolved clip bounds to `efx_draw_run` and the
  `efx_render_runs` key so a clip change splits a run; verify a unit test shows
  same-texture/same-blend records with different clips form separate runs
- [x] 3.4 Apply each 2D run's scissor with
  `sg_apply_scissor_rect(..., true)` in `src/platform/pipeline.c`, mirroring the
  GL render-target y-flip (`surface_h - (y + h)` when `P.rt_flip`/`flip` is
  active and using the pass attachment's height), and restore the full-surface
  scissor before every mesh, billboard, particle, target, and post record;
  verify a golden scene that interleaves clipped 2D runs with 3D and scene
  draws shows no clipped 3D pixels and no missing or vertically mirrored 2D
  pixels

## 4. Unit and portable script tests

- [x] 4.1 Add render/unit coverage for the validation matrix (missing, unknown,
  wrong-typed, `NaN`/`Infinity`, negative extents, zero extents, `null`) and
  assert a failed call preserves the previous clip; verify the C unit test
  suite passes
- [x] 4.2 Add portable script cases for snapshot ordering, frame reset,
  camera pan/zoom/rotation independence, `null` clearing, replacement without
  intersection, caller-object mutation, and the 3D/billboard/particle/clear
  exclusions; verify desktop and web produce identical results
- [x] 4.3 Add the new error cases to `tests/scripts/s_error_catalog.js` and its
  expected output, then verify the desktop and web error-catalog tests pass
  with byte-identical output

## 5. Golden scene

- [x] 5.1 Add `tests/goldens/clip_rect/main.js` covering clipped quads, text,
  shapes, sprites, a render-target draw, a fractional frame-to-surface scale,
  a partially off-screen rect, and an interleaved unclipped 3D/billboard/particle
  draw; verify the scene runs with `--capture-frame` and the expected clipped
  and unclipped regions are visually correct
- [x] 5.2 Register `clip_rect` in the golden scene list in
  `tests/CMakeLists.txt`; verify `golden_clip_rect` is created when the golden
  image exists and is skipped cleanly before capture
- [x] 5.3 Capture and commit `tests/goldens/clip_rect/golden.png` on the
  verification server with the pinned headless Chrome/llvmpipe setup; verify
  `golden_clip_rect` passes on Linux against the committed image

## 6. Documentation, ADR, and generated references

- [x] 6.1 Update `docs/js-api.md` with the frame-space, single-slot, 2D-only
  clip rule and its relationship to `setBlendMode` and the future 3D viewport;
  verify the guidance matches the spec and the TSDoc
- [x] 6.2 Regenerate `docs/api/`, `llms.txt`, and `llms-full.txt` from the
  declaration with `npm --prefix gallery run docs:markdown`; verify
  `npm --prefix gallery run docs:check` reports no drift
- [x] 6.3 Write `docs/decisions/0082-2d-clip-rect.md` from
  `docs/decisions/TEMPLATE.md`, recording the frame-space/single-slot/2D-only
  decision and the rejected alternatives, and add it to
  `docs/decisions/README.md`; verify the ADR index links to an existing file

## 7. Verification and four-target gate

- [x] 7.1 Run
  `npx openspec validate "add-2d-clip-rect" --type change --strict` and verify
  all deltas validate, including the modified `feature-roadmap` wording
- [x] 7.2 Run the headless unit suite and the portable script suite locally
  with `cmake -B build -DEFX_HEADLESS=ON` and verify the non-golden tests pass
- [x] 7.3 Commit, push the branch, and run
  `python3 tools/verify_remote.py all <branch>`; verify the native and web
  golden-bearing jobs pass before dispatching the gate
- [ ] 7.4 Dispatch `gh workflow run ci.yml --ref <branch>` and iterate in order
  Linux → Windows → macOS until the full four-target gate is green; verify the
  `docs` job (`docs:check` plus `check:ts-samples`) also passes
