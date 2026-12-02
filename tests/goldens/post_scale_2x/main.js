// Supersampling golden: high-contrast rotated geometry plus a 1:1 checker
// tile, rendered at 2x scene resolution and box-filtered down by the linear
// final blit. At scale 1 the quad edges are a pixel staircase and the checker
// beats against the grid; the 2x scene resolves them before the resolve.
efx.graphics.setClearColor([0.02, 0.03, 0.06, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });
const N = 128;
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
        size: [640, 480], color: [0.06, 0.09, 0.16, 1],
    });
    efx.graphics.drawQuad(efx.graphics.whiteTexture, 110, 70, {
        size: [380, 300], rotation: 18, color: [1.0, 0.78, 0.25, 1],
    });
    efx.graphics.drawQuad(efx.graphics.whiteTexture, 300, 140, {
        size: [300, 320], rotation: -24, color: [0.22, 0.58, 0.92, 1],
    });
    efx.graphics.drawQuad(efx.graphics.whiteTexture, 220, 330, {
        size: [240, 120], rotation: 41, color: [0.9, 0.3, 0.35, 0.75],
    });
    efx.graphics.drawQuad(checker, 0, 480 - N / 2, { size: [N / 2, N / 2] });
}
