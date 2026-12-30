# Design

## Context

Sokol's `sapp_desc.high_dpi` is the switch that makes a windowed run request a
full-resolution framebuffer on HiDPI displays. `high_dpi == false` (the
zero-initialized default) forces `dpi_scale = 1.0` on web and macOS even when
the display/browser reports a device pixel ratio above 1.

EFX already builds its public window contract around surface pixels and a
ratio:

- `efx_input_set_window(sapp_width(), sapp_height(), sapp_dpi_scale())` stores
  surface width/height and `dpiScale` (`src/platform/platform.c`,
  `src/input/input.c`).
- `efx.window.width/height/dpiScale` exposes those values; the API reference
  tells scripts to divide by `dpiScale` for logical dimensions.
- `efx_render_set_viewport(sapp_width(), sapp_height())` renders at framebuffer
  size and maps the active 2D frame onto that surface.
- Input is mapped from surface pixels into the active 2D frame per ADR 0060.

Only the platform descriptor leaves `high_dpi` off. A consumer patch on the
efx-ui Pages build set it to true and produced a crisp Retina canvas, proving
the gap.

## Goals / Non-Goals

**Goals:**
- Windowed runs on HiDPI displays get a full-resolution surface and a true
  `dpiScale`.
- Fixed-size capture runs stay 1x at 640x480 so golden images and readback
  dimensions do not change.
- A web harness test proves the device-pixel-ratio path and prevents
  regression.
- Gallery samples that assume surface height equals frame height are corrected.

**Non-Goals:**
- No script-facing `high_dpi` option; the platform default is the fix.
- No change to capture mode, golden baselines, or the fixed capture clock.
- No redesign of fixed-frame samples' font baking; apps that need crisp text
  already have `dpiScale` (efx-ui uses it).
- No new native Retina test harness; existing golden/capture tests guard 1x
  captures and native Retina is checked manually.

## Decisions

**D1 — Set `d.high_dpi = g_capture.frame == 0` in `efx_platform_run()`.**

- Normal windowed runs (native and Emscripten) request the high-DPI
  framebuffer. Sokol then reports framebuffer dimensions through
  `sapp_width()/sapp_height()` and the real scale through `sapp_dpi_scale()`.
- Capture runs keep `high_dpi = false`. The Metal capture path allocates a
  fixed `EFX_CAP_W x EFX_CAP_H` (640x480) texture and the web capture reads
  `canvas.toDataURL()`; keeping capture at 1x preserves both and the committed
  goldens.
- *Rejected: web-only `#if defined(__EMSCRIPTEN__) d.high_dpi = true`.* Solves
  the immediate web demo but leaves native Retina at 1x, and the API contract
  already models high-DPI surfaces on every target.
- *Rejected: add a script API / platform option to enable high-DPI.* No
  consumer asked for a low-DPI mode; adding a script option would be a new
  API for a platform default. A future option can be added if a real use case
  appears.
- *Rejected: keep the efx-ui host patch.* Consumer-local workaround, fails the
  "consumer workaround never closes an engine bug" rule (ADR 0079), and every
  other embed/sample remains low resolution.

**D2 — Keep capture at 1x by condition, not by a new flag.** `g_capture.frame`
is already parsed before `sapp_desc` is filled, so capture mode is the one run
mode that must stay deterministic and fixed-size. No API or CLI change is
needed.

**D3 — Fix `game-neon-pong` pointer mapping.** Its mouse handler computes
`pointerY = e.y * (FRAME_H / efx.window.height)`. Since ADR 0060, `e.y` is
already in the active 2D frame's pixels (the sample sets a 640x480 frame), so
the scaling is redundant and breaks when the surface height doubles under
high-DPI. Use `pointerY = e.y` directly. The other samples that read
`efx.window.width/height` (`startup-flight`, `shadow-flight`) define their 2D
frame from the window and scale all layout relative to it, so they fill the
larger surface without changes.

**D4 — Regression test in the web harness.** Add a fixture root
`tests/fixtures/web/root_dpi` that reports `efx.window.dpiScale` and surface
size and exits 0 only when scale is 2 and the surface is 1280x960 in a
viewport of 640x480 CSS pixels. `tools/run_web_harness.mjs` runs it with
Puppeteer `page.setViewport({ width: 640, height: 480, deviceScaleFactor: 2 })`.
The harness reuses the golden web build (which preloads the fixture roots);
in `src/web/bridge_core.c`, a `?root=` query therefore marks a windowed
harness run and leaves `W.capture.frame = 0`, while `?scene=` golden runs keep
their fixed capture. The fixture fails on the old `high_dpi = false` build and
passes after D1. Existing web golden and native capture tests guard the 1x
capture path.

**D5 — No unmanaged resources or script API changes.** The change only sets a
`bool` on the platform descriptor; no new native resources, types, or JS
surface. The generated `docs/api/` reference is unchanged. ADR 0084 records
the durable policy (windowed high-DPI, capture 1x) and references ADR 0020
(golden capture) and ADR 0060 (frame-space input).

## Risks

- **Window metric changes on Retina:** scripts that treated
  `efx.window.width/height` as logical now see surface pixels and a non-1
  `dpiScale`. This is the documented contract; the sample audit above covers
  the curated gallery. Third-party scripts using `efx.window` directly should
  divide by `dpiScale` when they need logical size.
- **Default `player_web.html` canvas CSS:** the web player sizes the canvas
  backing store from CSS size x DPR. The gallery runner and efx-ui runner use
  a full-viewport CSS canvas; verify the default shell still displays at CSS
  size after the flag is enabled.
- **Native window size:** window request stays logical (1024x600); on Retina
  the framebuffer becomes 2048x1200 while the window remains the same physical
  size. Capture mode is unaffected.

## Verification plan

1. `ctest` native + Emscripten smoke/unit tests.
2. Golden tests on native and headless Chrome: must remain byte/tolerance
   identical because capture stays 1x.
3. Web harness with the new 2x fixture (fails before D1, passes after).
4. Gallery build/smoke and a manual Retina check (native + web gallery).
5. Full four-target GitHub Actions gate on branch `fix/high-dpi`, then merge,
   archive, tag `v0.7.1`, and confirm release assets.
