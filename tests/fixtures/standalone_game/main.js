if (efx.io.loadText('data.txt') !== 'standalone-game\n') {
    throw new Error('standalone payload load');
}
efx.log('standalone-game-ok');

var frames = 0;
efx.registerUpdateHook(function () {
    frames++;
    if (frames >= 6) {
        efx.quit(0);
    }
});
