// Scene ambient: inherited by default materials, overridden by a material
// ambient colour, ignored by unlit, and snapshotted per drawMesh record.
efx.graphics.setClearColor([0.02, 0.02, 0.03, 1]);
efx.graphics.setCamera3D([0, 0, 7.5], [0, 0, 0], 55);

const inherit = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 0.8, segments: 20 }));
const override = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 0.8, segments: 20 }));
const unlit = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 0.8, segments: 20 }));
const snapshot = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 0.8, segments: 20 }));

override.setSurfaceMaterial(0, {
    ambient: { color: [0.1, 0.3, 0.55, 1] },
    diffuse: { color: [0, 0, 0, 1] },
    specular: { color: [0, 0, 0, 1] },
    emissive: { color: [0, 0, 0, 1] },
});
unlit.setSurfaceMaterial(0, {
    unlit: true,
    diffuse: { color: [0.2, 0.6, 0.2, 1] },
});

function update() {}

function render() {
    // The first three records inherit the warm scene ambient; the last one is
    // recorded after the change and must keep the green value.
    efx.graphics.setAmbientLight([0.45, 0.15, 0.15, 1]);
    efx.graphics.drawMesh(inherit, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [-3.3, 0, 0]),
    });
    efx.graphics.drawMesh(override, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [-1.1, 0, 0]),
    });
    efx.graphics.drawMesh(unlit, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [1.1, 0, 0]),
    });
    efx.graphics.setAmbientLight([0.15, 0.4, 0.15, 1]);
    efx.graphics.drawMesh(snapshot, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [3.3, 0, 0]),
    });
}
