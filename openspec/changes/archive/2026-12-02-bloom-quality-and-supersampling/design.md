# Design

## Context

The post layer is one declarative chain resolved over an implicit, engine-owned
8-bit scene target (ADR 0029). With no chain and scale 1 the frame renders
direct to the surface byte-identically; otherwise the default segment renders
into the scene target, entries run through ping-pong temporaries, and a final
blit writes the surface. Every post pass is a fullscreen `post.glsl` program
with uniform-driven options and no permutations (ADR 0021/0026); all
attachments use the env-default unorm format (ADR 0025), so values are LDR and
clamped at every stage.

Three relevant facts shape this change:

- The bloom chain is bright-pass at half res → 2-pass gaussian at half res →
  additive composite at full res. The bright pass is a hard `lum > threshold`
  cut and the composite clamps `base + add × strength` to `[0, 1]`.
- The downsample at half-res copies uses `POST_COPY` — one bilinear tap.
- The bloom blur step is `2 / half_dim` in UV units, independent of output
  resolution, and `scene_w/h` comes from `post_dim(vw, scale)` with no cap.

`EFX_RENDER_MAX_TARGET_SIZE` is 4096; target creation fails above it and
`efx_pipeline_play` falls back to `use_post = 0`, silently dropping the chain
(including on `scale: 2` at 2560×1440 and larger surfaces).

## Goals / Non-Goals

**Goals:**

- A bloom that ramps in smoothly, keeps headroom at overlaps, does not shimmer
  when the camera moves, and covers a resolution-independent fraction of the
  frame.
- A pinned, documented, tested supersampling path at `scale: 2` that never
  silently drops the post chain because of the target cap.
- Keep the LDR/ADR 0025 format contract, the pass registry shape, and the
  fast path untouched.

**Non-Goals:**

- Any HDR/linear-light/display-transform work (see ADR 0070 for the recorded
  rejection).
- New script-visible options or effects; the effect list, validation, and
  error classes are unchanged.
- Changing the 4096 cap, target memory policy, the capture path, or MSAA.

## Decisions

### 1. Soft knee in the bright pass, hue preserved

The bright pass keeps the hue-preserving
`src.rgb × max(contribution, 0) / lum` shape and replaces the cut with the
standard quadratic knee:

```
knee   = max(threshold × 0.25, 1e-4)
t      = clamp(lum - threshold + knee, 0, 2 × knee)
soft   = t² / (4 × knee)
amount = max(soft, lum - threshold)
out    = src.rgb × amount / max(lum, 1e-4)
```

With the default `threshold = 0.8` the knee spans `0.6 … 1.0`: exactly zero
below `0.6`, about 6% at the threshold, and the same value at `1.0` as the old
hard cut. `threshold = 0` degenerates to "everything contributes", which the
guards preserve. The width is a fixed engine constant because ADR 0029 makes
bloom internals registry-owned and golden-pinned; exposing a `knee` option
would add API surface with no scenario behind it.

Alternatives: keeping the hard cut (still pops); a `smoothstep` over the whole
0..1 range (blooms mid-tones, no longer a highlight effect).

### 2. Screen composite, still `mix`-lerped

```
add    = clamp(tex_b.rgb × strength, 0, 1)
screen = 1 - (1 - base.rgb) × (1 - add)
out    = mix(base.rgb, screen, mix)
```

This is energy-preserving: `base = add = 1` gives 1, `0.8 + 0.7` gives 0.94
instead of a clipped 1, and hue shifts only where a channel actually
saturates. `strength = 0` is identity and `mix = 0` still returns the input,
so the existing "Mix zero is identity" scenario holds. Alternatives: additive
with clamp (the current flat-white overlaps); multiplicative (drops the base
where bloom is strong); a tonemap-style roll-off (darkens mid-tones and
belongs to the rejected HDR path).

### 3. One 4-tap box downsample program

Add `post_downsample` to `post.glsl` and a `POST_DOWNSAMPLE` slot to the
program table (`post_shd[POST_PROG_COUNT]`, no more fixed `[6]`):

```
o = 0.5 × src_texel        // one source texel = 1/src_w, 1/src_h
out = ¼ × (s(uv ± o.x, uv ± o.y)  // four bilinear taps
```

