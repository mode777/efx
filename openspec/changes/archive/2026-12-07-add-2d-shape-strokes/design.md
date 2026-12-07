# Design

## Context

See `proposal.md` for motivation and `add-2d-shape-fills/design.md` for the
tier-1 triangle-batch design. Tier 2 has no renderer work: the triangle record,
frame vertex pool, run merge, camera snapshot, and display-list budget already
exist. The new work is the path stroker and the script-visible line options.

The relevant reference behavior:

- **raylib/rshapes has no general mitered polyline.** `DrawLineEx` is one quad
  with butt ends; `DrawPolyLinesEx` only strokes regular polygons via an
  apothem-derived inner/outer radius; `DrawRectangleLinesEx` is four inside
  rectangles. There is no `miterLimit`, join enum, or arbitrary polyline.
- **NanoVG has the needed model.** `nvg__calculateJoins` computes the average
  adjacent normal, the miter ratio, a miter-limit bevel fallback, and an inner
  bevel when an offset would overshoot a short segment. `nvg__expandStroke`
  emits paired outer/inner cross-sections, joins, and caps. It supports
  `MITER | BEVEL | ROUND` joins and `BUTT | SQUARE | ROUND` caps.

## Goals / Non-Goals

**Goals:**

- Make `mode: 'line'` uniform across rectangles, circles, and polygons.
- Make `drawLine` a real open polyline with multiple points, width, joins, and
  caps.
- Produce non-overlapping stroke geometry for simple paths so translucent
  strokes blend once at joins.
- Keep the tier-1 fill path bit-identical when `mode` is omitted.

**Non-Goals:**

- Round joins/caps, dashes, curves, arcs, rings, pies, rounded rectangles,
  gradients, textured strokes, anti-aliasing, or self-intersection boolean
  cleanup.
- A new shader, pipeline, resource, fixed bank, or third-party dependency.

## Decisions

### D1 — One `mode` field, not outline verbs

`drawRect`, `drawCircle`, and `drawPolygon` take `mode?: 'fill' | 'line'`,
default `'fill'`. `drawLine` is always stroked and takes no `mode`.

Why:

- One vocabulary per shape; no `drawRectOutline`/`drawCircleOutline`/
  `drawPolygonOutline` family.
- Adding `mode` is additive: every tier-1 call keeps its behavior.
- The implementation is naturally uniform: every line-mode shape is a closed
  point list, and `drawLine` is an open one.

