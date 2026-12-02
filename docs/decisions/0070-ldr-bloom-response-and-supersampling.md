# 0070 — LDR bloom response and supersampling as the quality lever

Status: Accepted (2026-12, change `bloom-quality-and-supersampling`)

Supports: vision.md — simple post processing; ADR 0015 (fixed-function
consumer API; no script-visible passes); ADR 0021/0026 (canned single-source
uniform-driven shaders, no permutations); ADR 0025 (engine-owned attachment
formats); ADR 0029 (declarative chain over an implicit scene target);
ADR 0020 (golden-image verification).

## Context

The post chain is display-referred LDR: the scene target and temporaries use
the env-default unorm format, and every stage clamps to `[0, 1]` (ADR 0025).
The bloom entry was a hard luminance cut, a half-res gaussian, and an
additive composite clamped to white; the half-res copy used one bilinear tap,
and the blur step was tuned to the 640×480 golden. Separately, `setRenderScale`
already accepted 2× but had no golden above 1× (only 0.5× scales were pinned),
and a scene target above the engine's 4096-pixel cap failed to allocate,
silently dropping the whole post chain.

## Decision

- **Soft-knee prefilter.** The bright pass keeps the hue-preserving
  `src.rgb × amount / lum` shape. For threshold `T`, `knee = max(0.25·T,
  1e-4)`, `t = clamp(lum − T + knee, 0, 2·knee)`,
  `amount = max(t²/(4·knee), lum − T)`. With the default `T = 0.8` the knee
  spans 0.6…1.0; `T = 0` degenerates to "everything contributes". The knee
  width is a fixed engine constant — not a new option.
- **Screen composite.** Bloom writes
  `mix(base, 1 − (1 − base)(1 − add·strength), mix)` instead of additive plus
  clamp, so overlapping highlights keep headroom and hue. `mix = 0` and
  `strength = 0` remain identity.
- **One 4-tap 2× downsample program.** `post_downsample` averages four
  bilinear taps at ±0.5 source texel; it is the bloom and large-radius blur
  half-res copy. The final blit and same-size copies keep `post_copy`'s
  single sample.
- **Resolution-relative bloom radius.** The bloom blur step is
  `2·max(1, scene_h/480)/half_dim` per axis: exactly the old 480p step at
  480p, wider at higher resolutions, never narrower below it. The 9-tap count
  and weights are unchanged.
- **2× supersampling is the documented AA lever.** `setRenderScale(2, {
  filter: 'linear' })` supersamples the scene and box-filters it down on the
  existing blit. It stays opt-in; the engine sets no default.
- **Scene targets clamp at the cap.** `post_scene_size` clamps the rounded-up
  scene dimension to `EFX_RENDER_MAX_TARGET_SIZE` (4096), and the pipeline
  takes its scene dimensions from `efx_render_surface_size` so the reported
  camera surface and the actual target agree. A >4096 supersample now resolves
  the chain at the cap instead of dropping it; the script-visible scale state
  is unchanged.

## Consequences

- The bloom response is now a curve, not a cut, and the bright-pass/composite
  output changes by design: `post_bloom` is re-baselined and
  `post_bloom_knee` / `post_scale_2x` pin the new behaviour. `post_blur_large`
  and `post_mix` stay within 1/255 of their committed PNGs (for an exact even
  2× reduction the four taps reduce to the same 2×2 box the old
  boundary-bilinear copy produced), so they are not re-baselined. The blur
  radius is unchanged at 480p, so the bloom re-baseline is a response change,
  not a size change.
- The downsampled large-blur path shares the new pass; both blur paths remain
  one registry-owned implementation detail (ADR 0029).
- The 4096 clamp is a behaviour change only on surfaces that previously lost
  the chain; it is not a new API and the unit case pins the reported surface
  size.
- HDR, linear-light, MSAA and output dithering remain outside this pipeline.
  Adding any of them changes the attachment format contract or needs an
  always-on resolve, and each is a new decision rather than a bloom tweak.
- 8-bit intermediates still band; dithering would require revisiting ADR
  0029's byte-identical fast path.

## Rejected alternatives

- **HDR scene targets + tonemap.** Needs FP16 attachments and a second
  pipeline set (Sokol bakes attachment formats into pipelines), plus a
  display-transform decision; the LDR scene is the project's existing look and
  ADR 0025's format rule.
- **MSAA.** Needs offscreen multisample resolve, and the capture path renders
  into a non-MSAA injected texture, so window/capture parity would break.
  2× supersampling reuses the existing scene target and blit for most of the
  benefit.
- **Keep additive-plus-clamp.** Overlapping highlights become flat white and
  lose hue; the screen composite costs nothing extra.
- **Keep the hard threshold.** Produces a visible pop as objects cross the
  threshold; a `smoothstep` over the whole range instead would bloom
  mid-tones.
- **Expose `knee`, `radius`, or `white` options.** New API surface with no
  scenario; ADR 0029 makes bloom internals registry-owned and golden-pinned.
- **Leave the 4096 silent drop.** A documented quality mode that does nothing
  on 1440p/4K surfaces; throwing from `setRenderScale` would go stale after a
  resize, so clamping at resolve is the only consistent point.
- **Output dithering in this change.** Needs a final pass on the fast path and
  an ADR 0029 amendment; tracked separately.
