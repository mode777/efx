# 0076 — Animation libraries and bone queries: explicit glTF documents, copy-on-set slots, and joint matrices

Status: Accepted (2026-12, change `f15-animation-libraries`; amends the script-opacity constraints of ADR 0017/0033)

Supports: ADR 0007 (resource roots), ADR 0011/0012 (native-backed
resource lifecycle), ADR 0017 (skeleton stays implicit in the Mesh),
ADR 0024 (deep-copied MeshData), ADR 0033 (glTF rig payload),
ADR 0035 (CPU skinning), ADR 0057 (in-place resource-root swap).

## Context

The F6c/F7 rig payload was deliberately opaque: joint names were discarded
and clips belonged to whichever mesh was imported, with channels addressed by
file-local node indices. That is sufficient for one glb that contains a mesh
and its animation, but not for two production use cases:

- attaching a rigid part (weapon, face piece) to a posed bone without an
  engine-side attach registry, and
- sharing an animation library across different meshes whose skeletons match
  by bone name.

The one-shot `loadMeshData` path also forces a reparse whenever a file's
mesh and animations are extracted separately, and leaves no seam for future
image/material extraction.

## Decision

- **The glTF container is explicit.** `efx.graphics.loadGltf(path)` returns a
  native-backed `GltfDocument` retaining the parsed container. It exposes
  `meshNames` / `animationNames`, `createMeshData(opts?)`,
  `createAnimationLibrary()`, and `destroy()`. Extracted resources own deep
  copies and may outlive the document. A resource-root swap invalidates live
  documents through a generation counter. `loadMeshData` remains a one-shot
  wrapper (`loadGltf` + extract + destroy), and `loadAnimationLibrary` is its
  animation equivalent.
- **Joint names are preserved in the implicit rig.** `efx_rig` carries a name
  per joint (`""` when unnamed) parallel to its node indices. The skeleton is
  still not a separate resource.
- **Clips can be external, skeleton-free libraries.** `AnimationLibrary`
  stores clips whose channels target **bone names**. It carries no skeleton
  and no document. `Mesh.setAnimationLibrary(lib, name?)` copies and rebinds
  the library into a mesh slot by exact bone-name match; unmatched channels
  are dropped. The empty name is the default slot and replaces the mesh's
  imported clips; named slots preserve them. `removeAnimationLibrary` drops a
  slot. Because the copy is immediate, the source library may be destroyed.
- **Addressing is Godot-style.** A bare `PoseSample.clip` name (or number)
  addresses the default library; `'library/clip'` splits at the first `/`.
  The default library is checked for an exact whole-string match first; slot
  names may not contain `/`. Numbers remain default-slot indices. There is no
  retained library handle in the Mesh, and no playback state.
- **Bone attachments use queries, not attach state.** A posed mesh exposes
  `jointCount`, `jointNames`, `jointMatrix(joint)` (`W[j]`, joint-local →
  mesh space), and `skinMatrix(joint)` (`W[j] · inverseBind[j]`, bind space →
  posed mesh space), all evaluated against the last successful pose (or the
  bind pose before one). The script composes the draw transform; there is no
  scene graph, attach/detach API, or engine playback clock.
- **Root motion stays script-side.** A track on a joint is visible through
  `jointMatrix`; a track on a non-joint ancestor remains ignored by the
  joint-only rig. A Godot-style designated root track + unroot/delta API is a
  future change, not part of F15.
- **All resources follow the native-backed lifecycle.** `GltfDocument` and
  `AnimationLibrary` are opaque classes with idempotent `destroy()`, a GC
  finalizer backstop, and teardown release. Mesh slot copies are owned by the
  Mesh and freed on replacement/removal/destroy.

## Consequences

- One glb can serve as both a mesh source and an animation source for several
  meshes; parsing is explicit and reusable.
- A mesh is self-contained after `setAnimationLibrary`: destroying the source
  library cannot dangle, and a mesh can be posed without any library object.
- Clip memory is copied per consuming mesh. That is small (times/values only)
  and is the accepted cost of a simple lifetime; the public API leaves room
  for shared immutable backing later without a script change.
- `loadMeshData`, imported clips, numeric clip indices, and existing pose
  calls keep working. The documented "no rig queries / no clip resources"
  rule is deliberately reversed; no consumer function is removed.
- `jointMatrix`/`skinMatrix` make rigid attachments and three.js-style root
  motion possible, but do not implement retargeting or engine-managed root
  motion.
- A long-lived document retains the parsed glb; the normal pattern is
  extract-and-destroy. Open documents are invalidated by a root swap.

## Rejected alternatives

- **Live library handles in the Mesh / reference counting**: avoids copies,
  but adds dangling-handle and lifetime rules to `pose`; libraries are static
  and clip data is small, so copy-on-set won.
- **Merge all library clips into one flat name map**: `loco/Run` and
  `combat/Run` would collide; named slots are the point.
- **Default-library merge instead of replace**: leaves stale clips after a
  runtime swap; replace is the clean set semantics.
- **An engine `attach()`/scene-graph node**: conflicts with the immediate-mode
  model and duplicates transforms the script already composes.
- **A separate Skeleton resource**: the skeleton remains implicit in the Mesh
  (ADR 0017); only joint names and matrices become queryable.
- **Raw skeleton construction in F15**: no concrete need; skeletons arrive
  with the mesh. The library seam leaves procedural clip authoring additive.
- **Removing `loadMeshData`**: forces document lifetime management on every
  one-mesh caller and adds sample churn without a semantic benefit.
