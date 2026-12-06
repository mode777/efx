# Tasks

## 1. Material data and marshalling

- [x] 1.1 `src/render/render.h` / `src/render/render_records.c`: add
  `toon_threshold`, `toon_softness`, and `toon_enabled` to `efx_material`;
  default them to `0.5`, `0.05`, and `0` in `DEFAULT_MATERIAL`; update the
  material-wire comment. Verify: `rg` shows the fields and defaults, and a
  headless build compiles.
- [x] 1.2 `src/prelude/prelude.js`: extend `__efxMaterialWire` to a 28-float
  block (`24` threshold, `25` softness, `26` enabled, `27` reserved), add the
  nested `toon` known-field check, defaults, `null`/absent off handling, and
  `TypeError`/`RangeError` messages matching the spec. Verify: the new
  validation cases pass and `python3 tools/gen_prelude.py --check` is
  regenerated later in 4.3.
- [x] 1.3 `src/web/js/core.js`: mirror the `toon` validation, 28-float block,
  defaults, and exact error messages in `__efxMaterial`. Verify: desktop/web
  error-catalog cases in 3.3 are byte-identical.
- [x] 1.4 `src/api/api.c` (`efx_api_read_material`): accept `toon` in the
  known-field list, parse the nested record, validate `threshold`/`softness`,
  and set the new material fields. Verify: `tests/unit/api_tests.c` cases for
  defaults, types, ranges, unknown fields, and snapshot pass.
- [x] 1.5 `src/api/api_3d.c`, `src/web/bridge_render3d.c`, and
  `src/web/js/audio.js`: update `wire_mat_from_block`, `bridge_mat_from_wire`,
  the material block length checks, the desktop heightfield `nb` check (fix
  the stale `21u`), and the `createMeshData`/heightfield strides from 24 to
  28 floats. Verify: `rg` finds no remaining 24-float material stride and a
  headless/Emscripten build compiles.
- [x] 1.6 `src/platform/pipeline.c`: fill a new `toon_params` uniform (`x =
  threshold`, `y = softness`, `z = enabled`, `w = 0`) from the bound material
  in `mesh_surface_material`. Verify: the uniform block matches the
  regenerated `shaders/mesh.h` and the mesh pipeline builds.

## 2. Shader and CPU reference

- [x] 2.1 `shaders/mesh.glsl`: add `toon_params`, a `efx_toon_ramp(x)` helper
  with the `x <= 0`, `e1 > e0`, and hard-step branches, and apply it to
  `ndl` inside `efx_light_term` before the diffuse term. Regenerate
  `shaders/mesh.h` with the pinned sokol-shdc target. Verify: native and
  Emscripten builds compile and the disabled path leaves the existing Phong
  arithmetic unchanged.
- [x] 2.2 `src/render/render_mesh.c`: add the same `toon_ramp` helper and apply
  it in `lighting_term`; keep the existing `efx_lighting_shade` signature.
  Verify: the new CPU-reference cases in 3.1 pass, and all existing lighting
  tests pass unchanged with `toon` off.

## 3. Tests and goldens

- [x] 3.1 `tests/unit/render_tests.c`: add CPU-reference cases for off
  identity, hard step, soft band (`0.4/0.5/0.6 → 0/0.5/1`), the `x = 0`
  back-light case, per-light application, shadow-after-ramp, unlit precedence,
  and unchanged ambient/emissive/specular. Verify: `ctest -R render_tests`
  passes.
- [x] 3.2 `tests/unit/api_tests.c`: add material cases for `toon` defaults,
  `null`/absent off, `{}` defaults, wrong types, out-of-range values, unknown
  nested fields, snapshot semantics, and `unlit` + `toon`. Verify:
  `ctest -R api_tests` passes.
- [ ] 3.3 `tests/scripts/s_error_catalog.js`: add desktop/web cases for the
  `toon` validation errors and assert identical classes and messages. Verify:
  the error-catalog comparison passes on both runtimes.
