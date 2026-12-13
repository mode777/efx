// F18 golden: two sequential 3D stages in one frame, each a true viewport
// with a surface-derived aspect (the 640x360 frame is stretched onto the
// 640x480 capture surface), plus a viewport inside a RenderTarget. A 2D HUD
// surrounds the stages and must stay full-frame. A sphere is drawn in every
// stage so a wrong aspect is visible as an ellipse.

function makeChecker(size, cell) {
    const px = new Uint8Array(size * size * 4);
    for (let y = 0; y < size; y++) {
        for (let x = 0; x < size; x++) {
            const on = ((x / cell) | 0) % 2 === ((y / cell) | 0) % 2;
            const i = (y * size + x) * 4;
            px[i] = on ? 28 : 18;
            px[i + 1] = on ? 32 : 22;
            px[i + 2] = on ? 44 : 30;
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
efx.graphics.setCamera3D([0, 0, 5], [0, 0, 0], 60);

const sphere = efx.graphics.createMesh(efx.graphics.makeSphere({ radius: 1, segments: 24 }));
sphere.setSurfaceMaterial(0, {
    diffuse: { color: [0.35, 0.75, 1, 1] },
    unlit: true,
});
const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 0.9 }));
cube.setSurfaceMaterial(0, {
    diffuse: { color: [1, 0.55, 0.2, 1] },
    unlit: true,
});
const sparks = efx.graphics.createParticleSystem(glow, 24, 1000, {
    emissionRate: 0,
    position: [0, 0, 0],
    speed: 0,
    sizes: [0.35],
    colors: [1, 0.75, 0.3, 1],
    blend: 'additive',
    facing: 'view',
    emissionShape: { shape: 'box', size: [1.6, 1.0, 0.2] },
});
sparks.emit(16);

function stage(x, y, w, h) {
    efx.graphics.setViewport3D({ x: x, y: y, w: w, h: h });
    efx.graphics.drawMesh(sphere, { cull: false });
    efx.graphics.drawMesh(cube, {
        cull: false,
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [1.8, 0, 0]),
    });
    efx.graphics.drawBillboard(glow, [-1.4, 1.0, 0.2],
                               { size: 0.7, color: [0.3, 1, 0.5, 1] });
    efx.graphics.drawParticles(sparks);
    efx.graphics.setViewport3D(null);
}

function panel(x, y, w, h, label) {
    efx.graphics.drawRect(x, y, w, h, {
        mode: 'line',
        lineWidth: 2,
        color: [0.75, 0.85, 1, 1],
    });
    efx.graphics.drawText(label, font, x + 8, y - 18,
                          { color: [0.85, 0.92, 1, 1] });
}

function render() {
    // Render the target first: endRenderTarget opens a new default pass with
    // the frame clear, so no default-surface content may precede it.
    const rt = efx.graphics.createRenderTarget(128, 128);
    efx.graphics.beginRenderTarget(rt);
    efx.graphics.setCamera2D({ frame: [128, 128] });
    efx.graphics.setViewport3D({ x: 8, y: 8, w: 96, h: 112 });
    efx.graphics.drawMesh(sphere, { cull: false });
    efx.graphics.drawMesh(cube, {
        cull: false,
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [1.8, 0, 0]),
    });
    efx.graphics.setViewport3D(null);
    efx.graphics.endRenderTarget();
    efx.graphics.setCamera2D({ frame: [640, 360] });

    // Full-frame 2D background and HUD; these must not be cut by any stage.
    efx.graphics.drawQuad(checker, 0, 0, { size: [640, 360] });
    efx.graphics.drawRect(0, 0, 640, 26, { color: [0.06, 0.08, 0.14, 1] });
    efx.graphics.drawText('3D viewport stages (surface aspect)', font, 12, 5,
                          { color: [0.85, 0.92, 1, 1] });
    efx.graphics.drawRect(0, 336, 640, 24, { color: [0.06, 0.08, 0.14, 1] });
    efx.graphics.drawText('2D HUD is full-frame', font, 12, 338,
                          { color: [0.85, 0.92, 1, 1] });

    // Two sequential viewports in one frame. Both use the same camera; the
    // spheres stay round because each stage uses its mapped surface aspect.
    stage(32, 48, 240, 180);
    panel(32, 48, 240, 180, 'stage A 1:1');
    stage(352, 80, 240, 120);
    panel(352, 80, 240, 120, 'stage B 3:2');

    // A target rendered through its own viewport, then sampled as a 2D quad.
    efx.graphics.drawQuad(rt, 16, 244, { size: [101, 84] });
    panel(16, 244, 101, 84, 'RT stage');
    rt.destroy();

    // An empty viewport hides 3D but leaves 2D untouched.
    efx.graphics.setViewport3D({ x: 0, y: 0, w: 0, h: 40 });
    efx.graphics.drawMesh(sphere, { cull: false });
    efx.graphics.setViewport3D(null);
    efx.graphics.drawRect(540, 250, 84, 64, {
        mode: 'line', lineWidth: 2, color: [1, 0.35, 0.35, 1],
    });
    efx.graphics.drawText('empty', font, 552, 272,
                          { color: [1, 0.45, 0.45, 1] });
}

efx.registerRenderHook(render);
