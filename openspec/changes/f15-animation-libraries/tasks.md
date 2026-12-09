# Tasks

## 1. Rig names and joint queries

- [ ] 1.1 Extend `efx_rig` with a joint-name array and copy each glTF joint node's `name` in `build_skeleton` (empty for unnamed, duplicates preserved, joint order); verify with a unit test on a fixture containing named, duplicate, and unnamed joints.
- [ ] 1.2 Refactor the skin evaluator to optionally return and retain each joint's world matrix for the last successful pose, with bind-pose reconstruction from the inverse bind matrices when never posed; verify a unit test compares `jointMatrix` to a CPU FK reference and `skinMatrix` to `W · IBM`.
- [ ] 1.3 Expose native rig query helpers (`joint_count`, `joint_names`, `joint_matrix`, `skin_matrix`) with first-name lookup, zero-based index validation, and fresh 16-float results; verify with unit tests for bind pose, posed values, duplicate names, empty names, and error codes.
- [ ] 1.4 Add `Mesh.jointCount`, `Mesh.jointNames`, `Mesh.jointMatrix`, and `Mesh.skinMatrix` to the shared prelude and both runtime bindings, returning fresh plain `Mat4` data and the documented `TypeError`/`RangeError`/`Error` taxonomy; verify API tests on desktop and web plus the cross-runtime error catalog.

## 2. glTF document

- [ ] 2.1 Refactor the glTF importer around a retained document (parsed `cgltf_data`, resource-root handle/path, decoded-image/texture caches) and add a resource-root generation check that invalidates live documents on a root swap; verify with unit tests for extraction after destroy, repeated extraction, and invalidation.
- [ ] 2.2 Implement `efx.graphics.loadGltf`, `GltfDocument.meshNames` / `animationNames`, and `createMeshData(opts?)` with the existing mesh selection, geometry, material, texture, skin, and embedded-clip semantics; verify with a fixture containing multiple meshes, unnamed entries, repeated extraction, and invalid selections.
- [ ] 2.3 Reimplement `loadMeshData` as the load-document → extract-mesh → destroy wrapper with unchanged content and no document leak; verify with the existing glTF import tests and a new no-leak/lifetime test.
- [ ] 2.4 Add the `GltfDocument` native-backed class to the desktop binding and the Emscripten bridge with matching create/destroy/extract/query behavior; verify with cross-runtime tests and the updated error catalog.

## 3. Animation libraries and mesh slots

- [ ] 3.1 Add the `AnimationLibrary` data model and glTF extraction: every animation becomes a clip, channels record the target node's name, unnamed targets are skipped, names/`clipN` and interpolation match mesh import; verify with unit tests for named/unnamed targets, empty libraries, duplicate clip names, and CUBICSPLINE approximation.
- [ ] 3.2 Implement `GltfDocument.createAnimationLibrary()` and `efx.graphics.loadAnimationLibrary(path)` with deep copies that outlive the document; verify extraction, document-destroy independence, missing-asset errors, and GC/destroy behavior with unit tests.
- [ ] 3.3 Add the mesh slot table with the default slot seeded from imported clips plus named slots, implement `setAnimationLibrary(lib, name?)` copy/rebind/replace and `removeAnimationLibrary(name?)`, and expose `animationLibraryNames`; verify add/replace/remove, default replacement, named preservation, unmatched-name dropping, empty slots, and library-destroy independence with unit tests.
- [ ] 3.4 Implement Godot-style pose addressing in the shared prelude: bare names and numbers for the default slot, `library/clip` split at the first slash, exact default-name precedence, and the documented error classes; resolve samples to flat internal clip indices before the existing pose wire; verify pose/blend/addressing/error tests on both runtimes.
- [ ] 3.5 Add the `AnimationLibrary` class and all new `Mesh` slot/query methods to the desktop binding and Emscripten bridge, including the pose resolution path; verify cross-runtime parity for success values, slot replacement, and byte-identical errors.

## 4. Documentation, ADR, and roadmap

- [ ] 4.1 Write `docs/decisions/0076-animation-libraries-and-bone-queries.md` per `TEMPLATE.md` (document/container model, copy-on-set named slots, Godot addressing, joint/skin queries, root-motion boundary, rejected attach-state/shared-handle alternatives) and index it as amending ADR 0017/0033; verify `docs/decisions/README.md` lists it and no old ADR is falsely superseded.
- [ ] 4.2 Update `docs/js-api.md`: resource classification, the `GltfDocument`/`AnimationLibrary` loaders, default/named slot rules, `'library/clip'` addressing, joint/skin matrix semantics, `loadMeshData` wrapper status, and the root-motion limitation/recipe.
- [ ] 4.3 Update `gallery/src/api/efx.d.ts` with the new classes, query properties, Mesh methods, and pose string forms; extend `gallery/src/api/efx.type-test.ts`; run `npm --prefix gallery run check` to verify it.
- [ ] 4.4 Regenerate `docs/api/` with `npm --prefix gallery run docs:markdown` and verify `npm --prefix gallery run docs:check` passes with no hand edits.
- [ ] 4.5 Update `AGENTS.md` for F15, the document/library/query pointers, and the new repo-map/verification facts; verify the roadmap spec's milestone text and AGENTS agree.
- [ ] 4.6 Add or update a gallery sample that loads a rigged character and a separate animation-library glb, sets the library on multiple geometry-different meshes, and draws one rigid bone attachment with `skinMatrix`; include CC0 credits and verify the sample builds/runs.

## 5. Tests and verification

- [ ] 5.1 Add headless `ctest` unit tests for document extraction/lifetime, library extraction/binding/addressing/replacement, rig queries, and the mesh slot lifecycle; verify `ctest` passes on a `-DEFX_HEADLESS=ON` build.
- [ ] 5.2 Add a golden scene proving two geometry-different meshes share one external library and a rigid attachment follows a posed joint; capture it on the verification server (llvmpipe per `docs/verification-server.md`) and verify the golden-image diff passes.
- [ ] 5.3 Run the web driver and `tools/run_web_compare.mjs` for a script exercising the new classes, slot replacement, addressing, and joint/skin queries; verify desktop/web output and error catalog parity.
- [ ] 5.4 Run `npx openspec validate "f15-animation-libraries" --type change --strict`, the gallery type check, docs check, and `python3 tools/gen_prelude.py --check` (after regenerating `src/prelude/prelude.h` if the prelude changed); verify all pass.
- [ ] 5.5 Commit and push the branch, then run `python3 tools/verify_remote.py all <branch>` on the SSH verification server; fix and re-run until both golden-bearing jobs are green.
- [ ] 5.6 Dispatch the GitHub Actions gate with `gh workflow run ci.yml --ref <branch>` and iterate Linux → Windows → macOS until the full four-target matrix is green.
- [ ] 5.7 Merge the branch into `main` with `git merge --no-ff` and a `Merge f15-animation-libraries: ...` message, push, verify the Pages sample deployment, then archive the change with the OpenSpec archive workflow.
