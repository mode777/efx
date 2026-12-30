# Spec Delta

## ADDED Requirements

### Requirement: High-DPI windowed surfaces
Windowed runs (resource-root and REPL) SHALL request a full-resolution
framebuffer when the platform supports HiDPI, so the rendering surface and
canvas backing store match the device pixel ratio. `efx.window.width` and
`height` SHALL report surface pixels and `efx.window.dpiScale` SHALL report the
surface-to-logical ratio. Fixed-size capture runs (`--capture-frame`) SHALL
stay at 1x, 640x480, with `dpiScale` 1, so deterministic capture output and
golden dimensions do not change.

#### Scenario: Windowed run reports the device pixel ratio
- **WHEN** a windowed run starts on a display or browser page whose device pixel ratio is greater than 1
- **THEN** the rendering surface and canvas backing store are sized to the device pixel ratio, `efx.window.dpiScale` reports that ratio, and `efx.window.width` and `height` report the scaled surface dimensions

#### Scenario: Web canvas backing matches the device pixel ratio
- **WHEN** the web player runs in a page with `devicePixelRatio` 2 and a 640x480 CSS canvas
- **THEN** the canvas backing store is 1280x960, `efx.window.dpiScale` is 2, and the 2D frame and input mapping remain in frame pixels

#### Scenario: Capture stays at 1x
- **WHEN** `--capture-frame` runs on the same high-DPI display or page
- **THEN** the capture surface stays 640x480 with `dpiScale` 1 and produces the same golden-image dimensions as before
