# 0084 — Windowed runs request HiDPI surfaces; fixed captures stay 1x

Status: Accepted (2026-12, `high-dpi-framebuffer`)

## Context

EFX's script contract already distinguishes surface pixels from logical
layout: `efx.window.width/height` are surface pixels, `efx.window.dpiScale` is
the surface-to-logical ratio, and input is mapped from the surface into the
active 2D frame (ADR 0060). `efx_platform_run()` in `src/platform/platform.c`
zeroed `sapp_desc` without setting `high_dpi`, so Sokol left `dpiScale` at 1
and sized the framebuffer/canvas backing to logical dimensions on Retina/HiDPI
displays. Web demos were upscaled by the browser and native Retina windows
rendered at 1x. A consumer-side patch in efx-ui proved that enabling Sokol's
`high_dpi` fixes the resolution, but per ADR 0079 a consumer workaround does
not close an engine bug. See `openspec/changes/high-dpi-framebuffer/`.

## Decision

`efx_platform_run()` sets `d.high_dpi = g_capture.frame == 0` on `sapp_desc`.

- **Windowed runs** (resource-root and REPL, native and Emscripten) request a
  full-resolution framebuffer. `sapp_width()/sapp_height()` and
  `sapp_dpi_scale()` report the real surface size and ratio, which the platform
  layer forwards to `efx_input_set_window()`, `efx_render_set_viewport()`, and
  the script `efx.window` view. Layout stays in the script's 2D frame; apps
  that bake text at device density use `dpiScale` (efx-ui does).
- **Fixed-size captures** (`--capture-frame`) keep `high_dpi = false`: the
  640x480 capture surface, Metal capture texture, web `toDataURL` readback,
  and committed golden dimensions stay unchanged. Capture determinism and
  golden verification (ADR 0020, 0081) are unaffected.
- No script API or `efx_platform_desc` field is added; the platform default is
  the single rule. `gallery/samples/curated/game-neon-pong/main.js` drops its
  redundant surface-height->frame rescale (pointer events are already in frame
  pixels).
- Regression coverage: `tools/run_web_harness.mjs` runs
  `tests/fixtures/web/root_dpi` at a device scale factor of 2 and requires
  `efx.window.dpiScale === 2` with a 1280x960 surface.

## Consequences

- HiDPI canvas backing stores and native framebuffers match the device pixel
  ratio; 2D shapes, 3D rendering, and DPI-aware text render at native
  resolution.
- Scripts that read `efx.window.width/height` as logical dimensions must divide
  by `efx.window.dpiScale`; this is the documented contract. Fixed-frame
  scripts keep their frame-space layout and simply render into a higher-density
  surface.
- Capture runs are deliberately low-DPI; do not set `high_dpi` on the capture
  path without also revisiting capture texture dimensions and goldens.

## Rejected alternatives

- **Web-only `#if defined(__EMSCRIPTEN__) d.high_dpi = true`.** Fixes the demo
  but leaves native Retina at 1x; the existing window/input contract already
  supports high-DPI surfaces on every target.
- **A script-facing or platform-descriptor `high_dpi` option.** No consumer
  needs a low-DPI windowed mode; a new option would expand the API for a
  platform default. It can be added later if a concrete use case appears.
- **Keep the efx-ui Pages patch.** Consumer-local, hidden from other embeds
  and samples, and contrary to the bug-first rule that a workaround never
  closes an engine bug (ADR 0079).
- **Scale the capture canvas by device pixel ratio too.** Would change golden
  image dimensions and deterministic capture across HiDPI machines; captures
  are fixed 640x480 test infrastructure (ADR 0020).
