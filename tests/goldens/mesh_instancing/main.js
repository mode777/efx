// Mesh playback instancing golden: a deterministic 8x8 grid of cubes drawn
// from ONE Mesh in consecutive drawMesh calls. Only the per-copy transform
// and tint change, so playback coalesces the records into one instanced draw
// per surface. The committed golden is shared with mesh_instancing_reference,
// which draws the same grid with an invisible run-breaker between copies; both
// tests passing against the same image is the per-record equivalence receipt.
efx.graphics.setClearColor([0.025, 0.03, 0.055, 1]);
efx.graphics.setCamera3D([0, 7.5, 13], [0, 0.2, 0], 52);
efx.graphics.setDirectionalLight({
    dir: [-0.35, -1.0, -0.45],
    color: [1.0, 0.93, 0.82, 1],
});
efx.graphics.setAmbientLight([0.10, 0.12, 0.18, 1]);

const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 0.82 }));
cube.setSurfaceMaterial(0, {
    ambient: { color: [0.08, 0.10, 0.14, 1] },
    diffuse: { color: [1, 1, 1, 1] },
    specular: { color: [0.9, 0.9, 0.9, 1], shininess: 28 },
    emissive: { color: [0, 0, 0, 1] },
});

const grid = [];
for (let row = 0; row < 8; row++) {
    for (let col = 0; col < 8; col++) {
        const x = (col - 3.5) * 1.22;
        const z = (row - 3.5) * 1.22;
        const a = (col + row * 8) / 63;
        grid.push({
            x, z,
            yaw: (col * 17 + row * 29) % 360,
            color: [
                0.35 + 0.65 * a,
                0.55 + 0.35 * Math.sin(a * Math.PI),
                0.95 - 0.55 * a,
                1,
            ],
        });
    }
}

function update() {}

function render() {
    for (let i = 0; i < grid.length; i++) {
        const g = grid[i];
        efx.graphics.drawMesh(cube, {
            transform: efx.math.mat4.transform([g.x, 0.41, g.z], g.yaw),
            color: g.color,
        });
    }
}
