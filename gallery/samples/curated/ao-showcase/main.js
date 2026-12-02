// Ambient occlusion showcase: a Polyfork "Olympian Throne" GLB with a baked
// AO map on TEXCOORD_1. The AO map is imported into the ambient channel and
// darkens only the ambient fill; the directional light and its shadow map
// remain direct visibility. The camera orbits so the throne's crevices and
// the ground shadow can both be inspected.
efx.graphics.setClearColor([0.015, 0.02, 0.03, 1]);
efx.graphics.setAmbientLight([0.20, 0.22, 0.25, 1]);
efx.graphics.setDirectionalLight({
    dir: [-0.55, -1.0, -0.35],
    color: [1.0, 0.96, 0.9, 1],
});
efx.graphics.setShadows(true);

const throne = efx.graphics.createMesh(
    efx.graphics.loadMeshData('olympian-throne.glb'));

const ground = efx.graphics.createMesh(
    efx.graphics.makePlane({ size: 6, segments: 1 }));
ground.setSurfaceMaterial(0, {
    ambient: { color: [0.10, 0.10, 0.11, 1] },
    diffuse: { color: [0.20, 0.22, 0.25, 1] },
    specular: { color: [0.05, 0.05, 0.05, 1], shininess: 8 },
});

const groundXform = efx.math.mat4.translate(
    efx.math.mat4.identity(), [0, -0.01, 0]);

let t = 0;
function update(dt) { t = efx.time.now; }

function render() {
    const a = t * 0.16;
    efx.graphics.setCamera3D(
        [Math.sin(a) * 3.8, 2.3, Math.cos(a) * 3.8],
        [0, 1.2, 0], 50, { far: 12 });
    efx.graphics.drawMesh(ground, { transform: groundXform });
    efx.graphics.drawMesh(throne);
}
