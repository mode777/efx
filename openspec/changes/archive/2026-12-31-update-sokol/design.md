# Design

## Context

See `proposal.md` for motivation. The pinned Sokol snapshot predates the
resource-update API overhaul: `src/platform/pipeline.c` creates dynamic
buffers/images with `.usage.dynamic_update`, calls `sg_update_buffer` in
playback, calls `sg_update_image` for dynamic textures, and builds mip chains
as per-level `sg_image_data.mip_levels[]`. The target snapshot removes those
APIs, replaces them with transient writes plus staging/copy functions, changes
`sg_image_desc.data` to one packed range, removes the `immutable` usage flag,
and adds validation (including defined-content checks). `sokol_audio.h` also
switches the Linux default to PulseAudio, and `sokol_app.h` includes cleanup
and key-event adjustments.

The render-layer sink (`efx_render_sink` in `src/render/render.h`) is the
boundary: all scripts, web bridge, headless/sink-less runs, and render tests
interact with buffers/textures through it. Keeping that seam's signatures and
semantics stable confines the Sokol migration to `src/platform/`.

Planning snapshot: Sokol master `3cfdd911c21bec5cdbc7d404bb46df07415c0605`
(2026-12-29). Re-confirm and record the exact snapshot in `vendor/README.md` at
apply.

## Goals / Non-Goals

**Goals:**

- Compile and run on the re-pinned Sokol with identical script-visible and
  rendered behavior (same goldens, error catalog, run modes).
- Migrate each resource class to the Sokol mechanism intended for it, not a
  blanket workaround.
- Isolate the change to the platform layer plus necessary vendor/docs edits;
  keep the render seam and headless tests intact.
- Leave the codebase ready to reconsider partial texture updates on top of the
  new copy primitives once green.

**Non-Goals:**

- No partial/region texture API, shadow textures, or changed `Texture.update`
  semantics. Existing exact-size full-update behavior is preserved.
- No new Sokol headers/backends (Vulkan, WebGPU, `sokol_cmdbuf`,
  `sokol_filedialog`), no shader-feature adoption, no sokol-tools-bin bump
  unless a required shader compile forces it.
- No Linux PulseAudio adoption, no new package dependency, no audio feature
  change.
- No new golden images or tolerance changes.

## Decisions

### D1 — Pin all four headers to one snapshot; migrate in place

Replace `sokol_app.h`, `sokol_gfx.h`, `sokol_glue.h`, `sokol_audio.h` together
with one recorded commit (ADR 0006). The migration edits stay in
`src/platform/pipeline.c` (plus `audio_backend.c` and, if the app API requires
it, `platform.c`/`capture.c`). Rejected: pinning a pre-removal intermediate
commit (misses fixes and is still an outage waiting to happen) and keeping
the old snapshot with a local backport (diverges from upstream and duplicates
the resource-update work).

### D2 — Map resource kinds to Sokol's intended upload paths

- **Frame-local streaming buffers** (`P.vbuf`, `P.inst_vbuf`, skinned posed
  vertex buffers, and any other buffer rewritten every frame before playback):
  create with `.usage.write_transient` (plus `.vertex_buffer`) and write via
  `sg_write_buffer_transient`. These are consumed for rendering in the same
  frame, so transient usage is the direct match and avoids a staging copy.
  Audit the playback order so each buffer is written in the frame before its
  first bind and never written after being bound in that frame (Sokol's new
  validation rule). If any buffer turns out to need persistence across frames,
  use a staging buffer + `sg_copy_buffer_to_buffer` instead.
- **Persistent texture updates** (`efx_render_texture_update`, palette/video
  updates and `Texture.update`): create textures with `.usage.copy_dst` and
  upload via a staging buffer (`staging_buffer + write_transient + copy_src`)
  using `sg_write_buffer_transient` followed by `sg_copy_buffer_to_image` with
  the full texture region. Use a platform-owned growable per-frame staging
  arena: append each upload at a 4-byte aligned offset, issue all
  `write_buffer_transient` calls, then issue the `copy_buffer_to_image` calls
  outside passes before playback. This preserves the existing full-replacement
  + coalesced-per-frame behavior and avoids per-texture staging buffers.
  Rejected: `sg_write_image_transient` + `sg_copy_image_to_image` (upstream
  recommends staging buffers as more flexible and potentially cheaper);
  direct CPU writes (no longer exist for persistent images).
