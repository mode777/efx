// F7 shadow golden: a posed skinned quad casts a directional shadow. The
// shadow pass must consume the same CPU-posed vertex buffer as the main pass,
// so the silhouette follows the blended "move"/"turn" pose rather than the
// bind pose.
efx.graphics.setClearColor([0.035, 0.045, 0.07, 1]);
efx.graphics.setCamera3D([4.2, 3.2, 5.0], [0, 1.0, 0], 50);
efx.graphics.setDirectionalLight({ dir: [-0.5, -1.0, -0.4], color: [1, 0.96, 0.9, 1] });
efx.graphics.setShadows(true);

const ground = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1 }));
ground.setSurfaceMaterial(0, {
    ambient: { color: [0.12, 0.12, 0.11, 1] },
    diffuse: { color: [0.55, 0.56, 0.50, 1] },
    specular: { color: [0.12, 0.12, 0.12, 1], shininess: 8 },
});
const skinned = efx.graphics.createMesh(efx.graphics.loadMeshData('skin.gltf'));
skinned.setSurfaceMaterial(0, {
    ambient: { color: [0.08, 0.10, 0.08, 1] },
    diffuse: { color: [0.72, 0.82, 0.42, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 24 },
});

const groundXform = efx.math.mat4.scale(
    efx.math.mat4.translate(efx.math.mat4.identity(), [0, -0.05, 0]),
    [10, 0.1, 10]);
const skinXform = efx.math.mat4.translate(efx.math.mat4.identity(),
                                          [0, 2.0, 0]);

function update() {}

function render() {
    skinned.pose([
        { clip: 'move', time: 0.5, weight: 1 },
        { clip: 'turn', time: 0.75, weight: 1 },
    ]);
    efx.graphics.drawMesh(ground, { transform: groundXform });
    efx.graphics.drawMesh(skinned, { transform: skinXform, skinned: true });
}
