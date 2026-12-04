# Tasks

## 1. Mesh run plan

- [x] 1.1 Add the internal `efx_mesh_run` type and the `efx_render_mesh_runs` declaration to `src/render/render.h`, following the existing quad/billboard run plans; verify with a headless configure/build (`cmake -B build -DEFX_HEADLESS=ON` then `cmake --build build -j4`) and confirm the new declaration compiles.
- [x] 1.2 Implement the mesh-run scan in `src/render/render_records.c`: group consecutive mesh records only when mesh, target, camera, lights, fog, resolved `surface_blend[]`/`surface_alpha[]`, `skinned`, and `depth_write` match; emit runs of two or more; stop at any non-mesh record. Verify with the headless build and `ctest --test-dir build -R render --output-on-failure`.
- [x] 1.3 Add `render_tests.c` cases for the positive run plan: transform-only and color-only differences still coalesce; a compatible run preserves record order; a run of one is not emitted. Register the cases and verify `ctest --test-dir build -R render --output-on-failure` lists and passes them.
- [x] 1.4 Add `render_tests.c` cases for every split and invariant: camera, light, fog, mesh, target, `depthWrite`, `skinned`, resolved blend, and resolved alpha changes split; an intervening quad/billboard/particle/target record splits; culled draws do not appear in a run; budget accounting is unchanged. Verify the focused render suite passes.

## 2. Instanced shader and playback

- [x] 2.1 Extend `shaders/mesh.glsl` with the `flat` tint varying used by both the existing mesh program and the new instanced program, and add `mesh_inst_vs` with per-instance `mvp`, `model`, and `tint` inputs plus cofactor-derived normals; add the `mesh_inst` program sharing `mesh_fs`. Regenerate `shaders/mesh.h` with the pinned sokol-shdc via `cmake -B build -DEFX_SHDC=<pinned-path> ... --target regen_shaders` and verify the generated header exposes the instanced shader and the headless build compiles it.
- [x] 2.2 Add the `pipe_mesh_instance` layout (`mvp[16]`, `model[16]`, `tint[4]`), instance scratch storage, a per-frame instance buffer, and the pre-pass in `src/platform/pipeline.c`: compute one MVP per record from the run's camera/aspect, grow the buffer to the exact run-record count, upload once before the first pass, and record per-run byte offsets. Verify the build and confirm a frame with no mesh runs performs no instance upload.
- [x] 2.3 Create the instanced mesh shader/pipeline variants in `pipeline.c` for the three blend modes × two depth-write states × two winding states, with buffer 0 as the existing mesh vertex layout and buffer 1 as the per-instance layout (`SG_VERTEXSTEP_PER_INSTANCE`, step rate 1). Verify the build and confirm the pipeline count and attributes stay within `SG_MAX_VERTEX_ATTRIBUTES` (14 used).
- [x] 2.4 Implement run playback: skip blend surfaces and push each record's blend surfaces to the existing transparent list; bind the instanced pipeline, the shared mesh/instance buffers at the run offset, the material maps, and the white/shadow views; upload the skinned posed buffer once per pose revision; apply the shared fragment uniforms with a white tint; draw `sg_draw(0, index_count, run.count)` per opaque/mask surface. Wire the run plan into `efx_pipeline_play`/`play_records` so run records are skipped after the run draw. Verify a display-capable capture of the new `mesh_instancing` scene exits 0 with no Sokol validation errors.
- [x] 2.5 Verify the routing fallbacks in a display-capable build: a mesh with an alpha-blend surface still defers and sorts per record, and a skinned mesh drawn repeatedly with different transforms uses one posed buffer and per-copy model matrices. Use the existing alpha-mode/skin golden scenes plus a temporary capture scene; confirm no validation errors and unchanged output within tolerance.

## 3. Golden equivalence scenes

