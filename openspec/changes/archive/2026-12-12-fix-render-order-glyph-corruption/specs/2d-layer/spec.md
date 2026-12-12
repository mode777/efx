# Spec Delta

## ADDED Requirements

### Requirement: 2D playback across interleaved 3D records

Every 2D draw record type — textured quads, text quads, sprite batches, and
shape triangle batches — SHALL render identically to the same record sequence
without 3D records when a 3D mesh record precedes it, follows it, or sits
between two of its records. The renderer MUST NOT drop, reorder, merge, or
corrupt a 2D record because of an intervening record of another kind.

Interleaving SHALL NOT change painter's order among 2D records, render-target
segmentation, per-record camera and blend snapshots, or the sampled region of
a 2D texture. In particular, a glyph-atlas texture bound by a text record
SHALL sample the same region and content after any 3D records as it would
without them.

#### Scenario: Text batch after a skinned mesh
- **WHEN** a frame records a skinned-mesh draw and then a substantial text
  batch using a font baked before the 3D draw
- **THEN** every text record plays back, the glyphs sample the baked atlas,
  and no text record is lost or garbled

#### Scenario: Interleaved 2D records keep painter's order
- **WHEN** a frame records overlapping 2D quads with a 3D mesh record between
  two of them
- **THEN** the 2D quads keep their record order relative to each other, and
  the interleaved mesh record does not change which 2D quad is on top

#### Scenario: 2D texture sampling is unchanged by 3D records
- **WHEN** a 2D quad samples a known region of a texture before and after a 3D
  mesh record in the same frame
- **THEN** both draws sample the same region and render the same pixels in
  their uncovered areas

#### Scenario: Render-target segments stay isolated
- **WHEN** 2D records inside a `beginRenderTarget`/`endRenderTarget` segment
  are interleaved with 3D records
- **THEN** each segment's 2D content lands in its own surface exactly as it
  does without 3D records
