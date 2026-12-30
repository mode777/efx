let frames = 0;

function update() {
    frames++;
    if (frames < 1) return;
    const ok = efx.window.dpiScale === 2
        && efx.window.width === 1280
        && efx.window.height === 960;
    efx.log(ok
        ? 'dpi-ok'
        : 'dpi-bad scale=' + efx.window.dpiScale + ' size=' + efx.window.width + 'x' + efx.window.height);
    efx.quit(ok ? 0 : 1);
}
