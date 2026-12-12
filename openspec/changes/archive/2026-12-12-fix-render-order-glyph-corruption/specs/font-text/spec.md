# Spec Delta

## ADDED Requirements

### Requirement: Atlas sampling is independent of scene order

A `Font`'s baked atlas SHALL sample correctly whether the font is created
before, during, or after 3D draws in a frame, and whether skinned-mesh records
precede, follow, or sit between its text records. No warm-up frame and no
3D-only frame SHALL be required before baking a font or drawing text.

Text drawn from two different fonts in the same interleaved frame SHALL sample
each font's own atlas, and destroying or creating unrelated textures and
meshes SHALL NOT change a live font's atlas contents.

#### Scenario: Baking before a skinned mesh works
- **WHEN** a script bakes a font, draws a skinned mesh, and then draws text with
  that font in the same frame
- **THEN** the text samples the atlas baked before the mesh and renders
  correctly

#### Scenario: Baking after a 3D warm-up is equivalent
- **WHEN** the same text scene bakes its font after a 3D-only frame and the
  same scene bakes it before any 3D draw
- **THEN** both scenes produce the same text pixels within the golden-image
  tolerance

#### Scenario: Two fonts stay distinct across a mesh draw
- **WHEN** a frame draws text from two different fonts with a skinned-mesh draw
  between them
- **THEN** each text record samples its own font's atlas and neither atlas is
  replaced or corrupted

#### Scenario: Unrelated resource churn leaves the atlas intact
- **WHEN** a frame creates and destroys unrelated textures or meshes while a
  font is alive and text is recorded around them
- **THEN** the font's atlas still samples the original baked glyphs
