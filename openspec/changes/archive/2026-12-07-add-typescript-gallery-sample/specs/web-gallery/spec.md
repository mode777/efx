# Spec Delta

## ADDED Requirements

### Requirement: TypeScript authoring sample

The curated gallery catalog SHALL include a TypeScript-authored sample at
`gallery/samples/curated/typescript-showcase/`. The authored source SHALL be
TypeScript that demonstrates `import`/`export` across multiple files and a JSON
module, and the shipped entry point SHALL be CommonJS JavaScript compiled from
that source. After compilation the sample SHALL use only the public `efx` API
and standard ES6, with no browser or Node.js dependency.

The sample directory SHALL remain a self-contained player resource root: the
compiled `main.js` and module JavaScript SHALL be committed and runnable
without a Node.js toolchain or a build step. The TypeScript authoring inputs
SHALL NOT be required at runtime and SHALL NOT be included in the sample's
derived asset pack. The sample SHALL type-check against the canonical
`gallery/src/api/efx.d.ts`, and its committed JavaScript SHALL be
reproducible from the TypeScript source by a committed deterministic build
check that fails on drift.

#### Scenario: Catalog contains the TypeScript sample

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the `typescript-showcase` entry and selecting it runs the
  sample in the application area

#### Scenario: Compiled CommonJS is what runs

- **WHEN** the sample's committed `main.js` and module files are inspected and
  run under the player's resource-root contract
- **THEN** they are CommonJS modules produced from the TypeScript source, and
  the sample runs without loading a `.ts` file or invoking a compiler

#### Scenario: Type check and drift check are enforced

- **WHEN** the gallery check runs with stale compiled output or a type error
- **THEN** it fails and identifies the sample and the mismatching output

#### Scenario: Authoring inputs are not shipped

- **WHEN** the gallery derives the sample's mountable asset pack
- **THEN** the pack contains the compiled JavaScript and runtime resources but
  no `.ts` source, declaration, `tsconfig.json`, or build metadata files

#### Scenario: Sample is portable and smoke-covered

- **WHEN** the sample directory is used as the player's resource root, or the
  gallery smoke run executes
- **THEN** the sample runs using only the public API and standard ES6, and the
  player smoke and gallery smoke fail on any error from it
