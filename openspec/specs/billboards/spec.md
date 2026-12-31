# billboards Specification

## Purpose
Defines world-space billboard drawing: textured quads placed at a 3D position
and oriented toward the recorded 3D camera, with a configurable facing axis,
atlas regions, in-plane rotation, tint, and a depth-tested/no-depth-write
render policy.

## Requirements

### Requirement: World-space billboard drawing

`efx.graphics.drawBillboard(texture, pos, opts?)` SHALL record one textured quad placed at the
world position `pos` (a `[x, y, z]` array of finite numbers) and oriented by
the engine using the **3D camera recorded at call time**, with the source
`texture` leading the argument list. The function SHALL be
C-implemented mid-level and SHALL have identical names, signatures, semantics,
and error behavior across the desktop and web bindings. Scripts SHALL NOT
supply or read the camera to orient a billboard.

`texture` SHALL be required and MUST be a
live Texture or RenderTarget — passing nothing, a value that is neither, or a
destroyed resource SHALL throw `TypeError` and record nothing. The trailing
`opts` bag is optional and SHALL accept: `size`, either a finite number
(a uniform world-unit size) or a `[width, height]`
array of finite numbers; it names the quad's world dimensions (default
`1`). A `size` value that is finite but ≤ 0 (or a component of the array
form that is) SHALL be a **degenerate draw**: the call SHALL record nothing,
SHALL NOT throw, and SHALL leave all render state untouched — the same
tolerance `drawQuad` applies to zero-size quads. `color` SHALL be a tint
`[r, g, b, a]` (default opaque white).
`sourceRect` (`{ x, y, w, h }`) SHALL select an atlas region (default the full
texture); a zero extent or a region outside the texture bounds SHALL throw
`RangeError` and record nothing. `rotation` SHALL be a finite number of
degrees of in-plane spin about the quad's center (default `0`). `facing` SHALL
be `'view'` (default) or `'y'`. `normal` is meaningful only for
`facing: 'plane'`. `depthTest` SHALL be a boolean (default
`true`). `blend` SHALL be a blend mode string (`'alpha'` | `'additive'` |
`'subtractive'`) that overrides the frame's blend render state for this draw;
when omitted the frame state at record time applies. `palette` SHALL be an
integer `0..255` selecting the palette row for an indexed texture (default
`0`); it is ignored for RGBA8 textures. Unknown fields and
wrongly-typed values SHALL throw `TypeError`; a non-finite array size entry
SHALL throw `RangeError` and a non-finite scalar size SHALL throw `TypeError`
(the pre-existing rule); an invalid `blend` or a non-integer/out-of-range
`palette` SHALL throw `TypeError`/`RangeError` as appropriate; a throw
records nothing.

#### Scenario: View-facing billboard follows the camera

- **WHEN** a `facing: 'view'` billboard is drawn at a fixed world position and
  the 3D camera is moved to a new position around it
- **THEN** the quad turns to stay square to the camera, so it is always seen
  face-on

#### Scenario: Y-axis billboard keeps world up

- **WHEN** a `facing: 'y'` billboard is drawn and the camera moves around it,
  including vertically
- **THEN** the quad's up edge stays aligned with world `+Y` and it yaws toward
  the camera without pitching

#### Scenario: Atlas region is sampled

- **WHEN** `drawBillboard` is called with `sourceRect` naming a region of the
  texture
- **THEN** only that region is sampled and drawn, matching `drawQuad`'s
  `sourceRect` semantics

#### Scenario: Rotation spins the quad in its own plane

- **WHEN** a billboard is drawn with `rotation: 90`
- **THEN** the quad turns 90 degrees about its center in its own plane,
  leaving its position and orientation basis otherwise unchanged

#### Scenario: Camera state is snapshotted per record

- **WHEN** a billboard is recorded, the 3D camera is then changed, and another
  billboard is recorded
- **THEN** each billboard uses the camera state at its own record time

#### Scenario: Per-draw blend overrides the frame state

- **WHEN** the frame's blend state is `'alpha'` and a billboard is drawn with
  `blend: 'additive'`
- **THEN** that billboard is additive and other draws in the frame keep the
  frame state

#### Scenario: Invalid input throws and records nothing

- **WHEN** `drawBillboard` is called with no texture, a non-sample value, a
  destroyed Texture/RenderTarget, `size: [1]`, `facing: 'diagonal'`,
  `depthTest: 1`, `blend: 'multiply'`, a non-integer or out-of-range
  `palette`, or an unknown option field
- **THEN** the call throws (`TypeError` or `RangeError` as appropriate) and
  records no billboard

#### Scenario: Degenerate size records nothing

- **WHEN** `drawBillboard` is called with `size: 0`, `size: -2`, or
  `size: [1, 0]`, between two valid draws
- **THEN** no error is thrown, no billboard is recorded for those calls, and
  the frame is identical to one where the calls were absent

