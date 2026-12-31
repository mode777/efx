# Spec Delta

## ADDED Requirements

### Requirement: Palette animation showcase sample

The curated gallery catalog SHALL include a palette showcase sample at
`gallery/samples/curated/palette-showcase/` using only the public `efx` API
and standard ES6 with no browser or Node.js dependency. The sample SHALL run
from its directory as a player resource root, appear in the native player
smoke tests, and be covered by the gallery smoke run.

#### Scenario: Catalog contains the palette showcase

- **WHEN** the curated gallery catalog is read
- **THEN** it contains the `palette-showcase` entry and selecting it runs the
  sample in the application area

#### Scenario: Sample is portable and smoke-covered

- **WHEN** the sample directory is used as the player's resource root, or the
  native and gallery smoke runs execute
- **THEN** the sample runs using only the public API and standard ES6, loading
  its indexed PNG and font from its pack, and the smoke fails on any error from
  it

### Requirement: Showcase indexed PNG asset

The palette showcase SHALL ship a real indexed PNG file, `palette.png`,
decoded with `efx.graphics.loadIndexedImage` and uploaded with
`createTexture`. The PNG SHALL be 8-bit, non-interlaced, color type 3 with a
PLTE palette. A committed deterministic generator SHALL reproduce it
byte-for-byte, and its provenance and generation/check recipe SHALL be
recorded in `gallery/samples/curated/CREDITS.md`.

#### Scenario: Real indexed PNG asset decodes and regenerates

- **WHEN** the sample runs and the asset-generator check is executed
- **THEN** `palette.png` decodes through `loadIndexedImage` as an `indexed8`
  image with its palette, and the committed generator reproduces the committed
  PNG byte-for-byte

### Requirement: Showcase palette swaps and animation

The palette showcase SHALL configure palette rows with `setPalette` and draw
the same indexed texture through the PNG's embedded palette, at least four
alternate static palette rows, and a live animated palette row. Its update
hook SHALL modify the live row with `setPalette` while the sample runs so the
rendered colors cycle without rewriting indexed texels, and the frame SHALL
show both the live row and static rows.

#### Scenario: One texture renders through multiple palette rows

- **WHEN** the sample renders a frame
- **THEN** the same indexed texture is drawn with the embedded palette row,
  the live palette row, and at least four static alternate palette rows

#### Scenario: Palette row animates while the sample runs

- **WHEN** the sample's update/render cycle advances over time
- **THEN** `setPalette` updates the live palette row with interpolated colors
  and the rendered output using that row changes color without changing the
  indexed texture data
