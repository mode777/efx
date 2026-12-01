# Proposal

## Why

The landed directional shadow map fits the **entire camera far plane** — the
default camera reaches 100 world units — and then spreads only `1024 × 1024`
texels across it. In the gallery this is about `0.1` world units per shadow
texel, so a 1.4-unit cube casts a roughly 14-texel shadow and the checker panel
turns into a blocky smear. The resolution problem is mostly the fit, not just
the map size.

## What Changes

- **Bound the shadow fit.** The orthographic light camera SHALL fit a fixed
  near range of the canonical view (`30` world units) instead of the whole far
  plane. Fragments and receivers beyond that range stay fully lit; the map
  still covers the recorded casters for depth range.
- **Raise the fixed map to `2048 × 2048`.** With the tighter fit this is about
  7× more linear texels on the visible shadow area than today, for 16 MB of
  depth memory (still safe on WebGL2 and the software rasterizers).
- **No API change.** `efx.graphics.setShadows(enabled)` remains the only
  control; there is no distance, resolution, or cascade option.
- **Re-capture the two shadow goldens** (opaque/alpha-mask and skinned) because
  the intended shadow edges become sharper. Existing shadow-free goldens stay
  unchanged.

## Capabilities

### New Capabilities
<!-- none -->

### Modified Capabilities
- `shadows`: the per-frame map is fitted to a bounded near range rather than
  the whole far plane, and the fixed quality budget becomes `2048 × 2048`.

## Impact

- **Code:** `src/render/render_shadow.h`/`.c` (fixed shadow-distance constant
  and fit parameter), `src/platform/pipeline.c` (pass the constant, use the
  2048 map), `tests/unit/render_tests.c` (bounded-fit and size coverage).
- **Tests/goldens:** re-capture `tests/goldens/shadow_directional` and
  `tests/goldens/shadow_skinned`; the web golden job follows automatically.
- **API/docs:** `gallery/src/api/efx.d.ts` and regenerated `docs/api/` describe
  the bounded shadow range; `docs/js-api.md` gains the same note. New
  **ADR `docs/decisions/0067-bounded-directional-shadow-fit.md`** amending
  ADR 0066's fixed full-frustum/1024 budget; add it to the ADR index. No new
  dependency.
- **Milestone:** no roadmap milestone — post-roadmap quality follow-up (F1–F14
  complete).

## Non-goals

- Cascaded shadow maps, multiple maps, or a configurable shadow distance.
- A `4096 × 4096` map (memory/WebGL cost) or a PCF-kernel change.
- Shadowing geometry beyond the fixed near range; those fragments stay lit.
- Re-baselining any non-shadow golden.
