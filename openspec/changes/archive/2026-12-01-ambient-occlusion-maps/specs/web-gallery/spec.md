# Spec Delta

## ADDED Requirements

### Requirement: Ambient occlusion showcase sample

The curated gallery catalog SHALL include an ambient-occlusion showcase
sample at `gallery/samples/curated/ao-showcase/`, using the Polyfork
"Olympian Throne" GLB with baked AO. The asset SHALL be prepared as one glTF
mesh with six primitives — one per authored part — preserving each primitive's
material and baking the node translations into the geometry; the shared AO
texture SHALL be downscaled with the recipe recorded in
`gallery/samples/curated/CREDITS.md`. The asset's provenance and distribution
terms SHALL be recorded there; the source is Polyfork (polyfork.dev), and
binary distribution is permitted.

The sample SHALL set a non-black scene ambient fill and the engine's single
directional light, call `setShadows(true)`, draw a ground plane that receives
the model's directional shadow, and orbit the camera around the model so the
AO in crevices and the directional shadow are both visible. The sample SHALL
use only the public `efx` API and standard ES6, SHALL run as a resource root
under the player and gallery runner, SHALL appear in the curated manifest, and
SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the ambient-occlusion showcase

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the `ao-showcase` entry and selecting it runs the
  Olympian Throne scene in the application area

#### Scenario: AO is visible under directional light and shadows

- **WHEN** the ambient-occlusion showcase runs
- **THEN** the throne renders with a non-black ambient fill, its baked AO map
  darkens the ambient term in crevices, the directional light and
  `setShadows(true)` are active, and the ground plane receives the directional
  shadow

#### Scenario: Showcase is portable to the player

- **WHEN** the `ao-showcase` directory or its derived pack is used as the
  player's resource root
- **THEN** the sample loads the prepared GLB and runs using only the public API
  and standard ES6

#### Scenario: Showcase is exercised by the smoke

- **WHEN** the gallery smoke run executes
- **THEN** the `ao-showcase` sample is among the samples it drives, and the
  smoke fails on any console or page error from it
