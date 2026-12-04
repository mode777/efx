# Spec Delta

## ADDED Requirements

### Requirement: Instanced mesh showcase sample

The curated gallery catalog SHALL include an instanced-mesh showcase sample at
`gallery/samples/curated/mesh-swarm/`. The sample SHALL draw a visually dense
field of at least 256 copies of one procedural mesh with consecutive
`drawMesh` calls, varying per-copy transforms and tints while leaving the
camera, lights, fog, blend, depth, and Mesh state unchanged between those
calls, so the renderer's mesh playback coalescing is exercised. The sample
SHALL use only the public `efx` API and standard ES6, SHALL contain only
`main.js` (no asset pack or third-party assets), SHALL be listed in
`gallery/samples/curated/manifest.json` with a title and description, and
SHALL be covered by the gallery smoke run.

#### Scenario: Catalog contains the instanced mesh showcase

- **WHEN** the curated gallery catalog is read and the `mesh-swarm` entry is
  selected
- **THEN** the swarm scene runs in the application area and animates its
  copies

#### Scenario: Showcase uses per-copy transforms and tints

- **WHEN** the showcase renders a frame
- **THEN** its copies occupy different positions and orientations and show
  per-copy color variation, all from the same Mesh

#### Scenario: Showcase uses the coalescing-friendly draw pattern

- **WHEN** the showcase's render hook records its far-field copies
- **THEN** those copies are the same Mesh drawn in consecutive `drawMesh`
  calls with no camera, light, fog, blend, depth, or Mesh change between
  them

#### Scenario: Showcase is portable to the player

- **WHEN** the `mesh-swarm` directory is used as the player's resource root
- **THEN** its `main.js` runs using only the public `efx` API and standard
  ES6, with no asset loads and no browser or Node.js dependencies

#### Scenario: Showcase needs no asset pack

- **WHEN** the gallery runner selects `mesh-swarm` and its directory contains
  only `main.js`
- **THEN** the sample runs with no pack mounted and no resource-pack fetch

#### Scenario: Showcase is exercised by the gallery smoke

- **WHEN** the gallery smoke run executes
- **THEN** `mesh-swarm` is among the samples it drives, and the smoke fails on
  any console or page error from it
