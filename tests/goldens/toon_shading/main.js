// Toon diffuse golden: three spheres in a row under one directional light.
// The left sphere is a soft band (threshold 0.5, softness 0.1), the middle is
// a hard step (threshold 0.45, softness 0), and the right is a Phong control.
// A non-black scene ambient supplies the shadow tone; specular is black so the
// banding is the only shading term. Static camera, no shadows, no post FX.
efx.graphics.setClearColor([0.02, 0.03, 0.05, 1]);
efx.graphics.setCamera3D([0, 0.2, 7.5], [0, 0, 0], 55);
efx.graphics.setAmbientLight([0.18, 0.15, 0.28, 1]);
efx.graphics.setDirectionalLight({
    dir: [-0.6, -0.5, -0.6],
    color: [1.0, 0.95, 0.85, 1],
});

const sphere = efx.graphics.makeSphere({ radius: 1.2, segments: 32 });

const soft = efx.graphics.createMesh(sphere);
soft.setSurfaceMaterial(0, {
    diffuse:  { color: [0.95, 0.45, 0.2, 1] },
    specular: { color: [0, 0, 0, 1] },
    emissive: { color: [0, 0, 0, 1] },
    toon:     { threshold: 0.5, softness: 0.1 },
});

const hard = efx.graphics.createMesh(sphere);
hard.setSurfaceMaterial(0, {
    diffuse:  { color: [0.25, 0.65, 0.95, 1] },
    specular: { color: [0, 0, 0, 1] },
    emissive: { color: [0, 0, 0, 1] },
    toon:     { threshold: 0.45, softness: 0 },
});

const phong = efx.graphics.createMesh(sphere);
phong.setSurfaceMaterial(0, {
    diffuse:  { color: [0.65, 0.85, 0.35, 1] },
    specular: { color: [0, 0, 0, 1] },
    emissive: { color: [0, 0, 0, 1] },
});

function update() {}

function render() {
    efx.graphics.drawMesh(soft, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [-2.5, 0, 0]),
    });
    efx.graphics.drawMesh(hard, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [0, 0, 0]),
    });
    efx.graphics.drawMesh(phong, {
        transform: efx.math.mat4.translate(efx.math.mat4.identity(), [2.5, 0, 0]),
    });
}
