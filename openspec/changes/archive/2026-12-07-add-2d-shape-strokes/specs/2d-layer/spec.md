# Spec Delta

## ADDED Requirements

### Requirement: 2D shape line mode

The shape verbs SHALL accept `mode: 'fill' | 'line'` (default `'fill'`). Line
mode SHALL stroke the closed boundary centered on it with `lineWidth` (default
1, frame pixels). Fill mode is unchanged. The shape's rotation, scale, and
origin SHALL transform the whole stroke, including its width.

#### Scenario: Default mode remains fill

- **WHEN** `drawRect`, `drawCircle`, or `drawPolygon` is called without `mode`
- **THEN** the result is identical to the tier-1 filled shape

#### Scenario: Closed shapes stroke their boundary

- **WHEN** a rectangle, circle, or polygon is recorded with `mode: 'line'` and
  `lineWidth: 4`
- **THEN** a 4-pixel band centered on the closed boundary is drawn, the
  interior is untouched, and the band joins at every vertex

#### Scenario: Stroke transforms with the shape

- **WHEN** a line-mode rectangle is recorded with rotation, scale, and an
  explicit origin
- **THEN** the entire stroke rotates and scales with the shape, including its
  line width

### Requirement: Line mode validation and extreme widths

Line mode SHALL treat a finite `lineWidth` ≤ 0 as a no-op, throw `TypeError`
for a non-numeric width or unknown `mode`, and throw `RangeError` for a
non-finite width. A stroke at least as wide as a rect/circle's minimum extent
SHALL fill its outer extent. Stroke records SHALL inherit the tier-1 camera,
blend, target, and display-list contract.

#### Scenario: Over-wide rect and circle strokes fill their outer extent

- **WHEN** a rect's `lineWidth` is at least its smaller side, or a circle's
  `lineWidth` is at least twice its radius
- **THEN** the whole outer stroke extent is filled without an interior hole

#### Scenario: Invalid line mode arguments throw

- **WHEN** a shape receives an unknown `mode`, a non-numeric `lineWidth`, or an
  infinite `lineWidth`
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

#### Scenario: Stroke camera and blend are snapshotted

- **WHEN** a stroke is recorded, then `setCamera2D` or `setBlendMode` changes,
  then another stroke is recorded
- **THEN** each stroke renders with the camera and blend state at its own
  record time

### Requirement: Miter and bevel joins

Line mode SHALL accept `join: 'miter' | 'bevel'` (default `'miter'`) and
`miterLimit` (default 4, finite, ≥ 1). A miter join SHALL use the adjacent
offset intersection; when its miter-length/line-width ratio exceeds
`miterLimit`, the join SHALL bevel. `join: 'bevel'` always bevels. At sharp
concave vertices the inner side SHALL bevel when its offset would overshoot, so
a translucent stroke does not double-blend at joins. Self-intersecting paths
are unsupported.

#### Scenario: Right-angle corners miter

- **WHEN** a line-mode rectangle is recorded with the default join and limit
- **THEN** each corner is a sharp mitered corner, not a chamfer

#### Scenario: Miter limit falls back to bevel

- **WHEN** a polygon has a corner sharper than `miterLimit: 4` allows and is
  recorded with the default miter join
- **THEN** that corner is beveled; the same corner with `miterLimit: 10` draws
  a mitered point

#### Scenario: Explicit bevel join

- **WHEN** a shape is recorded with `join: 'bevel'`
- **THEN** every corner is chamfered regardless of the miter limit

#### Scenario: Translucent joins do not double-blend

- **WHEN** a translucent wide stroke is recorded around a sharp or concave
  vertex
- **THEN** the joined area has the same opacity as the straight segments, with
  no darker overlap patch

#### Scenario: Invalid join settings throw

- **WHEN** a shape receives an unknown `join`, a non-numeric `miterLimit`, a
  non-finite limit, or a limit below 1
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Polyline drawing and caps

`drawLine(points, opts?)` SHALL record one open polyline from two or more
`[x, y]` points in frame pixels, with joins at interior vertices and caps at
the ends; it SHALL NOT close the path. Consecutive duplicate points SHALL be
skipped; fewer than two distinct points SHALL be a no-op. `cap` SHALL be
`'butt'` (default) or `'square'`; square extends half the line width past each
endpoint. A one-point input, malformed points, or more than 4096 points SHALL
throw; `lineWidth` ≤ 0 records nothing.

#### Scenario: Two-point line with butt caps

- **WHEN** `drawLine([[10, 20], [110, 20]], { lineWidth: 4 })` is recorded
- **THEN** a 4-pixel horizontal band ends exactly at x=10 and x=110 with
  perpendicular ends

#### Scenario: Multi-point line joins at interior vertices

- **WHEN** a polyline with three or more points is recorded
- **THEN** each interior vertex uses the selected join and only the two outer
  ends receive caps

#### Scenario: Square caps extend the line

- **WHEN** the same two-point line is recorded with `cap: 'square'`
- **THEN** the band extends half the line width beyond each endpoint along the
  segment direction

#### Scenario: Duplicate points are skipped

- **WHEN** a polyline contains repeated consecutive coordinates but still has
  at least two distinct points
- **THEN** the zero-length segments are ignored and the visible line is
  unchanged; a path with fewer than two distinct points records nothing

#### Scenario: Invalid polyline arguments throw

- **WHEN** `drawLine` receives one point, a point that is not a two-number
  array, a non-finite coordinate, more than 4096 points, an unknown `cap`, or a
  non-numeric `lineWidth`
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

#### Scenario: Closed outlines use polygon line mode

- **WHEN** a caller needs a closed outline
- **THEN** `drawPolygon` with `mode: 'line'` closes the path and applies joins
  at every vertex, while `drawLine` never closes it