Rejected alternative: **separate outline verbs** (raylib's `*Lines` shape).
More members, and either a missing polygon outline or a second stroke code
path.

### D2 — Strokes are centered on the path

The stroke band is the set of points within `lineWidth/2` of the path. A
rectangle outline therefore extends `lineWidth/2` outside its bounds; a circle
outline is an annulus around the radius; a polygon outline straddles its edges.

Why: centering is the one rule that generalizes to open and closed paths and
to miter joins. Inside/outside offsets need a polygon offsetting algorithm and
break down at concave vertices.

Rejected alternative: **inside strokes** (raylib's rectangle behavior).
Simple for rectangles, but not uniform for circles/polygons and not what a
centered miter join naturally produces.

### D3 — One generic stroker for all line modes

Every line-mode draw builds a point list and calls one stroker:

- rectangle: its four corners, closed;
- circle: its tessellated rim points, closed;
- polygon: its points, closed;
- `drawLine`: its points, open.

The stroker emits triangles into the tier-1 triangle batch. There are no
special-case rectangle/circle border functions.

Why:

- One join/limit/cap implementation, so the semantics cannot diverge by shape.
- A circle outline is just a many-segment polygon; a rectangle is a four-point
  one.
- The same code can later serve `drawPolyline`, arcs, or rounded rectangles.

Rejected alternative: **quad-per-segment plus circles at corners.** Overlaps
at every corner, double-blends translucent strokes, and still needs a cap/join
story.

### D4 — NanoVG-style miter math, implemented in-house

For each interior vertex, with unit left normals `n0`, `n1` of the adjacent
edges and half-width `w = lineWidth / 2`:

```
dm   = (n0 + n1) / 2
d2   = |dm|²
miter point = P + dm * w / d2
miter ratio = 1 / sqrt(d2)
```

If `miter ratio > miterLimit`, the join is a bevel. The implementation also
bevels the inner side when the offset would overshoot the adjacent segment
lengths (NanoVG's inner-bevel rule), which is what keeps concave corners from
spiking or overlapping. The triangle stream is built from paired outer/inner
cross-sections, segment quads, join wedges, and caps.

Why:

- It is a proven approach to exactly the miter-limit/bevel/inner-bevel problem.
- It produces adjacent, non-overlapping geometry for simple paths; translucent
  strokes do not darken at joins.
- The math is small enough to implement and test directly in our render module.

Alternatives rejected:

- **Vendor NanoVG.** It brings fonts, images, GL backends, and a large state
  machine for one tessellator. The relevant logic is small; in-house code with
  our own tests is lighter and avoids a new dependency evaluation.
- **Copy raylib/rshapes.** No miter or arbitrary-polyline logic exists there.
- **SDF strokes.** Would require a new shader and does not generalize to
  arbitrary closed polygons; it is a future AA/quality path, not the
  foundation.

NanoVG is zlib-licensed; it is used as a behavioral/mathematical reference,
not as a linked or vendored dependency. If implementation ends up adapting a
non-trivial code block closely, add an attribution note to the ADR rather
than silently copying it.

### D5 — `join` starts with miter and bevel; round is additive

`join?: 'miter' | 'bevel'`, default `'miter'`. `miterLimit` default 4 (SVG),
finite and ≥ 1. A miter over the limit falls back to bevel.

Why:

- Miter is the requested default; bevel is both the required fallback and a
  useful explicit style.
- Round joins need an arc subdivision rule and more geometry; they can be
  added as a third enum value without changing existing calls.
- NanoVG and Canvas default the limit to 10; SVG uses 4. Four bevels spikes
  sharper than roughly 29°, which is a safer HUD/UI default. A caller who
  wants longer spikes raises the limit.

### D6 — Caps start with butt and square; round is additive

`drawLine` accepts `cap?: 'butt' | 'square'`, default `'butt'`. Butt ends at
the endpoint; square extends `lineWidth/2` along the segment direction beyond
it. Round caps use the same future arc rule as round joins and are out of
scope.

Why: butt and square are exact quad extensions; they cover the common UI and
debug-line cases without adding an arc tessellator. Round is additive.

### D7 — Closed vs open paths

- `drawRect` / `drawCircle` / `drawPolygon` line mode: closed paths. Every
  vertex gets a join, including the wrap vertex; no caps.
- `drawLine`: open path. Interior vertices get joins; the two ends get caps;
  the path is never closed.
- To draw a closed outline, use `drawPolygon({ mode: 'line' })`. Repeating the
  first point in `drawLine` does not make it a special closed path; it is
  treated as a duplicate/degenerate endpoint.

Rejected alternative: a `closed` flag on `drawLine`. It duplicates
`drawPolygon`'s shape semantics and makes the verb ambiguous.

### D8 — Over-wide strokes

For rect/circle, a stroke at least as wide as the shape's minimum extent is
rendered as a filled outer extent (rect: `width + lineWidth` by
`height + lineWidth`; circle: radius `radius + lineWidth/2`). This avoids a
negative inner offset. Polygons use the same stroker; an over-wide stroke on a
concave polygon may self-overlap, which falls under the simple-path
limitation.

Why: it gives rect/circle a predictable result and avoids special-casing an
impossible inner rectangle/circle. Polygon offsetting at extreme widths is not
worth a boolean/offset engine in this tier.

### D9 — Width, scale, and transform semantics

`lineWidth` is in frame pixels before the shape transform. The shape's
`rotation`, `scale`, and `origin` apply to the whole stroke, so `scale: 2`
doubles the stroke width as well as the path. `drawLine` has no shape
transform options; its points are already in frame space and its width is
absolute.

Why: it matches `drawQuad`'s "scale the whole draw" semantics and keeps the
record self-contained. Users who want a screen-constant width can divide by
the shape scale themselves.

### D10 — No new resources or renderer paths

Each line-mode call records one triangle batch through the tier-1 record.
There is no stroke resource, no cached geometry, no new pipeline, and no new
shader. The geometry still counts toward the tier-1 display-list budget.

### D11 — Error and degenerate policy

- `mode` other than `'fill'`/`'line'`: `TypeError`.
- `lineWidth` non-numeric: `TypeError`; non-finite: `RangeError`; finite
  ≤ 0: no-op.
- `join`/`cap` unknown: `TypeError`.
- `miterLimit` non-numeric: `TypeError`; non-finite or < 1: `RangeError`.
- `drawLine` with one point, malformed points, or > 4096 points: throw.
- Consecutive duplicate points are skipped; fewer than two distinct points is
  a no-op.
- `drawPolygon` line mode keeps the tier-1 point validation and degenerate
  zero-area no-op.
- Fill mode ignores valid line-only fields; invalid types still throw.

## Risks / Trade-offs

- **Stroker correctness at joins** → unit-test miter ratios, bevel fallback,
  inner bevel, closed/open paths, and winding; compare triangle-area sums with
  analytic expectations.
- **Translucent double-blending** → paired cross-section geometry plus inner
  bevel; a translucent mitered/concave stroke golden is the gate.
- **Miter spikes** → default limit 4 and bevel fallback; tests for a 20° corner
  at limits 4 and 10.
- **Self-intersecting paths** → explicitly unsupported; simple paths are the
  contract. No attempt to implement boolean cleanup.
- **Over-wide/concave strokes** → defined for rect/circle; best effort for
  polygons; tests cover no-crash and the documented rect/circle fill.
- **Hot-path regression** → tier 2 adds no renderer changes; default fill
  behavior and existing goldens must stay identical.
- **Stacked delta** → tier 2's `js-api` membership includes tier-1's shape
  verbs; apply `add-2d-shape-fills` first. The proposal records this explicitly.
- **API surface** → two join values and two cap values keep the first stroke
  tier small; round is additive and does not require a breaking change.

## Migration Plan

Tier 2 of the stack:

1. `add-2d-shape-fills`.
2. `add-2d-shape-strokes` (this change).
3. `adopt-2d-shapes-in-samples`.

No existing frame changes unless `mode: 'line'` or `drawLine` is used. Apply
tier 1 before validating/archiving this change because its `js-api` delta
carries the tier-1 shape members. Rollback is a revert of this change before
tier 3 is applied.
