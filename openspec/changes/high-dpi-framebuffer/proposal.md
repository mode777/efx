# Proposal

## Why

Windowed EFX runs render at 1x logical resolution on HiDPI/Retina displays.
`efx_platform_run()` in `src/platform/platform.c` zeroes `sapp_desc` and never
sets `d.high_dpi`, so Sokol leaves `sapp_dpi_scale()` at `1.0` and sizes the
framebuffer/canvas backing store to CSS/point dimensions:

- on the web, `_sapp_emsc_run` only reads
  `emscripten_get_device_pixel_ratio()` when `high_dpi` is true, so the canvas
  backing store stays at CSS size and the browser upscales it;
- on macOS, `_sapp_macos_update_dimensions` only reads the window's
  `backingScaleFactor` when `high_dpi` is true.

The script API already documents the correct contract: `efx.window.width` and
`height` are surface pixels, `efx.window.dpiScale` is the surface-to-logical
ratio, and input is mapped from the surface into the active 2D frame. The
platform layer is simply not requesting the full-resolution surface Sokol
supports. A host-side workaround (patching `high_dpi = true` into the efx-ui
Pages build) demonstrated the fix but is consumer-local; per ADR 0079 a
consumer workaround does not close an engine bug.

## What Changes

- `efx_platform_run()` requests a full-resolution framebuffer
  (`d.high_dpi = true`) for normal windowed runs so `sapp_width/height` and
  `sapp_dpi_scale()` report the real surface size and device pixel ratio.
- Fixed-size capture runs (`--capture-frame`) keep `high_dpi = false`, so the
  640x480 capture surface, golden images, and readback dimensions are unchanged.
- `gallery/samples/curated/game-neon-pong/main.js` stops re-scaling 2D-frame
  pointer coordinates by `efx.window.height` (under high-DPI that surface size
  is no longer the frame height).
- The web runtime harness gains a high-DPI regression scenario using a device
  scale factor of 2: `efx.window.dpiScale` is 2 and the surface is the CSS size
  times 2; a `--capture-frame` run stays at scale 1 and 640x480. In the golden
  web build, `?root=` harness runs are treated as windowed (no fixed capture)
  so the harness exercises the high-DPI path instead of capture mode.
- ADR 0084 records the durable rule: windowed runs use high-DPI surfaces;
  deterministic captures stay 1x.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `player-runtime`: the window/frame-loop contract gains a high-DPI surface
  requirement for windowed runs, while capture runs stay at scale 1.

## Impact

- Code: `src/platform/platform.c` (`sapp_desc.high_dpi`),
  `src/web/bridge_core.c` (harness `?root=` runs stay windowed),
  `gallery/samples/curated/game-neon-pong/main.js` (pointer mapping),
  `tools/run_web_harness.mjs` plus a fixture root under
  `tests/fixtures/web/`.
- Script API: no signature change. `efx.window` and input semantics were
  already documented as surface pixels + `dpiScale` and frame-space input.
  `docs/js-api.md` and the generated `docs/api/` reference are unchanged.
- Decisions: new `docs/decisions/0084-high-dpi-windowed-surfaces.md` and an
  index row in `docs/decisions/README.md`.
- Platform behavior: macOS/Windows/web windowed runs become full resolution on
  HiDPI displays; fixed-frame scripts keep their frame-space layout while the
  surface backing resolution increases. Capture mode and golden images are
  unchanged.
- Consumers: `efx-ui` can drop its `high-dpi` patch after consuming the new EFX
  release.

## Non-goals

- No script-facing option to toggle high-DPI at runtime.
- No change to capture dimensions, golden images, or the deterministic capture
  clock.
- No automatic rescaling of fixed-frame sample typography; scripts that bake
  fonts at logical sizes must use `dpiScale` themselves (as efx-ui does).
- No native Retina automation beyond the existing golden/capture gates and a
  manual platform check.
