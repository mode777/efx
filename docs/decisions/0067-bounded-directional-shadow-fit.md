# 0067 — Directional shadows fit a bounded near range and use a 2048² map

Status: Accepted (2026-12, change `sharpen-directional-shadows`; amends the
fixed budget in [0066](0066-directional-shadow-mapping.md))

## Context

ADR 0066 landed one frame-global directional shadow map fitted to the entire
canonical camera frustum at `1024 × 1024`. With the default camera far plane of
100 world units, that spreads roughly 1024 texels over a light-space extent near
100 units — about `0.1` world units per texel. A 1.4-unit cube casts a roughly
14-texel shadow, and the gallery's checker panel becomes a blocky smear. The
fit, not only the map side, is the dominant quality limit.

## Decision

- **Fit a fixed 30-world-unit near slice.** `efx_shadow_fit_camera` builds its
  x/y corners at `min(camera.far_z, EFX_SHADOW_DISTANCE)` instead of the full
  far plane. The z range still unions the slice with all eligible caster AABBs,
  so a caster behind the visible slice can contribute depth. Receivers whose
  projected `uvz` falls outside the map stay lit (the existing shader rule).
- **Use `2048 × 2048` for the engine-owned depth map.** The map is still one
  lazily allocated, reused, platform-private resource. The 3×3 PCF kernel,
  comparison sampler, two-sided casting, CPU-composed matrices, and boolean
  `setShadows` API are unchanged.
- The 30-unit range and 2048 side are internal constants; scripts still have no
  distance, resolution, bias, or cascade control.

## Consequences

- The same near shadow area gets roughly 6–7× more linear texels than the
  full-far-plane/1024 combination. Memory rises from 4 MB to 16 MB for the
  depth image, still within the engine's 4096 target cap and common WebGL2
  limits.
- Receivers beyond the fitted footprint are intentionally unshadowed. A large
  world that needs distant shadows requires a future cascades or options-bag
  change, not a silent constant change.
- The two shadow goldens are intentionally re-baselined; shadow-free goldens
  stay unchanged. ADR 0066's frame-global ownership and CPU matrix rules remain
  in force.

## Rejected alternatives

- **Keep the full-frustum fit and only raise the map to 4096²** — 4× linear
  density at 64 MB, with most texels still spent on the empty far plane.
- **Fit only to caster AABBs** — a large ground plane or distant prop can
  dominate the extent, and receivers without a recorded caster can lose
  coverage.
- **Cascaded shadow maps** — the right long-term answer for large worlds, but a
  much larger pass/uniform/golden/verification change; deferred.
- **Dynamic resolution or a script distance option** — adds visible state and
  frame-to-frame edge changes to a one-toggle feature.
