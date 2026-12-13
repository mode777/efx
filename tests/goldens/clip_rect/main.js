// F17 golden: a frame-space 2D clip cuts quads, text, shapes, sprites, and a
// render-target sample, while interleaved 3D, billboard, and particle draws
// inside an active clip stay uncut. The 640x360 frame is stretched onto the
// 640x480 capture surface, so the fractional frame-to-surface scale and the
// half-pixel pixel-center rule are pinned too.

function makeChecker(size, cell) {
    const px = new Uint8Array(size * size * 4);
    for (let y = 0; y < size; y++) {
        for (let x = 0; x < size; x++) {
            const on = ((x / cell) | 0) % 2 === ((y / cell) | 0) % 2;
            const i = (y * size + x) * 4;
            px[i] = on ? 235 : 35;
            px[i + 1] = on ? 170 : 80;
            px[i + 2] = on ? 70 : 130;
            px[i + 3] = 255;
        }
    }
    return px;
}

function makeGlow(size) {
    const px = new Uint8Array(size * size * 4);
    for (let y = 0; y < size; y++) {
        for (let x = 0; x < size; x++) {
            const dx = ((x + 0.5) / size) * 2 - 1;
            const dy = ((y + 0.5) / size) * 2 - 1;
            const d = Math.min(1, Math.sqrt(dx * dx + dy * dy));
            const a = Math.round((1 - d) * (1 - d) * 255);
            const i = (y * size + x) * 4;
            px[i] = 255;
            px[i + 1] = 255;
            px[i + 2] = 255;
            px[i + 3] = a;
        }
    }
    return px;
}

const checker = efx.graphics.createTexture(
    efx.graphics.createImageData(64, 64, makeChecker(64, 8)),
    { wrap: 'repeat', filter: 'nearest' },
);
const glow = efx.graphics.createTexture(
    efx.graphics.createImageData(16, 16, makeGlow(16)),
);
const font = efx.graphics.createFont(efx.graphics.loadFontData('font.ttf'), 18, {
    filter: 'nearest',
});

efx.graphics.setClearColor([0.03, 0.04, 0.07, 1]);
efx.graphics.setCamera2D({ frame: [640, 360] });
efx.graphics.setCamera3D([0, 0, 5], [0, 0, 0], 55);
efx.graphics.setLight(0, { pos: [2, 3, 4], color: [1, 1, 1, 1], range: 30 });

const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1 }));
cube.setSurfaceMaterial(0, {
    diffuse: { color: [0.55, 0.85, 1, 1] },
    unlit: true,
});
const sparks = efx.graphics.createParticleSystem(glow, 32, 1000, {
    emissionRate: 0,
    position: [0, 0, 0],
    speed: 0,
    sizes: [0.35],
    colors: [1, 0.75, 0.3, 1],
    blend: 'additive',
    facing: 'view',
    emissionShape: { shape: 'box', size: [1.4, 0.7, 0.2] },
});
sparks.emit(24);

function render() {
    // Render the target first: beginRenderTarget/endRenderTarget opens a new
    // default pass with the frame clear, so no default-surface draw may come
    // before the target segment in this scene.
    const rt = efx.graphics.createRenderTarget(128, 128);
    efx.graphics.beginRenderTarget(rt);
    efx.graphics.setCamera2D({ frame: [128, 128] });
    efx.graphics.setClipRect({ x: 8, y: 8, w: 96, h: 112 });
    efx.graphics.drawQuad(checker, 0, 0, { size: [128, 128] });
    efx.graphics.drawText('RT', font, 18, 20, { color: [0.05, 0.06, 0.1, 1] });
    efx.graphics.drawCircle(64, 76, 38, { color: [0.95, 0.3, 0.45, 0.95] });
    efx.graphics.setClipRect(null);
    efx.graphics.endRenderTarget();
    efx.graphics.setCamera2D({ frame: [640, 360] });

    // Left panel: one clip cuts a stretched quad, text, a shape pair, a
    // sprite batch, and an open polyline.
    efx.graphics.setClipRect({ x: 24, y: 32, w: 280, h: 164 });
    efx.graphics.drawQuad(checker, 0, 0, { size: [640, 360] });
    efx.graphics.drawText('clip cut this text at the panel edge', font, 36, 48,
                          { color: [0.05, 0.06, 0.1, 1] });
    efx.graphics.drawRect(40, 76, 120, 44, { color: [1, 0.4, 0.2, 0.95] });
    efx.graphics.drawCircle(90, 150, 30, { color: [0.2, 0.9, 0.55, 0.9] });
    efx.graphics.drawPolygon([[160, 84], [250, 84], [205, 148]],
                             { color: [0.55, 0.45, 1, 0.95] });
    efx.graphics.drawSprites(checker, [
        { x: 170, y: 150, size: [20, 20] },
        { x: 196, y: 150, size: [20, 20] },
        { x: 222, y: 150, size: [20, 20] },
    ]);
    efx.graphics.drawLine([[36, 180], [160, 180], [160, 120]], {
        color: [1, 0.85, 0.25, 1],
        lineWidth: 5,
        join: 'bevel',
    });
    efx.graphics.setClipRect(null);

    // Right panel: a render-target sample drawn under a different clip. The
    // target's own content was recorded under its own clip.
    efx.graphics.setClipRect({ x: 336, y: 32, w: 280, h: 164 });
    efx.graphics.drawQuad(rt, 336, 32, { size: [280, 164] });
    efx.graphics.setClipRect(null);
    rt.destroy();

    // Bottom-left: a rect partly off-screen and a clip with negative origin.
    efx.graphics.setClipRect({ x: -30, y: 300, w: 180, h: 120 });
    efx.graphics.drawQuad(checker, 0, 290, { size: [220, 90] });
    efx.graphics.drawText('off-screen edge', font, 8, 314,
                          { color: [0.05, 0.06, 0.1, 1] });
    efx.graphics.setClipRect(null);

    // Center: a clip is active while 3D, billboard, and particle records are
    // interleaved. None of them may be cut by the 2D scissor.
    efx.graphics.setClipRect({ x: 250, y: 196, w: 140, h: 104 });
    efx.graphics.drawMesh(cube, {
        transform: efx.math.mat4.rotate(
            efx.math.mat4.translate(efx.math.mat4.identity(), [0, 0, 0]),
            25, [0.3, 1, 0.2]),
        color: [1, 1, 1, 1],
    });
    efx.graphics.drawBillboard(glow, [-1.2, 1.3, 0.5],
                               { size: 0.6, color: [0.3, 1, 0.5, 1] });
    efx.graphics.drawParticles(sparks);
    efx.graphics.setClipRect(null);

    // Readable bounds and labels, drawn unclipped after the fact.
    efx.graphics.drawRect(24, 32, 280, 164, { mode: 'line', lineWidth: 2,
                                              color: [0.9, 0.95, 1, 1] });
    efx.graphics.drawRect(336, 32, 280, 164, { mode: 'line', lineWidth: 2,
                                               color: [0.9, 0.95, 1, 1] });
    efx.graphics.drawText('2D clip panels', font, 24, 8,
                          { color: [0.9, 0.95, 1, 1] });
    efx.graphics.drawText('3D stays uncut', font, 468, 210,
                          { color: [0.9, 0.95, 1, 1] });
}

efx.registerRenderHook(render);
