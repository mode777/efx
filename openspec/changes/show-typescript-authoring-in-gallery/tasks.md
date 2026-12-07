# Tasks

## 1. Catalog and sample metadata

- [x] 1.1 Extend `gallery/src/lib/catalog.ts` with `language`, `entry`, `runtime`, and read-only `files` metadata while keeping existing JavaScript/golden samples compatible; verify the gallery TypeScript check passes.
- [x] 1.2 Update `gallery/scripts/gen-catalog.mjs` to detect `main.ts`, emit the authored TypeScript as `source`, the committed `main.js` as `runtime`, and sibling `.ts`/`.json` files as `files`; verify the generated catalog entry shows `main.ts` and the compiled runtime.
- [x] 1.3 Confirm the TypeScript sample's asset pack still contains only committed `.js`/JSON and the player smoke path is unchanged; verify `sampleFiles('typescript-showcase')` excludes `.ts`/`tsconfig.json`.

## 2. TypeScript editor

- [x] 2.1 Update `gallery/src/lib/Editor.svelte` to accept `language` and `files`, configure Monaco TypeScript defaults with the canonical `efx.d.ts` and CommonJS/ES2020 options, and register sibling files as read-only models; verify a TypeScript sample opens as `main.ts` with resolving imports.
- [x] 2.2 Expose an in-browser transpile operation that uses Monaco's TypeScript worker `getEmitOutput` to convert the current editor model to CommonJS; verify it emits `exports.update`/`exports.render` for the TypeScript sample.
- [x] 2.3 Handle model switching and disposal when samples change, and make the compiler-unavailable fallback report a clear error instead of evaluating TypeScript as JavaScript; verify switching JS → TS → JS does not leak or attach a disposed model.

## 3. Gallery run wiring

- [x] 3.1 Update `gallery/src/App.svelte` to keep authored `source` and runtime JavaScript separate, show `main.ts`/`main.js` in the code header, and run the committed runtime on selection/Reset.
- [x] 3.2 Make Run await the TypeScript transpiler for TypeScript samples and send the emitted JavaScript to the existing `Frame`; verify a JS sample still runs its editor content directly.
- [x] 3.3 Surface transpiler errors through the existing gallery error channel without breaking the shell; verify the error text is visible and the sample frame remains usable.

## 4. Smoke coverage

- [x] 4.1 Extend `tools/run_gallery_smoke.mjs` to select the TypeScript showcase, assert the editor is showing `main.ts`/TypeScript, edit a TS marker, press Run, and observe the marker in the runner.
- [ ] 4.2 Verify the existing gallery smoke still passes for JavaScript samples, the editor/Reset path, keyboard input, and dropped archives.

## 5. Verification

- [x] 5.1 Run `npm --prefix gallery run check`, `npm --prefix gallery run build`, and `openspec validate "show-typescript-authoring-in-gallery" --type change --strict`; confirm all pass.
- [ ] 5.2 Build and run the gallery smoke locally or on the verification server; confirm the TypeScript editor and edited-marker checks pass with no console/page errors.
- [ ] 5.3 Commit and push the branch, run `python3 tools/verify_remote.py all show-typescript-authoring-in-gallery`, then dispatch the CI gate and wait for all four targets to pass.
