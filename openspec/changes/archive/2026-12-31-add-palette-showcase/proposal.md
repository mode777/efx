# Proposal

## Why

The `paletted-sprites` capability now supports indexed PNG loading, fixed
palette rows, and per-draw palette selection, but the gallery has no showcase
that exercises the complete path with a real shipped asset. Procedural demos
would prove the API mechanics without showing why it exists: one compact
indexed bitmap can be recolored and animated by changing palette rows instead
of rewriting texels.

A curated showcase gives visitors a tangible example of palette swaps and live
palette animation, and gives the gallery/player smoke coverage a real indexed
PNG asset loaded through `loadIndexedImage`.

## What Changes

- Add curated sample `gallery/samples/curated/palette-showcase/` (title
  **Palette Animation**, category **Textures**) with a real 128×96 indexed PNG
  pixel-art scene, `palette.png`, plus the standard CC0 Kenney `font.ttf` for
  labels.
- Add a deterministic stdlib-only generator,
  `gallery/scripts/gen-palette-assets.py`, that emits the indexed PNG (color
  type 3, 8-bit, non-interlaced, 32-color PLTE) with palette-index families
  for sky, celestial glow, clouds, mountains, cliffs, water, glints, and
  aurora; the script supports `--check` for drift detection.
- Implement the sample with public API only: `loadIndexedImage('palette.png')`
  → `createTexture(..., { wrap: 'clamp', filter: 'nearest' })`, then
  `setPalette` rows:
  - row 0: the PNG's embedded PLTE/tRNS palette;
  - row 1: a live palette re-interpolated among Dawn/Noon/Dusk/Midnight themes
    and re-uploaded with `setPalette` in `update`, so the same texture visibly
    cycles colors;
  - rows 2–5: the four static theme palettes.
  The frame draws the large scene with row 1, the source preview with row 0,
  four static swap thumbnails with rows 2–5, and a live swatch grid fed from
  the current row 1 colors.
- Register the sample in `gallery/samples/curated/manifest.json`, regenerate
  the catalog, record asset provenance/deterministic recipe in
  `gallery/samples/curated/CREDITS.md`, add a native player smoke test, and
  drive the sample explicitly by title in `tools/run_gallery_smoke.mjs`.
- Add a `web-gallery` requirement covering the catalog entry, real indexed
  PNG asset, deterministic generator, multi-row palette rendering, live
  palette animation, provenance, portability, and smoke coverage.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `web-gallery`: ADD a **Palette animation showcase sample** requirement
  covering the curated catalog entry, the shipped indexed PNG asset and its
  deterministic generator/credits, drawing one indexed texture through
  multiple palette rows (embedded, static swaps, and a live `setPalette`
  animation), and native/gallery smoke coverage.

## Impact

- **Code**: new
  `gallery/samples/curated/palette-showcase/main.js`, `palette.png`, and
  `font.ttf`; new `gallery/scripts/gen-palette-assets.py`;
  `gallery/samples/curated/manifest.json`; regenerated
  `gallery/src/samples/generated.json`; `tests/CMakeLists.txt`;
  `tools/run_gallery_smoke.mjs`. No engine, shader, renderer, prelude, or
  script-facing API changes.
- **Docs**: update `gallery/samples/curated/CREDITS.md` with the `palette.png`
  provenance/recipe and the reused CC0 font row. No change to `docs/js-api.md`
  or `docs/api/` because the script API is unchanged. No ADR — this is a
  curated content sample using the already-specified paletted-sprites API, not
  a durable architecture decision.
- **Verification**: `python3 gallery/scripts/gen-palette-assets.py --check`,
  `npx openspec validate "add-palette-showcase" --type change --strict`,
  `npm --prefix gallery run check`, the native `smoke_showcase_palette` ctest,
  gallery smoke by title, `python3 tools/verify_remote.py all
  feat/palette-showcase`, and the four-target GitHub Actions gate.

## Non-goals

- No new engine or script API, no palette shader/batching changes, and no
  indexed PNG decoder changes.
- No golden-image scene; this is an interactive/time-varying gallery showcase,
  not a deterministic capture baseline.
- No third-party art asset beyond reusing the already-credited CC0 Kenney
  font; the pixel-art PNG is authored in-repo.
- No runtime dependency on Python or the generator script; the generated PNG
  is committed and loaded as a normal sample asset.
