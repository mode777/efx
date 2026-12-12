# Spec Delta

## ADDED Requirements

### Requirement: Interleaved 2D/3D regression gate

The test suite SHALL contain a committed minimal regression scene that records
a skinned-mesh draw followed by a substantial text batch, where the font is
baked before the 3D draw. The scene SHALL have a committed golden image and
SHALL be registered in the golden-image harness on all four targets.

The regression test SHALL be added before the fix and its failure on unfixed
`main` SHALL be recorded as evidence in the change. After the fix, the scene
SHALL pass golden-image comparison under the ADR 0020 tolerance policy on
Windows, Linux, macOS, and Emscripten, with no tolerance relaxation specific to
this scene.

A repeated-run stability check SHALL capture the same scene at least five times
per target. Every capture SHALL match the committed golden within tolerance and
SHALL show the expected text; a blank, partial, garbled, or frame-dropped
capture SHALL fail the check. The repeat check SHALL run as part of the
standard test suite, and any failure SHALL name the run and retain its capture
artifact for triage.

#### Scenario: Regression scene fails before the fix
- **WHEN** the committed interleaved scene is run against unfixed `main`
- **THEN** at least one target's frame shows corrupted or missing glyphs, a
  dropped frame, or a capture that fails the golden comparison, and that
  failure is recorded in the change

#### Scenario: Regression scene passes after the fix
- **WHEN** the interleaved scene runs on the fixed engine
- **THEN** the captured frame matches the committed golden within tolerance on
  all four targets and the test exits 0

#### Scenario: Repeated runs stay stable
- **WHEN** the scene is captured five or more times on the same target
- **THEN** every capture shows the expected text and matches the golden within
  tolerance, and no run is blank, partial, or garbled

#### Scenario: Interleaving variants share one gate
- **WHEN** the scene records the text before, after, and between skinned-mesh
  draws
- **THEN** every ordering passes the same golden-image and repeated-run checks
