# Spec Delta

## ADDED Requirements

### Requirement: Filled rectangle drawing

`drawRect(x, y, width, height, opts?)` SHALL record one filled, axis-aligned
rectangle. `x`/`y` SHALL place its top-left corner in the current 2D frame
pixels; `width`/`height` SHALL be finite numbers. A finite component ≤ 0 SHALL
be a degenerate draw that records nothing and throws nothing. Non-numeric
values SHALL throw `TypeError`; non-finite values SHALL throw `RangeError`.

#### Scenario: Default rectangle fill

- **WHEN** `drawRect(20, 30, 100, 40)` is recorded in a 640×480 frame
- **THEN** a white rectangle covers `x` 20..120 and `y` 30..70 and the rest of
  the frame is unchanged

#### Scenario: Rectangle color and transform

- **WHEN** `drawRect(20, 30, 100, 40, { color: [1, 0, 0, 1], rotation: 90,
  scale: 2 })` is recorded
- **THEN** a red 200×80 rectangle is drawn rotated 90° clockwise around its
  default center pivot

#### Scenario: Degenerate rectangle records nothing

- **WHEN** `drawRect` is called with width 0, height 0, or a negative
  dimension between two valid draws
- **THEN** no error is thrown and the frame is identical to one where the
  degenerate calls were absent

#### Scenario: Invalid rectangle dimensions throw

- **WHEN** `drawRect` receives a missing dimension, a string dimension, or an
  infinite dimension
- **THEN** the call throws `TypeError` or `RangeError` respectively and
  records nothing

### Requirement: Filled circle drawing

`drawCircle(x, y, radius, opts?)` SHALL record one filled circle centered at
`x`/`y` in the current 2D frame pixels. `radius` SHALL be a finite number; a
finite radius ≤ 0 SHALL be a degenerate no-op. `opts.segments` SHALL select the
rim subdivision count as an integer in `3..4096` (default 32). The tessellation
SHALL be a triangle fan whose first rim point is on the `+x` axis and advances
clockwise in the y-down frame.

#### Scenario: Circle is centered on the requested point

- **WHEN** `drawCircle(320, 240, 100)` is recorded in a 640×480 frame
- **THEN** the filled region is centered at `(320, 240)` and extends 100 pixels
  in every direction within the tessellation error

#### Scenario: Segment count changes the tessellation deterministically

- **WHEN** the same circle is recorded with `segments: 3`, `segments: 32`, and
  the default
- **THEN** the default is identical to `segments: 32`, and the `segments: 3`
  draw is a triangle covering a smaller area

#### Scenario: Degenerate circle records nothing

- **WHEN** `drawCircle` is called with radius 0 or a negative radius
- **THEN** no error is thrown and no shape is recorded

#### Scenario: Invalid circle arguments throw

- **WHEN** `drawCircle` receives a non-numeric radius, an infinite radius, a
  non-integer `segments`, or `segments` outside `3..4096`
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Filled polygon drawing

`drawPolygon(points, opts?)` SHALL record one filled simple polygon from
`points`, an array of `[x, y]` pairs in current 2D frame pixels. It SHALL accept
concave simple polygons and triangulate them deterministically. At least three
finite points SHALL be required; malformed points or more than 4096 points SHALL
throw `TypeError` or `RangeError`. Zero-area input SHALL be a degenerate no-op;
winding SHALL NOT change the filled region.

#### Scenario: Concave polygon fills its interior

- **WHEN** a star-shaped simple polygon is recorded
- **THEN** the entire enclosed area is filled, including the concave points,
  and no triangle covers the outside of the polygon

#### Scenario: Winding does not change the fill

- **WHEN** the same polygon points are supplied clockwise and
  counter-clockwise
- **THEN** both calls record the same filled region

#### Scenario: Degenerate polygon records nothing

- **WHEN** the points are collinear, all identical, or enclose zero area
- **THEN** no error is thrown and no shape is recorded

#### Scenario: Invalid polygon points throw

- **WHEN** `drawPolygon` receives fewer than three points, a point that is not
  a two-number array, a non-finite coordinate, or more than 4096 points
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Shape option semantics

Shape fills SHALL accept `color` (default opaque white), `rotation` (degrees
clockwise, default 0), `scale` (uniform, default 1, > 0), `origin` (Vec2), and
`blend` (per-draw override). Each record SHALL snapshot the 2D camera and blend
state at call time. Unknown fields or wrong types SHALL throw `TypeError`;
non-finite values SHALL throw `RangeError`. `origin` is shape-local: from the
rectangle's top-left, the circle's center, or the polygon's bounding-box center.

#### Scenario: Origin changes the rotation pivot

- **WHEN** a rectangle is recorded with `origin: [0, 0]` and rotation 90 and
  another with the default origin
- **THEN** the first rotates around its top-left corner and the second around
  its center

#### Scenario: Camera state is snapshotted per record

- **WHEN** a shape is recorded, then `setCamera2D` changes the view, then
  another shape is recorded
- **THEN** each shape renders with the camera state at its own record time

#### Scenario: Per-draw blend overrides the frame state

- **WHEN** the frame blend state is `alpha` and a shape is recorded with
  `blend: 'additive'`
- **THEN** only that shape is additive and a later shape without `blend` uses
  the frame state at its record time

#### Scenario: Invalid shape options throw

- **WHEN** a shape call receives an unknown option field, a wrong-typed
  `color`/`origin`/`blend`, a non-finite `rotation`, or a `scale` ≤ 0
- **THEN** the call throws `TypeError` or `RangeError` respectively and records
  nothing

### Requirement: Shape display-list behavior

Shape fills SHALL be display-list records, not native resources: one shape call
SHALL record one triangle batch in painter's order. Consecutive shape records
and white-textured quad records sharing a blend MAY batch into the same 2D
strip; shape geometry SHALL count toward the existing per-frame display-list
budget. Shapes SHALL record in surface-less run modes and SHALL respect
render-target segmentation and the active blend state.

#### Scenario: Painter's order includes shapes

- **WHEN** a shape is recorded between two overlapping quads
- **THEN** the shape is covered by the later quad and covers the earlier one

#### Scenario: Shape geometry is budgeted

- **WHEN** a script records shape geometry until the per-frame display-list
  budget is exceeded
- **THEN** the run stops with the documented budget error and a non-zero exit
  code

#### Scenario: Shapes record without a rendering surface

- **WHEN** a `--script` run calls `drawRect`, `drawCircle`, or `drawPolygon`
- **THEN** the calls succeed without uploading or rendering anything

#### Scenario: Shapes render inside a render target

- **WHEN** a shape is recorded between `beginRenderTarget` and
  `endRenderTarget`
- **THEN** the shape appears in the target's content exactly as the equivalent
  quad draw would, with the target's coordinate orientation

#### Scenario: No shape resource is exposed

- **WHEN** a script calls a shape verb and enumerates `efx.graphics`
- **THEN** the call returns `undefined`, no `Shape`/`ShapeData` class or handle
  exists, and there is no shape destroy path
