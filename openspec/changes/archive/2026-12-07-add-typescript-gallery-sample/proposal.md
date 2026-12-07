# Proposal

## Why

The product vision and README both promise that TypeScript is a supported
authoring language: `import`/`export` are compiled to CommonJS, which the
engine's module runtime already consumes. No curated sample proves that claim
end to end, so the first thing a TypeScript user looks for — a runnable,
typed example — is missing. Adding one also turns the existing interop
contract into a continuously verified path through the real player and the
gallery, rather than a fixture that only imitates `tsc` output.

## What Changes

- Add a curated gallery sample, `gallery/samples/curated/typescript-showcase/`,
  authored in TypeScript and compiled to CommonJS. The sample is a small lit
  3D scene split across typed modules plus a JSON module, demonstrating
  `import`/`export`, interfaces, a class, and typed engine calls.
- Commit the compiled `main.js` and module `.js` files next to their `.ts`
  sources so the sample directory remains a self-contained player resource
  root in a fresh checkout, with no Node toolchain required at runtime.
- Add a deterministic gallery build/check script that compiles the sample with
  the repo-pinned TypeScript, type-checks it against the canonical
  `gallery/src/api/efx.d.ts`, and fails when the committed JavaScript drifts
  from the TypeScript source. Wire it into the gallery check and the CI/Pages
  checks.
- Keep TypeScript authoring inputs (`.ts`, `.d.ts`, `tsconfig.json`, build
  metadata/maps) out of the sample's mountable pack and release archive; the
  shipped resource root contains only runtime files.
- Register the sample in the curated manifest, regenerate the gallery catalog,
  and cover it with a native player smoke test and the gallery smoke run.
- Update the README's TypeScript note to point at the runnable sample.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `web-gallery`: ADD a **TypeScript authoring sample** requirement covering
  the catalog entry, TypeScript-to-CommonJS compilation, committed runnable
  output, type checking against the API declaration, exclusion of authoring
  inputs from the shipped pack, player portability, and smoke coverage.

## Impact

- **Code**: a new curated sample directory (`main.ts`, typed library modules,
  a JSON module, `tsconfig.json`, an ambient-type reference, and committed
  compiled `.js`); `gallery/samples/curated/manifest.json`; regenerated
  `gallery/src/samples/generated.json`; a new `gallery/scripts/` compile/check
  helper; `gallery/package.json` scripts; `gallery/scripts/lib/samples.mjs`
  pack exclusions; `tests/CMakeLists.txt` player smoke; the gallery smoke
  driver; CI and Pages workflow check steps.
- **Docs**: `README.md` gains a pointer to the runnable TypeScript sample.
  No `docs/js-api.md` or `docs/api/` change — the script-facing API is
  unchanged. No ADR — the vision already declares TypeScript as an authoring
  language and `script-modules` already specifies the CommonJS interop; this
  change adds a sample and its build check, not a new architecture decision.
- **Verification**: `npm --prefix gallery run check`,
  `npm --prefix gallery run build`, the `smoke_showcase_typescript` ctest, the
  gallery smoke run, the remote verification harness, and the standard
  four-target gate.
- **Non-goals**: loading or transpiling `.ts` in the player or browser at
  runtime; bundling a TypeScript compiler into the gallery editor; changing
  the module format, resolver, or any engine/API behavior; converting
  existing samples to TypeScript; shipping `node_modules` or Node built-ins.
