# Proposal

## Why

The vendored Sokol snapshot (master @ `2e75443`, 2026-09-15) is about 500
upstream commits behind and, more importantly, upstream has completed a
breaking resource-update API overhaul since then. The old
`sg_update_buffer`/`sg_append_buffer`/`sg_update_image` functions and
`dynamic_update` usage flags that `src/platform/pipeline.c` uses have been
removed, replaced by transient writes plus staging/copy operations. EFX cannot
move to a current Sokol without a deliberate platform-layer migration, and the
new upload primitives are also the foundation for the deferred partial-texture
work. Other post-pin fixes include backend correctness, validation, event, and
shutdown improvements that are worth landing before more feature work.

## What Changes

- **Re-pin the four vendored Sokol headers** (`sokol_app.h`, `sokol_gfx.h`,
  `sokol_glue.h`, `sokol_audio.h`) to a fixed upstream commit (planning
  snapshot: master `3cfdd911c21bec5cdbc7d404bb46df07415c0605`, 2026-12-29) and
  update `vendor/README.md`.
- **Migrate resource updates in `src/platform/pipeline.c`:**
  - Per-frame streaming vertex/instance/skinned buffers move from
    `sg_update_buffer` + `usage.dynamic_update` to the new write-transient
    or staging+copies model, preserving allocation/reuse and per-frame upload
    behavior.
  - Dynamic textures move from `sg_update_image` + `usage.dynamic_update` to
    the persistent upload path (staging buffer + `sg_copy_buffer_to_image`,
    or write-unsealed/creation data where appropriate), keeping the existing
    full-texture `Texture.update(imageData)` contract and the single sink seam.
  - Mipmapped image creation adapts to `sg_image_desc.data` being one packed
    range (or uses `write_unsealed` per level) while keeping the deterministic
    CPU box-filter chain and image results identical.
- **Adapt to new/changed validation and API details:** removed `immutable`
  usage flag, image-description layout, view/pass expectations, content-defined
  checks, and any `sokol_app` API cleanups affecting the platform layer. Keep
  shadowing depth store actions and render targets valid.
- **Linux audio backend:** keep the current ALSA build/runtime behavior via
  `SAUDIO_USE_ALSA` (the new default is PulseAudio) so this change does not add
  a package/link dependency; note PulseAudio as a possible follow-up.
- **Record the durable mechanism change:** amend ADR 0061's platform-side note
  (and its index summary row) to say the upload sink now uses Sokol's
  staging/copy path rather than `sg_update_image`, and amend ADR 0035's
  analogous `sg_update_buffer` pose-upload note. The script-visible
  dynamic-texture contract is unchanged.
- **Verification:** pass the full four-target gate (all unit/script suites,
  golden harness and web compare, docs checks) before merging.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

None. The re-pin and migration are behavior-preserving: existing
`2d-layer`, `3d-core`, `render-targets`, `shadows`, `font-text`,
`video-playback`, `audio`, `input`, `player-runtime`, and `verification`
requirements remain the contract. `.openspec.yaml` sets `skip_specs: true`.
Partial/region texture updates are explicitly not included; they will be
re-evaluated after this change is green, using the new Sokol primitives.

## Impact

- **Vendor**: `vendor/sokol/sokol_gfx.h`, `sokol_app.h`, `sokol_glue.h`,
  `sokol_audio.h`; `vendor/README.md` pin/notes.
- **Platform code**: `src/platform/pipeline.c` (buffers, images, mip upload,
  render targets, passes), `src/platform/audio_backend.c` (ALSA define),
  and any `src/platform/platform.c` / `capture.c` adjustments for the newer
  `sokol_app.h` contract.
- **Render seam**: `src/render/render.h` / `render_texture.c` sink contract
  stays intact; only the platform implementation behind it changes. No
  script API, prelude, web bridge, or `docs/api/` changes.
- **Build**: no new dependency if the ALSA backend is kept via
  `SAUDIO_USE_ALSA`; otherwise `libpulse-dev` + `-lpulse-simple -lpulse` would
  be required. No change to `sokol-tools-bin`/shader generation unless a shader
  rebuild is required by validation.
- **Docs/records**: `vendor/README.md`; apply-phase amendments to ADR 0061
  (+ `docs/decisions/README.md` row) and ADR 0035; no new ADR (ADR 0006
  governs pins) and no `AGENTS.md` change unless a new invariant emerges.
  `docs/verification-server.md` only if the build environment changes.
- **Verification**: full four-target gate; expect identical golden images and
  no script-level changes. Any behavior drift is treated as a regression to
  resolve or document, not a re-baseline.
- **Dependencies**: independent of `update-vendored-libs` in code, though
  both touch `vendor/`; land `update-vendored-libs` first per the plan.

## Non-goals

- No partial/region texture update API, shadow texture memory, or other
  texture-update features; those are deferred until after this change and will
  be re-evaluated against Sokol's new copy primitives.
- No new Sokol headers (Vulkan/WebGPU backends, `sokol_cmdbuf.h`,
  `sokol_filedialog.h`, etc.), no Vulkan/WebGPU backend adoption.
- No switch to the PulseAudio Linux backend; no audio feature changes.
- No script-facing API changes, no changed error messages, no quickjs or other
  vendored dependency updates (`update-vendored-libs` handles those).
- No golden-image re-baseline unless a genuine upstream fix makes an old image
  wrong and the change records why.
