// glTF mip golden: a 64x64 four-colour checker tiled 32x on a 24x24 ground
// plane under a directional light. Near the camera the checks are crisp;
// toward the horizon the texture minifies and the imported mip chain
// converges to the average colour instead of aliasing.
efx.graphics.setClearColor([0.02, 0.03, 0.06, 1]);
efx.graphics.setAmbientLight([0.22, 0.22, 0.26, 1]);
efx.graphics.setCamera3D([0, 4.5, 9], [0, 0, -4], 55);
efx.graphics.setDirectionalLight({ dir: [-0.25, -1.0, -0.35], color: [1, 1, 1, 1] });
const plane = efx.graphics.createMesh(efx.graphics.loadMeshData('mipmap_plane.gltf'));
function update() {}
function render() {
    efx.graphics.drawMesh(plane);
}
