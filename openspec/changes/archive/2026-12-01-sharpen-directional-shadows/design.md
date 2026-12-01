# Design

## Context

See `proposal.md` for the visual problem. The landed fit
(`src/render/render_shadow.c`) reconstructs the canonical camera's eight
frustum corners using the camera's full `far_z` (default `100`) and fits the
light-space x/y box to those corners. At `1024 × 1024` the default view gives
roughly `0.1` world units per texel; the shadow map is dominated by empty far
plane, not by the objects that cast.

The map size and fit distance are internal constants; the script API remains
`setShadows(enabled)`.

## Goals / Non-Goals

**Goals:**

- Spend the fixed shadow budget on the near view where contact shadows are
  visible.
- Keep one map, one pass, and the existing CPU-composed matrices/PCF/bias.
- Keep the four-target and WebGL memory envelope safe.

**Non-Goals:**

- Cascades, multiple maps, per-object flags, or a configurable distance.
- A `4096` map or a different filter kernel.
- Shadowing receivers beyond the fixed near range.

## Decisions

### D1 — Fit a fixed 30-unit near slice

Add `EFX_SHADOW_DISTANCE` (`30.0f`) to `render_shadow.h` and an explicit
`max_distance` parameter to `efx_shadow_fit_camera`. The fit builds the eight
corners at `min(cam->far_z, max_distance)` instead of the full far plane; the
z range still unions those corners with every eligible caster AABB so a caster
behind the visible slice can contribute depth. The square x/y extent therefore
tracks the near view, not the far plane. The platform passes
`EFX_SHADOW_DISTANCE`.

Receivers whose projected `uvz` falls outside the fitted box are already
treated as fully lit by the shader; no new branch is needed. A camera whose
own far plane is shorter than `30` keeps its existing far plane.

Why 30: the gallery scene is roughly 13 units across with the camera around 7
units from the target; 30 covers the play area while shrinking the default
light-space extent from ~100 to ~30-40 world units. At `2048` that is roughly
`0.015-0.02` units/texel, about 6-7× the current linear density.

Alternatives rejected:

- **Keep the full-frustum fit and only raise the map to 4096** — 4× linear
  density at 64 MB, still mostly spent on the far plane; weaker on WebGL.
- **Fit only to caster AABBs** — a large ground plane or distant prop can
  dominate the extent, and receivers without a recorded caster can lose
  coverage.
- **Cascades** — the correct large-world answer, but a much larger pass,
  uniform, golden, and verification change; deferred.

### D2 — Raise the fixed map to 2048²

`EFX_SHADOW_MAP_SIZE` becomes `2048`. The depth image is `2048 × 2048 × 4` =
16 MB, within the engine's `4096` target cap and WebGL2's common limits; the
shadow pass and the dummy 1×1 depth view are otherwise unchanged. The PCF
kernel stays 3×3, and the bias/normal offset scale automatically with the
smaller texel (`texel_world` and `depth_bias` are derived from the fit).

Alternatives rejected:

- **`4096 × 4096`** — 64 MB depth plus a 4× fragment cost for the shadow pass;
  too heavy for the WebGL/software targets relative to the gain.
- **Dynamic resolution** — introduces script-visible quality state and
  frame-to-frame edge changes; not wanted for a one-toggle feature.

### D3 — No API change; recapture the two shadow goldens

`setShadows` stays boolean. The doc comment and `docs/js-api.md` state that
shadowing covers a fixed near range and distant receivers stay lit. Both
shadow goldens are recaptured on the server; the existing shadow-free suite
must remain unchanged.

## Risks / Trade-offs

- **Distant shadows disappear beyond 30 units** → intentional, documented;
  the user chose the bounded fit. A future change can add cascades or an
  options bag.
- **Map memory grows 4×** → 16 MB is acceptable on all four targets; the map
  is lazily allocated and reused.
- **Sharper edges expose bias** → the fit-derived normal/depth bias shrinks
  with the texel; re-capture and the four-target goldens are the check.
- **Camera-frustum fit still changes with camera motion** → the 30-unit slice
  is fixed and the texel snap remains; no new temporal behavior is introduced.

## Migration Plan

No data/API migration. Existing shadow-free goldens stay unchanged; the two
shadow goldens are intentionally re-baselined. Rollback is `setShadows(false)`
or reverting the change.
