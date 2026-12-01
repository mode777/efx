// AO + direct-light golden: the baked AO texture modulates only the ambient
// term; the directional diffuse/specular and emissive terms stay unchanged.
efx.graphics.setClearColor([0.01, 0.015, 0.025, 1]);
efx.graphics.setCamera3D([0, 0, 4.5], [0, 0, 0], 55);
efx.graphics.setDirectionalLight({
    dir: [-0.6, -0.8, -0.25],
    color: [0.75, 0.7, 0.62, 1],
});

const W = 4, H = 4;
const px = new Uint8Array(W * H * 4);
for (let y = 0; y < H; y++) {
    for (let x = 0; x < W; x++) {
        const v = ((x + y) & 1) ? 210 : 30;
        const i = (y * W + x) * 4;
        px[i] = px[i + 1] = px[i + 2] = v;
        px[i + 3] = 255;
    }
}
const ao = efx.graphics.createTexture(
    efx.graphics.createImageData(W, H, px),
    { filter: 'nearest', wrap: 'clamp' });

const ball = efx.graphics.createMesh(efx.graphics.makeSphere({
    radius: 1.25, segments: 32,
}));
ball.setSurfaceMaterial(0, {
    ambient: { color: [0.28, 0.28, 0.30, 1], map: ao,
               mapChannel: 'r', strength: 1, uvSet: 0 },
    diffuse: { color: [0.75, 0.55, 0.30, 1] },
    specular: { color: [0.35, 0.30, 0.22, 1], shininess: 24 },
    emissive: { color: [0.06, 0.05, 0.04, 1] },
});

function update() {}
function render() { efx.graphics.drawMesh(ball); }
