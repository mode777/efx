# Spec Delta

## MODIFIED Requirements

### Requirement: Editable source with run control

The gallery SHALL display the selected sample's authored source (JavaScript or
TypeScript) in an in-browser code editor that the visitor can edit, SHALL
provide a control that executes the editor's current content as the sample —
compiling TypeScript to CommonJS first when the sample is TypeScript-authored —
and SHALL surface a sample's script error to the visitor without breaking the
gallery shell.

#### Scenario: Edits are executed on run

- **WHEN** the visitor edits the sample source and activates the run control
- **THEN** the application area runs the edited source

#### Scenario: Reset restores the original source

- **WHEN** the visitor activates the reset control
- **THEN** the editor returns the selected sample to its original source

#### Scenario: Script error is surfaced

- **WHEN** the running sample's script throws an error
- **THEN** the gallery reports the error to the visitor and the rest of the
  gallery remains usable

### Requirement: Samples use only the public API

Sample source SHALL use only the `efx` namespace and standard ES6 after any
TypeScript authoring source is compiled to JavaScript, with no browser or
Node.js dependencies, so a sample remains runnable by the player under the
same dependency restriction as any game script.

#### Scenario: Sample is portable to the player

- **WHEN** a catalog sample's compiled source is run by the player against the
  same resource-root contract
- **THEN** it runs without referencing any browser or Node.js API

## ADDED Requirements

### Requirement: TypeScript authoring in the gallery

The gallery catalog SHALL carry a TypeScript-authored sample's authored source
(`main.ts`, typed modules, and JSON modules) alongside its committed CommonJS
runtime source (`main.js`). When a TypeScript sample is selected, the code
editor SHALL display the authored TypeScript in TypeScript mode with the
canonical `gallery/src/api/efx.d.ts` type document available, and SHALL register
the sample's sibling TypeScript and JSON files as read-only editor models so
relative imports resolve for completion and diagnostics. Activating Run SHALL
compile the editor's current TypeScript content to CommonJS in the browser and
execute the result. The committed JavaScript and the sample's player asset pack
SHALL remain the runtime source for the player and SHALL NOT require a
compiler. If in-browser compilation is unavailable, Run SHALL report an error
through the sample error channel rather than executing TypeScript as
JavaScript. The gallery smoke run SHALL verify that the TypeScript sample opens
as TypeScript and that an edited TypeScript marker reaches the running sample.

#### Scenario: TypeScript sample opens as TypeScript

- **WHEN** the visitor selects the TypeScript showcase
- **THEN** the code editor shows `main.ts` in TypeScript mode, not the compiled
  `main.js`

#### Scenario: Edited TypeScript is compiled and runs

- **WHEN** the visitor edits the TypeScript source and activates Run
- **THEN** the edited TypeScript is compiled to CommonJS and the application
  area runs the compiled result

#### Scenario: Sibling files and API types are available

- **WHEN** the TypeScript editor resolves imports or checks `efx` calls
- **THEN** the sample's typed modules and JSON data are available as read-only
  models and the canonical API declaration provides `efx` types

#### Scenario: Player still runs committed JavaScript

- **WHEN** the sample directory or its derived pack is used as the player's
  resource root
- **THEN** the player runs the committed `main.js` and module JavaScript
  without a TypeScript compiler

#### Scenario: Compiler unavailable surfaces an error

- **WHEN** the in-browser TypeScript compiler is unavailable and the visitor
  activates Run for a TypeScript sample
- **THEN** the gallery reports an error through the sample error channel and
  does not evaluate the TypeScript source as JavaScript

#### Scenario: Smoke covers TypeScript authoring

- **WHEN** the gallery smoke run selects the TypeScript showcase and runs an
  edited TypeScript marker
- **THEN** the sample opens in TypeScript mode and the marker is observed in
  the running sample with no console or page errors
