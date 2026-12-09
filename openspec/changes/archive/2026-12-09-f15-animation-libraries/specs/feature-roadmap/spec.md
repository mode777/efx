# Spec Delta

## MODIFIED Requirements

### Requirement: Fixed milestone order

The roadmap SHALL define the F1–F8 ordered feature ladder — F1 (player
skeleton), F2 (2D layer + display list + verification harness), F3 (3D core),
F4 (lighting + Phong, split F4a/F4b), F5 (render targets + post FX), F6
(resource packaging + glTF 2.0 asset import + REPL), F7 (skinning +
animation), F8 (high-level JS layer + text) — plus explicitly
declared **orthogonal** milestones that are not inserted into the F3–F8
dependency chain: F9 (input — keyboard + mouse query and event API), whose
only predecessors are the F1–F2 window/frame loop and dual script bindings;
F10 (script modules — CommonJS), whose only predecessors are the F1–F2
dual script bindings and the F6a dir/zip resource provider; F11 (particles
+ billboards — CPU particle systems, world-space billboards, batched 2D
sprites), whose only predecessors are the F2 2D quad/display-list contract and
the F3 3D camera/depth core (and F6a for particle textures loaded from files);
F12 (collision + character + impulse dynamics — a bespoke pure-C collision
world, a kinematic capsule character controller, linear impulse dynamics, and
spatial queries), whose only predecessors are the F3 3D camera/math/mesh core
and the F6a/F6b resource + glTF import (for collision meshes loaded from
files); F13 (gamepad input — a vendored poll backend plus a pure-C
normalized semantic button/axis surface), whose only predecessor is F9 (the
C-owned frame-staged input core it extends); F14 (audio playback — a
vendored playback backend plus a dependency-free pure-C mixer that plays static
and streamed audio sources through one fixed playback bank with an engine-owned
master gain), whose only
predecessors are the F1–F2 window/frame loop and dual script bindings plus the
F6a dir/zip resource provider; and F15 (animation libraries and rig queries —
explicit glTF container extraction, external animation libraries bound to
mesh-scoped default and named slots by bone name, and joint/skin matrix
queries for script-composed attachments), whose only predecessors are F6
(glTF import) and F7 (CPU posing), both already gated. F9, F10, F11, F12, F13,
F14, and F15 MAY be implemented once their predecessors' gates have passed,
independently of each other and of the remaining F3–F8 milestones; F10 is an
explicit enabler of F8's pure-JS high-level layer. F6 asset import
SHALL cover glTF 2.0 payloads: meshes, images (textures), skins, and
animation clips. Each milestone SHALL build only on
capabilities delivered by its predecessors (for F9–F11, the F1–F2
foundation, plus F6a for F10 and F11, plus F3 for F11; for F12, the F3 core
plus F6a/F6b; for F13, the F9 input core; for F14, the F1–F2 foundation plus
F6a; for F15, F6a–F6c plus F7), and the milestone order MUST NOT be
reordered without a change to this capability.

#### Scenario: Locating a feature in the ladder
- **WHEN** a future feature proposal is drafted
- **THEN** the roadmap assigns it exactly one milestone, and that milestone's
  predecessor list is unambiguous

#### Scenario: Out-of-order proposal
- **WHEN** a proposal implements functionality that belongs to a milestone whose
  predecessors have not passed their verification gate
- **THEN** the proposal is out of roadmap order and MUST NOT proceed to
  implementation until the predecessor's gate passes

#### Scenario: Orthogonal milestone proceeds early
- **WHEN** a proposal implements F9 (input), F10 (script modules), F11
  (particles + billboards), F12 (collision + character + impulse dynamics),
  F13 (gamepad input), or F14 (audio playback) after its predecessor gates
  have passed but before F7 or F8 complete
- **THEN** the proposal is in roadmap order, because those milestones' only
  predecessors are F1–F2 (and F6a for F10, plus F6a and F3 for F11, plus F3
  and F6a/F6b for F12, plus F9 for F13, plus F6a for F14)

#### Scenario: Post-ladder milestone proceeds
- **WHEN** a proposal implements F15 (animation libraries and rig queries)
  after F6 and F7 have passed their gates
- **THEN** the proposal is in roadmap order even though it follows F14,
  because F15's only predecessors are F6 and F7

## ADDED Requirements

### Requirement: F15 animation libraries and rig queries milestone

The roadmap SHALL define F15 (animation libraries and rig queries) as the
first post-ladder orthogonal milestone. F15 SHALL cover explicit glTF
container extraction, external animation libraries copied into mesh-scoped
default and named slots and rebound by exact bone name, Godot-style clip
addressing, and read-only joint/skin matrix queries for script-composed bone
attachments. F15 SHALL NOT add engine playback state, a separate skeleton
resource, retargeting, or a scene graph. Its only predecessors SHALL be F6
(glTF import) and F7 (CPU posing), both already gated.

F15's verification SHALL include headless unit tests for document extraction,
bone-name binding, default/named addressing, slot replacement/removal, and
joint/skin matrix values; a golden scene proving that two geometry-different
meshes share one library and that a rigid attachment follows a posed joint;
cross-runtime parity for the new resource classes and errors; and the full
four-target gate.

#### Scenario: F15 proposal position
- **WHEN** a proposal names F15 and its F6/F7 predecessors
- **THEN** the proposal is in roadmap order and may proceed to implementation

#### Scenario: F15 verification gate
- **WHEN** F15 is declared complete
- **THEN** the document/library/binding/query unit tests, the shared-library
  and attachment golden scene, cross-runtime parity, and the four-target gate
  have all passed
