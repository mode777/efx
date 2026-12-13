# Tasks

## 1. API contract and type document

- [x] 1.1 Add the `ViewportRect` value interface (`x`, `y`, `w`, `h`, frame
  pixels, tagged with a `@group` such as `Values`) and the
  `EfxGraphics.setViewport3D(rect: ViewportRect | null): void` declaration
  with TSDoc under `gallery/src/api/efx.d.ts`; verify
  `npm --prefix gallery run check` type-checks the declaration and
  `npm --prefix gallery run docs:markdown` renders `setViewport3D` and
  `ViewportRect`
- [x] 1.2 Add positive and negative cases to
  `gallery/src/api/efx.type-test.ts` (valid rect, `null`, missing/extra fields,
  wrong field types) and verify `npm --prefix gallery run check` passes with
  the new errors expected

## 2. Validation and runtime bindings

- [x] 2.1 Add the shared-prelude `setViewport3D` validator behind the private
  `natives` object in `src/prelude/prelude.js`: `null` restores the full
  surface; objects require exactly `x`/`y`/`w`/`h`; wrong/missing/unknown
  fields throw `TypeError`; non-finite values and negative `w`/`h` throw
  `RangeError`; `w`/`h` of 0 are accepted and copied; verify the portable
  validation script and `gen_prelude.py --check` pass after regenerating
  `src/prelude/prelude.h`
- [x] 2.2 Add the desktop marshal-only wire
  `efx_js_set_viewport3d_wire` in `src/api/api_3d.c` or `api_2d.c` and register
  it on `build_prelude_natives` in `src/runtime/runtime.c`; verify a headless
  script call reaches the render state and returns no JS exception
- [x] 2.3 Add the web `natives.setViewport3D` entry and
  `_efx_bridge_set_viewport_3d` in `src/web/bridge_render3d.c` or
  `bridge_render2d.c`; verify the Emscripten build and the cross-runtime script
  comparison produce the same results and errors as desktop

## 3. Render state, records, and playback

- [x] 3.1 Add the persistent 3D viewport state and
  `efx_render_set_viewport3d` to `src/render/render_records.c`, reset it in
  `efx_render_reset_state` (game swap) but not in `efx_render_begin_frame`, and
  expose the declaration in `src/render/render.h`; verify unit tests cover set,
  replace, clear, copy, persistence across frames, and game-swap reset
- [x] 3.2 Resolve the active frame-space rect to an integer surface viewport
  and its surface-derived aspect using the documented pixel-center rule, add
  the resolved `efx_viewport3d` to mesh, billboard, and particle records, and
  make empty viewports skip 3D playback; verify unit tests cover 1:1,
  fractional/non-uniform frame scaling, negative/outside rects, zero extents,
  and explicit frame or target-size changes between records
- [x] 3.3 Add the viewport to mesh and billboard run compatibility keys, apply
  each 3D run/record's viewport and scissor at playback, apply the recorded
  viewport per deferred transparent mesh, and restore the full viewport/scissor
  before every 2D run, non-3D record, target boundary, and post chain; verify
  unit tests show viewport changes split runs and a golden scene interleaving
  3D stages with 2D HUD shows no leakage
- [x] 3.4 Mirror the GL render-target y-flip in the viewport/scissor y
  (`surface_h - (y + h)`) using the active pass attachment's height; verify a
  golden scene with a viewport inside a RenderTarget renders upright and
  correctly cut on all targets

## 4. Projection, culling, screenRay, and shadows

- [x] 4.1 Make `view_projection` and record playback use the record's viewport
  aspect instead of the surface-only aspect, and make `drawMesh` frustum
  culling resolve and use the active viewport aspect at record time; verify
  unit tests cover a mesh culled by a narrow viewport but kept by the full
  surface
- [x] 4.2 Update `efx_render_screen_ray` to map frame coordinates through the
  live viewport's surface rect and surface-derived aspect (full surface when
  no viewport is set), and throw `Error` for an empty viewport; verify script
  tests show the viewport-center ray is the camera forward ray and off-center
  picking matches drawn geometry
- [x] 4.3 Make the directional shadow fit use the first lit mesh record's
  viewport aspect; verify a narrow/wide viewport still shadows the visible
  stage and the shadow pass itself ignores the screen viewport

## 5. Unit and portable script tests

- [x] 5.1 Add render/unit coverage for the validation matrix (missing, unknown,
  wrong-typed, `NaN`/`Infinity`, negative extents, zero extents, `null`),
  persistence, game-swap reset, record snapshots, mapped aspect, culling, and
  `screenRay`; verify the C unit test suite passes
- [x] 5.2 Add a portable `s_18_viewport.js` for set/replace/clear, sequential
  viewports, all 3D draw types versus 2D unaffected, render-target mapping,
  empty-viewport behavior, and `screenRay`; verify desktop and web produce
  identical results
- [x] 5.3 Add the new error cases to `tests/scripts/s_error_catalog.js` and its
  expected output, then verify the desktop and web error-catalog tests pass
  with byte-identical output

## 6. Golden scene

- [x] 6.1 Add `tests/goldens/viewport3d/main.js` with a 3D stage in a
  sub-rect (round sphere/cube proving the surface-derived aspect), a 2D HUD
  around it, a sequential second viewport, a viewport inside a RenderTarget,
  an empty/partially outside viewport, and 3D/2D interleaving; verify the
  scene runs with `--capture-frame` and the expected regions are visually
  correct
- [x] 6.2 Register `viewport3d` in the golden scene list in
  `tests/CMakeLists.txt`; verify `golden_viewport3d` is created when the
  golden image exists and is skipped cleanly before capture
- [x] 6.3 Capture and commit `tests/goldens/viewport3d/golden.png` on the
  verification server with the pinned headless Chrome/llvmpipe setup; verify
  `golden_viewport3d` passes on Linux against the committed image

## 7. Documentation, ADR, and generated references

- [x] 7.1 Update `docs/js-api.md` with the frame-space/surface-aspect,
  persistent, 3D-only viewport rule, its independence from `setClipRect`, the
  full-surface clear/shared-depth contract, and viewport-aware `screenRay`;
  verify the guidance matches the spec and the TSDoc
- [x] 7.2 Regenerate `docs/api/`, `llms.txt`, and `llms-full.txt` from the
  declaration with `npm --prefix gallery run docs:markdown`; verify
  `npm --prefix gallery run docs:check` reports no drift
- [x] 7.3 Write `docs/decisions/0083-3d-viewport.md` from
  `docs/decisions/TEMPLATE.md`, recording the frame-space/surface-aspect,
  persistent, full-surface-clear/shared-depth, and 2D-clip-separation
  decisions and the rejected alternatives, and add it to
  `docs/decisions/README.md`; verify the ADR index links to an existing file

## 8. Verification and four-target gate

- [x] 8.1 Run
  `npx openspec validate "add-3d-viewport-scissor" --type change --strict` and
  verify all deltas validate, including the modified `3d-core` and `js-api`
  requirements
- [x] 8.2 Run the headless unit suite and the portable script suite locally
  with `cmake -B build -DEFX_HEADLESS=ON` and verify the non-golden tests pass
- [ ] 8.3 Commit, push the branch, and run
  `python3 tools/verify_remote.py all <branch>`; verify the native and web
  golden-bearing jobs pass before dispatching the gate
- [ ] 8.4 Dispatch `gh workflow run ci.yml --ref <branch>` and iterate in order
  Linux → Windows → macOS until the full four-target gate is green; verify the
  `docs` job (`docs:check` plus `check:ts-samples`) also passes
