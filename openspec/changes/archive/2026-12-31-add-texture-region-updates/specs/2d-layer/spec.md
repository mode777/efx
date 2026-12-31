# Spec Delta

## ADDED Requirements

### Requirement: Region texture updates

On a `dynamic: true` Texture, `update(imageData, x, y, opts?)` SHALL place
the whole ImageData or its optional `opts.sourceRect` crop at integer pixel
offset `(x, y)`, preserving texels outside that rectangle. `x`, `y`, and
`sourceRect` fields are integers; `opts` accepts only `sourceRect`. The
single-argument exact-size `update(imageData)` is unchanged. Validation is
atomic, updates in a frame apply in call order, and every draw played in the
frame sees the final state.

#### Scenario: Region update replaces only its destination rectangle
- **WHEN** a script creates a 64×64 dynamic RGBA8 texture from known colors,
  calls `update` with a 16×16 differently colored ImageData at `(24, 16)`,
  and draws it full-frame
- **THEN** the 16×16 destination area shows the new colors and every texel
  outside it keeps the original colors

#### Scenario: Region update content persists without further updates
- **WHEN** a script performs a region update in one frame and draws the
  texture in a later frame without another update
- **THEN** the patched region and the unchanged surrounding texels are both
  still present

#### Scenario: Source rectangle uploads only its crop
- **WHEN** a script calls `update` with a larger ImageData, destination
  `(x, y)`, and `opts.sourceRect` selecting a sub-rectangle, then draws the
  texture
- **THEN** only the cropped pixels appear at `(x, y)` and destination texels
  outside that rectangle are unchanged

#### Scenario: Indexed texture region update preserves surrounding indices
- **WHEN** a script updates an `indexed8` dynamic texture from an `indexed8`
  ImageData at an offset, including a crop whose row width is not a multiple
  of four bytes, and draws it with a palette
- **THEN** the destination indices show the new palette colors and all
  surrounding indices and colors are unchanged

#### Scenario: Multiple updates in one frame apply in call order
- **WHEN** a script calls the region overload several times on one texture in
  the same frame, including overlapping destination rectangles, then records
  draws
- **THEN** the updates apply in call order with the last write winning on
  overlap, and every draw played in that frame samples the final state

#### Scenario: Invalid region coordinates or bounds throw RangeError
- **WHEN** a script passes non-integer or non-finite coordinates, a zero or
  negative source extent, or a destination/source rectangle extending outside
  its texture or ImageData bounds
- **THEN** the call throws `RangeError` and leaves every texel unchanged

#### Scenario: Region update rejects invalid arguments with TypeError
- **WHEN** a script passes a non-ImageData value, a wrong-typed coordinate,
  a non-object options value, an unknown option field, a malformed
  `sourceRect`, a non-dynamic or destroyed texture, or an ImageData whose
  pixel format differs from the texture
- **THEN** the call throws `TypeError` and leaves every texel unchanged

#### Scenario: Region update is CPU-only without a rendering surface
- **WHEN** a `--script` run creates a dynamic texture and calls the region
  overload with valid arguments
- **THEN** the call succeeds, `width` and `height` still report the texture
  size, and nothing is uploaded or rendered
