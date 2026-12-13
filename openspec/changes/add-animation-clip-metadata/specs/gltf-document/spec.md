# Spec Delta

## MODIFIED Requirements

### Requirement: Animation extraction from a document

`GltfDocument.createAnimationLibrary()` SHALL extract every animation in the
container into a new independent `AnimationLibrary`. Each clip SHALL preserve
the glTF animation name (or the stable `clipN` when unnamed), its LINEAR/STEP
sampling and CUBICSPLINE-to-LINEAR approximation, and its channels keyed by
the **target node name** for later bone-name binding. Channels whose target
node has no name SHALL be skipped at extraction because they cannot be rebound
across files. Each extracted clip SHALL also carry its metadata: `duration`
SHALL be the latest sample time across the surviving channels (`0` when no
channels or keyframes survive), and `trackCount` SHALL be the number of
surviving channels. The extracted library SHALL expose that metadata through
`clipInfo`, parallel to `clipNames`. An asset with no animations SHALL produce
an empty library whose `clipNames` and `clipInfo` are empty. Extraction SHALL
copy all clip data so the library outlives the document.

#### Scenario: Extract all animations

- **WHEN** a script calls `doc.createAnimationLibrary()` on a document with
  animations
- **THEN** it receives a library containing one clip per glTF animation, in
  source order, with the same names and interpolation behavior as mesh import

#### Scenario: Channels are keyed by target name

- **WHEN** a source animation channel targets a named node
- **THEN** the library channel records that node name as its binding target,
  not the source file's node index

#### Scenario: Unnamed targets are skipped

- **WHEN** an animation channel targets a node without a name
- **THEN** that channel is omitted from the extracted clip and extraction does
  not fail

#### Scenario: Animation-less document yields an empty library

- **WHEN** a document contains no animations
- **THEN** `createAnimationLibrary()` returns a live library with an empty
  `clipNames` and an empty `clipInfo`

#### Scenario: Extracted clips carry metadata

- **WHEN** a document's animation has surviving channels with different end
  times
- **THEN** its extracted clip's `duration` is the latest surviving sample
  time, its `trackCount` equals the surviving channel count, and both are
  available through the extracted library's `clipInfo`
