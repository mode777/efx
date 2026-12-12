# Spec Delta

## ADDED Requirements

### Requirement: 3D playback is isolated from 2D playback

A 3D mesh record, including a skinned-mesh draw and its posed-vertex upload,
SHALL NOT alter any state a later or interleaved 2D record depends on. It MUST
NOT drop or reorder 2D records, invalidate 2D texture bindings, overwrite the
glyph-atlas contents sampled by text records, or change the per-record camera
and blend snapshots.

Consecutive compatible mesh records MAY still coalesce into one instanced
draw, but coalescing SHALL be invisible to 2D records: a coalesced run MUST
NOT consume, skip, or reorder an adjacent 2D record, and a 3D record between
two 2D records MUST NOT merge those 2D records across it. Mesh surfaces
routed to the documented transparent sub-pass keep that sub-pass's
per-segment ordering; the regression gate's interleaved scene uses opaque
mesh surfaces.

#### Scenario: Skinned mesh does not disturb following text
- **WHEN** a frame records a skinned-mesh draw followed by a large text batch
- **THEN** the mesh renders posed, every text record renders, and no glyph is
  blank or sampled from another texture

#### Scenario: Mesh-run coalescing preserves adjacent 2D draws
- **WHEN** two compatible mesh records coalesce and a text batch is recorded
  immediately before and after the run
- **THEN** the earlier text stays behind the run, the later text stays after
  it, and both text batches render correctly

#### Scenario: A mesh record between 2D records keeps the split
- **WHEN** a 3D mesh record is recorded between two 2D records that share a
  texture and blend mode
- **THEN** the two 2D records are not merged across the mesh record and play
  back on their own sides of it

#### Scenario: Skinned pose upload does not corrupt frame data
- **WHEN** a skinned mesh poses and uploads its vertices in a frame that also
  records 2D text
- **THEN** all recorded 2D text plays back unchanged and no other frame
  resource is overwritten
