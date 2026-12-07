# Proposal

## Why

Tier 1 gives 2D filled rectangles, circles, and polygons. It deliberately
leaves the other half of a basic-shape API missing: outlines, thick line
segments, and polylines. A HUD border, a radar ring, a selection polygon
outline, or a debug path still has to be assembled from separate quad
draws—which overlap at corners and produce visible seams when translucent.

This is **tier 2 of a three-change stack**:

1. `add-2d-shape-fills` — filled rectangles, circles, and polygons.
2. `add-2d-shape-strokes` — the modal line mode, line width, miter joins,
   caps, and multi-point `drawLine`.
3. `adopt-2d-shapes-in-samples` — migrate the existing curated samples.

Tier 2 builds directly on tier 1's flat-colored triangle batch and adds no
renderer machinery. It is the stroke-geometry layer: a generic miter
tessellator that treats rectangles, circles, polygons, and polylines as the
same kind of path.

## What Changes

- Extend the three tier-1 verbs with a shared mode:
  - `drawRect(x, y, width, height, { mode: 'line', ... })`
  - `drawCircle(x, y, radius, { mode: 'line', ... })`
  - `drawPolygon(points, { mode: 'line', ... })`
  - `mode` defaults to `'fill'`; tier-1 calls keep their exact behavior.
- Add a multi-point, open-path verb:
  - `drawLine(points, opts?)` records a polyline with joins at interior
    vertices and caps at the two ends. It accepts two or more points and does
    not close the path; `drawPolygon` with `mode: 'line'` is the closed form.
- Add stroke controls: `lineWidth` (default 1), `join` (`'miter'` default or
  `'bevel'`), `miterLimit` (default 4, standard miter-length / line-width
  ratio), and `cap` (`'butt'` default or `'square'`, `drawLine` only).
- Strokes are **centered on the path**. Miter joins are the default; a join
  whose miter ratio exceeds `miterLimit` falls back to a bevel. The
  tessellator also bevels the inner side of sharp/concave corners where the
  offset would otherwise overshoot, so a translucent stroke does not
  double-blend at joins.
- Implement one deterministic C stroke tessellator used by every line mode:
  rectangle and circle outlines are simply closed point lists; polygon
  outlines are the polygon points; `drawLine` is an open point list with caps.
  The miter/limit/inner-bevel rules follow NanoVG's proven approach
  (`nvg__calculateJoins` / `nvg__expandStroke`), implemented in-house rather
  than vendored. raylib/rshapes was checked and does not provide a general
  mitered polyline.
- Reuse tier 1's triangle record and existing 2D strip. No new shader,
  pipeline, vertex buffer architecture, resource, fixed limit, or dependency.
- Publish the additions in `gallery/src/api/efx.d.ts`, regenerate `docs/api/`,
  update the `docs/js-api.md` stroke guidance, and record the miter-stroker
  decision in a new ADR.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `2d-layer`: ADD a **2D shape strokes and polylines** requirement covering
  `mode`, `lineWidth`, `join`, `miterLimit`, `cap`, the centered-stroke rule,
  miter/bevel geometry, closed vs open paths, multi-point `drawLine`,
  degenerate no-ops, error behavior, and the shared camera/blend/display-list
  contract. The tier-1 fill requirements remain unchanged.
- `js-api`: MODIFY the **Graphics namespace API** membership to include
  `drawLine` alongside the tier-1 `drawRect` / `drawCircle` / `drawPolygon`
  entries. This delta is stacked on `add-2d-shape-fills`; apply tier 1 first.

## Impact

- **Code**: a new stroke tessellator in the shape geometry module (miter
  vectors, miter-limit bevel fallback, inner bevel, caps, closed/open path
  handling), the normalized wire functions for `mode` / `lineWidth` / `join` /
  `miterLimit` / `cap`, shared-prelude validators and install, the web bridge,
  `gallery/src/api/efx.d.ts`, the regenerated `docs/api/` reference, the
  generated `src/prelude/prelude.h`, and tests.
- **Script API**: `DrawShapeOptions` gains the stroke fields;
  `DrawLineOptions` is new; `drawLine` is a new `efx.graphics` member. New ADR
  `docs/decisions/0075-2d-strokes-use-a-miter-tessellator.md` (next free
  number at implementation time), indexed in `docs/decisions/README.md`.
  The ADR records why raylib is not the reference, why NanoVG's miter/inner-
  bevel rules are, and why this stays in-house.
- **Verification**: unit tests for miter geometry, miter-limit beveling,
  inner-bevel/no-overlap behavior, caps, closed vs open paths, winding, and
  the huge-width edge cases; portable validation and error-catalog cases; a
  translucent mitered-stroke golden. All four targets remain gated.
- **Out of scope (non-goals)**: round joins and round caps (additive later);
  anti-aliasing/SDF strokes; dashes; curves/Bezier paths; arcs/rings/pies;
  rounded rectangles; gradients; textured strokes; self-intersecting path
  boolean cleanup; changes to tier-1 fill geometry; migrating existing samples
  (tier 3); a new shader, pipeline, resource class, fixed bank, or dependency.
