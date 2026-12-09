// One glTF document provides both the mesh and an external animation
// library. Two independent mesh copies share the library through a named
// Godot-style slot, and a small cube is attached to the "Tip" bone with
// skinMatrix — no engine attach state.
efx.graphics.setClearColor([0.04, 0.05, 0.08, 1]);
efx.graphics.setCamera3D([0, 1.1, 4.8], [0, 0.6, 0], 50);
efx.graphics.setDirectionalLight({ dir: [-0.35, -0.8, -0.45],
                                   color: [0.9, 0.92, 1, 1] });
efx.graphics.setLight(0, { pos: [-2, 2.5, 3], color: [1, 0.92, 0.8, 1], range: 12 });

const doc = efx.graphics.loadGltf('skin.gltf');
const lib = doc.createAnimationLibrary();
const mdA = doc.createMeshData();
const mdB = doc.createMeshData();
doc.destroy();

const a = efx.graphics.createMesh(mdA);
const b = efx.graphics.createMesh(mdB);
mdA.destroy();
mdB.destroy();
a.setAnimationLibrary(lib, 'loco');
b.setAnimationLibrary(lib, 'loco');
lib.destroy();

a.setSurfaceMaterial(0, { diffuse: { color: [0.35, 0.75, 0.95, 1] } });
b.setSurfaceMaterial(0, { diffuse: { color: [0.95, 0.55, 0.35, 1] } });

const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 0.15 }));
cube.setSurfaceMaterial(0, {
    ambient: { color: [0.08, 0.08, 0.1, 1] },
    diffuse: { color: [0.95, 0.85, 0.35, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 32 },
});
const ground = efx.graphics.createMesh(efx.graphics.makeCube({ size: 1 }));
ground.setSurfaceMaterial(0, { diffuse: { color: [0.16, 0.18, 0.22, 1] } });

const placeA = efx.math.mat4.translate(efx.math.mat4.identity(), [-1.15, 0.7, 0]);
const placeB = efx.math.mat4.translate(efx.math.mat4.identity(), [1.15, 0.7, 0]);
const groundXform = efx.math.mat4.transform([0, -0.35, 0], 0, 0, 0, [8, 0.1, 8]);

let t = 0;
function update() { t = efx.time.now; }

function render() {
    a.pose({ clip: 'loco/move', time: t });
    b.pose([{ clip: 'loco/move', time: t, weight: 1 },
            { clip: 'loco/turn', time: t * 0.7, weight: 1 }]);
    efx.graphics.drawMesh(ground, { transform: groundXform });
    efx.graphics.drawMesh(a, { transform: placeA, skinned: true });
    efx.graphics.drawMesh(b, { transform: placeB, skinned: true });
    efx.graphics.drawMesh(cube, {
        transform: efx.math.mat4.multiply(placeB, b.skinMatrix('Tip')),
    });
}
