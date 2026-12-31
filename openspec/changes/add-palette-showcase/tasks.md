# Tasks

## 1. Indexed PNG asset and generator

- [x] 1.1 Add `gallery/scripts/gen-palette-assets.py` (stdlib `struct`/`zlib`, no Pillow) that deterministically writes a 128×96 color-type-3, 8-bit, non-interlaced indexed PNG with a 32-color PLTE and semantically grouped palette-index families, supports `--check` drift detection, and generate `gallery/samples/curated/palette-showcase/palette.png`; verify the PNG decodes as indexed and the check passes.
- [x] 1.2 Copy the standard CC0 `font.ttf` from `gallery/samples/curated/text-showcase/` into `gallery/samples/curated/palette-showcase/`, add provenance rows for `palette.png` and `font.ttf` plus the deterministic-generator recipe to `gallery/samples/curated/CREDITS.md`, and verify the credited recipe matches the committed generator/asset.

## 2. Palette animation sample

- [x] 2.1 Implement `gallery/samples/curated/palette-showcase/main.js` using only the public API and standard ES6: load `palette.png` with `loadIndexedImage`, create a nearest/clamp indexed texture, set row 0 to the embedded palette, build and set four static theme rows (Dawn/Noon/Dusk/Midnight), build a live row 1 that interpolates and calls `setPalette(1, ...)` in `update`, and draw the large scene (row 1), source preview (row 0), four static swap thumbnails (rows 2–5), and a live palette swatch grid with text labels.
- [x] 2.2 Add the `palette-showcase` entry (title **Palette Animation**, category **Textures**) to `gallery/samples/curated/manifest.json`; regenerate the gallery catalog with `npm --prefix gallery run gen:catalog`; verify `gallery/src/samples/generated.json` includes the sample and its derived pack includes `main.js`, `palette.png`, and `font.ttf`.

## 3. Spec, smoke, and verification

- [x] 3.1 Keep the `web-gallery` spec delta in sync with the implementation and run `npx openspec validate "add-palette-showcase" --type change --strict`; verify it passes.
- [x] 3.2 Add `smoke_showcase_palette` to `tests/CMakeLists.txt` and an explicit **Palette Animation** click to `tools/run_gallery_smoke.mjs`; verify the native smoke passes locally or on the verification server and the gallery smoke reports the sample runs with no console/page errors.
- [x] 3.3 Run local checks: `python3 gallery/scripts/gen-palette-assets.py --check`, `npm --prefix gallery run check`, and the relevant native ctest/smoke; verify no API docs drift (`docs/api/` and `docs/js-api.md` remain untouched because the API is unchanged).
- [ ] 3.4 Commit and push the branch, run `python3 tools/verify_remote.py all feat/palette-showcase` per `AGENTS.md`, fix any failures, then dispatch the four-target GitHub Actions gate (`gh workflow run ci.yml --ref feat/palette-showcase`) and confirm all jobs pass.

## Workflow follow-up

- Merge on green with the repo's merge-message convention, archive the change with OpenSpec, and push.