- [x] 3.4 `gallery/src/api/efx.type-test.ts`: add valid `toon` forms and
  invalid forms guarded with `@ts-expect-error`. Verify:
  `npm --prefix gallery run check` passes.
- [ ] 3.5 Add `tests/goldens/toon_shading/` with a static camera, procedural
  primitives, one directional light, a non-black ambient, and black specular:
  a soft-band sphere, a hard-step sphere, and a Phong control. Capture
  `golden.png` on the verification server with the documented llvmpipe recipe,
  then verify `ctest -R '^golden_toon_shading$'` passes and the existing
  goldens remain unchanged.
- [ ] 3.6 Verify the new scene through the web golden path
  (`python3 tools/verify_remote.py all <branch>` or the pinned Chrome golden
  runner) and confirm the soft band stays within the 2/255, 99.5% tolerance.
  If the hard-step surface is unstable on a backend, keep the soft band as the
  committed gate and cover the hard step in the CPU/unit tests.

## 4. Docs, ADR, and generated artifacts

- [x] 4.1 `gallery/src/api/efx.d.ts`: add the `ToonShading` value record and
  `Material.toon`, with TSDoc for defaults, ranges, `softness: 0`, per-light
  application, the ambient/diffuse tones, unchanged specular, and unlit
  precedence. Verify: the declaration matches the spec and the type test
  compiles.
- [x] 4.2 `docs/js-api.md`: add the toon diffuse-ramp guidance under material
  appearance flags, including the formula, defaults, the two existing tones,
  black specular for a pure two-tone look, and the no-outlines scope. Verify:
  the guidelines and declaration describe the same behavior and errors.
- [x] 4.3 Regenerate the committed reference with
  `npm --prefix gallery run docs:markdown`, run `npm --prefix gallery run
  docs:check`, regenerate `src/prelude/prelude.h` with
  `python3 tools/gen_prelude.py`, and run
  `python3 tools/gen_prelude.py --check`. Verify: both drift checks pass.
- [x] 4.4 Write `docs/decisions/0073-toon-diffuse-ramp.md` per
  `docs/decisions/TEMPLATE.md`: per-material `threshold`/`softness`, the
  per-light transfer, `T(0) = 0`, no new sampler/pipeline/record state, and
  rejected global-toggle/shading-enum/ramp-texture/outline alternatives. Add
  the row to `docs/decisions/README.md`. Verify: the ADR exists, is indexed,
  and `npx openspec validate "add-toon-shading" --type change --strict`
  passes.
- [x] 4.5 Audit `AGENTS.md`, `docs/js-api.md`, and the `render.h` material
  comment for stale wire counts or invariants; update the code/guideline
  pointer rather than adding per-change history to `AGENTS.md`. Verify: no
  stale 24-float material references remain outside the archive.

## 5. Verification gate

- [x] 5.1 Local headless suite: configure `cmake -B build
  -DEFX_HEADLESS=ON`, build `-j4`, and run
  `ctest --test-dir build -E golden`; confirm zero failures and the new
  unit/API cases pass.
- [ ] 5.2 Server pre-filter (per `AGENTS.md`): commit the change to a branch,
  push, and run `python3 tools/verify_remote.py all <branch>`; confirm native
  ctest including the new golden, the Emscripten golden suite, the gallery
  smoke, and the cross-runtime compare are green. Fix and re-verify until
  green; do not dispatch CI before this passes.
- [ ] 5.3 Four-target gate: dispatch `gh workflow run ci.yml --ref <branch>`
  after 5.2 is green, and confirm Linux, Windows, macOS, and the web/golden
  jobs pass with archives published.
- [ ] 5.4 Merge on green with `git merge --no-ff` and a
  `Merge add-toon-shading: <summary> (ADR 0073)` message, push `main`, then
  archive the change with `npx openspec archive "add-toon-shading"` and push
  the archive commit. Verify: the change moves under
  `openspec/changes/archive/` and the main `lighting` spec contains the new
  requirements.
