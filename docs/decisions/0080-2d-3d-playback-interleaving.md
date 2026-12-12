# 0080 — 2D/3D playback interleaving is order-independent

Status: Accepted (2026-12, `fix-render-order-glyph-corruption`)

## Context

The display list plays records in call order, and the engine's contract is
that a script may interleave 2D and 3D draws freely (ADR 0019). EFX v0.6.0
nevertheless failed on a large text batch drawn after a skinned-mesh draw:
glyphs were corrupted or blank and frames were dropped on macOS ARM64. The
consumer worked around it by reordering UI, avoiding custom meshes, and
pre-warming fonts, which hid the defect instead of fixing the engine.

Apply investigation traced the failure to the shared skinning pose path, not
to 2D run batching: a clip channel may target a non-joint glTF node, and
`sample_clip` indexed a node→joint map sized only by the highest joint node.
A target above that bound read past the allocation and could write a garbage
joint index into the pose arrays. The resulting heap corruption is
layout-dependent, which is why the reported symptom was intermittent.
`tests/goldens/render_order_glyph` now locks the case: unfixed `main` exits
139 (SIGSEGV) on the scene, while the fixed build captures the same image on
repeated runs.

## Decision

Interleaving 2D and 3D records in any order SHALL render correctly and
deterministically. Record order is playback order for equal sort keys, and a
record may not corrupt, drop, reorder, or merge a 2D record across an
intervening 3D record.

Two implementation rules follow:

- **Pose inputs are bounded before indexing.** Animation channels that
  target nodes outside a skin's joint set — including node indices above the
  highest joint node — are ignored. The node→joint map carries its bound and
  the resulting joint index is checked against `joint_count` before any pose
  array write (`src/render/skin.c`). Bounded rejection is not a consumer
  workaround; it is the correct semantic for non-joint animation targets.
- **Batching stays invisible.** 2D runs split at every non-2D record,
  mesh-run coalescing may not consume or cross 2D records, and instanced mesh
  playback may not alter a later 2D draw's texture binding or per-record
  camera/blend snapshot. Render-target segments remain hard boundaries. The
  documented transparent sub-pass keeps its per-segment sorting (it is a
  designed deferred pass, not an ordering constraint on consumers); the
  interleaved regression scene uses opaque surfaces so the gate tests the
  main path.

The regression gate captures
`tests/goldens/render_order_glyph` at least five times per target, requires
every capture to match the committed golden, and requires the scene's text to
be present. A failure names the run and retains its artifact.

## Consequences

- Font bake order and 3D warm-up frames are irrelevant; a font baked before
  any 3D draw renders correctly after an interleaved skinned mesh.
- Future batching/instancing/culling changes must keep the interleaved scene
  green; a change that cannot do so is a regression, not a tuning trade-off.
- Interleaving is decoupled from consumer ordering rules. Removing the
  `efx-playground` workarounds is safe only after the four-target gate with
  this scene is green; the engine never ships a "draw UI last" requirement.
- Skinning now treats out-of-set clip channels as no-ops. Assets that relied
  on undefined behavior from those channels have no supported behavior to
  preserve.

## Rejected alternatives

- **Keep a consumer ordering rule (draw heavy UI before 3D).** Contradicts
  the immediate-mode/display-list contract and leaves every other consumer
  exposed. Rejected.
- **Retry frames or delay the text batch until the mesh finishes.** Masks
  the heap corruption and turns a deterministic engine bug into a timing
  workaround. Rejected; B1 explicitly forbids closing on a workaround.
- **Size the node→joint map by every clip target instead of bounding the
  read.** A malicious or malformed target index would size an arbitrarily
  large allocation; bounding the lookup and rejecting non-joint targets is
  both safe and semantically correct. Rejected.
- **Force all 2D records into a separate pass after the 3D pass.** Would
  violate painter's order for 2D records interleaved before a mesh and make
  batching state harder to reason about. Rejected in favor of record-order
  playback with bounded pose inputs.
