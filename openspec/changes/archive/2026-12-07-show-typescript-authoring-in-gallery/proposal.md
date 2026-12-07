# Proposal

## Why

The TypeScript showcase currently proves that committed `tsc` output runs, but
the gallery editor displays that compiled JavaScript, not the authored
TypeScript. Visitors cannot see the typed source or edit it, so the sample
does not demonstrate the authoring experience it exists to advertise.

## What Changes

- Make the gallery catalog carry both a sample's authored source and its
  runtime JavaScript when they differ: for `typescript-showcase` the editor
  receives `main.ts` plus its typed modules and JSON data, while the runner
  keeps the committed `main.js` output.
- Open TypeScript samples in Monaco's TypeScript mode with the existing
  `gallery/src/api/efx.d.ts` extra library and sibling file models, so
  completions and diagnostics work and relative imports resolve.
- On **Run**, compile the current TypeScript editor content to CommonJS with
  Monaco's already-loaded TypeScript worker and send that JavaScript to the
  existing runner iframe. JavaScript samples keep the current path.
- Keep the player contract unchanged: curated sample directories and packs
  still contain committed `.js`, never TypeScript, and no compiler is added to
  the player or a sample's runtime.
- Update the gallery smoke to prove that the TypeScript sample opens as
  TypeScript and that an edited TypeScript marker reaches the running sample.
- Keep build-time `tsc` type checking and drift checking as the source of
  truth for the committed sample.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `web-gallery`: MODIFY the **Editable source with run control** requirement so
  a TypeScript sample's authored source is what the editor shows and what Run
  compiles before execution. MODIFY the **Samples use only the public API**
  requirement to state that the restriction applies after TypeScript
  compilation. ADD a **TypeScript authoring in the gallery** requirement
  covering TypeScript mode, the `efx` type document, sibling models, in-browser
  compilation, the unchanged committed-JavaScript player contract, the
  compiler-unavailable error, and smoke coverage.

## Impact

- **Code**: `gallery/src/App.svelte`, `gallery/src/lib/Editor.svelte`,
  `gallery/src/lib/catalog.ts`, `gallery/scripts/gen-catalog.mjs`, and
  `tools/run_gallery_smoke.mjs`. No player, engine, API, prelude, shader, or
  build-system changes; no new npm dependency (Monaco already ships the
  TypeScript worker).
- **Docs**: no `docs/js-api.md` or `docs/api/` change — the script-facing API
  is unchanged. No ADR — this is a gallery presentation/execution change using
  the already-specified TypeScript/CommonJS interop.
- **Verification**: `npm --prefix gallery run check`,
  `npm --prefix gallery run build`, the gallery smoke run, the existing native
  `smoke_showcase_typescript` ctest, the remote verification harness, and the
  standard four-target gate.
- **Non-goals**: a multi-file editor with tabs or editable library modules;
  in-browser semantic type checking beyond Monaco's diagnostics; loading or
  transpiling TypeScript in the player, runner, or sample packs; changing the
  committed `tsc` build/drift workflow; adding decorators or other
  language features that do not map to the CommonJS runtime.