- [x] 3.1 Create `tests/goldens/mesh_instancing/main.js` with a deterministic grid of at least 64 copies of one procedural cube mesh, per-copy transforms and tints, one unchanged camera/light/fog state, and a leading comment describing the scene. Verify the scene runs under `player --capture-frame 2` on the verification server and writes a PNG.
- [x] 3.2 Create `tests/goldens/mesh_instancing_reference/main.js` with the same visuals and a 1×1 fully transparent quad recorded between each mesh draw so the mesh run is forced back to per-record playback; add a comment explaining the reference role. Verify its capture on the verification server succeeds.
- [x] 3.3 Register `mesh_instancing` and `mesh_instancing_reference` in the `tests/CMakeLists.txt` golden scene list; verify a golden-enabled configure reports both tests (or defers them only until their `golden.png` exists) with `ctest -N`.
- [x] 3.4 Capture `tests/goldens/mesh_instancing/golden.png` on the verification server's llvmpipe path, copy that exact file into `tests/goldens/mesh_instancing_reference/golden.png`, and run both `golden_mesh_instancing` and `golden_mesh_instancing_reference`; both must pass against the shared image as the equivalence receipt.
- [x] 3.5 Run the full native golden suite on the verification server and confirm no existing scene drifts beyond the settled tolerance; investigate any drift before accepting or re-baselining a golden.
- [x] 3.6 Run the web golden suite for both new scenes and the existing scenes; confirm the browser capture matches the shared committed golden within tolerance and the cross-runtime comparison is clean.

## 4. Showcase sample

- [x] 4.1 Create `gallery/samples/curated/mesh-swarm/main.js`: at least 256 copies of one procedural cube mesh, drawn in one consecutive `drawMesh` loop with per-copy transforms and tints, an orbiting camera, and no camera/light/fog/blend/depth/Mesh changes inside the loop; no asset loads and no browser/Node dependencies. Verify it runs as a player resource root (`player gallery/samples/curated/mesh-swarm/`) and renders a dense animated swarm.
- [x] 4.2 Add the `mesh-swarm` entry to `gallery/samples/curated/manifest.json` with a title, category, and description that names the plain-`drawMesh` coalescing pattern; run `npm --prefix gallery run gen:catalog` and verify `gallery/src/samples/generated.json` contains the entry and its source.
- [x] 4.3 Extend `tools/run_gallery_smoke.mjs` to click the `Mesh Swarm` sample by title (like the explicit AO showcase check) so it is covered beyond the default sequential sample budget; verify the smoke prints `gallery smoke PASSED` with no console/page errors from the sample.
- [x] 4.4 Build the gallery (`npm --prefix gallery ci`, `EFX_WEB_BUILD=build-web npm --prefix gallery run prepare:player`, `npm --prefix gallery run build`) and verify `mesh-swarm` is present in the generated catalog and the built site serves it without an asset pack.

## 5. ADR and documentation

- [x] 5.1 Write `docs/decisions/0072-renderer-mesh-playback-instancing.md` per `docs/decisions/TEMPLATE.md`: context, the record-coalescing decision, per-instance MVP/model/tint and cofactor normals, the transparent per-record fallback, shared skinned pose, the 16-attribute limit/fallback, unchanged culling/budget/shadows, and the deferred public API/instanced shadows. Verify the file follows the template and states the rejected alternatives with reasons.
- [x] 5.2 Add the 0072 row to `docs/decisions/README.md`; verify the link targets the new file and the index remains ordered.
- [x] 5.3 Confirm no script-facing documentation changes are required: `gallery/src/api/efx.d.ts`, `docs/js-api.md`, and `docs/api/` must be unchanged because there is no new API. Verify with `git diff --name-only` and record the result in the change summary; update `AGENTS.md` only if a durable invariant is missing from its existing display-list bullet.

## 6. Verification and gate

- [x] 6.1 Run `npx openspec validate "add-mesh-instancing" --type change --strict` and fix any spec, design, or task validation issue until it passes.
- [x] 6.2 Run the headless configure/build/test locally: `cmake -B build -DEFX_HEADLESS=ON`, `cmake --build build -j4`, `ctest --test-dir build --output-on-failure`; confirm the render-run unit cases and the existing unit suites pass.
- [x] 6.3 Commit and push the branch, then run `python3 tools/verify_remote.py all <branch>`; confirm native ctest including the two new goldens and the full existing golden suite, web goldens, web compare, web harness, and gallery smoke all pass.
- [ ] 6.4 Dispatch the four-target gate with `gh workflow run ci.yml --ref <branch>`; iterate in order — Linux first, then Windows, then macOS — and fix failures until the full matrix is green. Do not dispatch before task 6.3 is green.
