// Supersampling golden: a high-frequency rotated checker rendered at 2x scene
// resolution and box-filtered down by the linear final blit. At scale 1 the
// same scene beats against the pixel grid; the 2x scene target averages it.
efx.graphics.setClearColor([0.02, 0.03, 0.06, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });
const N = 512;
const px = new Uint8Array(N * N * 4);
for (let y = 0; y < N; y++) {
    for (let x = 0; x < N; x++) {
        const i = (y * N + x) * 4;
        const v = ((x ^ y) & 1) ? 235 : 25;
        px[i] = px[i + 1] = px[i + 2] = v;
        px[i + 3] = 255;
    }
}
const checker = efx.graphics.createTexture(
    efx.graphics.createImageData(N, N, px), { filter: 'nearest' });
efx.graphics.setRenderScale(2, { filter: 'linear' });
function update() {}
function render() {
    efx.graphics.drawQuad(efx.graphics.whiteTexture, 0, 0, {
        size: [640, 480], color: [0.10, 0.14, 0.22, 1],
    });
    efx.graphics.drawQuad(checker, -130, -210, {
        size: [900, 900], rotation: 30, color: [1, 1, 1, 1],
    });
}
