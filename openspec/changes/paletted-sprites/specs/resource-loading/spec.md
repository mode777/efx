# Spec Delta

## ADDED Requirements

### Requirement: Indexed image loading

`efx.graphics.loadIndexedImage(path)` SHALL synchronously decode an indexed
PNG (color type 3, bit depth 8, non-interlaced, PLTE + optional tRNS) into
`{ image, palette }`: `image` is a live `'indexed8'` ImageData holding the
original palette indices, and `palette` is 256 `Color` entries built from
PLTE/tRNS with unused entries transparent. `loadImage` stays RGBA8. Corrupt,
non-indexed, or unsupported PNGs SHALL throw and return nothing.

#### Scenario: Indexed PNG preserves original indices

- **WHEN** a script calls `loadIndexedImage` on an indexed PNG whose palette has duplicate colors
- **THEN** `image` is an `'indexed8'` ImageData with the image's width and height containing the original index bytes, not remapped colors

#### Scenario: PNG palette and transparency become Colors

- **WHEN** the indexed PNG has a PLTE chunk and a tRNS chunk
- **THEN** `palette` contains 256 `Color` entries with the palette RGB values and tRNS alpha values (opaque where tRNS is absent, transparent for unused entries)

#### Scenario: Loader output feeds the palette and texture path

- **WHEN** a script calls `setPalette(0, result.palette)` and `createTexture(result.image)` and draws the texture
- **THEN** the rendered image matches the PNG's intended palette colors

#### Scenario: Unsupported or corrupt PNG fails cleanly

- **WHEN** `loadIndexedImage` is called on a JPEG, an RGBA PNG, an interlaced or bit-depth-1/2/4 PNG, or truncated data
- **THEN** the call throws an `Error` and returns no partial image or palette

#### Scenario: Missing resource and malformed path errors

- **WHEN** `loadIndexedImage` is called with a path not present in the root or with a non-string path
- **THEN** the missing resource throws an `Error` and the malformed path throws `TypeError`, with identical behavior on desktop and web
