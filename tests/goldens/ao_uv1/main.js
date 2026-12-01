// AO + UV1 golden: a UV1-only plane lit solely by ambient light. The AO
// texture has a red gradient; the ambient term is ambient.color x
// mix(1, ao, strength). Sampling UV0 by mistake would make the whole plane
// one texel, so the visible gradient proves uvSet:1 reaches the GPU.
efx.graphics.setClearColor([0.01, 0.01, 0.02, 1]);
efx.graphics.setCamera3D([0, 0, 5], [0, 0, 0], 55);

const W = 4, H = 4;
const px = new Uint8Array(W * H * 4);
for (let y = 0; y < H; y++) {
    for (let x = 0; x < W; x++) {
        const v = Math.round((x / (W - 1)) * 255);
        const i = (y * W + x) * 4;
        px[i] = px[i + 1] = px[i + 2] = v;
        px[i + 3] = 255;
    }
}
const ao = efx.graphics.createTexture(
    efx.graphics.createImageData(W, H, px),
    { filter: 'nearest', wrap: 'clamp' });

const S = 20;
const plane = efx.graphics.createMesh(efx.graphics.createMeshData([{
    positions: [-S, -S, 0, S, -S, 0, S, S, 0, -S, S, 0],
    normals: [0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1],
    uvs1: [0, 0, 1, 0, 1, 1, 0, 1],
    indices: [0, 1, 2, 0, 2, 3],
}]));
plane.setSurfaceMaterial(0, {
    ambient: { color: [0.8, 0.8, 0.8, 1], map: ao,
               mapChannel: 'r', strength: 0.8, uvSet: 1 },
    diffuse: { color: [0, 0, 0, 1] },
    specular: { color: [0, 0, 0, 1] },
    emissive: { color: [0, 0, 0, 1] },
});

function update() {}
function render() { efx.graphics.drawMesh(plane); }
