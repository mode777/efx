// Paletted sprites golden: default grayscale palette 0, two configured
// palettes, edge indices 0/1/254/255, tint/alpha, and same-palette sprites.
efx.graphics.setClearColor([0.05, 0.06, 0.09, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });

const sw = 8;
const sh = 8;
const px = new Uint8Array(sw * sh);
for (let y = 0; y < sh; y++) {
    for (let x = 0; x < sw; x++) {
        px[y * sw + x] = (x + y * 3) % 8;
    }
}
const tex = efx.graphics.createTexture(
    efx.graphics.createImageData(sw, sh, px, { format: 'indexed8' }),
    { wrap: 'clamp', filter: 'nearest' });

function palette(seed) {
    const out = new Array(256);
    for (let i = 0; i < 256; i++) {
        if (i === 0) out[i] = [0.02, 0.02, 0.03, 1];
        else if (i === 1) out[i] = [0.9, 0.2, 0.15, 1];
        else if (i === 2) out[i] = [0.15, 0.75, 0.25, 1];
        else if (i === 3) out[i] = [0.15, 0.35, 0.9, 1];
        else if (i === 4) out[i] = [0.9, 0.75, 0.15, 1];
        else if (i === 5) out[i] = [0.7, 0.2, 0.8, 0.85];
        else if (i === 6) out[i] = [0.1, 0.8, 0.8, 1];
        else if (i === 7) out[i] = [0.95, 0.95, 0.95, 1];
        else if (i === 254) out[i] = [1, 0.4 + seed * 0.1, 0.2, 1];
        else if (i === 255) out[i] = [0.2, 0.4, 1, 0.9];
        else out[i] = [i / 255, i / 255, i / 255, 1];
    }
    return out;
}

efx.graphics.setPalette(1, palette(0));
efx.graphics.setPalette(2, palette(1));

// Edge indices across the palette ramps/rows.
const edge = efx.graphics.createTexture(
    efx.graphics.createImageData(4, 1, new Uint8Array([0, 1, 254, 255]),
                                 { format: 'indexed8' }),
    { wrap: 'clamp', filter: 'nearest' });

function update() {}

function render() {
    // Default palette 0 (grayscale ramp), palette 1, and tinted palette 2.
    efx.graphics.drawQuad(tex, 40, 40, { size: [160, 160], palette: 0 });
    efx.graphics.drawQuad(tex, 220, 40, { size: [160, 160], palette: 1 });
    efx.graphics.drawQuad(tex, 400, 40, {
        size: [160, 160], palette: 2, color: [1, 0.55, 0.55, 0.8],
    });
    efx.graphics.drawQuad(edge, 40, 240, { size: [320, 80], palette: 1 });
    efx.graphics.drawQuad(edge, 380, 240, { size: [200, 80], palette: 2 });
    // Consecutive sprites sharing palette 1 batch into one run.
    efx.graphics.drawSprites(tex, [
        { x: 40, y: 350, size: [64, 64] },
        { x: 116, y: 350, size: [64, 64] },
        { x: 192, y: 350, size: [64, 64] },
    ], { palette: 1 });
}
