# 0085 — Paletted sprites: indexed8/R8 textures and a fixed 256×256 palette table

Status: Accepted (2026-12, change `paletted-sprites`)

## Context

Sprites and other 2D art are stored as RGBA8 today (four bytes per pixel),
which cannot express palette swaps or palette animation without rewriting the
art. The engine already reserved `CreateImageDataOptions.format`, routes all
quad, sprite, billboard, and particle draws through the one canned quad shader
(`shaders/quad.glsl`, ADR 0021), and carries one texture handle per display
record. True palette lookup needs raw palette indices preserved from indexed
PNGs; `stb_image` resolves PLTE entries into RGB/RGBA and discards them.

## Decision

- **Indexed8 format and R8 textures.** `createImageData(..., { format:
  'indexed8' })` stores one palette-index byte per pixel (`width * height`
  bytes); `createTexture` uploads it as `SG_PIXELFORMAT_R8` (`EFX_TEX_FORMAT_INDEXED8`
  in `src/render/render.h`). Indexed textures are nearest-only and single-level:
  `filter: 'linear'` and `mipmaps: true` throw `TypeError`; `dynamic: true`
  works with format-matched same-size updates. Indexed textures are accepted
  by the quad-shader sampling paths (`drawQuad`, `drawSprites`, `drawBillboard`,
  particles) and rejected with `TypeError` as 3D material maps or alpha masks,
  where the RGBA material shader would otherwise sample R8 as red.
- **Fixed palette table and hidden atlas.** The render module owns a fixed
  256×256 RGBA8 CPU table (row = palette 0..255, column = color index 0..255),
  initialized to the opaque identity grayscale ramp for every row; palette 0
  is the default. `efx.graphics.setPalette(index, colors)` writes one row of
  256 `Color` values atomically; the table is plain fixed state (no resource
  class or slot bank), reset on game swap/reset, and changes are visible to
  every draw played after the call. A hidden engine-owned 256×256 dynamic
  RGBA8 texture (clamp/nearest) mirrors the table through the normal texture
  sink, uploading the full mip-0 at most once per dirty frame before playback
  and recreating on `efx_pipeline_rebind` after reset.
- **Separate canned indexed shader program.** `shaders/quad.glsl` gains a
  second fragment program (`quad_idx`) sharing `quad_vs`, with binding 0 for
  the R8 index texture/sampler, binding 1 for the palette atlas and a fixed
  nearest/clamp sampler, and a palette-row uniform: `idx = floor(r*255 + 0.5)`,
  lookup at `((idx + 0.5)/256, (row + 0.5)/256)`, multiplied by `efx_color`.
  `pipe_state` adds `quad_idx_shd`, `quad_idx_pip[3]`, and `bill_idx_pip[3]`;
  the existing RGBA8 quad/billboard pipelines and shader are untouched so
  existing goldens remain identical. `draw_textured` selects the indexed
  pipeline and binds the atlas only for `EFX_TEX_FORMAT_INDEXED8`.
- **Per-draw palette uniform and run grouping.** `drawQuad`, `drawSprites`
  (batch-level opts), `drawBillboard`, `createParticleSystem`, and
  `ParticleSystem.set` accept `palette` (integer `0..255`, default `0`),
  snapshotted into quad/billboard/particle records. `efx_draw_run` and
  `efx_billboard_run` add `palette`; indexed draws coalesce only when texture,
  blend, clip, and palette match, while RGBA8 records normalize palette to 0
  so their batching is unchanged. The palette index stays a per-run uniform
  (no per-vertex palette attribute).
- **Indexed PNG decoder.** `efx_image_decode_indexed` in
  `src/resource/image.c` parses PNG chunks (IHDR/PLTE/tRNS/IDAT/IEND), requires
  color type 3, bit depth 8, non-interlaced, inflates with the already-vendored
  miniz zlib API, unfilters all five PNG filters with byte stride 1, and emits
  raw indices plus a 256-entry RGBA palette (tRNS alpha, unused entries
  transparent), validating chunk bounds/CRC and expected output size. It is
  exposed as `efx.graphics.loadIndexedImage(path)` returning `{ image,
  palette }` on desktop and web; `loadImage` stays RGBA8.

## Consequences

- Indexed sprites use one byte per texel in GPU memory plus a fixed 256 KiB
  palette atlas; palette swaps/animation only change palette uploads, not index
  data. Same-palette runs batch into one draw call; alternating palettes split
  runs by design.
- Indexed textures cannot use linear filtering, mipmaps, or 3D material maps;
  sub-byte/interlaced/16-bit indexed PNGs remain unsupported by
  `loadIndexedImage` (raw indexed files still flow through `efx.io.loadData` +
  `createImageData(..., { format: 'indexed8' })`).
- Regenerating `shaders/quad.h` requires the pinned sokol-shdc tool per ADR
  0021; the committed header changes while the RGBA8 shader path stays fixed.
- The palette table is engine-owned fixed state, not a resource class or slot
  bank; game swaps reset it to the default ramp.

## Rejected alternatives

- **CPU palette expansion at upload:** simpler renderer, but costs 4× memory,
  cannot swap palettes without re-uploading pixels, and is not the requested
  second texture lookup.
- **Palette stored on each `Texture`:** adds retention/duplication complexity
  when one index sheet is drawn with multiple palettes and prevents the fixed
  shared table with per-draw selection.
- **One unified quad shader with a mode-uniform branch:** adds a second
  binding, uniform upload, and branch to every 2D draw (including text and
  shapes) and risks existing goldens; a separate fragment program keeps the
  RGBA8 path untouched.
- **Per-vertex palette attribute:** would allow mixed palettes in one draw call
  but contradicts the chosen uniform/per-run batching model and needs extra
  vertex data.
- **stb_image for indexed PNGs / vendoring another PNG decoder / prebake-only
  tooling:** stb resolves PLTE to RGB and loses indices; miniz already provides
  inflate so only a small chunk/filter reader is needed; prebaking pushes a
  mandatory step onto every asset pipeline.
