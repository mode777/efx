# Spec Delta

## ADDED Requirements

### Requirement: Existing samples use the 2D shape API

Every curated sample that draws a standalone solid 2D rectangle, circle,
polygon, or line SHALL use `drawRect`, `drawCircle`, `drawPolygon`, or
`drawLine` instead of a sample-local solid-shape helper or a raw `drawQuad`
with the white texture. Textured, gradient, glow, full-screen, particle, and
effect draws SHALL remain unchanged. Migrated samples SHALL preserve gameplay,
controls, assets, public-API-only compliance, and smoke coverage.

#### Scenario: Solid rectangle helpers are replaced

- **WHEN** a curated sample contains a local helper that only wraps
  `drawQuad(whiteTexture, ...)` to draw a solid rectangle
- **THEN** the sample calls `drawRect` directly and the helper is removed

#### Scenario: Discs and rings use circles

- **WHEN** a sample draws a disc or ring by stacking rectangles or composing
  multiple fills
- **THEN** it uses `drawCircle`, or `drawCircle` with `mode: 'line'` for an
  outline, and the stacked-rectangle helper is removed

#### Scenario: Outlines and polylines use line mode

- **WHEN** a sample assembles a stroke, outline, or multi-point path from
  separate solid quads
- **THEN** it uses `drawPolygon` with `mode: 'line'` for a closed path or
  `drawLine` for an open path, with the documented width/join/cap options

#### Scenario: Textured and effect draws stay quads

- **WHEN** a sample draw uses a real texture, gradient, glow, post-effect, or
  full-screen fade
- **THEN** it remains on `drawQuad` or its existing effect path and is not
  converted to a solid shape verb

#### Scenario: Migrated samples still run

- **WHEN** the gallery is built and the affected samples are exercised by their
  player smoke cases or the gallery smoke run
- **THEN** each sample loads and runs without console/page errors and keeps its
  original gameplay, controls, and public-API-only constraint

#### Scenario: Catalog matches the migrated sources

- **WHEN** the curated sample sources are migrated and the catalog is
  regenerated
- **THEN** `gallery/src/samples/generated.json` embeds the new sources, the
  sample set and assets are unchanged, and the gallery build/type check passes
