# Spec Delta

## ADDED Requirements

### Requirement: Animation clip metadata

An `AnimationLibrary` SHALL expose a read-only `clipInfo` array with one entry
per clip, in the same source order as `clipNames`. Each entry SHALL be an
`AnimationClipInfo` record with `name`, `duration`, and `trackCount`. `name`
SHALL equal the corresponding `clipNames` entry. `duration` SHALL be the clip
length in seconds, defined as the latest sample time across every track in the
clip, and SHALL be `0` when the clip has no tracks or no keyframes.
`trackCount` SHALL be the number of tracks in the clip after extraction drops
channels whose target node has no name. The array and its records SHALL be
fresh data on every property read, so mutating them SHALL NOT change the
library or any later read. Reading `clipInfo` on a destroyed library SHALL
throw `TypeError`.

#### Scenario: Metadata matches clip names

- **WHEN** a script reads `clipInfo` on a library with several clips
- **THEN** it receives the same number of entries as `clipNames`, in source
  order, and each entry's `name` equals the corresponding `clipNames` entry

#### Scenario: Duration is the latest sample time

- **WHEN** a clip's tracks end at different times
- **THEN** that clip's `duration` is the latest of those sample times in
  seconds

#### Scenario: Empty clips report zero

- **WHEN** a clip has no tracks or no keyframes, or the library has no clips
- **THEN** its `duration` and `trackCount` are `0`, and an empty library's
  `clipInfo` is an empty array

#### Scenario: Dropped unnamed tracks are not counted

- **WHEN** a clip was extracted from an asset whose animation targeted an
  unnamed node
- **THEN** `trackCount` counts only the surviving named-target tracks, and
  `duration` ignores the dropped track's sample times

#### Scenario: Metadata is a fresh snapshot

- **WHEN** a script mutates the array or a record returned by `clipInfo` and
  then reads `clipInfo` again
- **THEN** the second read is unchanged

#### Scenario: Destroyed library metadata is rejected

- **WHEN** a script reads `clipInfo` on a destroyed library
- **THEN** the property access throws `TypeError`
