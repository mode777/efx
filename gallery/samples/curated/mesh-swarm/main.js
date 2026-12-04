// Mesh Swarm: a 16x16 field of cubes drawn from ONE Mesh in a single
// consecutive drawMesh loop. Only the per-copy transform and tint change, so
// playback coalesces the 256 records into one instanced draw per surface. No
// instancing API is involved — this is the ordinary drawMesh loop pattern.
efx.graphics.setClearColor([0.018, 0.025, 0.05, 1]);
efx.graphics.setDirectionalLight({
    dir: [-0.45, -1.0, -0.3],
    color: [1.0, 0.93, 0.82, 1],
});
efx.graphics.setAmbientLight([0.10, 0.13, 0.20, 1]);
efx.graphics.setFog({
    color: [0.018, 0.025, 0.05, 1],
    mode: 'exp2',
    density: 0.014,
});

const cube = efx.graphics.createMesh(efx.graphics.makeCube({ size: 0.58 }));
cube.setSurfaceMaterial(0, {
    ambient: { color: [0.10, 0.12, 0.18, 1] },
    diffuse: { color: [1, 1, 1, 1] },
    specular: { color: [1, 0.95, 0.85, 1], shininess: 42 },
    emissive: { color: [0, 0, 0, 1] },
});

const ground = efx.graphics.createMesh(efx.graphics.makePlane({
    size: 44,
    material: {
        ambient: { color: [0.03, 0.045, 0.06, 1] },
        diffuse: { color: [0.10, 0.14, 0.17, 1] },
        specular: { color: [0.25, 0.28, 0.30, 1], shininess: 18 },
    },
}));

const COUNT = 16;
const swarm = [];
for (let row = 0; row < COUNT; row++) {
    for (let col = 0; col < COUNT; col++) {
        const t = (col + row * COUNT) / (COUNT * COUNT - 1);
        swarm.push({
            x: (col - (COUNT - 1) / 2) * 1.0,
            z: (row - (COUNT - 1) / 2) * 1.0,
            phase: t * Math.PI * 6,
            yaw: (col * 23 + row * 41) % 360,
            scale: 0.85 + 0.3 * Math.sin(t * Math.PI * 5),
            color: [
                0.25 + 0.75 * (col / (COUNT - 1)),
                0.35 + 0.55 * (row / (COUNT - 1)),
                0.92 - 0.55 * t,
                1,
            ],
        });
    }
}

const CAM_RADIUS = 16.5;
const CAM_HEIGHT = 8.5;

function update() {}

function render() {
    const t = efx.time.now;
    const angle = t * 0.22;
    efx.graphics.setCamera3D(
        [Math.cos(angle) * CAM_RADIUS, CAM_HEIGHT,
         Math.sin(angle) * CAM_RADIUS],
        [0, 1.4, 0],
        50,
    );

    efx.graphics.drawMesh(ground);

    for (let i = 0; i < swarm.length; i++) {
        const c = swarm[i];
        const y = 1.15 + Math.sin(t * 1.4 + c.phase) * 0.55;
        const yaw = c.yaw + t * 12;
        const pitch = Math.sin(t * 0.8 + c.phase) * 18;
        efx.graphics.drawMesh(cube, {
            transform: efx.math.mat4.transform(
                [c.x, y, c.z], yaw, pitch, 0, c.scale),
            color: c.color,
        });
    }
}