It replaces `POST_COPY` at exactly the two 2× downsample sites: the bloom
half-res scene copy and the `blur radius > 8` half-res copy. (The bloom path
previously thresholded directly from the full-res scene; it now gains the
explicit downsample copy so the threshold runs on the filtered half-res
buffer, matching the large-blur path.) For an exact even 2× reduction the
four taps land on source texel centres and reduce to the same 2×2 box the
old boundary-bilinear copy produced; the two large-blur goldens therefore
differ by at most 1/255 (intermediate 8-bit rounding) and keep their
committed PNGs. The pass mainly makes the 2× reduction explicit and robust
for odd dimensions. `POST_COPY` keeps its single-sample behaviour for the
final blit and same-size copies, so render-scale output and `mix` passes are
unchanged. Alternatives: keep the
single tap (shimmer); a 13-tap COD-style downsample (more passes/taps than this
LDR chain needs and a bigger golden footprint).

### 4. Scene-height-relative bloom tap spacing

The bloom blur step becomes

```
s = 2 × max(1, scene_h / 480)
dx = s / half_w,  dy = s / half_h
```

At the 640×480 golden the factor is exactly 1.0, so the expression is
identical; above 480p the glow keeps the same fraction of the frame; below it
the step is floored so the glow never becomes smaller than today's. `scene_h`
is the clamped scene height, so a clamped supersample uses the actual target
height. The tap count stays 9 (current cost), only the spacing changes.

### 5. Clamp the scene dimensions in one place

`post_scene_size` gains the cap (`min(EFX_RENDER_MAX_TARGET_SIZE, ceil(surface
× scale))`). `efx_pipeline_play` already needs the same number and can get it
from the existing `efx_render_surface_size()` instead of recomputing
`post_dim` with the scale — the same call the 2D camera frame uses. At frame
resolve no user target is bound (`R.active_target == 0`), so that call returns
the scene size. That makes the reported rendering surface and the actual scene
target agree by construction, and the `use_post = 0` fallback is then only
reachable if target creation genuinely fails (memory), not because of the cap.

Alternatives: raise the cap (unbounded memory and backend attachment limits);
leave the silent drop (a documented quality mode that does nothing on common
1440p/4K surfaces); throw from `setRenderScale` (the surface can resize after
the call, so validation would be stale).

### 6. Supersampling stays an opt-in caller choice

No default change: a 2× scene target costs 4× fragments plus one full-screen
blit, which is the caller's trade. The change makes it discoverable (TSDoc
example, `post_scale_2x` golden) and correct at large surfaces (decision 5).
The engine still cannot express "quality preset"; that is script policy.

### 7. Verification strategy

- Re-baseline `post_bloom` (all three bloom changes) and verify
  `post_blur_large`/`post_mix` against their committed PNGs (the 4-tap pass is
  within 1/255, so they are not re-baselined).
- Add `post_bloom_knee`: a horizontal luminance ramp from below the knee to
  white, bloom at the default threshold, so the golden pins the monotonic
  transition (a hard cut would show a step at 0.8).
- Add `post_scale_2x`: a high-frequency 2D scene (rotated checker / thin
  diagonal lines) at `scale: 2, filter: linear`, pinning the downsample and
  the 1280×960 scene target inside the 640×480 capture.
- Add a `render_tests` case for the clamped `efx_render_surface_size` at a
  surface above the cap; no golden needs a 4096+ surface.
- Everything else — fast path, `post_scale_nearest/linear`, `post_order_*`,
  `post_colorfilter`, `post_user_rt`, all 3D/2D/lighting goldens — must be
  byte-identical.

## Risks / Trade-offs

- **Screen bloom is darker than additive bloom at overlaps.** → Intended; the
  `post_bloom` and `post_bloom_knee` goldens are reviewed side by side with the
  old PNGs before commit, and `strength` still scales the contribution.
- **The 4-tap downsample touches the large-blur path too.** → Verify
  `post_blur_large` and `post_mix` within the golden tolerance (the capture
  differs by ≤1/255 and the old PNGs stand); re-baseline only if a future
  backend exceeds 2/255.
- **Knee width is a taste constant pinned only by one golden.** → Keep it in
  one shader expression with the formula documented in ADR 0070; tuning later
  is a golden re-baseline, not an API change.
- **The scene cap changes reported surface dimensions on huge surfaces.** →
  The unit case pins the reported size; `post_scale_2x` pins the normal path;
  no existing golden exercises the clamp.
- **8-bit intermediates still band.** → Out of scope; dithering needs an
  always-on final pass (ADR 0029 amendment) and is recorded as rejected in
  ADR 0070, not silently ignored.
- **No new unmanaged script resources.** → The downsample pass and the scene
  target are engine-owned and not script-visible; nothing is added to the GC
  discipline (ADR 0011/0012).

## Migration Plan

No data or API migration. Rollback is a straight revert of the shader,
pipeline wiring, and the two dimension calls; the scale clamp only changes
behaviour on surfaces above the cap, and the fast path never enters the
modified code.

## Open Questions

None.