- **Creation-time image data** (static textures, font atlases, palette atlas,
  glTF textures): keep `sg_make_image` with initial data. For mipmapped images
  pack the CPU box-filter chain into one contiguous, tightly packed blob for
  the new single-range `sg_image_desc.data` (levels in order; size computed
  from `sg_query_surface_pitch`/known widths) instead of per-level arrays.
  Rejected: `write_unsealed` per level for every texture (more plumbing and a
  seal step for no gain here; it remains an option if a non-contiguous source
  appears). Keep the CPU filter/determinism unchanged (ADR 0034).
- **Render targets and shadow pass:** drop `.usage.immutable`; rely on
  environment-default color/depth formats as before (ADR 0025). Audit all
  sampled attachments against the new defined-content validation; the shadow
  depth pass already sets `store_action = STORE`, and any uninitialized/dummy
  sampled image must be given defined content or explicit store behavior. Do
  not change render-pass semantics or attachment formats.
- **Views/pipelines/shaders:** keep the existing `sg_make_view`/sampler/
  pipeline descriptions; update only struct fields removed/changed by the
  re-pin. The committed canned shader header stays unchanged unless the new
  `sokol_gfx.h` refuses it; no new shader features.

### D3 — Keep Linux audio on ALSA for this change

Define `SAUDIO_USE_ALSA (1)` before including `sokol_audio.h` (in
`src/platform/audio_backend.c`, or via a platform compile definition) and keep
the existing `-lasound` link. This avoids `libpulse-dev` on CI and the
verification server and preserves current push-mode audio behavior. Rejected:
switching to PulseAudio now (adds a build/runtime dependency and expands the
change's blast radius; can be a follow-up once the baseline is green).

### D4 — `sokol_app` changes are adopted only as required

Keep EFX's existing `sapp_desc` and callback usage; adapt to renamed/removed
fields or new validation if needed. Do not adopt new features (touch/filedialog/
new key APIs). Check input tests/smoke behavior around the key-mapping and
`char_code` changes; any intentional behavior fix is recorded, not hidden in a
golden.

### D5 — Records and verification

- Amend ADR 0061's platform-side note (and its index summary row) to say the
  dynamic-texture upload mechanism is now Sokol's staging/copy path rather than
  `sg_update_image`; the script-visible dynamic opt-in/full-replace contract is
  unchanged. Add an analogous amendment to ADR 0035 where it names
  `sg_update_buffer` for pose uploads. No new ADR — ADR 0006 governs pinning.
- Verification: local headless ctest for engine logic, then the SSH server
  (`tools/verify_remote.py all`), then the four-target gate including native
  and web goldens. No golden changes expected. Because headless builds exclude
  Sokol, platform compilation and playback must be proven by the native/web
  builds and golden harness; add no success claims without those runs.
- Rollback: revert the snapshot + platform migration commits together. No data
  migration.

## Risks / Trade-offs

- **[New validation catches existing latent issues (undefined content, depth
  store actions, transient write-after-bind)]** → Run the full suite/goldens
  early on a branch; fix the platform-side lifecycle rather than disabling
  validation. Audit playback order for every write-transient buffer and every
  sampled image before dispatch.
- **[Streaming-buffer behavior changes (slot rotation, same-frame write
  ordering)]** → Keep per-frame write-before-bind discipline; compare goldens
  across all four targets; add or extend headless/mocked checks only where
  they can observe engine logic (the Sokol path is covered by native/web
  captures).
- **[Staging arena sizing / memory growth]** → Grow the arena on demand and
  survive allocation failure without corrupting prior frames; keep the
  per-frame reset/all-or-nothing upload behavior. If growth becomes complex,
  fall back to a bounded per-upload staging buffer as a simpler correct path.
- **[`sg_image_desc.data` packed layout breaks mip/texture tests]** → Keep the
  box-filter chain byte-identical and validate with existing mipmap goldens;
  pack level sizes explicitly rather than assuming contiguous allocations.
- **[PulseAudio default breaks Linux link/build]** → Covered by D3
  (`SAUDIO_USE_ALSA`); confirm build still links `asound` and that no
  `libpulse` include is pulled in.
- **[Upstream API drift during apply]** → Record the exact pinned commit in
  `vendor/README.md` and adapt only what that snapshot requires; do not chase
  later master changes mid-apply.
- **[Feature pressure to add region updates here]** → Explicit non-goal: keep
  `update(imageData)` semantics unchanged; record any opportunities from the
  new copy API in the change summary for the later re-evaluation.

## Migration Plan

1. Branch from green `main`; verify current baseline and confirm the target
   Sokol snapshot.
2. Replace the four headers + update `vendor/README.md`; compile to collect
   API breakages before editing behavior.
3. Migrate pipeline resources in reviewable steps: buffers → textures/staging →
   mip packing → render targets/passes → app/audio adaptations.
4. Run local headless tests, then SSH verification, then the four-target gate;
   iterate Linux → Windows → macOS as needed.
5. Land ADR amendments (0061, 0035) and merge on green; archive. Then
   re-evaluate partial texture updates against the new Sokol copy primitives.

## Open Questions

None blocking for this change. Whether the eventual texture-update design
keeps a CPU shadow or uses direct region copies is explicitly deferred until
after this migration is green.

## Applied audit and amendments (apply phase)

- **Resource mapping (task 1.2).**
  - Frame-local buffers (`P.vbuf`, `P.inst_vbuf`, per-surface `posed_vbuf`):
    `.usage.write_transient` + `sg_write_buffer_transient`. No streaming
    buffer needs cross-frame persistence: posed source data remains available
    on the CPU, so each surface uploads once per frame (tracked by a pipeline
    frame sequence) before first bind; the shadow pass is included. No
    `sg_copy_buffer_to_buffer` path is needed.
  - Dynamic textures (user `Texture.update`, palette, video): created with
    `.usage.copy_dst` and initial pixels; updates are written into a growable
    transient staging buffer (`.staging_buffer`, `.write_transient`,
    `.copy_src`) and copied with `sg_copy_buffer_to_image` at the start of
    `efx_pipeline_play`, after `efx_render_palette_sync` and before any pass.
    Multiple updates in a frame execute in call order (last copy wins); stale
    staged buffers retired during growth are destroyed after the copies.
  - Mipmapped creation images: the CPU 2×2 box chain is packed level-by-level
    into one contiguous tightly packed `sg_image_desc.data` range (level 0
    included); allocation failure degrades to one level. Static mesh/quad
    buffers keep initial-data creation.
  - Render targets/shadow: attachment usage unchanged; the 1×1 fallback depth
    image is given defined content by one clear+STORE depth-only pass at
    install (the shadow shader always samples slot 5). The real shadow map
    already stores depth. Capture injection fields use singular
    `mtl_texture`.
  - `sokol_app`: `sapp_acquire_swapchain` must be called once per frame; the
    platform caches `sglue_swapchain()` for the frame and reuses it across
    multiple default-surface passes (render-target segments), resetting at
    the start of each `efx_pipeline_play`. `sokol_audio.h` keeps ALSA via
    `SAUDIO_USE_ALSA (1)`.
- **ADR amendments (task 5.1).** ADR 0061 (+ README index row) now records the
  staging/copy platform upload path in place of `sg_update_image`; ADR 0035
  records the per-frame transient posed-vertex upload in place of
  `sg_update_buffer`. Script API, `docs/js-api.md`, `docs/api/`, and
  `efx.d.ts` are unchanged.
- **Texture updates remain deferred.** No region/partial update API or shadow
  memory was added; the new `sg_copy_buffer_to_image` region parameters are
  available for the post-migration re-evaluation.
