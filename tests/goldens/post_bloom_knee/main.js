// Bloom soft-knee golden: a horizontal luminance ramp from 0.5 to 1.0 under
// bloom at the default threshold. The prefilter's knee spans 0.6..1.0, so the
// added glow ramps in continuously; a hard cut would show a step at 0.8.
efx.graphics.setClearColor([0, 0, 0, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });
const W = 256;
const px = new Uint8Array(W * 4);
for (let x = 0; x < W; x++) {
    const v = 128 + Math.round((x * 127) / (W - 1));
    const i = x * 4;
    px[i] = px[i + 1] = px[i + 2] = v;
    px[i + 3] = 255;
}
const ramp = efx.graphics.createTexture(efx.graphics.createImageData(W, 1, px));
efx.graphics.setPostEffects([{ effect: 'bloom', threshold: 0.8, strength: 0.5 }]);
function update() {}
function render() {
    efx.graphics.drawQuad(ramp, 0, 0, { size: [640, 480] });
}
