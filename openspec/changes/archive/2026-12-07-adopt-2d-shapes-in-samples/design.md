# Design

## Context

See `proposal.md` for motivation. Tiers 1 and 2 add the public shape verbs and
their reference documentation; this tier only changes curated sample sources
and regenerates the committed catalog. The affected samples run both as
directory resource roots in the player smoke and as bundled gallery samples in
the browser smoke.

## Goals / Non-Goals

**Goals:**

- Make the existing examples the first real consumers of `drawRect`,
  `drawCircle`, `drawPolygon`, and `drawLine`.
- Remove duplicated solid-shape boilerplate without changing sample intent.
- Keep the catalog deterministic and the gallery/sample smoke green.

**Non-Goals:**

- New samples, assets, goldens, gameplay changes, or visual redesigns.
- Engine/API changes; tiers 1 and 2 own those.
- Converting textured, gradient, glow, post-effect, or full-screen draws.

## Decisions

### D1 — One migration rule, with an audit

A sample draw is migrated when it is a **solid 2D primitive**: a rectangle,
circle, polygon, or line drawn with the white texture or a local helper that
only wraps a solid `drawQuad`. The implementation audits
`gallery/samples/curated/` after the known targets and converts any remaining
matches. Textured, UV-mapped, gradient, glow, particle, billboard, and
full-screen effect draws stay on their existing paths.

Why: a principle-based rule keeps the change consistent and prevents a
half-migrated catalog; the audit catches samples added since this proposal.

Rejected alternative: **migrate only the six known helpers.** Leaves disguised
white-texture bars in `audio-showcase`, `game-bot-arena`, and `game-mini-golf`,
so the samples tell two different stories.

### D2 — Remove boilerplate helpers, keep semantic helpers

A helper that only forwards to `drawQuad(whiteTexture, ...)` (e.g. `bar`) is
deleted and call sites use the verb directly. A helper that adds sample-specific
semantics (shake offset, palette lookup, glow composition) may remain, but its
solid primitive draw uses the shape verb. This keeps the teaching value of the
sample while removing the duplicated low-level draw.

### D3 — Preserve intent, not necessarily every pixel

`bar`/`rect` → `drawRect` should be pixel-equivalent (same axis-aligned
coverage, tint, and blend). The `gamepad-tester` stacked-rectangle `disc`
becomes a real `drawCircle`; this intentionally improves the curve and may
change edge pixels. No committed golden covers the samples, and no golden is
changed by this tier.

### D4 — Exercise both tiers where natural

The migration should use line mode where the sample already draws an outline
or ring (notably the gamepad-tester rings and selection outlines), and
`drawLine` where a sample already has an open multi-point path. It should not
invent new decorative geometry just to exercise the API.

### D5 — No docs or ADR

The script-facing reference and design guidance are produced in tiers 1 and 2.
This tier changes sample source only, so there is no `docs/js-api.md`,
`docs/api/`, or ADR update. The gallery catalog is regenerated from source.

### D6 — Verification is gallery- and sample-smoke based

- `npm --prefix gallery run check` (gallery TypeScript/type document).
- `npm --prefix gallery run build` (regenerates the catalog and bundles the
  samples).
- The affected samples' player smoke cases (`smoke_showcase_gamepad`,
  `smoke_showcase_audio`, and any other migrated sample with a registered
  case) plus `node tools/run_gallery_smoke.mjs` after the native player/gallery
  build.
- The standard four-target gate. No new unit test is needed for sample source.

Rejected alternative: **add a source-lint rule that bans white-texture
`drawQuad`.** Too broad—full-screen fades and effect code legitimately use the
white texture—and it would encode sample style in a brittle regex.

## Risks / Trade-offs

- **Sample behavior regression** → migrate in small groups, run the sample's
  player smoke and the gallery smoke after each group.
- **Catalog drift** → regenerate `gallery/src/samples/generated.json` via
  `gen:catalog`/build and check the diff contains only the expected source
  changes.
- **Disc visual change** → intentionally accepted; it is the same gameplay
  geometry with a smoother curve and the sample still smoke-runs.
- **Scope creep into effect draws** → the audit uses the "solid 2D primitive"
  rule and leaves textured/glow/full-screen paths untouched.
- **Stacked changes** → apply `add-2d-shape-fills` and
  `add-2d-shape-strokes` before this change; the samples call verbs that do not
  exist until both are applied.

## Migration Plan

1. Apply tier 1 (`add-2d-shape-fills`).
2. Apply tier 2 (`add-2d-shape-strokes`).
3. Migrate samples in groups: the four `bar` games, `input-playground`,
   `gamepad-tester`, then the direct solid bars in `audio-showcase`,
   `game-bot-arena`, and `game-mini-golf`; audit the rest.
4. Regenerate the catalog, build the gallery, run the sample/gallery smoke,
   then the four-target gate.

Rollback is a revert of this change; it does not affect the engine or the
shape API.
