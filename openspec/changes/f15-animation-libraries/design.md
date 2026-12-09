# Design

## Context

See `proposal.md` — Why. F6c carries an `efx_rig` from `MeshData` into `Mesh`
(joint node indices, joint parents, inverse bind matrices, and clips whose
channels target file-local node indices); F7 evaluates that rig on the CPU and
frees the joint world matrices after writing the posed vertex buffers. The
importer is one-shot: `loadMeshData` opens, parses, extracts one mesh, and
discards the `cgltf_data`. The relevant behavior contracts are
`openspec/specs/gltf-import`, `rig-import`, `skinning-animation`, and
`js-api`.

Constraints that shape this design:

- No engine playback state: the script owns the clock (ADR 0035, F7).
- No separate skeleton resource or scene graph; the skeleton stays an implicit
  Mesh payload (ADR 0017).
- Fixed-function consumer API; CPU skinning; no new shader or vertex layout.
- Native-backed resources are opaque classes with explicit `destroy()` and a
  GC-finalizer backstop (ADR 0011/0012).
- The engine runtime is single-threaded, and the resource root may be swapped
  in place on native (ADR 0057).

## Goals / Non-Goals

**Goals:**

- A retained glTF document with independent mesh/animation extraction.
- External clip libraries keyed by bone name and copied into mesh-scoped
  default/named slots.
- Godot-style addressing (`''` default, `'lib/Clip'` named) with runtime slot
  replacement.
- Read-only joint/skin matrix queries that make rigid bone attachments
  script-composable.
- Keep `loadMeshData` and existing `Mesh.pose` name/index behavior working.

**Non-Goals:**

- Playback state, clocks, crossfades, layers, or state machines.
- A `Skeleton` resource, scene graph, or engine attach registry.
- Retargeting, IK, morph targets, GPU skinning, or root-motion extraction from
  non-joint ancestors.
- Procedural clip/skeleton authoring.
- Per-draw material overrides.

## Decisions

### D1 — A retained `GltfDocument` owns the parse; extracted resources own deep copies

`loadGltf` creates a native-backed document that retains the parsed
`cgltf_data`, resource-root handle, path, and the existing decoded-image/
texture cache. `createMeshData` and `createAnimationLibrary` run the existing
build helpers against that data and deep-copy everything they return. The
document can therefore be destroyed immediately after extraction, and repeated
extractions are independent.

Alternatives considered:

- Keep only one-shot loaders and add `loadAnimationLibrary(path)`: loses
  parse-once and the future image/material seam; rejected.
- Return live views into the document: forces document lifetime onto every
  extracted resource; rejected.
- Reparse on every extraction: no document resource, but defeats the point;
  rejected.

A resource-root generation counter is checked on every document use. A root
swap increments it and invalidates live documents rather than allowing stale
`res`/path resolution. Documents are expected to be short-lived; this is the
only new lifetime hazard.

`loadMeshData` is reimplemented as load-document → extract → destroy. It stays
a convenience with bounded lifetime; `loadGltf` is canonical for more than one
resource. `loadAnimationLibrary` uses the same pattern.

### D2 — Preserve joint names in the rig

`efx_rig` gains a `char **joint_names` array parallel to `joint_nodes`,
copied from each glTF joint node's `name` (empty string when unnamed). Names
are preserved verbatim and in joint order; duplicate names are allowed and
resolve first-match. This is the single source for both `Mesh.jointNames` and
library channel binding. No source node hierarchy is retained beyond what the
rig already needs.

Alternative: store names only in the external library and map by node index.
Rejected because cross-file binding needs the **target** mesh's names, and the
target rig has no other name source.

### D3 — `AnimationLibrary` is skeleton-free and targets bone names

A library is a native-backed container:

```
AnimationLibrary
  clip[]            // name, channels
  channel[]         // target bone name, path, interpolation, times, values
```

`createAnimationLibrary` walks every glTF animation. A channel records the
target node's **name**; unnamed targets are skipped (they cannot bind across
files). Clip names use the glTF name or `clipN`. The library retains no skin,
joint hierarchy, or document. Clip data is copied, so the library can outlive
the document.

Alternative: keep node indices and a source-skeleton map. Rejected because it
would make the library file-bound and force retargeting infrastructure the
requirements do not need. Name binding is the Godot-style loose coupling.

### D4 — Mesh slots copy and rebind on `set`; the default slot replaces imported clips

Each mesh owns a slot table: a default slot (`''`) initialized from the mesh's
imported clips, plus named slots added later. `setAnimationLibrary(lib, name)`
add-or-replaces one slot:

1. Validate the mesh is live and rigged and the name is a string without `/`.
2. For every clip in the library, copy its metadata and rebind each channel's
   `target_name` to the receiver's `joint_nodes[joint]` by exact name.
3. Drop channels with no matching joint; keep the clip even if empty (it poses
   to bind), so names remain enumerable.
4. Free the previous slot's clips, then install the copy.

The default slot starts with the imported clips. Setting `''` removes and
replaces that entire set; setting a named slot never touches the default or
other slots. `removeAnimationLibrary('')` therefore clears imported clips.
This is the clean swap semantics; a merge would leave stale clips after a
runtime replacement. Users who want to keep imported clips use a named slot.

Pose resolution is done in the shared prelude before the existing pose wire:
the prelude resolves `clip` to a flat internal clip index (slot + name/index)
and sends the same `(clip, time, weight)` triples as today. Internal storage is
a flat clip array with a slot tag, not a separate resource per slot, so the
CPU pose path and `efx_skin_evaluate` stay unchanged.

Alternatives considered:

- Hold a live library handle in the mesh and resolve at pose time: no copies,
  but introduces retain/release, dangling-handle failures, and per-frame
  resolution; rejected for this use case because libraries are static.
