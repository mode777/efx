// Region texture updates golden: dynamic RGBA8 and indexed8 textures patched
// with a direct region, a sourceRect crop, an odd-width indexed crop, and
// overlapping same-frame updates. Untouched texels must remain visible, and
// the frame-1 updates must persist into the captured frame without re-upload.
efx.graphics.setClearColor([0.03, 0.04, 0.07, 1]);
efx.graphics.setCamera2D({ frame: [640, 480] });

const palette = new Array(256);
for (let i = 0; i < 256; i++) {
    palette[i] = [i / 255, i / 255, i / 255, 1];
}
const swatches = [
    [0.08, 0.09, 0.12, 1], [0.9, 0.2, 0.2, 1], [0.2, 0.8, 0.25, 1],
    [0.2, 0.4, 0.95, 1], [1.0, 0.85, 0.15, 1], [0.95, 0.25, 0.8, 1],
    [0.1, 0.85, 0.95, 1], [0.95, 0.95, 0.95, 1], [1.0, 0.55, 0.1, 1],
    [0.5, 0.25, 0.9, 1], [0.95, 0.6, 0.55, 1], [0.4, 0.9, 0.6, 1],
    [0.35, 0.65, 1.0, 1], [0.95, 0.9, 0.5, 1], [0.75, 0.45, 0.95, 1],
    [0.55, 0.95, 0.95, 1],
];
for (let i = 0; i < swatches.length; i++) {
    palette[i] = swatches[i];
}
efx.graphics.setPalette(1, palette);

function rgbaPixel(px, w, x, y, c) {
    const o = (y * w + x) * 4;
    px[o] = Math.round(c[0] * 255);
    px[o + 1] = Math.round(c[1] * 255);
    px[o + 2] = Math.round(c[2] * 255);
    px[o + 3] = Math.round(c[3] * 255);
}

// RGBA8 base: a 64x64 diagonal test pattern.
const rw = 64, rh = 64;
const rbase = new Uint8Array(rw * rh * 4);
for (let y = 0; y < rh; y++) {
    for (let x = 0; x < rw; x++) {
        rgbaPixel(rbase, rw, x, y, [
            (x * 4 + 20) / 255, (y * 4 + 30) / 255,
            ((x + y) * 2 + 40) / 255, 1,
        ]);
    }
}
const rtex = efx.graphics.createTexture(
    efx.graphics.createImageData(rw, rh, rbase),
    { dynamic: true, wrap: 'clamp', filter: 'nearest' });

// A 32x32 source image used for a 13x9 sourceRect crop.
const aw = 32, ah = 32;
const atlas = new Uint8Array(aw * ah * 4);
for (let y = 0; y < ah; y++) {
    for (let x = 0; x < aw; x++) {
        const c = ((x / 4 | 0) + (y / 4 | 0)) & 1
            ? [0.95, 0.3, 0.2, 1] : [0.95, 0.85, 0.2, 1];
        rgbaPixel(atlas, aw, x, y, c);
    }
}

// Indexed8 base 16x8 and a larger 8x4 source for an odd-width 5x3 crop.
const iw = 16, ih = 8;
const ibase = new Uint8Array(iw * ih);
for (let y = 0; y < ih; y++) {
    for (let x = 0; x < iw; x++) {
        ibase[y * iw + x] = (x + y) % 4;
    }
}
const itex = efx.graphics.createTexture(
    efx.graphics.createImageData(iw, ih, ibase, { format: 'indexed8' }),
    { dynamic: true, wrap: 'clamp' });

const isrc = new Uint8Array(8 * 4);
for (let y = 0; y < 4; y++) {
    for (let x = 0; x < 8; x++) {
        isrc[y * 8 + x] = 8 + ((x * 3 + y * 5) % 8);
    }
}

let updated = false;
function update() {
    if (updated) return;
    updated = true;

    // Direct region patch at (8, 8), 16x16 solid orange.
    const patch = new Uint8Array(16 * 16 * 4);
    for (let i = 0; i < 16 * 16; i++) {
        rgbaPixel(patch, 16, i % 16, i / 16 | 0, [1.0, 0.55, 0.1, 1]);
    }
    rtex.update(efx.graphics.createImageData(16, 16, patch), 8, 8);

    // SourceRect crop from the larger 32x32 image at destination (14, 42).
    rtex.update(efx.graphics.createImageData(aw, ah, atlas), 14, 42,
                { sourceRect: { x: 11, y: 7, w: 13, h: 9 } });

    // Two overlapping patches in the same frame: the later one wins.
    const cyan = new Uint8Array(12 * 12 * 4);
    const magenta = new Uint8Array(6 * 6 * 4);
    for (let i = 0; i < 12 * 12; i++) {
        rgbaPixel(cyan, 12, i % 12, i / 12 | 0, [0.1, 0.85, 0.95, 1]);
    }
    for (let i = 0; i < 6 * 6; i++) {
        rgbaPixel(magenta, 6, i % 6, i / 6 | 0, [0.95, 0.25, 0.8, 1]);
    }
    rtex.update(efx.graphics.createImageData(12, 12, cyan), 40, 40);
    rtex.update(efx.graphics.createImageData(6, 6, magenta), 43, 43);

    // Odd-width indexed crop (5 pixels wide) at destination (4, 2).
    itex.update(efx.graphics.createImageData(8, 4, isrc,
                                             { format: 'indexed8' }),
                4, 2, { sourceRect: { x: 1, y: 1, w: 5, h: 3 } });
}

function render() {
    efx.graphics.drawQuad(rtex, 32, 32, { size: [256, 256] });
    efx.graphics.drawQuad(itex, 320, 60, { size: [256, 128], palette: 1 });
}
