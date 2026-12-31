# Proposal

## Why

Sprites and other 2D art are stored as RGBA8 textures today, which costs four
bytes per pixel and makes palette swaps or palette animation require rewriting
the sprite art itself. Retro-style art and palette-driven effects are a natural
fit for EFX's fixed-function renderer: store an 8-bit palette index per texel,
look the color up in a shared palette table, and let scripts switch palettes
per draw while consecutive draws using the same palette stay batched.

The engine already reserves `CreateImageDataOptions.format` for future formats
and routes all 2D quads, sprites, billboards, and particles through the single
canned quad shader, so the feature can share the existing texture, display-list,
and run-batching machinery. The one missing asset path is getting raw palette
indices out of an indexed PNG; `loadImage` uses stb_image, which resolves the
PNG palette to RGBA and discards the original indices.

## What Changes

- **Indexed image format.** `createImageData(width, height, pixels, { format: 'indexed8' })`
  stores one byte per pixel (a palette index `0..255`); `format` still defaults
  to `'rgba8'` and `loadImage` keeps returning RGBA8. `createTexture` uploads
  indexed data as `R8`, samples it nearest-only, rejects `mipmaps: true` and
  `filter: 'linear'`, supports `dynamic: true` with format-matched `update()`,
  and rejects indexed textures where 3D material maps/alpha masks expect RGBA.
- **Fixed palette table.** The engine owns one 256×256 RGBA8 palette atlas
  (256 palettes × 256 colors; row = palette, column = color index) initialized
  to an identity grayscale ramp (so palette 0 is a usable default). The new
  `efx.graphics.setPalette(index, colors)` replaces one palette row with 256
  `Color` entries; changes are visible to draws played after the call and
  persist until the game is swapped/reset.
- **Per-draw palette selection.** `drawQuad`, `drawSprites` (batch-level opts),
  `drawBillboard`, and `createParticleSystem` / `ParticleSystem.set` accept an
  integer `palette` (`0..255`, default `0`). Indexed draws resolve the palette
  color through the shared atlas in a second canned shader program; the
  palette index is a per-run uniform. Consecutive indexed draws sharing
  texture, blend, clip, and palette batch together; RGBA8 draws and goldens
  keep the existing path unchanged.
- **Indexed PNG loader.** `efx.graphics.loadIndexedImage(path)` decodes indexed
  PNGs (color type 3, bit depth 8, non-interlaced, PLTE + optional tRNS) to
  `{ image, palette }`: an `indexed8` `ImageData` holding the original indices
  and 256 palette `Color` entries. It uses a small PNG chunk reader plus the
  already-vendored miniz zlib inflate; `loadImage` remains unchanged for RGBA
  and palette-expanded use.
- **Docs and records.** Update `docs/js-api.md`, the type declaration
  `gallery/src/api/efx.d.ts`, and regenerate `docs/api/`, `llms.txt`, and
  `llms-full.txt`; add a new ADR `docs/decisions/0085-paletted-sprites.md`
  indexed in `docs/decisions/README.md`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `2d-layer`: adds the `indexed8` image format and R8 texture rules, the
  engine-owned palette table, per-draw palette selection for quads/sprites,
  and palette-aware run batching.
- `billboards`: adds the per-draw `palette` option and includes the resolved
  palette index in billboard run batching.
- `particles`: adds the particle system `palette` option (creation, `set`, and
  draw-record snapshot).
- `resource-loading`: adds `loadIndexedImage` for indexed PNG assets with
  palette extraction.
- `js-api`: adds `setPalette` and `loadIndexedImage` to the `efx.graphics`
  surface, documents the fixed 256×256 palette table and per-draw palette
  options, and requires the generated reference/type-document updates.

## Impact

- Code: `src/prelude/prelude.js`, `src/api/api_2d.c`, `src/api/api_particles.c`,
  `src/api/api_resource.c`, `src/api/api_internal.h`, `src/runtime/runtime.c`,
  `src/render/render.h`, `src/render/render_texture.c`,
  `src/render/render_records.c`, `src/render/render_internal.h`,
  `src/resource/image.c` / `image.h`, `src/platform/pipeline.c`,
  `src/web/bridge_render2d.c`, `src/web/bridge_resource.c`,
  `src/web/js/audio.js`, `src/web/js/core.js`, `shaders/quad.glsl` and the
  regenerated `shaders/quad.h`.
- Script API: `createImageData` gains `'indexed8'`; `createTexture` gains
  indexed-texture rules; `setPalette` and `loadIndexedImage` are added;
  `drawQuad`, `drawSprites`, `drawBillboard`, `createParticleSystem`, and
  `ParticleSystem.set` accept `palette`. Existing RGBA8 behavior, `loadImage`,
  and default palette 0 keep current scripts source-compatible.
- Rendering: a second canned quad-shader program and pipeline set for indexed
  textures plus one engine-owned 256×256 dynamic palette atlas; existing RGBA
  quad/billboard pipelines stay unchanged.
- Fixed limits: the palette table is fixed engine-owned state (256 palettes ×
  256 colors), not a resource class or script-visible slot bank; palette state
  resets on game swap/reset.
- Platform behavior: `SG_PIXELFORMAT_R8` and RGBA8 palette sampling work on
  GL/GLES3, D3D11, Metal, and web GLES3; no new dependency (miniz is already
  linked into `efx_core`).
- Decisions: new ADR `docs/decisions/0085-paletted-sprites.md`; index row in
  `docs/decisions/README.md`.
- Verification: headless C unit tests for format/palette/batching/PNG decode,
  native and web golden/unit coverage, docs generation checks, and the normal
  four-target CI gate.

## Non-goals

- No 3D mesh material-map palette support: indexed textures used as material
  maps or alpha masks are rejected; glTF-imported textures remain RGBA8.
- No support for indexed PNG sub-byte bit depths (1/2/4), interlaced (Adam7)
  PNGs, 16-bit PNGs, or other indexed image formats in `loadIndexedImage`.
- No palette index as a per-vertex attribute or mixed-palette single draw call;
  the palette index stays a uniform.
- No growable palette count, per-texture palette ownership, palette resource
  class, script-visible slot bank, or persistence across game swaps.
- No mipmaps, linear filtering, or mip-aware palette lookup for indexed
  textures.
- No shader-authored palettes or script shaders; the palette lookup is an
  engine-owned canned shader path.
