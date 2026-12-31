# Design

## Context

See `proposal.md` for motivation and the `web-gallery` delta for required
behavior. The relevant constraints:

- `paletted-sprites` (ADR 0085) provides `loadIndexedImage(path)` returning
  `{ image, palette }`, `createTexture` for `indexed8` data (nearest-only, no
  mipmaps), a fixed 256×256 palette table with `setPalette(index, colors)`, and
  per-draw `palette` rows on `drawQuad`/`drawSprites`/billboards/particles.
- Curated sample directories are self-contained player resource roots; the
  gallery build derives mountable packs from directories with extra resources.
- Python asset generators in this repo use stdlib only and expose `--check`
  drift detection (for example `gen-radial-assets.py`).
- Gallery smoke clicks specific titles beyond the sequential run budget.

## Goals / Non-Goals

**Goals:**

- Show a real indexed PNG asset loaded through `loadIndexedImage`, not
  procedural `createImageData` pixels.
- Demonstrate both palette swaps (one texture, several rows) and live palette
  animation (`setPalette` updating a row the running draw uses).
- Keep the sample readable, public-API-only, deterministic to generate, and
  covered by native and web smoke runs.

**Non-Goals:**

- No engine/API additions or shader work.
- No golden scene, animation playback state, or persistent asset pipeline.
- No third-party pixel-art download.

## Decisions

### Authored 128×96 indexed PNG generated deterministically in-repo

The art is a compact pixel-art "palette cove": dithered sky, aurora ribbons,
moon/sun, clouds, layered mountains, cliffs with a lighthouse, water with
reflections, and a small sailboat. It uses 32 palette indices grouped by
semantic family (0–5 sky, 6–7 celestial, 8–9 clouds, 10–13 far mountains,
14–17 near cliffs, 18–23 water, 24–27 glints, 28–31 aurora). A committed
stdlib Python generator (`gallery/scripts/gen-palette-assets.py`) writes the
PNG with IHDR/PLTE/IDAT/IEND (color type 3, bit depth 8, non-interlaced, no
interlace, no tRNS needed) and has a `--check` mode.

Why authored in-repo: guarantees a genuinely indexed PNG with semantically
grouped indices (needed for coherent palette swaps), has clear CC0 provenance,
and avoids shipping a third-party asset whose original indices may be
unsuitable for palette animation.

Rejected alternatives:
- **Download an external indexed sprite:** uncertain license/provenance, and
  externally optimized palettes often scatter color families, making palette
  animation muddy.
- **Procedural pixels in `main.js` only:** explicitly does not use a real asset
  file and skips `loadIndexedImage`/PLTE/tRNS entirely.
- **Ship several pre-expanded RGBA PNGs:** larger files and no actual palette
  animation; the index texture would not be recolored.

### Four static themes plus a live interpolated palette row

`main.js` builds four 256-entry palette rows from readable HSL ramps:
Dawn, Noon, Dusk, and Midnight. Palette indices map to the semantic families
above, so each theme recolors sky/aurora/water/land coherently. At load:

- row 0 receives the decoded PNG's embedded palette (`asset.palette`);
- rows 2–5 receive the four static theme palettes;
- row 1 is the live palette, initialized to Dawn and updated in `update(dt)`
  (driven by `efx.time.now`) by interpolating between adjacent themes with a
  smoothstep and calling `setPalette(1, livePalette)`.

The render frame draws the same texture with row 1 as the large scene, row 0
as the source preview, rows 2–5 as a bottom row of four static palette-swap
thumbnails, and an 8×4 swatch grid fed from the current live row 1 colors.
This proves both swapping and animation without touching texture pixels.

Rejected alternatives:
- **Multiple indexed PNGs, one per mood:** defeats the "one index texture,
  many palettes" point and multiplies assets.
- **Only animating via tint/color multiplies:** changes brightness but cannot
  map index families to independent hues and would not demonstrate palette
  animation.
- **Updating palette rows only once at load:** no live animation; the user
  specifically asked for palette animation as a bonus.

### Curated pack, credits, catalog, and smoke integration

The sample follows existing curated conventions: manifest entry with category
`Textures`, generated catalog entry, and a derived mountable pack (because it
contains `palette.png` and `font.ttf`). The font is a byte-for-byte copy of
`text-showcase/font.ttf` (CC0 Kenney). `CREDITS.md` gains rows for both files
plus a recipe pointing at the generator and its `--check` command.

Smoke coverage lands in both layers: a native `smoke_showcase_palette` ctest
runs `--script` against the sample directory (proves resource-root loading and
top-level palette setup), and `tools/run_gallery_smoke.mjs` clicks **Palette
Animation** by title (proves the web bridge path and live runtime with no
console/page errors).

## Risks / Trade-offs

- Calling `setPalette` every frame re-uploads the palette atlas once per dirty
  frame by design; for one sample this is tiny and demonstrates the intended
  palette-animation workload.
- Integer 3× nearest scaling keeps the 128×96 art crisp; non-integer sizes are
  avoided for the large scene and thumbnails.
- Several animated palette colors are interpolated in RGB; smoothstep hides
  transitions and keeps every intermediate row valid.

## Migration Plan

No migration: additive sample, generator, manifest/docs, and tests. Existing
samples and API behavior are unchanged. Rollback is deleting the sample
directory, generator, manifest entry, catalog regeneration, credits rows, and
smoke registrations.
