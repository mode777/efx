// Palette Animation — a real indexed PNG (palette.png, 128x96 color-type-3)
// loaded with loadIndexedImage and uploaded once as an indexed texture. The
// same 1-byte-per-pixel bitmap is recolored entirely through palette rows:
// row 0 is the PNG's embedded PLTE palette, rows 2-5 are saved Dawn/Noon/Dusk/
// Midnight swaps, and row 1 is rebuilt every frame with setPalette so the big
// scene cycles live between the four themes without touching a single texel.

const G = efx.graphics;
G.setClearColor([0.025, 0.03, 0.055, 1]);
G.setCamera2D({ frame: [640, 480] });

// ---- colour helpers: themes are built from readable HSL ramps ------------
function hsl(h, s, l) {
    h = ((h % 360) + 360) % 360;
    const c = (1 - Math.abs(2 * l - 1)) * s;
    const hp = h / 60;
    const x = c * (1 - Math.abs((hp % 2) - 1));
    let r = 0, g = 0, b = 0;
    if (hp < 1) { r = c; g = x; }
    else if (hp < 2) { r = x; g = c; }
    else if (hp < 3) { g = c; b = x; }
    else if (hp < 4) { g = x; b = c; }
    else if (hp < 5) { r = x; b = c; }
    else { r = c; b = x; }
    const m = l - c / 2;
    return [r + m, g + m, b + m, 1];
}

function ramp(n, from, to) {
    const out = [];
    const dh = ((to[0] - from[0] + 540) % 360) - 180;
    for (let i = 0; i < n; i++) {
        const t = i / (n - 1);
        out.push(hsl(from[0] + dh * t,
                     from[1] + (to[1] - from[1]) * t,
                     from[2] + (to[2] - from[2]) * t));
    }
    return out;
}

// Indices follow palette.png's semantic families:
// 0-5 sky, 6-7 glow, 8-9 clouds, 10-13 far mountains, 14-17 near cliffs,
// 18-23 water, 24-27 reflections, 28-31 aurora.
function buildPalette(spec) {
    const out = new Array(256);
    for (let i = 0; i < 256; i++) out[i] = [0, 0, 0, 0];
    const put = (offset, colors) => {
        for (let i = 0; i < colors.length; i++) out[offset + i] = colors[i];
    };
    put(0, ramp(6, spec.sky[0], spec.sky[1]));
    out[6] = hsl(spec.moon[0], spec.moon[1], spec.moon[2]);
    out[7] = hsl(spec.halo[0], spec.halo[1], spec.halo[2]);
    out[8] = hsl(spec.cloudLight[0], spec.cloudLight[1], spec.cloudLight[2]);
    out[9] = hsl(spec.cloudShadow[0], spec.cloudShadow[1], spec.cloudShadow[2]);
    put(10, ramp(4, spec.far[0], spec.far[1]));
    put(14, ramp(4, spec.near[0], spec.near[1]));
    put(18, ramp(6, spec.water[0], spec.water[1]));
    put(24, ramp(4, spec.glint[0], spec.glint[1]));
    put(28, ramp(4, spec.aurora[0], spec.aurora[1]));
    return out;
}

const THEMES = [
    {
        name: 'DAWN',
        spec: {
            sky: [[235, 0.50, 0.24], [15, 0.90, 0.76]],
            moon: [42, 1.00, 0.86], halo: [28, 1.00, 0.72],
            cloudLight: [18, 0.90, 0.78], cloudShadow: [300, 0.35, 0.48],
            far: [[245, 0.35, 0.22], [320, 0.45, 0.52]],
            near: [[255, 0.35, 0.13], [320, 0.30, 0.38]],
            water: [[15, 0.75, 0.66], [240, 0.45, 0.16]],
            glint: [[260, 0.35, 0.55], [40, 1.00, 0.90]],
            aurora: [[155, 0.70, 0.32], [285, 0.80, 0.72]],
        },
    },
    {
        name: 'NOON',
        spec: {
            sky: [[212, 0.70, 0.40], [190, 0.55, 0.80]],
            moon: [55, 1.00, 0.92], halo: [48, 1.00, 0.78],
            cloudLight: [0, 0.00, 0.98], cloudShadow: [210, 0.25, 0.68],
            far: [[215, 0.35, 0.34], [195, 0.35, 0.66]],
            near: [[205, 0.35, 0.22], [120, 0.30, 0.50]],
            water: [[186, 0.65, 0.66], [218, 0.65, 0.22]],
            glint: [[195, 0.35, 0.68], [55, 0.95, 0.96]],
            aurora: [[170, 0.55, 0.50], [70, 0.80, 0.72]],
        },
    },
    {
        name: 'DUSK',
        spec: {
            sky: [[243, 0.58, 0.18], [4, 0.78, 0.67]],
            moon: [40, 0.95, 0.88], halo: [25, 0.95, 0.72],
            cloudLight: [8, 0.78, 0.76], cloudShadow: [315, 0.34, 0.42],
            far: [[258, 0.36, 0.20], [340, 0.48, 0.48]],
            near: [[252, 0.40, 0.12], [325, 0.30, 0.38]],
            water: [[350, 0.50, 0.56], [240, 0.50, 0.14]],
            glint: [[260, 0.35, 0.55], [35, 1.00, 0.90]],
            aurora: [[165, 0.65, 0.34], [160, 0.75, 0.78]],
        },
    },
    {
        name: 'MIDNIGHT',
        spec: {
            sky: [[235, 0.55, 0.08], [260, 0.45, 0.30]],
            moon: [200, 0.55, 0.92], halo: [210, 0.60, 0.72],
            cloudLight: [225, 0.35, 0.66], cloudShadow: [250, 0.35, 0.26],
            far: [[245, 0.38, 0.15], [270, 0.38, 0.36]],
            near: [[245, 0.38, 0.08], [275, 0.30, 0.26]],
            water: [[205, 0.48, 0.42], [235, 0.55, 0.08]],
            glint: [[220, 0.40, 0.45], [190, 0.65, 0.92]],
            aurora: [[185, 0.75, 0.30], [315, 0.85, 0.72]],
        },
    },
];

