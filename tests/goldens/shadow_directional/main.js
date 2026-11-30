// Directional shadow golden: a ground box, an opaque cube, a sphere, and an
// alpha-masked panel casting filtered shadows from one directional light.
// Static camera/frame so the four-target golden comparison is stable.
efx.graphics.setClearColor([0.035, 0.045, 0.07, 1]);
efx.graphics.setCamera3D([5.2, 3.8, 6.2], [0, 0.9, 0], 52);
efx.graphics.setDirectionalLight({ dir: [-0.55, -1.0, -0.35], color: [1, 0.96, 0.9, 1] });
efx.graphics.setShadows(true);

const groundMat = {
    ambient: { color: [0.12, 0.12, 0.11, 1] },
    diffuse: { color: [0.55, 0.56, 0.50, 1] },
    specular: { color: [0.12, 0.12, 0.12, 1], shininess: 8 },
};
const heroMat = {
    ambient: { color: [0.10, 0.08, 0.06, 1] },
    diffuse: { color: [0.95, 0.55, 0.22, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 32 },
};
const ballMat = {
    ambient: { color: [0.08, 0.09, 0.12, 1] },
    diffuse: { color: [0.42, 0.62, 0.92, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 48 },
};

const ground = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1 }));
ground.setSurfaceMaterial(0, groundMat);
const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1.4 }));
cube.setSurfaceMaterial(0, heroMat);
const ball = efx.graphics.createMesh(efx.graphics.makeSphere({ radius: 0.8, segments: 28 }));
ball.setSurfaceMaterial(0, ballMat);
// F7 skinned caster: the shadow pass must use the same posed buffer as the
// main pass (skin.gltf ships beside this scene and in assets.zip).
const skinned = efx.graphics.createMesh(efx.graphics.loadMeshData('skin.gltf'));

// 8x8 checker alpha mask: the panel shows a checkerboard and the shadow keeps
// the same holes (the caster samples the mask at the same 0.5 threshold).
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
const cutoutMask = efx.graphics.createTexture(
    efx.graphics.createImageData(W, H, px),
    { filter: 'nearest', wrap: 'clamp' });
const panel = efx.graphics.createMesh(
    efx.graphics.makeCube({ size: 1, material: { alphaMask: cutoutMask } }));
panel.setSurfaceMaterial(0, {
    ambient: { color: [0.10, 0.10, 0.10, 1] },
    diffuse: { color: [0.85, 0.78, 0.55, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 16 },
    alphaMask: cutoutMask,
});

const groundXform = efx.math.mat4.scale(
    efx.math.mat4.translate(efx.math.mat4.identity(), [0, -0.05, 0]),
    [13, 0.1, 13]);
const cubeXform = efx.math.mat4.translate(
    efx.math.mat4.rotate(efx.math.mat4.identity(), 18, [0, 1, 0]),
    [-1.7, 0.7, 0.2]);
const ballXform = efx.math.mat4.translate(efx.math.mat4.identity(),
                                          [0.7, 0.8, -1.35]);
const panelXform = efx.math.mat4.scale(
    efx.math.mat4.translate(efx.math.mat4.identity(), [2.1, 2.2, 0.3]),
    [1.6, 1.6, 0.08]);
const skinXform = efx.math.mat4.translate(efx.math.mat4.identity(),
                                          [3.0, 1.5, -2.1]);

function update() {}

function render() {
    skinned.pose([
        { clip: 'move', time: 0.5, weight: 1 },
        { clip: 'turn', time: 0.75, weight: 1 },
    ]);
    efx.graphics.drawMesh(ground, { transform: groundXform });
    efx.graphics.drawMesh(cube, { transform: cubeXform });
    efx.graphics.drawMesh(ball, { transform: ballXform });
    efx.graphics.drawMesh(panel, { transform: panelXform });
    efx.graphics.drawMesh(skinned, { transform: skinXform, skinned: true });
}
