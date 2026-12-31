# Spec Delta

## ADDED Requirements

### Requirement: Texture region update API

`Texture.update` SHALL expose two typed call forms: `update(imageData)` for
exact-size full replacement and `update(imageData, x, y, opts?)` for region
placement, where `x`/`y` are required positional pixels and `opts` is an
all-optional bag containing only `sourceRect`. The declaration and generated
reference SHALL document both forms, the integer-pixel rule, and identical
desktop/web error behavior.

#### Scenario: Both update call forms type-check
- **WHEN** `tex.update(img)`, `tex.update(patch, 10, 20)`, and
  `tex.update(atlas, 10, 20, { sourceRect: { x: 0, y: 0, w: 16, h: 16 } })`
  are type-checked
- **THEN** all three calls compile

#### Scenario: Region coordinates are required positional arguments
- **WHEN** `tex.update(patch, { x: 10, y: 20 })` or `tex.update(patch, 10)`
  is type-checked
- **THEN** the type document rejects the call because region coordinates may
  not be supplied through an options bag or partially omitted

#### Scenario: Update option bag only accepts sourceRect
- **WHEN** `tex.update(patch, 0, 0, {})` and the `sourceRect` call are
  type-checked, and calls with an unknown bag field or malformed
  `sourceRect` are type-checked
- **THEN** the empty bag and valid `sourceRect` compile, while the unknown
  field and malformed `sourceRect` are rejected

#### Scenario: Generated reference documents both overloads
- **WHEN** the generated API reference for `Texture` is read
- **THEN** it documents the full-replacement and region overloads, the
  optional `sourceRect` crop, integer pixel coordinates, and the documented
  `TypeError`/`RangeError` failure classes

#### Scenario: Desktop and web region validation is identical
- **WHEN** the same invalid region-update calls are run on the desktop and web
  runtimes
- **THEN** both throw the same error class with byte-identical messages,
  pinned by the cross-runtime error catalog
