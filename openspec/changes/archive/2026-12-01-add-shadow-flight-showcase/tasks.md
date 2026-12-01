# Tasks

## 1. Sample and catalog

- [x] 1.1 Create `gallery/samples/curated/shadow-flight/main.js` with the procedural forest, moving camera, starfighter, and `setShadows(true)`; add the “Shadow Flight” Showcase entry to `gallery/samples/curated/manifest.json`. Verify: `npm --prefix gallery run build` succeeds and the generated catalog includes `shadow-flight`.
- [x] 1.2 Add `smoke_showcase_shadow_flight` to `tests/CMakeLists.txt` (`--script;…/main.js;--root;…`). Verify: the test runs with exit 0 in a display-enabled build.

## 2. Scene quality

- [x] 2.1 Tune the corridor path, camera height/speed, tree density, fog, sun/fill lighting, and ship scale/bank so the flight reads as a low Star Fox-style pass through a stylized wood with visible moving tree and ship shadows. Verify: capture a short sequence on the verification server and inspect the shadow sweep; no trees in the center lane and no visible prop pop.
- [x] 2.2 Verify the sample is deterministic (seeded layout, time-only motion) and allocation-light (meshes/textures created once; no `Math.random`). Verify: two launches produce the same layout; a quick WebGL/gallery smoke run shows no console errors.

## 3. Verification and landing

- [x] 3.1 Run `npx openspec validate "add-shadow-flight-showcase" --type change --strict`, `npm --prefix gallery run check`, and `npm --prefix gallery run build`. Verify: all exit 0 and the catalog includes the new sample.
- [x] 3.2 Run `python3 tools/verify_remote.py gallery <branch>` and dispatch the four-target CI gate; iterate until green. Verify: the gallery smoke and the full matrix pass.
- [x] 3.3 Merge with `git merge --no-ff`, push `main`, archive the change, and confirm the Pages deployment publishes the new sample. Verify: the deployed gallery catalog includes “Shadow Flight” and the sample runs without console errors.
