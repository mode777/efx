# Design

## Context

See `proposal.md` — Why. The relevant current constraints:

- All textures flow through one render registry (`src/render/render_texture.c`,
  `tex_slot`) and one Sokol sink (`pipe_create_texture`/`pipe_update_texture`
  in `src/platform/pipeline.c`), both hardcoded to RGBA8 (`w*h*4` bytes,
  `SG_PIXELFORMAT_RGBA8`, CPU 2×2 box mip chain).
- `ImageData` and its wire/bridge storage (`efxjs_imagedata`, web `img_slot`)
  hold only `pixels`, `w`, `h`, `alive`; the prelude validates
  `CreateImageDataOptions.format` against `'rgba8'` only even though the field
  is already reserved in `gallery/src/api/efx.d.ts`.
- The canned quad program (`shaders/quad.glsl`) is the single render path for
  2D quads/shapes, `drawSprites`, `drawBillboard`, and particles. It has no
  uniform block and one texture/sampler pair at binding 0. `pipeline.c`
  selects `quad_pip[blend]`/`bill_pip[blend]`; `draw_textured()` binds one
  view/sampler and draws a vertex range.
- Display-list records carry a texture handle plus blend/clip/viewport state;
  `efx_render_runs`/`efx_render_billboard_runs` coalesce consecutive records
  sharing texture + blend + clip (+ depth-test for billboards).
- `loadImage` decodes with stb_image forced to 4 components
  (`src/resource/image.c`), so PNG PLTE indices are lost. miniz is already
  linked into `efx_core` for the zip resource provider.
- `efx_render_reset`/game swap tears down game-owned textures and resets
  defaults; `efx_pipeline_rebind` recreates the engine white texture view on
  the live sink.

## Goals / Non-Goals

**Goals:**

- Add an 8-bit indexed texture format (`indexed8`, GPU `R8`) that flows through
  the existing ImageData → createTexture → Texture → display-list path.
- Provide one fixed engine-owned 256×256 RGBA8 palette table updated via
  `setPalette(index, colors)`, with a grayscale default so indexed images
  render without setup.
- Select the palette row per draw via a uniform, keeping consecutive
  same-palette indexed draws batched and leaving the RGBA8 shader path and
  existing goldens untouched.
- Decode indexed PNGs (PLTE + tRNS) to raw index bytes + palette colors in
  pure C using miniz, exposed as `loadIndexedImage(path)`.
- Keep all four targets and CPU-only `--script` mode consistent.

**Non-Goals:**

- 3D mesh material/alpha-mask palette support (indexed textures are rejected
  there); no glTF indexed import.
- Sub-byte PNG bit depths, interlaced PNG, or any decoder beyond indexed
  PNG color type 3 / bit depth 8.
- Per-vertex palette attributes, mixed-palette single draw calls, writable or
  growable palette counts, or palette resources/classes.
- Mipmaps or linear filtering for indexed textures.

## Decisions

### D1 — `indexed8` ImageData and R8 textures

- Extend `ImageData` with a stored format (`rgba8` default, `indexed8`);
  `createImageData` checks `w*h*4` vs `w*h` bytes and stores the format.
  `efxjs_imagedata`, the shared prelude validator, the native wire, and web
  `img_slot`/`efx_bridge_imagedata_*` carry the format.
- `efx_render_texture_create`/the sink's `create_texture`/`update_texture`
  gain an explicit format (or byte-width) argument. `pipe_create_texture`
  uploads `SG_PIXELFORMAT_R8` with `w*h` bytes and skips the mip-chain builder;
  `pipe_update_texture` uploads `w*h` bytes for R8. `pipe_tex` records the
  format so `efx_render_texture_format()` can answer texture-format queries.
- Indexed textures are nearest-only and single-level: `createTexture` rejects
  `filter: 'linear'` and `mipmaps: true` with `TypeError`, defaulting omitted
  filter to nearest. `dynamic: true` is allowed; `update()` requires a
  same-size `indexed8` ImageData (rgba8/other-size throws `TypeError`).
- Indexed textures are accepted wherever the quad shader samples a texture
  (`drawQuad`, `drawSprites`, `drawBillboard`, particle systems) and rejected
  with `TypeError` when bound as a mesh material map or alpha mask, because
  the RGBA material shader would otherwise show the index channel as red.
  RenderTargets and RGBA8 textures are unchanged.
- *Rejected: expand palette indices to RGBA8 on the CPU.* It would avoid
  shader work but costs 4× memory, cannot swap palettes without re-uploading
  pixels, and is not the requested second lookup.
- *Rejected: store the palette on the `Texture`.* It complicates retention
  and duplication when one index sheet is drawn with multiple palettes, and
  blocks the fixed 256-row shared table.

### D2 — Fixed 256×256 palette table and hidden atlas texture

- The render module owns one 256×256×4 CPU palette buffer (`palette[row][col]`
  RGBA8), initialized to the identity grayscale ramp for every row so palette
  0 is a usable default and unconfigured rows still render predictably. The
  buffer is fixed state in `render_state`, reset to the default ramp by
  `efx_render_reset` (game swap/reset) and preserved across normal frames.
