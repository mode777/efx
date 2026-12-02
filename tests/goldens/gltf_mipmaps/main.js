// glTF mip golden: a 64x64 four-colour checker on an imported two-primitive
// mesh. The 24x24 ground is UV-tiled 96x, so every visible ground pixel is
// fully minified and converges to the average colour; the 4x4 near swatch
// uses the whole image once and stays crisp, proving the imported mip chain
// filters minification without breaking magnification.
efx.graphics.setClearColor([0.02, 0.03, 0.06, 1]);
efx.graphics.setAmbientLight([0.22, 0.22, 0.26, 1]);
efx.graphics.setCamera3D([0, 4.5, 9], [0, 0, -4], 55);
efx.graphics.setDirectionalLight({ dir: [-0.25, -1.0, -0.35], color: [1, 1, 1, 1] });
const plane = efx.graphics.createMesh(efx.graphics.loadMeshData('mipmap_plane.gltf'));
function update() {}
function render() {
    efx.graphics.drawMesh(plane);
}
