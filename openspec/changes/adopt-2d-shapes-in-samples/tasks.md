# Tasks

## 1. Inventory and migration rule

- [ ] 1.1 Audit `gallery/samples/curated/` for every standalone solid 2D
  rectangle, circle, polygon, or line draw, including local `bar`/`rect`/`disc`
  helpers and direct `drawQuad(whiteTexture, ...)` calls. Classify each as
  migrate or leave (textured, gradient, glow, full-screen, particle, billboard,
  or effect). Verify: the audit list covers the known targets and records why
  every remaining white-texture draw stays.

## 2. Migrate the bar-helper games

- [ ] 2.1 Replace `game-neon-pong`'s `bar` helper and its call sites with
  `drawRect`; keep the glow quads, dashes, and gameplay unchanged. Verify: the
  sample still loads in the gallery smoke and its solid rectangles match the
  previous layout.
- [ ] 2.2 Replace `game-bloom-breakout` and `game-glow-gauntlet`'s `bar`
  helpers with `drawRect`; keep brick/gate colors, shake offsets, and glow
  effects unchanged. Verify: both game smoke entries still boot with no
  console/page errors.
- [ ] 2.3 Replace `input-playground`'s palette/selection `bar` uses with
  `drawRect` (or `drawCircle` for a ring if that is the cleaner expression);
  leave the particle squares and cursor effects on their batched quad path.
  Verify: the sample loads and the palette interaction still renders.

## 3. Migrate the gamepad tester

- [ ] 3.1 Replace `gamepad-tester`'s `rect` helper with `drawRect`, the stacked
  rectangle `disc` with `drawCircle`, and the outer/inner disc rings with
  `drawCircle({ mode: 'line' })` where they are true rings. Verify:
  `ctest -R smoke_showcase_gamepad` passes and the rendered controls retain
  their positions, hit layout, and gameplay behavior.
- [ ] 3.2 Confirm the trigger/bar zero-size cases now rely on the shape API's
  documented degenerate no-op instead of a local `w <= 0` guard; remove the
  stale comment about `drawQuad` rejecting non-positive sizes. Verify: the
  sample source no longer carries the obsolete guard/comment and still loads.

## 4. Migrate direct solid HUD draws

- [ ] 4.1 Replace `audio-showcase`'s white-texture meter/pad bars and
  `game-bot-arena`'s white-texture HUD bars with `drawRect`; keep their text,
  alpha pulses, and layout. Verify: `ctest -R smoke_showcase_audio` passes and
  Bot Arena still boots in the gallery smoke.
- [ ] 4.2 Replace `game-mini-golf`'s white-texture HUD bars and, if the audit
  classifies it as a standalone solid rect, `post-bloom-tv`'s white rectangle
  with `drawRect`. Verify: Mini Golf still boots in the gallery smoke; the
  post-bloom sample is unchanged outside the solid rectangle.
- [ ] 4.3 Audit the remaining curated samples after the known migrations and
  convert any leftover standalone solid-shape helper/draw. Do not convert
  particle quads, glow quads, or full-screen fades. Verify: a final source
  search finds no sample-local `bar`/`rect`/`disc` helper that only wraps a
  white-texture quad, and the audit exceptions are documented.

## 5. Catalog, build, and smoke

- [ ] 5.1 Regenerate the catalog and build the gallery:
  `npm --prefix gallery run gen:catalog`,
  `npm --prefix gallery run check`, `npm --prefix gallery run build`. Verify:
  `gallery/src/samples/generated.json` contains only the expected sample-source
  changes, the sample set/assets are unchanged, and the build passes.
- [ ] 5.2 Run the migrated samples through their player smoke cases and the
  headless gallery smoke (`node tools/run_gallery_smoke.mjs` after the player
  and gallery build); add a player smoke case for any migrated sample that has
  no existing case. Verify: every migrated sample boots, the game-sample loop
  passes, and there are no new console/page errors.
- [ ] 5.3 Run the full gate path: `npx openspec validate
  "adopt-2d-shapes-in-samples" --type change --strict`, commit, push, run
  `python3 tools/verify_remote.py all <branch>`, dispatch the four-target gate,
  and fix until green. Verify: all four targets pass and the diff contains no
  engine/API/docs files outside the intended sample and catalog changes.

## Workflow follow-up

- Apply `add-2d-shape-fills` and `add-2d-shape-strokes` first.
- Merge and archive this change after the sample/gallery smoke and four-target
  gate are green.
