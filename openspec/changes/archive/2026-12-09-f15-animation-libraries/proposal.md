# Proposal

## Why

Rigs imported from glTF are end-to-end opaque: bone names are discarded, clips
target file-local node indices, and `pose()` throws away the joint world
matrices it computes. That blocks two concrete production needs:

1. **Bone attachments** — a weapon or other rigid part must follow a bone at
   runtime and swap without an attach/detach registry.
2. **Shared animation libraries** — a rigged mesh and its animations may live
   in different glTF files, and different meshes (outfits, body parts) that
   share a bone-name skeleton must be able to play the same clips.

The current one-shot `loadMeshData` API also makes the glTF container
invisible: extracting a mesh and its animations reparses the file, and there
is no seam for future extraction of embedded images or materials.

## What Changes

- **Explicit glTF document**: `efx.graphics.loadGltf(path)` returns a
  native-backed `GltfDocument` exposing `meshNames` / `animationNames` and
  `createMeshData()` / `createAnimationLibrary()` extraction. Extracted
  resources deep-copy their data, so the document can be destroyed
  immediately after extraction.
- **Animation libraries**: a new native-backed `AnimationLibrary` resource
  holds clips whose channels target **bone names**, not file-local node
  indices. `efx.graphics.loadAnimationLibrary(path)` is the one-shot loader.
- **Mesh-scoped library slots**: `Mesh.setAnimationLibrary(lib, name = '')`
  copies and rebinds clips into the mesh. The empty name is the default
  library; its clips are addressed bare (`'Run'`). Named libraries are
  addressed Godot-style (`'loco/Run'`). `Mesh.removeAnimationLibrary(name)`
  drops a slot. Runtime replacement is the same `set` call.
- **Default library replaces imported clips**: the mesh's own glTF clips are
  its initial default library; setting a new default library replaces them.
  Named libraries preserve the default.
- **Bone-name binding**: source channels are matched to the mesh's joints by
  exact bone name; unmatched channels are dropped. Bone-identical meshes can
  share one library even when their geometry differs. Same-name skeletons
  with a different rest pose are best-effort, not proportional retargeting.
- **Joint/skin matrix queries**: `Mesh.jointCount`, `Mesh.jointNames`,
  `Mesh.jointMatrix(nameOrIndex)` (joint-local → mesh space) and
  `Mesh.skinMatrix(nameOrIndex)` (`W · inverseBind`, bind space → posed mesh
  space), evaluated against the last `pose()` (or bind pose before the first
  pose) and exposed as fresh plain `Mat4` data.
- **Roadmap position**: this is a new orthogonal milestone, **F15 (animation
  libraries and rig queries)**, whose predecessors are F6 (glTF import) and
  F7 (CPU posing), both already gated.
- **Compatibility**: `loadMeshData` is retained as a thin convenience wrapper
  (`loadGltf` + `createMeshData` + destroy) with unchanged behavior and
  embedded clips. `loadMeshData` is not removed.
- **BREAKING (documented contract, not call removal)**: the `rig-import` /
  `skinning-animation` rule that the rig is strictly opaque and that clips
  are only implicit Mesh payload is deliberately reversed. No existing
  consumer function is removed or re-signed; `Mesh.pose` keeps accepting
  names and indices, and meshes with imported clips still work without any
  library call.

## Capabilities

### New Capabilities

- `gltf-document`: two-phase glTF container access — `loadGltf`, resource
  enumeration, mesh/animation extraction, independent extracted resources,
  document lifetime and root-swap invalidation, and the `loadMeshData`
  compatibility wrapper.
- `animation-library`: the external `AnimationLibrary` resource, clip
  extraction keyed by target bone name, mesh-scoped default/named slots,
  copy-on-set rebinding, Godot-style clip addressing, runtime replacement and
  removal, and the `loadAnimationLibrary` convenience loader.

### Modified Capabilities

- `feature-roadmap`: add orthogonal milestone F15 with its position,
  predecessors, scope, and verification gate.
- `rig-import`: preserve glTF joint/node names in the rig payload; replace the
  "rig payload is opaque / no script surface" requirement with an implicit
  skeleton that is queryable by name.
- `skinning-animation`: `Mesh.pose` accepts Godot-style default/named library
  addressing; add joint and skin matrix queries; restate the stateless
  skeleton rule so joint queries and external clip libraries are allowed.
- `js-api`: add `GltfDocument` and `AnimationLibrary` to the native-backed
  class list and query-property catalog; add `loadGltf` and
  `loadAnimationLibrary` to `efx.graphics`; add the new `Mesh` methods and
  update the method/typing requirements.

## Impact

- **C/resource**: `src/resource/gltf.c` gains a retained document and
  name-targeted clip extraction; `src/render/render.h`, `render_mesh.c`, and
  `skin.c` carry joint names, named clip slots, last-pose world matrices, and
  the query helpers.
- **API/bindings**: `src/api/api_3d.c` / `api_internal.h`, the shared
  `src/prelude/prelude.js`, `src/web/js/core.js`, and the Emscripten bridge
  gain the new classes, loaders, methods, and pose addressing.
- **Docs**: `docs/js-api.md` (guidelines), `gallery/src/api/efx.d.ts` (source
  of truth), regenerated `docs/api/`, `AGENTS.md` (F15 and repo pointers), and
  gallery samples/tests.
- **ADR**: new `docs/decisions/0076-animation-libraries-and-bone-queries.md`,
  indexed in `docs/decisions/README.md`; it amends the script-opacity
  constraints of ADR 0017/0033 without superseding their payload decisions.
  This ADR is required because the change settles a durable resource-model
  exception (external clip libraries, queryable joints, explicit container).
- **Dependencies**: none new; cgltf is already vendored. No new third-party
  library or codec is introduced.
- **Verification**: unit tests for document/library binding and matrix
  queries, a golden scene with two different meshes sharing one library plus a
  rigid bone attachment, web/desktop parity, and the full four-target gate.

## Non-goals

- Engine-side playback state (play/pause/stop/clock), animation layers, or
  state machines; the script still owns time.
- GPU/vertex-shader skinning, IK, dual-quaternion skinning, morph targets, or
  proportional/bone-axis retargeting.
- Root-motion extraction as an engine feature, especially animation on
  non-joint ancestors; the `jointMatrix` query enables the three.js-style
  manual recipe, and a Godot-style designated root track is a future change.
- Engine-managed attachment state or a scene graph; attachments stay
  script-composed draw transforms.
- Raw skeleton construction or procedural clip editing; only the API seam is
  left open for later.
- Face-specific material or per-draw material overrides.
- Removing `loadMeshData` or changing `Mesh.pose`'s existing name/index
  behavior for the default library.
