# Design

## Context

See `proposal.md` for motivation and the `web-gallery` delta for the required
behavior. The relevant constraints are already in place:

- The player and gallery runner execute JavaScript only; `.ts` is never parsed
  at runtime.
- `openspec/specs/script-modules` already requires the `__esModule` /
  `__importDefault` / `__importStar` / `__exportStar` interop emitted by
  TypeScript's `commonjs` transform.
- `gallery/package.json` already pins `typescript` (6.0.x) as a devDependency.
- A curated sample directory is the player's resource root, and the gallery
  reads its `main.js` verbatim and derives a pack from the directory.

## Goals / Non-Goals

**Goals:**

- A runnable curated sample whose authored source is TypeScript and whose
  shipped JavaScript is demonstrably produced by `tsc`.
- A fresh checkout can run the sample with the player and the gallery without
  installing Node or running a compiler.
- Type errors and stale compiled output are caught by a deterministic check
  before deployment.
- No change to the engine, module runtime, public API, or gallery runner.

**Non-Goals:**

- Runtime TypeScript parsing or in-browser transpilation.
- Converting existing samples to TypeScript.
- A general-purpose bundler for game assets.
- Shipping TypeScript authoring inputs in player/gallery asset packs.

## Decisions

### Compile ahead of time and commit the JavaScript

The sample keeps `main.ts` and its typed modules as the source of truth, and
commits the emitted `main.js` / module `.js` files beside them. The catalog
continues to read `main.js`; the player continues to run the directory as-is;
no build step is required to play the sample.

Alternative: compile during `gen-catalog` and do not commit JavaScript. This
would make the curated directory non-runnable from a fresh checkout and would
make the gallery build depend on a Node compiler for a sample that is otherwise
plain resources. It also conflicts with the "curated directory is the resource
root" contract.

### Use the canonical API declaration through a reference file

A one-line `efx-ref.d.ts` inside the sample uses a triple-slash reference to
`../../../src/api/efx.d.ts`. This gives the sample full, current typing for the
global `efx` object without copying the declaration or adding an import that
would emit `require("efx")`.

Alternative: copy `efx.d.ts` into the sample. Rejected because it duplicates a
living document and drifts immediately.

Alternative: import types from a package. Rejected because the runtime has no
`node_modules` or bare-specifier support, and the type document is
intentionally ambient.

### Deterministic check script in the gallery toolchain

Add `gallery/scripts/ts-samples.mjs` with two modes:

- `--write`: compile each sample found by a `tsconfig.json` in place.
- `--check`: compile each sample to a temporary output directory, compare the
  emitted files byte-for-byte with the committed ones, and fail with the
  changed file names. A compile error also fails.

The script invokes the repository-pinned `typescript` compiler through the
local `tsc` entry point. It does not use `git diff`, so it works in a clean CI
checkout and does not mutate the working tree in check mode.

Alternatives considered:

- `tsc` in place followed by `git diff --exit-code`: simple, but writes into
  the checkout and gives a less precise failure.
- A bespoke transpiler (esbuild/Sucrase): adds a dependency and does not
  type-check.
- Compiling in the browser editor: adds a multi-megabyte compiler to the
  gallery and changes the editor's execute-what-you-see contract.

### Sample shape: typed modules, not a language tour

Use a small lit 3D scene with an orbiting core and moons. It demonstrates the
things a TypeScript author actually does with EFX:

- `import` / `export` across `main.ts` and a typed `lib/orbit.ts`;
- an interface for the JSON scene shape and a typed helper that returns
  `Vec3`;
- a small class or typed palette helper;
- a JSON module loaded through `require` after compilation;
- named `update` / `render` exports, which the entry-module contract registers.

Avoid language-feature noise (decorators, namespaces, `import.meta`) that does
not apply to the runtime or would not survive the CommonJS transform.

### Exclude authoring inputs from packs

`sampleFiles()` in `gallery/scripts/lib/samples.mjs` skips TypeScript
authoring inputs (`.ts` / `.d.ts`, `tsconfig.json`, `.tsbuildinfo`, and source
maps) in addition to its existing editor-noise filter. This keeps the mountable
pack and release archive runtime-only. The files stay in the repository for
authoring and review.

### Smoke coverage at both layers

- A native ctest player case runs the compiled `main.js` against the sample
  directory, proving the emitted CommonJS works in the actual QuickJS runtime.
- The gallery smoke clicks the sample by title (like the AO and mesh-swarm
  cases), since its catalog position is beyond the sequential run budget and
  proves the web bridge path.

## Risks / Trade-offs

- **Compiler upgrades can change emitted bytes.** Mitigation: the TypeScript
  version is pinned by `gallery/package-lock.json`, and the drift check makes
  any output change an explicit regeneration step.
- **The gallery editor shows compiled JavaScript, not TypeScript.**
  Mitigation: the compiled entry carries a short banner comment pointing at
  `main.ts`; showing/editing TS in the browser is a separate feature.
- **A future sample may want to ship a `.ts` file as a text resource.**
  Mitigation: `.ts` is not a supported runtime resource here; the exclusion is
  documented by the pack helper and easy to revisit.
- **Node's TypeScript 6 deprecates `moduleResolution: "node10"`.** Mitigation:
  the sample config omits `moduleResolution` and relies on the `module:
  "CommonJS"` default; the compiler version is pinned.
- **CI time grows slightly.** Mitigation: the check compiles two small files
  and runs in an existing samples job.

## Migration Plan

No runtime migration. Merge the sample and tooling checks, then let the normal
gallery deployment publish it. Rollback is removing the sample directory, its
manifest entry, and the check wiring; the engine and runtime are untouched.

## Open Questions

None.
