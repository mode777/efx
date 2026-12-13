# Spec Delta

## ADDED Requirements

### Requirement: Animation clip metadata API

The script API SHALL expose read-only per-clip metadata on `AnimationLibrary`
through `clipInfo`, parallel to `clipNames`. Each entry SHALL be an
`AnimationClipInfo` record with `name: string`, `duration: number` in seconds,
and `trackCount: number`. Reading `clipInfo` SHALL return a fresh array of
fresh records in source order; mutating it SHALL NOT affect the library.
Reading it on a destroyed library SHALL throw `TypeError`. The declaration
`gallery/src/api/efx.d.ts` SHALL type `AnimationClipInfo` and
`EfxAnimationLibrary.clipInfo`, and the committed `docs/api/` reference SHALL
be regenerated from it in the same change.

#### Scenario: Library metadata is exposed

- **WHEN** a script reads `lib.clipInfo` on a live library
- **THEN** it receives one record per clip, in source order, with `name`,
  `duration`, and `trackCount`

#### Scenario: Metadata records are snapshots

- **WHEN** a script changes a returned record or array and reads `clipInfo`
  again
- **THEN** the library's metadata is unchanged and the new read is fresh

#### Scenario: Type document covers the metadata surface

- **WHEN** the gallery type document and generated reference are read
- **THEN** they catalog `AnimationClipInfo` and `EfxAnimationLibrary.clipInfo`
  with all three fields, and the type test rejects missing, unknown, or
  wrongly-typed fields

#### Scenario: Destroyed library metadata is rejected

- **WHEN** a script reads `clipInfo` on a destroyed `AnimationLibrary`
- **THEN** the read throws `TypeError` and performs no operation
