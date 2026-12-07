# 0075 — 2D strokes use one in-house miter tessellator

Status: Accepted (2026-12, change `add-2d-shape-strokes`)

Supports: `vision.md` — raylib-like immediate mode, PS2-era graphics; ADR 0015
(fixed-function consumer contract); ADR 0019 (display-list record semantics);
ADR 0049 (shared option validation); ADR 0074 (2D shape fills on the quad
strip). Full process record: `openspec/changes/add-2d-shape-strokes/`.

## Context

Tier 1 added filled rectangles, circles, and simple polygons. Basic HUD work
still needs the other half: borders, rings, selection outlines, and debug
paths. Drawing those from separate quads overlaps at every corner and visibly
double-blends translucent strokes. The renderer already has a frame-transient
flat-colored triangle batch (ADR 0074), so tier 2 only needs a path stroker and
script-visible stroke options — not new renderer machinery.

Reference behavior was surveyed before choosing an implementation:

- **raylib/rshapes has no general mitered polyline.** `DrawLineEx` is one quad
  with butt ends; `DrawPolyLinesEx` only strokes regular polygons via an
  apothem; `DrawRectangleLinesEx` is four inside rectangles. There is no join
  enum, miter limit, or arbitrary polyline.
- **NanoVG has the needed model.** `nvg__calculateJoins` computes the average
  adjacent normal, miter ratio, miter-limit bevel fallback, and an inner bevel
  when an offset would overshoot a short segment; `nvg__expandStroke` emits
  paired outer/inner cross-sections, joins, and caps.

## Decision

- **One modal vocabulary.** `drawRect`, `drawCircle`, and `drawPolygon` take
  `mode: 'fill' | 'line'` (default `'fill'`); `drawLine(points, opts?)` is the
  open-path verb and takes no `mode`. Closed outlines use `drawPolygon` with
  `mode: 'line'`; `drawLine` never closes the path. Fill behavior is unchanged.
- **Strokes are centered on the path.** The band is the set of points within
  `lineWidth / 2` of the path. This is the one rule that generalizes to open
  and closed paths and to miter joins; inside/outside offsets need polygon
  offsetting and break down at concave vertices.
- **One tessellator for every line mode.** Each line-mode draw builds a point
  list and calls the same stroker: rectangle corners, circle rim points,
  polygon points (all closed), or `drawLine` points (open). There are no
  shape-specific border functions, so join and cap semantics cannot diverge.
- **NanoVG-style miter math, implemented in-house.** For adjacent unit left
  normals `n0`, `n1`, half-width `w`, and `dm = (n0 + n1) / 2`:
  miter point `P + dm * w / |dm|²`, miter ratio `1 / |dm|`. A ratio above
  `miterLimit` bevels; short/concave inner offsets bevel via the same
  segment-length rule. Emitted geometry is a strip of paired outer/inner
  cross-sections converted to triangles, so translucent joins blend once.
  The model follows NanoVG's published algorithm (zlib-licensed) as a
  behavioral and mathematical reference; no NanoVG code is linked, vendored,
  or copied wholesale.
- **Defaults and enums stay small.** `lineWidth` defaults to 1;
  `join` is `'miter'` (default) or `'bevel'`; `miterLimit` defaults to 4 (the
  SVG default, sharper than NanoVG/Canvas's 10) and must be finite and ≥ 1;
  `cap` is `'butt'` (default) or `'square'`, `drawLine` only. Round joins/caps
  are additive later.
- **Width is local before the shape transform.** `rotation`, `scale`, and
  `origin` transform the whole stroke, so `scale: 2` doubles the stroke width.
  `drawLine` has no shape transform; its points and width are frame-space.
- **Over-wide rect/circle strokes fill their outer extent.** A rect stroke at
  least the smaller side wide fills `width + lineWidth` by
  `height + lineWidth`; a circle stroke at least twice its radius wide fills
  radius `radius + lineWidth / 2`. This avoids an impossible negative inner
  offset; polygons remain best-effort for over-wide concave paths.
- **No new resources or renderer paths.** Every stroke is one tier-1 triangle
  batch on the existing quad strip. There is no stroke cache, resource,
  class, `destroy()`, pipeline, shader, fixed bank, or dependency, and the
  geometry counts toward the existing display-list budget.
- **Validation stays shared.** The option bag, `drawLine` point-list checks,
  and the canonical error classes/messages live once in the shared prelude
  (ADR 0049); desktop quickjs and the Emscripten bridge marshal normalized
  values into the same C functions. Paths cap at 4096 points; consecutive
  duplicates are skipped; fewer than two distinct open points or a zero-area
  closed path records nothing.

## Consequences

- A stroke can batch with adjacent white-textured quads and shapes because it
  is the same triangle record; text or a real texture still breaks the run.
- Camera, blend, render-target, and display-list-order semantics are inherited
  unchanged and remain snapshotted at record time.
- Simple non-self-intersecting paths are the contract. Self-intersecting
  input, boolean cleanup, dashes, curves, arcs, rounded rectangles, gradients,
  textured strokes, and anti-aliasing are explicitly unsupported. Render
  scale or post supersampling remains the quality path for aliased edges.
- Round joins and caps can be added as enum values without changing existing
  calls; an SDF/AA stroke path would be a separate quality feature.
- The stroker is regenerated per call. A future cached shape resource would be
  an additive optimization, not a change to the record contract.

## Rejected alternatives

- **Vendor NanoVG.** It brings fonts, images, GL backends, and a large state
  machine for one tessellator. The relevant join/cap logic is small; in-house
  code with direct tests is lighter and avoids a new dependency evaluation.
- **Copy raylib/rshapes.** It has no miter limit, join enum, or arbitrary
  mitered polyline, so it cannot express the requested behavior.
- **SDF strokes.** Requires a new shader and does not generalize to arbitrary
  closed polygons; kept as a future anti-aliasing path.
- **Quad-per-segment plus corner discs.** Overlaps at every join, double-blends
  translucent strokes, and still needs a cap/join story.
- **Separate outline verbs (`drawRectOutline`, …).** More API members and
  either a missing polygon outline or a second stroke code path.
- **A `closed` flag on `drawLine`.** Duplicates `drawPolygon`'s shape
  semantics and makes the verb ambiguous.
- **Inside strokes (raylib's rectangle behavior).** Simple for rectangles but
  not uniform for circles/polygons and not what a centered miter join
  naturally produces.
