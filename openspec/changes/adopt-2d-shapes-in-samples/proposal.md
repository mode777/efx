# Proposal

## Why

Tiers 1 and 2 add shape fills, modal line mode, miter joins, and multi-point
`drawLine`. The curated samples still express those primitives through local
`bar`/`rect` helpers, a stacked-rectangle `disc` helper, or direct
`drawQuad(whiteTexture, ...)` calls. Until the samples use the new verbs, the
API is unproven in the place users learn it from.

This is **tier 3 of a three-change stack**:

1. `add-2d-shape-fills`.
2. `add-2d-shape-strokes`.
3. `adopt-2d-shapes-in-samples` — this change.

It changes no engine code, no public API, and no assets. It is the dogfooding
and cleanup tier: the existing examples become the first real consumers of the
shape API.

## What Changes

- Migrate the curated samples that draw solid 2D primitives to the new verbs:
  - `bar`/`rect` helpers become `drawRect`;
  - stacked-rectangle discs and rings become `drawCircle` (frame and
    `mode: 'line'` where the sample draws an outline);
  - outline/polyline geometry that is currently assembled from quads becomes
    `mode: 'line'` or `drawLine`;
  - solid rectangles drawn directly with `drawQuad(whiteTexture, ...)` become
    `drawRect` when no texture/gradient effect is involved.
- Known targets: `game-neon-pong`, `game-bloom-breakout`,
  `game-glow-gauntlet`, `input-playground`, `gamepad-tester`,
  `audio-showcase`, `game-bot-arena`, and `game-mini-golf`. The implementation
  performs a final audit of `gallery/samples/curated/` so no remaining
  sample-local solid-shape helper is missed.
- Preserve each sample's gameplay, controls, public-API-only rule, and visual
  intent. Pixel identity is expected for `bar`/`rect` migrations; the
  gamepad-tester disc is allowed to improve from stacked rectangles to a real
  tessellated circle. No new assets and no visual redesign.
- Regenerate the committed gallery catalog and rebuild the gallery so the
  embedded sample sources match the migrated files. No new sample, manifest
  entry, or golden scene is added.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `web-gallery`: ADD an **Existing samples use the 2D shape API** requirement:
  every curated sample that draws a **standalone** solid 2D rectangle, circle,
  polygon, or line SHALL use the shape verbs instead of a local solid-shape
  helper or a raw white-texture quad, while textured, gradient, glow,
  full-screen, particle, and effect draws remain on `drawQuad`. The requirement
  also pins that migrated samples keep their gameplay, assets,
  public-API-only rule, and smoke coverage. No `2d-layer` or `js-api` deltas:
  tiers 1 and 2 already define the API.

## Impact

- **Code**: the curated sample `main.js` files listed above (and any additional
  solid-shape uses found by the audit); the committed
  `gallery/src/samples/generated.json` regenerated from them. No engine, wire,
  shader, renderer, or prelude code changes.
- **Docs**: no `docs/js-api.md` or `docs/api/` changes; the API reference is
  already produced by tiers 1 and 2. No ADR — this is a sample migration using
  the already-specified public API, not a durable architecture decision.
- **Verification**: `npm --prefix gallery run check` and
  `npm --prefix gallery run build`; the affected sample smoke cases
  (`smoke_showcase_gamepad`, `smoke_showcase_audio`, and the other migrated
  samples run through the player smoke or gallery smoke); the headless gallery
  smoke run (`node tools/run_gallery_smoke.mjs`) after the player/gallery
  build; the standard four-target gate.
- **Out of scope (non-goals)**: new samples or showcases; any engine/API/spec
  change beyond the gallery adoption requirement; visual redesigns; migrating
  textured, gradient, glow, post-effect, or full-screen draws that are not
  solid shapes; asset changes; golden-image changes; changing gameplay or
  controls.
