# Tasks

## 1. Platform high-DPI surface

- [ ] 1.1 In `src/platform/platform.c` `efx_platform_run()`, set
  `d.high_dpi = g_capture.frame == 0;` after zeroing `sapp_desc`, with a short
  comment explaining windowed high-DPI and 1x capture.
- [ ] 1.2 Verify capture mode still forces 640x480 at scale 1 (no change to
  `EFX_CAP_W`/`EFX_CAP_H`, capture texture setup, or web readback).
- [ ] 1.3 Audit curated samples for `efx.window` use; confirm
  `startup-flight` and `shadow-flight` size their frame from the surface and
  need no change.

## 2. Sample pointer fix

- [ ] 2.1 In `gallery/samples/curated/game-neon-pong/main.js`, change the
  `efx.mouse.onMove` handler to use `e.y` directly as `pointerY` (input is
  already in the 640x480 frame's pixels per ADR 0060) and remove the
  surface-height rescale.

## 3. Web high-DPI regression harness

- [ ] 3.1 Add `tests/fixtures/web/root_dpi/main.js`: on its first update,
  check `efx.window.dpiScale === 2`, `efx.window.width === 1280`,
  `efx.window.height === 960`, log `dpi-ok` / `dpi-bad ...`, and quit 0/1.
- [ ] 3.2 Update `tools/run_web_harness.mjs` to support a per-scenario
  `deviceScaleFactor` viewport setting and add `dpi_scale_2` using
  `root_dpi` at 640x480 CSS with device scale factor 2; expect exit 0 and
  `dpi-ok`, with the loop stopped.
- [ ] 3.3 Update `src/web/bridge_core.c` so a `?root=` query in the golden web
  build is a windowed harness run (`W.capture.frame = 0`); `?scene=` golden
  captures keep their fixed capture frame.
- [ ] 3.4 Confirm the new scenario fails with the old `high_dpi = false`
  behavior and passes with the fix (run it locally against the Emscripten
  golden build where available).

## 4. Decision record

- [ ] 4.1 Write `docs/decisions/0084-high-dpi-windowed-surfaces.md` (windowed
  runs request a high-DPI framebuffer; captures stay 1x/640x480; window
  metrics stay surface pixels + `dpiScale`; rejected alternatives: web-only
  flag, script option, host-side patch).
- [ ] 4.2 Add the ADR 0084 row to `docs/decisions/README.md`.

## 5. Verification

- [ ] 5.1 Local/headless: build native + Emscripten, run `ctest` (smoke,
  unit, golden where display/toolchain available), confirming goldens and
  capture dimensions are unchanged.
- [ ] 5.2 Web harness: `tools/run_web_harness.mjs` passes including the 2x
  DPI scenario; web golden tests pass.
- [ ] 5.3 Native Retina manual check (macOS): windowed player reports
  `dpiScale > 1`, surface dimensions scaled, layout logical; capture command
  still emits 640x480.
- [ ] 5.4 Run `openspec validate "high-dpi-framebuffer" --type change --strict`.
- [ ] 5.5 Full four-target CI gate on the branch (`gh workflow run ci.yml
  --ref fix/high-dpi`); merge on green, archive the change, bump/push tag
  `v0.7.1`, and verify the tag CI release assets.