- `setPalette(index, colors)` validates `index` (integer `0..255`, 256
  `Color` entries with the normal 3/4-component color acceptance), packs each
  channel to 0..255 (clamped like vertex color packing), writes the row
  atomically, and marks the atlas dirty. Invalid input throws before touching
  the buffer. In CPU-only runs the buffer is still updated; there is no GPU
  upload.
- The GPU side is an engine-owned hidden 256×256 RGBA8 dynamic texture created
  through the existing texture registry/sink, with fixed `clamp` wrap and
  `nearest` filter, managed like the white texture (`efx_render_palette_texture()`
  returns the hidden handle; `view_for_handle`/`sampler_for_handle` work
  unchanged). Before playback, if any row is dirty, the full 256 KiB mip-0 is
  uploaded once via `sg_update_image`; multiple `setPalette` calls in a frame
  coalesce into one upload. `efx_pipeline_rebind` recreates/rebinds the hidden
  texture and re-uploads the current CPU buffer after a game swap.
- Because the hidden texture is updated before playback, recorded draws see
  setPalette calls made later in the same frame, matching dynamic-texture
  playback semantics.
- *Rejected: 256 separate palette textures or a 2D array texture.* One
  256×256 RGBA8 texture is 256 KiB, uses one binding, addresses by
  `(index+0.5)/256` and `(palette+0.5)/256`, and needs no array-layer
  support.
- *Rejected: per-draw row uploads / partial `sg_update_image`.* Sokol updates
  a full mip level; coalescing one 256 KiB upload per dirty frame is simpler
  and negligible at sprite workloads.

### D3 — Indexed shader program and pipelines

- Add a second fragment program to `shaders/quad.glsl` for indexed draws that
  reuses the existing `quad_vs` vertex output, with:
  - binding 0: index texture (`texture2D`) + its nearest sampler;
  - binding 1: palette atlas (`texture2D`) + fixed nearest/clamp sampler;
  - uniform block carrying the palette row (`vec4` component, floor/round to
    an integer 0..255);
  - `idx = floor(texel.r * 255.0 + 0.5)`,
    `puv = vec2((idx + 0.5)/256.0, (row + 0.5)/256.0)`,
    `frag_color = texture(palette, puv) * efx_color`.
  Regenerate `shaders/quad.h` with the pinned sokol-shdc (`-f sokol_impl`,
  same slang list as the other shaders); never hand-edit generated headers.
- `pipe_state` adds `quad_idx_shd`, `quad_idx_pip[3]`,
  `bill_idx_pip[3]` (same blend/depth states as the existing quad/bill
  pipelines, binding the indexed shader). The existing `quad_pip`/`bill_pip`
  and their shader are untouched, so RGBA8/text/shape/physics-debug draws
  stay bit-identical.
- `draw_textured` (or a sibling helper) chooses the indexed pipeline when
  `efx_render_texture_format(handle)` is indexed, binds the hidden palette
  view/sampler at binding 1, and applies the palette-row uniform before
  `sg_draw`. Entry points in `play_records` pass the record palette through.
- *Rejected: one unified shader with a mode uniform/flag.* It would add a
  second binding, a uniform upload, and a branch to every 2D draw (including
  shapes, text, particles, billboards) and risks existing goldens; the
  separate fragment program keeps the hot legacy path untouched. Both share
  the vertex stage and record format.
- *Rejected: per-vertex palette attribute.* The palette index is required to
  be a uniform; per-vertex encoding would let mixed palettes batch but adds
  vertex data and shader require interpolation, contrary to the chosen
  batching model.

### D4 — Per-draw palette in records and batch runs

- Add `palette` (uint8, 0..255, default 0) to:
  - `efx_quad_record` (drawQuad and every drawSprites entry, from the
    drawQuad option or the drawSprites batch-level opts);
  - `efx_billboard_record` (from drawBillboard opts);
  - particle records / particle system config (createParticleSystem opts and
    `ParticleSystem.set`), snapshotted into `efx_particle_record` at
    `drawParticles` record time.
- Validation is shared prelude/native per existing conventions: non-number or
  non-integer → `TypeError`/`RangeError` appropriate to the existing
  hot-path rules; out-of-range integer → `RangeError`; failure records/creates
  nothing. For RGBA8 textures the option is accepted but ignored for
  rendering and run keys.
- Run coalescing: `efx_draw_run` and `efx_billboard_run` add `palette`; for
  indexed runs the palette must match to extend a run. For RGBA8 records the
  key normalizes palette to 0 (or skips the comparison) so existing batching
  is unchanged. The palette index stays a per-run uniform; a palette change
  inserts a run boundary.
- *Rejected: frame-state setter (`setPaletteIndex`).* The requirement is
  per-draw selection; per-draw options are explicit and do not add hidden
  frame-local state. Blend remains the only related frame default.

### D5 — Indexed PNG loader (`loadIndexedImage`)

