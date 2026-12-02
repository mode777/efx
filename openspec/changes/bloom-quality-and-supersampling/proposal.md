# Proposal

## Why

Bloom is the post-chain effect that spends the most pixels for the least
control, and its current shape throws light away: a hard luminance gate makes
highlights pop into the glow as they cross `threshold`, the additive composite
clamps every overlap to flat white, and the one-tap half-resolution downsample
aliases while the fixed blur step is tuned to 640×480 — at 1080p the glow is
proportionally tighter than the golden scene pins.

Separately, the engine already supports render scale up to 2×, which is the
cheapest antialiasing lever it has (supersample the scene, box-filter it down
on the existing blit). That path is implemented but undocumented and has no
golden coverage above 1×, and on surfaces where `surface × scale` exceeds the
engine's 4096-pixel target cap it silently drops the whole post chain instead
of clamping.

This change is the low-risk half of the visual-quality discussion: no HDR, no
new effects, no new script options — just a better-behaved LDR bloom, a
resolution-independent glow, and a verified/pinned supersampling path.

## What Changes

- **Bloom prefilter gets a soft knee.** The bright pass keeps the hue-preserving
  `src.rgb × contribution/lum` shape but replaces the binary cut with a
  quadratic knee centred on `threshold`; luminance well below the knee still
  contributes nothing, luminance at/above it contributes fully. The knee width
  is a fixed engine constant (no new option).
- **Bloom composite becomes energy-preserving.** The additive-plus-clamp
  composite becomes a screen blend
  `1 − (1 − base) × (1 − add × strength)`, still applied through the entry's
  `mix` lerp. Highlights stay below white without flat-clipping and keep their
  hue longer.
- **A 4-tap box downsample replaces the single bilinear tap** at the two
  internal downsample sites (bloom's half-res scene copy and the large-radius
  blur's half-res copy). This removes the shimmer/aliasing in the glow when the
  camera moves. The final blit and the copy pass keep their single-sample
  behaviour.
- **Bloom's blur step becomes scene-height-relative.** The internal tap spacing
  scales with `scene_h / 480`, floored at 1×, so a 1080p glow covers the same
  fraction of the frame as the 640×480 golden. The expression is exactly
  identical at 480p, so no existing golden moves for this part.
- **Supersampling is documented and pinned.** Add a `post_scale_2x` golden
  scene that renders at `setRenderScale(2, { filter: 'linear' })`, documenting
  2× SSAA as the engine's quality lever (no default change, no new API).
  Add a supersampling example to the `setRenderScale` reference.
- **Oversized scales clamp instead of dropping the chain.** When
  `surface × scale` exceeds `EFX_RENDER_MAX_TARGET_SIZE`, the engine-owned
  scene target clamps to the cap (and the final blit scales accordingly)
  instead of failing target creation and silently rendering the fast path.
  The script-visible scale state is unchanged. The reported rendering surface
  (`efx_render_surface_size`) and the playback path use the same clamp.
- **Verification.** Re-baseline `post_bloom` (soft knee + screen composite +
  4-tap downsample); verify `post_blur_large` and `post_mix` stay within the
  golden tolerance (for exact even 2× reductions the four taps reduce to the
  same box as the old boundary bilinear, and the server capture differs by at
  most 1/255, so their committed PNGs stand). Add `post_bloom_knee` (a
  luminance ramp across the threshold, pinning the soft transition) and
  `post_scale_2x` (supersampling). Add a unit case for the scene-size clamp. Every other golden — including the fast path and the
  sub-1× scale scenes — stays byte-identical.
- **Docs and decision record.** Update the `setRenderScale` TSDoc in
  `gallery/src/api/efx.d.ts` (2× example, 4096 cap note) and regenerate the
  committed `docs/api/` reference. Write
  `docs/decisions/0070-ldr-bloom-response-and-supersampling.md` and index it.
  `docs/js-api.md` is unchanged: no API design rule changes.

No script-facing fields, defaults, types, or error classes change; `threshold`
and `strength` keep their names and 0..1 bounds and only their documented
meaning is refined.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `post-fx`: bloom's `threshold` becomes the centre of a soft knee and
  `strength` a screen-blend contribution; the resolve requirement pins
  supersampling at `scale: 2` and the max-target clamp; a new golden/spec
  scenario covers the soft transition.

## Impact

- **Code**: `shaders/post.glsl` plus regenerated `shaders/post.h` (new
  downsample program, bright-pass knee, screen composite);
  `src/platform/pipeline.c` (program table/pipelines, bloom wiring,
  scene-dimension clamp, resolution-relative blur step);
  `src/render/render_post.c` and `src/render/render_target.c` (clamped
  scene-size reporting); `tests/unit/render_tests.c` (clamp case).
- **Goldens**: 1 re-baselined (`post_bloom`), 2 new (`post_bloom_knee`,
  `post_scale_2x`); `post_blur_large`/`post_mix` verified within 1/255 (old
  PNGs stand). All other scenes must stay byte-identical; the fast path is
  untouched.
- **Docs/build**: `gallery/src/api/efx.d.ts` + regenerated `docs/api/`; new
  ADR and index row. No prelude change, no generated `prelude.h` change, no
  web-bridge change.
- **Risk**: bloom output changes by design, so the three re-baselines need the
  server-side llvmpipe capture and a visual review against the old PNGs; the
  screen composite makes bright overlaps *darker* than the additive clamp,
  which is the intended trade. The 4-tap downsample touches the shared
  large-blur path, so `post_blur_large`/`post_mix` must be reviewed, not
  blindly regenerated. The clamp only changes behaviour on surfaces above the
  4096 cap (no existing golden exercises that), and `post_scale_2x` adds a
  1280×960 scene target to the capture — well inside the cap.

## Non-goals

- No HDR scene targets, FP16 attachments, exposure/tonemap pass, or display
  transform; the pipeline stays display-referred LDR (ADR 0029's format rule
  stands).
- No MSAA, no offscreen multisample resolve, no change to the capture path.
- No output dithering or banding work; that needs an always-on final pass and
  an ADR 0029 amendment.
- No new bloom options (`knee`, `radius`, `white`), no new post effects, no
  change to `blur`'s script-visible semantics.
- No change to `createTexture`'s `mipmaps` default, anisotropic filtering, or
  texture sampler policy.
- No new curated gallery sample; the `post_scale_2x` golden and the reference
  example are the demonstration.
- No change to the 4096 target cap itself or to target memory policy.

## Assumptions

- `scale: 2` is a caller-chosen quality mode, not a default; the engine does
  not enable supersampling implicitly.
- The soft-knee width is an engine constant tuned against the new golden, not
  an API surface (ADR 0029 already declares bloom internals registry-owned and
  golden-pinned).
- `post_scale_2x` is captured at the fixed 640×480 surface, so the 1280×960
  scene target is representative and cheap; larger-surface clamping is covered
  by the unit case instead of a huge golden.