### Requirement: Billboard depth and blend behavior

A billboard SHALL be drawn depth-tested against earlier 3D records when
`depthTest` is `true` (the default), and SHALL NOT write depth. Because it
does not write depth, overlapping billboards SHALL blend over one another in
record order rather than occluding each other. When `depthTest` is `false`,
the billboard SHALL be drawn without depth testing, so it appears over
previously drawn 3D content. Every billboard SHALL use, as its blend mode,
the `opts.blend` value when supplied, otherwise the frame's blend render state
(`'alpha'` | `'additive'` | `'subtractive'`) in effect when it was recorded;
the resolved mode SHALL be value-snapshotted at record time, so changing the
blend state or a later `setBlendMode` SHALL NOT affect it. Billboards SHALL NOT
participate in the 2D painter's-order depth behavior and SHALL NOT write to
any depth buffer.

#### Scenario: Occluded by opaque geometry

- **WHEN** a billboard is placed behind an opaque mesh relative to the camera
- **THEN** the billboard is not visible through the mesh where the mesh covers
  it

#### Scenario: Overlapping billboards do not occlude one another

- **WHEN** two additive billboards at different distances overlap
- **THEN** both contribute to the result regardless of their relative
  distances, because neither writes depth

#### Scenario: No depth write between billboards and later draws

- **WHEN** a billboard is drawn and then a mesh is drawn behind it
- **THEN** the mesh still renders where it is visible, because the billboard
  did not write depth

#### Scenario: depthTest false draws over geometry

- **WHEN** a billboard is drawn with `depthTest: false` at a position behind
  opaque geometry
- **THEN** it is drawn over the geometry

#### Scenario: Blend mode is snapshotted

- **WHEN** a billboard is recorded, then the frame state or `opts.blend` is
  used for another billboard, and the first billboard is played back
- **THEN** the first billboard keeps the mode resolved at its own record time

### Requirement: Billboard playback batching

The playback plan SHALL coalesce consecutive billboard records that share the
same resolved texture, the same resolved blend mode, the same depth-test
setting, and (for indexed textures) the same palette row into a single draw
call, so that billboard-heavy frames do not pay one draw
call and one pipeline/binding apply per record. Batching SHALL be an
optimization only: the rendered output of a batched frame SHALL be identical
to the same frame played back with one draw per billboard, because coalesced
records share one state and draw in record order from the shared vertex
buffer. A run SHALL break at any intervening record of another kind (quad,
mesh, particle, target switch) and whenever any shared
property differs. Records that a run spans keep their individual record
order, camera snapshot, orientation, atlas region, rotation, and tint; only
the draw-call granularity changes.

#### Scenario: Consecutive same-state billboards coalesce

- **WHEN** a frame records several `drawBillboard` calls in a row with the
  same texture, the same resolved blend mode, and the same `depthTest`
  setting
- **THEN** playback issues one draw call for the whole consecutive group, and
  the rendered frame is identical to per-record playback

#### Scenario: Intervening record breaks the run

- **WHEN** two billboards sharing texture, blend, and depth-test setting have
  a `drawQuad`, `drawMesh`, particle, or target-switch record between them
- **THEN** each billboard side of the intervening record draws in its own
  run, and the rendered frame is unchanged relative to per-record playback

#### Scenario: Differing state breaks the run

- **WHEN** consecutive billboards differ in texture, resolved blend mode, or
  `depthTest` setting
- **THEN** a run boundary is inserted at the change, and each group draws
  with exactly the state resolved at its records' record time

#### Scenario: Batching preserves depth-test behavior

- **WHEN** a batched run contains billboards with `depthTest: true` placed
  behind opaque geometry, and another batched run contains billboards with
  `depthTest: false` at the same positions
- **THEN** the first run's billboards are occluded by the geometry and the
  second run's billboards draw over it, matching the per-record depth and
  blend behavior requirement

### Requirement: Billboard palette selection

A billboard drawing an indexed Texture SHALL resolve its color through the
palette table row selected by its `palette` option (default `0`), then apply
its tint and blend. A palette change between billboards SHALL start a new
batched run; consecutive indexed billboards with the same palette row SHALL
batch together. RGBA8 billboards ignore `palette` for rendering and batching.

#### Scenario: Billboard palette selects a row

- **WHEN** two billboards use the same indexed texture with `palette: 1` and `palette: 2`
- **THEN** each billboard shows the colors of its selected palette row

#### Scenario: Billboard palette change breaks the run

- **WHEN** consecutive billboards use the same texture and depth-test setting but different `palette` values
- **THEN** each palette group draws in its own run with its own palette row

#### Scenario: Billboard default palette is row 0

- **WHEN** a billboard with an indexed texture omits `palette`
- **THEN** it uses palette row 0 and renders the default grayscale ramp when row 0 is unmodified
