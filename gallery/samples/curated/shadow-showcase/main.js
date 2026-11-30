// Real directional shadows: one automatically fitted shadow map darkens only
// the directional-light term while ambient and point light survive. The cube
// and sphere cast, the checker panel shows alpha-mask cutout shadows, and the
// ground receives. Orbit the camera with the mouse to inspect the map edges.
efx.graphics.setClearColor([0.035, 0.045, 0.07, 1]);
efx.graphics.setDirectionalLight({ dir: [-0.55, -1.0, -0.35], color: [1, 0.96, 0.9, 1] });
efx.graphics.setLight(0, { pos: [-3, 2.5, 3], color: [0.25, 0.35, 0.6, 1], range: 12 });
efx.graphics.setShadows(true);

const ground = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1 }));
ground.setSurfaceMaterial(0, {
    ambient: { color: [0.12, 0.12, 0.11, 1] },
    diffuse: { color: [0.52, 0.55, 0.48, 1] },
    specular: { color: [0.12, 0.12, 0.12, 1], shininess: 8 },
});
const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1.4 }));
cube.setSurfaceMaterial(0, {
    ambient: { color: [0.10, 0.08, 0.06, 1] },
    diffuse: { color: [0.95, 0.55, 0.22, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 32 },
});
const ball = efx.graphics.createMesh(efx.graphics.makeSphere({ radius: 0.8, segments: 24 }));
ball.setSurfaceMaterial(0, {
    ambient: { color: [0.08, 0.09, 0.12, 1] },
    diffuse: { color: [0.42, 0.62, 0.92, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 48 },
});

// checker alpha mask: same 0.5 cutout threshold in the main and shadow passes
const W = 8, H = 8;
const px = new Uint8Array(W * H * 4);
for (let y = 0; y < H; y++) {
    for (let x = 0; x < W; x++) {
        const i = (y * W + x) * 4;
        px[i] = 255;
        px[i + 1] = 255;
        px[i + 2] = 255;
        px[i + 3] = ((x + y) & 1) ? 255 : 0;
    }
}
const mask = efx.graphics.createTexture(
    efx.graphics.createImageData(W, H, px),
    { filter: 'nearest', wrap: 'clamp' });
const panel = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1 }));
panel.setSurfaceMaterial(0, {
    ambient: { color: [0.10, 0.10, 0.10, 1] },
    diffuse: { color: [0.85, 0.78, 0.55, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 16 },
    alphaMask: mask,
});

const groundXform = efx.math.mat4.scale(
    efx.math.mat4.translate(efx.math.mat4.identity(), [0, -0.05, 0]),
    [13, 0.1, 13]);
const panelXform = efx.math.mat4.scale(
    efx.math.mat4.translate(efx.math.mat4.identity(), [2.1, 2.2, 0.3]),
    [1.6, 1.6, 0.08]);

let t = 0;
function update(dt) { t = efx.time.now; }

function render() {
    const camA = t * 0.18;
    efx.graphics.setCamera3D([5.2 + Math.sin(camA) * 1.2, 3.8, 6.2 + Math.cos(camA) * 1.2],
                             [0, 0.9, 0], 52);
    efx.graphics.drawMesh(ground, { transform: groundXform });
    const spin = efx.math.mat4.rotate(efx.math.mat4.identity(), t * 22, [0, 1, 0]);
    efx.graphics.drawMesh(cube, {
        transform: efx.math.mat4.translate(spin, [-1.7, 0.7 + Math.sin(t * 1.7) * 0.12, 0.2]),
    });
    efx.graphics.drawMesh(ball, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [0.7, 0.8, -1.35]),
    });
    efx.graphics.drawMesh(panel, { transform: panelXform });
}