// ---- load the real indexed PNG and configure the palette table -----------
const loaded = G.loadIndexedImage('palette.png');
const scene = G.createTexture(loaded.image, {
    wrap: 'clamp',
    filter: 'nearest',
});

const ROW_SOURCE = 0;
const ROW_LIVE = 1;
const ROW_STATIC = 2;

const staticPalettes = THEMES.map((t) => buildPalette(t.spec));
const livePalette = staticPalettes[0].map((c) => c.slice());

G.setPalette(ROW_SOURCE, loaded.palette);
for (let i = 0; i < THEMES.length; i++) {
    G.setPalette(ROW_STATIC + i, staticPalettes[i]);
}
G.setPalette(ROW_LIVE, livePalette);

// ---- labels ----------------------------------------------------------------
const fontData = G.loadFontData('font.ttf');
const titleFont = G.createFont(fontData, 26, { outline: { width: 1 } });
const labelFont = G.createFont(fontData, 12);

const CYCLE_SECONDS = 4.5; // per theme; smoothstep crossfades between them
let phaseIndex = 0;

function update(dt) {
    const phase = (efx.time.now / CYCLE_SECONDS) % THEMES.length;
    phaseIndex = Math.floor(phase);
    const next = (phaseIndex + 1) % THEMES.length;
    const u = phase - phaseIndex;
    const k = u * u * (3 - 2 * u);
    const a = staticPalettes[phaseIndex];
    const b = staticPalettes[next];
    for (let i = 0; i < 32; i++) {
        const ca = a[i];
        const cb = b[i];
        const out = livePalette[i];
        out[0] = ca[0] + (cb[0] - ca[0]) * k;
        out[1] = ca[1] + (cb[1] - ca[1]) * k;
        out[2] = ca[2] + (cb[2] - ca[2]) * k;
        out[3] = 1;
    }
    G.setPalette(ROW_LIVE, livePalette);
}

function render() {
    const text = [0.86, 0.90, 0.98, 1];
    const muted = [0.58, 0.65, 0.80, 1];
    const accent = [0.55, 0.92, 0.90, 1];
    const panel = [0.09, 0.11, 0.18, 1];
    const frame = [0.16, 0.19, 0.30, 1];

    G.drawText('PALETTE ANIMATION', titleFont, 24, 8, { color: text });
    G.drawText('One indexed PNG - embedded palette + 4 saved swaps + live setPalette cycling',
               labelFont, 24, 40, { color: muted });

    // Main scene: live animated palette row 1, integer 3x nearest scale.
    G.drawRect(20, 56, 392, 296, { color: panel });
    G.drawRect(20, 56, 392, 2, { color: frame });
    G.drawQuad(scene, 24, 60, { size: [384, 288], palette: ROW_LIVE });

    // Right column: live palette swatches + the untouched embedded palette.
    const RX = 424;
    G.drawText('LIVE PALETTE - ROW 1', labelFont, RX, 58, { color: accent });
    for (let i = 0; i < 32; i++) {
        const sx = RX + (i % 8) * 24;
        const sy = 78 + Math.floor(i / 8) * 17;
        G.drawRect(sx, sy, 22, 15, { color: livePalette[i] });
    }

    G.drawText('EMBEDDED PNG - ROW 0', labelFont, RX, 154, { color: accent });
    G.drawRect(452, 172, 136, 104, { color: panel });
    G.drawRect(452, 172, 136, 2, { color: frame });
    G.drawQuad(scene, 456, 176, { size: [128, 96], palette: ROW_SOURCE });

    G.drawText('Same 1-byte index data.', labelFont, RX, 284, { color: muted });
    G.drawText('Row 1: live setPalette().', labelFont, RX, 302, { color: muted });
    G.drawText('Rows 2-5: saved swaps.', labelFont, RX, 320, { color: muted });
    G.drawText('Theme: ' + THEMES[phaseIndex].name + ' -> ' +
               THEMES[(phaseIndex + 1) % THEMES.length].name,
               labelFont, RX, 338, { color: accent });

    // Bottom strip: four saved palette swaps, one texture, native 1x art.
    const THUMB_X = [40, 184, 328, 472];
    for (let i = 0; i < THEMES.length; i++) {
        const x = THUMB_X[i];
        G.drawText(THEMES[i].name + '  row ' + (ROW_STATIC + i),
                   labelFont, x, 358, { color: accent });
        G.drawRect(x - 2, 376, 132, 100, { color: panel });
        G.drawRect(x - 2, 376, 132, 2, { color: frame });
        G.drawQuad(scene, x, 378, { size: [128, 96], palette: ROW_STATIC + i });
    }
}
