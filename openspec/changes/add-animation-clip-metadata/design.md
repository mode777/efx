# Design

## Context

See `proposal.md` — Why. Current state that shapes the approach:

- An external library is a flat `efx_animation_library` of
  `efx_anim_lib_clip` records (`src/render/render.h`): each clip has a name, a
  `channel_count`, and channels with sampled `times`/`values`. It stores no
  duration or derived metadata, and the library is immutable after extraction.
- The desktop binding exposes `clipNames` as a fresh JS array on each read
  (`efx_js_lib_getClipNames` in `src/api/api_animation.c`).
- On web, `EfxAnimationLibrary` in `src/web/js/core.js` builds `clipNames`
  from `_efx_bridge_library_clip_count` / `_efx_bridge_library_clip_name`
  (`src/web/bridge_render3d.c`).
- `GltfDocument.createAnimationLibrary()` drops channels whose target node has
  no name before the library is built (`src/resource/gltf.c`), so the surviving
  channels are the only meaningful track set.
- Script-facing metadata is a query: no playback state, no per-frame work, and
  no new resource lifetime. The existing `AnimationLibrary` remains a
  GC-finalized opaque class with explicit `destroy()` (ADR 0011, ADR 0012).

## Goals / Non-Goals

**Goals:**

- One obvious, typed way to read every clip's name, length, and track count.
- Deterministic values computed once in C and mirrored bit-for-bit on web.
- Same source order and duplicate-name behavior as `clipNames`.
- Zero change to loading, addressing, posing, slot copying, or destruction.

**Non-Goals:**

- Designing a general animation-inspection API (track names, targets, keyframe
  counts, interpolation, loop flags).
- Exposing metadata for clips embedded in `MeshData`/`Mesh`.
- Caching metadata in the clip structs or changing the parse/extraction path.

## Decisions

### D1. One `clipInfo` array parallel to `clipNames`

`AnimationLibrary.clipInfo` is a read-only array of
`{ name, duration, trackCount }` records, indexed exactly like `clipNames`.
This gives callers a single linear pass for a clip picker or timeline, keeps
source order and duplicate names aligned, and avoids a second name-resolution
rule. `name` is repeated in each record so a record is usable on its own.

Alternatives rejected:

- **`getClipInfo(nameOrIndex)` method**: consistent with `jointMatrix`, but it
  adds a second clip-resolution path (duplicate names, unknown-name error) that
  must match `pose` forever, for no gain over array indexing.
- **Separate `clipDurations` / `clipTrackCounts` numeric arrays**: smaller
  payloads but forces callers to zip three parallel arrays and has no place to
  add a future field.
- **Replacing `clipNames` with `clipInfo`**: a breaking change to a shipped
  surface for no migration benefit.

### D2. Duration is the latest sample time across surviving tracks

`duration = max(last time of each channel)`, in seconds, `0` when there are no
channels or no keyframes. This is the natural wrap period for
`PoseSample.time`, which already wraps modulo the clip length, and it matches
what a timeline needs. It is computed from the stored times, so the
CUBICSPLINE-to-LINEAR approximation does not change it.

Alternatives rejected:

- **Last time minus first time**: gives a span rather than a wrap period and
  breaks the existing modulo semantics for clips whose first key is not at 0.
- **Per-clip stored duration at parse time**: adds a field and duplicate
  bookkeeping to both `efx_animation_clip` and `efx_anim_lib_clip`, including
  every copy path, to save an O(tracks) scan on an occasional query.

### D3. Track count is the surviving channel count

`trackCount` is `channel_count` after extraction drops unnamed-target
channels. It describes the library clip itself, not how many tracks will bind
to a particular mesh (bone-name matching happens later in
`setAnimationLibrary`). The docs state this explicitly so callers do not read a
per-mesh bound count into it.

Alternatives rejected:

- **Count source channels before dropping**: reports tracks the library does
  not contain and cannot play.
- **Count per-mesh bound tracks**: depends on the receiver mesh and would
  require a different, mesh-scoped API.

### D4. Compute on read in C; no stored state

A small shared helper over `efx_animation_library` (declared in
`src/render/render.h`) walks a clip's channels and returns duration; the
binding reads `channel_count` for the track count. The desktop getter builds
the JS array and records directly, matching the existing `clipNames` getter.
Cost is O(channels) on an occasional query, libraries are immutable, and no
new field, synchronization, or extraction work is required.

### D5. Web reads the same C values through the bridge

The web bridge gains per-clip duration and track-count accessors that call the
same C helper. `EfxAnimationLibrary` in `src/web/js/core.js` assembles
`clipInfo` from the bridge count/name accessors plus those two values. Keeping
the arithmetic in C avoids duplicated float logic and keeps desktop and web
byte-identical.

### D6. Read semantics mirror `clipNames`

Every `clipInfo` read allocates a fresh array and fresh records; mutating them
cannot affect the library. A destroyed library throws `TypeError` through the
existing liveness guard. No new error classes are introduced.

### D7. No ADR

This is additive read-only metadata over already-retained data. It creates no
durable invariant, state slot, cross-target coordinate rule, or lifetime
model, so the decision belongs in this change record rather than
`docs/decisions/`.

## Risks / Trade-offs

- [`trackCount` mistaken for a mesh-bound count] → Name it `trackCount`, not
  `boundTrackCount`, and document in `docs/js-api.md` and TSDoc that it is the
  library clip's surviving channels before bone-name binding.
- [Duration differs if a channel has no keyframes] → Define `0` for empty
  clips and compute from the maximum of per-channel last times, so an empty
  channel contributes nothing rather than a negative or NaN value.
- [Cross-runtime float drift] → Compute duration once in C and pass a double
  through both bindings; the script tests assert exact fixture values on
  desktop and web.
- [Metadata grows into an inspection API] → Keep this change to three fields;
  additional fields need a new change and a spec delta.

## Migration Plan

Additive only: no existing API changes, no asset or payload changes, and no
consumer migration. Archive syncs the three delta specs into their main specs.
Rollback is removing the new property, declaration entries, bridge accessors,
and tests.
