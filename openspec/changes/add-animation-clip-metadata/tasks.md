# Tasks

## 1. API contract and type document

- [x] 1.1 Add the `AnimationClipInfo` value interface (`name`, `duration`,
  `trackCount`, tagged with a `@group` such as `Values`) and the read-only
  `EfxAnimationLibrary.clipInfo: AnimationClipInfo[]` declaration with TSDoc
  under `gallery/src/api/efx.d.ts`; verify `npm --prefix gallery run check`
  type-checks the declaration and `npm --prefix gallery run docs:markdown`
  renders `AnimationClipInfo` and `clipInfo`
- [x] 1.2 Add positive and negative cases to
  `gallery/src/api/efx.type-test.ts` (valid records, missing/extra fields,
  wrong field types, read-only property) and verify `npm --prefix gallery run
  check` passes with the new expected errors

## 2. Engine metadata and desktop binding

- [x] 2.1 Add the shared clip-metadata helper over `efx_animation_library`
  (declaration in `src/render/render.h`, implementation beside the existing
  clip helpers) returning the latest sample time across a clip's channels and
  `0` for no channels/keyframes; verify unit tests cover multiple end times,
  empty clips, and CUBICSPLINE-imported times
- [x] 2.2 Add the `clipInfo` getter to the `AnimationLibrary` prototype in
  `src/api/api_animation.c`, building a fresh array of fresh records in source
  order with `name`, `duration`, and `channel_count`; verify a headless script
  reads the values from `skin.gltf`, that the array length matches
  `clipNames`, and that a destroyed library throws `TypeError`

## 3. Web bridge and resource class

- [x] 3.1 Add per-clip duration and track-count accessors to
  `src/web/bridge_render3d.c` that call the same C helper and return `-1` for
  an invalid or destroyed library slot; verify the Emscripten build exports the
  new bridge symbols
- [x] 3.2 Add the `clipInfo` getter to `EfxAnimationLibrary` in
  `src/web/js/core.js`, assembling fresh records from the existing count/name
  accessors plus the new duration and track-count accessors; verify the web
  script test returns the same records as desktop

## 4. Unit and portable script tests

- [x] 4.1 Extend `tests/unit/resource_tests.c` with metadata assertions over
  the glTF fixtures: source-order names, duration from the latest surviving
  sample time, `trackCount` after unnamed-target channels are dropped, empty
  clip and empty library values, and independence from the destroyed
  document; verify the C unit suite passes
- [x] 4.2 Add `tests/scripts/s_f19.js` covering `clipInfo` shape and order,
  duration/track values for `move`/`turn`/`clip2`, fresh-snapshot mutation,
  empty-clip values, and the destroyed-library `TypeError`; register it for
  desktop and web in `tests/CMakeLists.txt` and verify both runtimes print the
  same success line
- [x] 4.3 Confirm no new error-catalog entries are needed beyond the existing
  destroyed-resource `TypeError`; verify the desktop and web error-catalog
  tests still pass unchanged

## 5. Documentation and generated reference

- [x] 5.1 Update `docs/js-api.md` — the resource table's `AnimationLibrary`
  row and the glTF/animation-library section — with `clipInfo`, the duration
  and surviving-track definitions, the fresh-snapshot rule, and the note that
  `trackCount` is library-scoped before bone-name binding; verify the guidance
  matches the spec and TSDoc
- [x] 5.2 Regenerate `docs/api/`, `llms.txt`, and `llms-full.txt` from the
  declaration with `npm --prefix gallery run docs:markdown`; verify
  `npm --prefix gallery run docs:check` reports no drift

## 6. Verification and four-target gate

- [x] 6.1 Run `npx openspec validate "add-animation-clip-metadata" --type
  change --strict` and verify all three deltas validate, including the
  modified `gltf-document` requirement and its reproduced scenarios
- [x] 6.2 Run the headless unit suite and the portable script suite locally
  with `cmake -B build -DEFX_HEADLESS=ON` and verify the non-golden tests and
  the new `s_f19` case pass
- [x] 6.3 Commit, push the branch, and run
  `python3 tools/verify_remote.py all <branch>`; verify the native and web
  golden-bearing jobs pass before dispatching the gate
- [x] 6.4 Dispatch `gh workflow run ci.yml --ref <branch>` and iterate in order
  Linux → Windows → macOS until the full four-target gate is green; verify the
  `docs` job (`docs:check` plus `check:ts-samples`) also passes