- Add a pure-C decoder beside `efx_image_decode` in `src/resource/image.c`
  (prototype in `image.h`): parse PNG signature/chunks, require IHDR color
  type 3 (indexed), bit depth 8, non-interlaced (`interlace == 0`), read PLTE
  (up to 256 entries) and optional tRNS, concatenate IDAT payloads, inflate
  with the vendored miniz zlib API, unfilter scanlines (filters 0–4 with
  bpp = 1), and emit `width*height` index bytes plus a 256×4 RGBA palette
  (PLTE RGB, tRNS alpha or 255, unused entries `[0,0,0,0]`). Validate chunk
  bounds, dimensions, and expected decompressed size to avoid overflows;
  corrupt/unsupported inputs return a decode error and no partial result.
- Add `efx.graphics.loadIndexedImage(path)` on both runtimes: native
  `api_resource.c` returns a plain JS object `{ image, palette }` with a live
  `indexed8` `ImageData` (constructed with the new format) and 256 `Color`
  arrays; web `bridge_resource.c` commits an image slot with the indexed
  format and hands palette bytes back to JS (`audio.js`) to shape the same
  object. Errors follow the existing loader contract (resource error codes /
  `-100` decode / `-5` OOM mapped to `Error`, non-string path `TypeError`).
- `loadImage` remains unchanged (stb → RGBA8). `createImageData(..., { format:
  'indexed8' })` + `efx.io.loadData` remains available for raw prebaked data.
- *Rejected: stb_image for indexed decode.* stb resolves PLTE into RGB/RGBA,
  losing indices and duplicate palette entries; no configuration exposes raw
  indices.
- *Rejected: vendor another PNG decoder.* miniz already supplies inflate,
  and only a small chunk/filter reader is needed for indexed PNG; avoids a new
  pinned dependency.
- *Rejected: prebake-only tooling.* It pushes a mandatory step onto every
  asset pipeline; the decoder is small and shared across all targets.

### D6 — Documentation, ADR, and resource exposure

- The palette table is fixed value state, not a script resource: it adds no
  native-backed class, no GC-managed handle, and no slot bank (lights remain
  the only slot bank). Indexed textures reuse `ImageData` and `Texture`;
  loaders return a plain JS object holding those existing resources.
- Add `docs/decisions/0085-paletted-sprites.md` (indexed R8 textures,
  fixed 256×256 palette atlas, per-draw uniform palette + batching, separate
  indexed canned shader program, miniz-based PNG index reader) and index it in
  `docs/decisions/README.md`.
- Update `docs/js-api.md` guidelines (persistent palette state vs frame-local
  render state, indexed texture restrictions, palette per-draw option,
  fixed-limit entry), `gallery/src/api/efx.d.ts` (format union, options,
  `setPalette`, `loadIndexedImage`, result type), and regenerate `docs/api/`,
  `llms.txt`, and `llms-full.txt` via `npm --prefix gallery run docs:markdown`.

## Risks / Trade-offs

- **[Shader regeneration needs the pinned sokol-shdc binary]** → Use the
  existing CMake `regen_shaders` path / pinned `sokol-tools-bin` per ADR 0021;
  commit only the regenerated `shaders/quad.h` and verify it matches the
  source in CI as today.
- **[R8 sampling/precision differs subtly across GL/D3D11/Metal]** → Sample
  nearest and reconstruct the index with `floor(r * 255 + 0.5)`; add a golden
  scenario on all drivers that checks index edges (0/1/254/255) and palette
  boundaries across rows.
- **[Palette row alternation causes one draw call per palette change]** →
  Expected: the palette index is a uniform. Document that same-palette runs
  batch; scripts should group same-palette draws. Per-vertex palette is a
  future alternative if needed.
- **[Full 256 KiB palette upload on a dirty frame]** → Only occurs when
  `setPalette` runs, once per frame; negligible compared with draw work.
  Dirty-flag coalescing avoids per-call uploads.
- **[Indexed textures accidentally used as 3D maps or text input]** → Reject
  indexed textures at material-map/alpha-mask binding; quad-shader paths
  handle them explicitly; keep text atlas internal RGBA8.
- **[Game swap leaks old palette state or stale GPU atlas]** → Reset the CPU
  palette buffer in `efx_render_reset`/defaults and recreate/re-upload the
  hidden texture in `efx_pipeline_rebind`; test the swap-reset scenario.
- **[PNG decoder mis-handles corrupt input or filter math]** → Bound-check
  every chunk/inflate output, implement all five PNG filters with byte stride
  1, add unit fixtures for each filter plus tRNS, duplicate palette colors,
  and rejection cases.

## Migration Plan

No data or script migration required: `format` defaults to `'rgba8'`,
`loadImage` is unchanged, and `palette` defaults to `0` with RGBA8 draws
ignoring it. Existing goldens must remain pixel-identical. Ship behind normal
change flow (branch, verification server, four-target CI gate); rollback is
reverting the change since no persistent format on disk changes.

## Open Questions

None — the per-draw palette, fixed 256×256 palette atlas, grayscale default,
indexed-only sampling rules, and miniz-based indexed PNG reader are settled by
the specs above. Implementation-level details (exact validation error strings,
which unit test file hosts each case) can follow existing conventions during
apply.