- Merge all clips into one name-keyed map: collisions between `loco/Run` and
  `combat/Run`; rejected.
- Default-library merge instead of replace: makes runtime replacement
  ambiguous; rejected.

### D5 — Godot-style addressing rules

- `''` is the default slot; bare names and numeric indices address it.
- A string with `/` is `<library>/<clip>` split at the first slash.
- The default slot is checked first for an exact whole-string match, then the
  split is attempted. This preserves odd default clip names containing `/`
  without giving up named slots.
- Slot names may not contain `/`; the clip remainder may.
- Unknown name → standard `Error`; bad index → `RangeError`; wrong type →
  `TypeError`.
- Numeric indices are default-slot only; named clips are name-addressed.

### D6 — Retain the last pose's joint world matrices; `skinMatrix` is the attachment primitive

`efx_skin_evaluate` currently computes `W[]` and `M[] = W · IBM` and frees both.
The mesh gains a `joint_count × 16` `float` world cache updated on every
successful `pose`. Before the first pose, `W[j]` is reconstructed as
`inverse(IBM[j])` (already the F7 bind-local derivation), and
`M[j] = W[j] · IBM[j] = identity`.

- `jointMatrix` returns `W[j]`: joint-local → mesh space, for socket-style
  props composed with an offset.
- `skinMatrix` returns `M[j]`: bind space → posed mesh space, for rigid parts
  authored in the host's bind coordinates and for "a vertex fully weighted to
  this joint".
- Both return fresh column-major arrays; scripts compose the mesh draw
  transform themselves. This deliberately adds no attach state.
- A failed pose leaves the previous cache untouched (same as the posed
  buffers).

This is the three.js-style primitive: root motion on a joint is readable via
`jointMatrix`; engine-managed unrooting/delta extraction is a future change.
Ancestor-node channels remain ignored (the rig has no non-joint hierarchy).

### D7 — Resource classes and memory

`GltfDocument` and `AnimationLibrary` are native-backed classes. Both expose
idempotent `destroy()`, register with the GC finalizer, count their native
sizes toward GC pressure, and are finalized at teardown. Queries return fresh
plain data. Mesh slot copies are owned by the mesh and freed on slot
replacement, mesh destroy, and teardown. A library never retains a mesh, and a
mesh never retains a library.

### D8 — Cross-runtime surface

The shared prelude performs option validation, slot/name resolution, and the
Godot string split once; native bindings receive flat indices/handles. Desktop
quickjs registers the new classes and methods in the existing API table; the
web bridge exposes matching create/destroy/extract/query/pose functions. The
cross-runtime error catalog is extended in the same change so both bindings
emit byte-identical messages.

### D9 — Root motion stays script-side

F15 exposes `jointMatrix` but does not add root-motion state. Root tracks that
target a joint (`Hips`) are already in the pose and can be read by the script;
tracks on an ancestor above the skin remain dropped by the existing joint-only
rig. A Godot-style `root_motion_track` + unroot/delta API is a separate change.

### D10 — Record the resource-model exception in ADR 0076

ADR 0017/0033 deliberately kept clips and joints implicit/opaque. This change
reverses that constraint for a concrete use case while keeping the skeleton
implicit and adding no playback state. `docs/decisions/0076-animation-libraries-and-bone-queries.md`
records the decision, the rejected shared-library/attach-state alternatives,
and the root-motion boundary; `docs/decisions/README.md` marks it as amending
0017/0033 without superseding their payload decisions.

### D11 — Keep `loadMeshData`; add only additive loaders

Removing it would force every caller to manage document lifetime and would add
sample churn for no behavioral gain. It remains a wrapper with unchanged
behavior. The new API is additive except for the documented rig-opacity
reversal.

## Risks / Trade-offs

- **Per-mesh clip copies duplicate memory** → clips are times/values only,
  much smaller than geometry; `set` happens on load/swap, not per frame. If a
  huge library is shared by many meshes, the same public API can later share
  immutable backing internally without a script change.
- **Name binding is not retargeting** → same names plus a different rest pose
  can drift on translation tracks. Document the compatible-skeleton contract;
  no proportional compensation in F15.
- **Duplicate/unnamed bone names** → empty names never bind; duplicate names
  resolve first-match. Surface the names (`jointNames`) so content errors are
  visible; no silent skeleton rename.
- **`/` in clip names** → default lookup is exact-first, but a default clip
  whose name collides with a slot path is shadowed by the slot path only after
  the exact check. Document the first-slash rule.
- **Document root-swap lifetime** → generation invalidation + extract-and-
  destroy guidance; wrappers have no leak.
- **Retained world matrices** → `joint_count × 64` bytes per mesh (about
  6.4 KB for 100 joints); acceptable versus the posed vertex buffers.
- **Web bridge surface growth** → two new classes, several methods, and pose
  resolution; covered by cross-runtime error and behavior tests.
- **Root motion on ancestor nodes** → remains unsupported; community-standard
  clips animate a root joint, and the limitation is documented with the
  manual recipe.
- **`animationLibraryNames` empty default** → the default slot may exist with
  zero clips; the slot table, not the flat clip array, owns slot existence.

## Migration Plan

Additive for consumers: existing `loadMeshData` / `Mesh.pose` calls keep
working, and imported clips become the default library. Update the type
document, regenerate `docs/api/`, update `docs/js-api.md`, add the F15 roadmap
entry and ADR 0076, and add samples/goldens. Rollback is a branch revert; the
new resources and methods are additive at the script level, so no asset data
migration is required.

## Open Questions

None blocking. The face-material/per-draw-material question is explicitly out
of scope, and the root-motion ancestor design is deferred as a separate
change.
