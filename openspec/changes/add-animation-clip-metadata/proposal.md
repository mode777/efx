# Proposal

## Why

F19 is the next item on the post-F14 roadmap: B1/B2 passed their four-target
gates and F17/F18 are complete and archived. An `AnimationLibrary` exposes only
`clipNames`; consumers must keep their own manifest to know how long a clip
runs or how many tracks it has. That manifest is redundant with the glTF data
the engine already parsed, and it drifts whenever an asset changes. Timeline
UIs, clip pickers, progress bars, and cycle timing need this metadata from the
library itself.

## What Changes

- Add a read-only `EfxAnimationLibrary.clipInfo` array parallel to
  `clipNames`, one entry per clip in source order. Each entry is
  `{ name, duration, trackCount }`:
  - `duration` is the clip length in **seconds**, the latest sample time
    across the clip's surviving tracks; `0` when a clip has no tracks or no
    keyframes.
  - `trackCount` is the number of tracks (animation channels) after
    extraction drops channels whose target node has no name.
  - `name` repeats the corresponding `clipNames` entry so one record is
    self-describing.
- The metadata is a fresh snapshot on every property read, like `clipNames`;
  mutating the returned array or records never changes the library.
- The values are computed by the engine from the retained clip data, so no
  external manifest, extra load call, or new GPU/CPU resource is introduced.
- `GltfDocument.createAnimationLibrary()` keeps its signature and behavior;
  the library it returns now also carries the computed metadata.
- Type the API in `gallery/src/api/efx.d.ts` with a new `AnimationClipInfo`
  value interface, extend the type test, update `docs/js-api.md`, and
  regenerate the committed `docs/api/` reference (plus `llms.txt` /
  `llms-full.txt`).
- Add unit tests over imported libraries, portable script tests on desktop and
  web, and cross-runtime parity; no golden scene is required because no
  rendering behavior changes.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `animation-library`: adds read-only per-clip metadata
  (`clipInfo`/`AnimationClipInfo`), its duration and track-count definitions,
  empty-input behavior, and fresh-snapshot semantics.
- `gltf-document`: extraction now records and exposes each clip's duration and
  surviving track count, computed after unnamed-target channels are dropped.
- `js-api`: exposes `AnimationClipInfo` and `EfxAnimationLibrary.clipInfo` in
  the declaration, type document, and generated reference contract.

## Impact

- Engine: add a shared metadata helper over `efx_animation_library` /
  `efx_anim_lib_clip` (declaration in `src/render/render.h`, implementation
  beside the existing clip helpers) and expose it through
  `src/api/api_animation.c` as the `clipInfo` getter on the
  `AnimationLibrary` prototype.
- Web: expose the same values through `src/web/bridge_render3d.c` and the
  `EfxAnimationLibrary` class in `src/web/js/core.js`, so desktop and web
  return identical records and errors.
- Docs: `gallery/src/api/efx.d.ts`, `gallery/src/api/efx.type-test.ts`,
  `docs/js-api.md` (resource table and glTF/library section), generated
  `docs/api/`, `llms.txt`, and `llms-full.txt`.
- Tests: `tests/unit/resource_tests.c` for duration/track-count computation
  (including empty clips, dropped unnamed targets, and CUBICSPLINE
  approximation), a portable script (`tests/scripts/s_f19.js` or an extension
  of `s_f15.js`) registered for desktop and web in `tests/CMakeLists.txt`,
  and the existing four-target gate.
- No new third-party dependency is introduced, so no dependency evaluation is
  required by the roadmap rule.

## Non-goals

- No loop/playback metadata: glTF animations carry no loop flag, and looping
  remains a script policy expressed through `PoseSample.time` wrapping.
- No per-track names, target lists, interpolation flags, or per-mesh bound
  track counts; `trackCount` is the library clip's surviving channel count
  before bone-name binding.
- No metadata on clips embedded in a `MeshData`/`Mesh`; F19 covers
  `AnimationLibrary` resources only.
- No changes to `clipNames`, `setAnimationLibrary`, clip addressing, posing,
  playback state, loaders, or document lifetime.
- No async/incremental loading (F20) or other roadmap work.

## ADR

No ADR — this is an additive read-only query over data the engine already
retains. It adds no new state, synchronization, resource lifetime, or
cross-cutting renderer invariant, so the durable-decision bar is not met.
