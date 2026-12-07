# Tasks

## 1. TypeScript sample source

- [x] 1.1 Create `gallery/samples/curated/typescript-showcase/` with `main.ts`, a typed `lib/orbit.ts`, a typed palette module, `data/scene.json`, `tsconfig.json`, and `efx-ref.d.ts` referencing the canonical `gallery/src/api/efx.d.ts`; verify the TypeScript program type-checks with `gallery/node_modules/.bin/tsc -p gallery/samples/curated/typescript-showcase --noEmit`.
- [x] 1.2 Implement the lit orbiting scene with interfaces, typed imports/exports, a JSON module, and named `update`/`render` exports; verify the sample compiles and the committed `main.js`/module `.js` files are emitted beside their sources.
- [x] 1.3 Add a short banner comment in `main.ts` noting that the shipped JavaScript is `tsc` output; verify the comment survives into the emitted `main.js`.

## 2. Build and check tooling

- [x] 2.1 Add `gallery/scripts/ts-samples.mjs` supporting `--write` (compile in place) and `--check` (compile to a temporary directory and byte-compare committed output), discovering samples by their `tsconfig.json`; verify both modes against the new sample, including a deliberate drift failure.
- [x] 2.2 Add `build:ts-samples` and `check:ts-samples` scripts to `gallery/package.json` and run `check:ts-samples` from `check`; verify `npm --prefix gallery run check:ts-samples` passes and `npm --prefix gallery run check` still passes.
- [x] 2.3 Extend `gallery/scripts/lib/samples.mjs` to exclude `.ts`/`.d.ts`, `tsconfig.json`, `.tsbuildinfo`, and source maps from sample packs; verify the derived `typescript-showcase` pack contains compiled JavaScript and JSON but no TypeScript authoring inputs.

## 3. Catalog and documentation

- [x] 3.1 Add the sample to `gallery/samples/curated/manifest.json` under Scripting, regenerate `gallery/src/samples/generated.json`, and verify the catalog entry's `source` is the compiled `main.js`.
- [x] 3.2 Update the README's TypeScript note with a pointer to the runnable sample; verify the path is correct and no generated API docs need regeneration.

## 4. Smoke and deployment checks

- [x] 4.1 Add `smoke_showcase_typescript` to `tests/CMakeLists.txt`; verify it passes under the native player (and covers the `--root` sample directory).
- [x] 4.2 Add an explicit TypeScript-showcase click to `tools/run_gallery_smoke.mjs` (like the AO and mesh-swarm cases); verify the built gallery smoke reports the sample runs with no console/page errors.
- [x] 4.3 Add `check:ts-samples` to the CI samples job and the Pages deploy workflow; verify both workflow files are syntactically valid and the check runs on a clean checkout.

## 5. Verification

- [x] 5.1 Run `openspec validate "add-typescript-gallery-sample" --type change --strict` and confirm the change validates.
- [x] 5.2 Run `npm --prefix gallery run check` and `npm --prefix gallery run build`; verify the catalog contains the sample and the sample pack excludes TypeScript inputs.
- [ ] 5.3 Commit and push the branch, run `python3 tools/verify_remote.py all add-typescript-gallery-sample`, fix failures, then dispatch `gh workflow run ci.yml --ref add-typescript-gallery-sample` and wait for all four targets to pass.
