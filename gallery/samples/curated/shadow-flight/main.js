// Shadow Flight: a Star Fox-style low pass through a stylized wood. The
// camera follows a winding forest corridor while a low-poly starfighter banks
// ahead; trees, rocks, path tiles, and the ship cast moving directional
// shadows across the moss floor. All geometry and textures are procedural.
efx.graphics.setClearColor([0.035, 0.065, 0.085, 1]);
efx.graphics.setDirectionalLight({
    dir: [-0.45, -1.0, -0.25],
    color: [1.0, 0.82, 0.56, 1],
});
efx.graphics.setFog({ color: [0.10, 0.16, 0.14, 1], mode: 'exp2', density: 0.012 });
efx.graphics.setShadows(true);

const PATH_SPEED = 22;
const FOREST_SPAN = 280;
const TREE_COUNT = 44;
const ROCK_COUNT = 20;
const TILE_COUNT = 30;
const CAM_START_Z = 20;

let seed = 0x5eed1234;
function rand() {
    seed = (seed * 1664525 + 1013904223) >>> 0;
    return seed / 4294967296;
}

/* The corridor is two low-frequency sines; the camera and every prop share it
 * so the trees always line a clear flight lane. */
function pathX(z) {
    return Math.sin(z * 0.018) * 6 + Math.sin(z * 0.006 + 1.3) * 12;
}

function pathYaw(z) {
    const dx = pathX(z - 1.5) - pathX(z);
    return Math.atan2(-dx, 1.5) * 180 / Math.PI;
}

/* ---------------------------------------------------------------- materials */
const groundMat = {
    ambient: { color: [0.14, 0.19, 0.12, 1] },
    diffuse: { color: [0.36, 0.50, 0.28, 1] },
    specular: { color: [0.08, 0.08, 0.08, 1], shininess: 6 },
};
const trunkMat = {
    ambient: { color: [0.13, 0.09, 0.05, 1] },
    diffuse: { color: [0.44, 0.29, 0.16, 1] },
    specular: { color: [0.10, 0.08, 0.05, 1], shininess: 8 },
};
const canopyMat = {
    ambient: { color: [0.15, 0.21, 0.13, 1] },
    diffuse: { color: [0.19, 0.50, 0.23, 1] },
    specular: { color: [0.12, 0.16, 0.10, 1], shininess: 12 },
};
const rockMat = {
    ambient: { color: [0.13, 0.14, 0.13, 1] },
    diffuse: { color: [0.42, 0.43, 0.38, 1] },
    specular: { color: [0.16, 0.16, 0.16, 1], shininess: 10 },
};
const dirtMat = {
    ambient: { color: [0.07, 0.06, 0.04, 1] },
    diffuse: { color: [0.30, 0.24, 0.15, 1] },
    specular: { color: [0.08, 0.06, 0.04, 1], shininess: 6 },
};
const shipBodyMat = {
    ambient: { color: [0.18, 0.08, 0.03, 1] },
    diffuse: { color: [0.95, 0.45, 0.14, 1] },
    specular: { color: [1, 0.8, 0.5, 1], shininess: 42 },
};
const shipWingMat = {
    ambient: { color: [0.10, 0.12, 0.16, 1] },
    diffuse: { color: [0.50, 0.60, 0.72, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 36 },
};
const shipGlassMat = {
    ambient: { color: [0.04, 0.10, 0.15, 1] },
    diffuse: { color: [0.20, 0.55, 0.85, 1] },
    specular: { color: [1, 1, 1, 1], shininess: 64 },
};

/* -------------------------------------------------------------- procedural art */
function makeSkyTexture() {
    const h = 64;
    const px = new Uint8Array(2 * h * 4);
    for (let y = 0; y < h; y++) {
        const t = y / (h - 1);
        const r = 0.035 + t * 0.13;
        const g = 0.07 + t * 0.13;
        const b = 0.10 + t * 0.10;
        for (let x = 0; x < 2; x++) {
            const i = (y * 2 + x) * 4;
            px[i] = Math.round(r * 255);
            px[i + 1] = Math.round(g * 255);
            px[i + 2] = Math.round(b * 255);
            px[i + 3] = 255;
        }
    }
    return efx.graphics.createTexture(
        efx.graphics.createImageData(2, h, px),
        { filter: 'linear', wrap: 'clamp' });
}

function makeGlowTexture() {
    const n = 32;
    const px = new Uint8Array(n * n * 4);
    for (let y = 0; y < n; y++) {
        for (let x = 0; x < n; x++) {
            const dx = (x + 0.5) / n * 2 - 1;
            const dy = (y + 0.5) / n * 2 - 1;
            const d = Math.sqrt(dx * dx + dy * dy);
            let a = Math.max(0, 1 - d);
            a = a * a * a;
            const i = (y * n + x) * 4;
            px[i] = 255;
            px[i + 1] = 255;
            px[i + 2] = 255;
            px[i + 3] = Math.round(a * 255);
        }
    }
    return efx.graphics.createTexture(
        efx.graphics.createImageData(n, n, px),
        { filter: 'linear', wrap: 'clamp' });
}

/* ------------------------------------------------------------------ meshes */
const ground = efx.graphics.createMesh(
    efx.graphics.makeCube({ size: 1, material: groundMat }));
const trunk = efx.graphics.createMesh(
    efx.graphics.makeCube({ size: 1, material: trunkMat }));
const canopy = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 1, segments: 8, material: canopyMat }));
const rock = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 1, segments: 6, material: rockMat }));
const tile = efx.graphics.createMesh(
    efx.graphics.makeCube({ size: 1, material: dirtMat }));
const shipBody = efx.graphics.createMesh(
    efx.graphics.makeCube({ size: 1, material: shipBodyMat }));
const shipNose = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 1, segments: 8, material: shipBodyMat }));
const shipWing = efx.graphics.createMesh(
    efx.graphics.makeCube({ size: 1, material: shipWingMat }));
const shipGlass = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: 1, segments: 8, material: shipGlassMat }));

const skyTex = makeSkyTexture();
const glowTex = makeGlowTexture();

/* ------------------------------------------------------------------- props */
const trees = [];
for (let i = 0; i < TREE_COUNT; i++) {
    trees.push({
        z: CAM_START_Z - i * (FOREST_SPAN / TREE_COUNT) - rand() * 4,
        side: (i & 1) ? 1 : -1,
        off: 6 + rand() * 11,
        trunkH: 5 + rand() * 4,
        canopyR: 2.2 + rand() * 1.7,
        canopyH: 3.0 + rand() * 2.0,
        yaw: rand() * 360,
        tint: 0.76 + rand() * 0.24,
        sway: rand() * 6.283,
    });
}

const rocks = [];
for (let i = 0; i < ROCK_COUNT; i++) {
    rocks.push({
        z: CAM_START_Z - i * (FOREST_SPAN / ROCK_COUNT) - rand() * 8,
        side: (i % 3 === 0) ? 1 : -1,
        off: 3.5 + rand() * 4.5,
        size: 0.5 + rand() * 1.1,
        yaw: rand() * 360,
        tint: 0.75 + rand() * 0.25,
    });
}

const tiles = [];
for (let i = 0; i < TILE_COUNT; i++) {
    tiles.push({
        z: CAM_START_Z - i * (FOREST_SPAN / TILE_COUNT),
    });
}

/* --------------------------------------------------------------- ship state */
function shipState(t, camZ) {
    const z = camZ - 7.5;
    const x = pathX(z);
    const y = 2.15 + Math.sin(t * 2.1) * 0.10;
    const yaw = pathYaw(z);
    const roll = yaw * 1.6 + Math.sin(t * 1.1) * 5.5;
    return { x, y, z, yaw, roll };
}

/* ------------------------------------------------------------------ hooks */
let t = 0;
function update(dt) {
    t = efx.time.now;
}

function drawTree(tree, camZ, now) {
    if (tree.z > camZ + 8 || tree.z < camZ - 70) return;
    const x = pathX(tree.z) + tree.side * tree.off;
    const sway = Math.sin(now * 0.8 + tree.sway) * 0.10;
    const trunkXform = efx.math.mat4.transform(
        [x, tree.trunkH * 0.5, tree.z], tree.yaw, 0, 0,
        [0.55, tree.trunkH, 0.55]);
    efx.graphics.drawMesh(trunk, {
        transform: trunkXform,
        color: [tree.tint, tree.tint, tree.tint, 1],
        cull: false,
    });
    const canopyY = tree.trunkH + tree.canopyH * 0.55;
    const canopyXform = efx.math.mat4.transform(
        [x + sway, canopyY, tree.z], tree.yaw + 20, 0, 0,
        [tree.canopyR, tree.canopyH, tree.canopyR]);
    efx.graphics.drawMesh(canopy, {
        transform: canopyXform,
        color: [tree.tint, tree.tint, tree.tint, 1],
        cull: false,
    });
}

function drawRock(stone, camZ) {
    if (stone.z > camZ + 8 || stone.z < camZ - 55) return;
    const x = pathX(stone.z) + stone.side * stone.off;
    efx.graphics.drawMesh(rock, {
        transform: efx.math.mat4.transform(
            [x, stone.size * 0.35, stone.z], stone.yaw, 0, 0,
            [stone.size, stone.size * 0.6, stone.size]),
        color: [stone.tint, stone.tint, stone.tint, 1],
        cull: false,
    });
}

function drawTile(tileDef, camZ) {
    if (tileDef.z > camZ + 10 || tileDef.z < camZ - 75) return;
    const x = pathX(tileDef.z);
    efx.graphics.drawMesh(tile, {
        transform: efx.math.mat4.transform(
            [x, 0.025, tileDef.z], pathYaw(tileDef.z), 0, 0,
            [3.8, 0.02, 9.6]),
        cull: false,
    });
}

function drawShip(ship) {
    const yawRad = ship.yaw * Math.PI / 180;
    const base = efx.math.mat4.transform(
        [ship.x, ship.y, ship.z], ship.yaw, 0, ship.roll, 1);

    // engine core + a short additive trail, drawn before the opaque ship so
    // the hull occludes the middle and only a halo remains
    const bx = Math.sin(yawRad);
    const bz = Math.cos(yawRad);
    for (let i = 0; i < 4; i++) {
        const d = 1.4 + i * 1.2;
        efx.graphics.drawBillboard(
            glowTex,
            [ship.x + bx * d, ship.y, ship.z + bz * d],
            {
                size: 0.9 - i * 0.18,
                color: [0.30, 0.65, 1.0, 0.60 - i * 0.13],
                facing: 'view',
                blend: 'additive',
            });
    }

    const body = efx.math.mat4.multiply(
        base, efx.math.mat4.transform([0, 0, 0], 0, 0, 0, [0.55, 0.32, 2.0]));
    efx.graphics.drawMesh(shipBody, { transform: body });

    const nose = efx.math.mat4.multiply(
        base, efx.math.mat4.transform([0, 0, -1.05], 0, 0, 0, [0.34, 0.28, 0.55]));
    efx.graphics.drawMesh(shipNose, { transform: nose });

    for (let s = -1; s <= 1; s += 2) {
        const wing = efx.math.mat4.multiply(
            base, efx.math.mat4.transform([s * 1.05, 0, 0.18], 0, 0, 0,
                                          [1.75, 0.10, 0.68]));
        efx.graphics.drawMesh(shipWing, { transform: wing });
    }

    const glass = efx.math.mat4.multiply(
        base, efx.math.mat4.transform([0, 0.25, -0.28], 0, 0, 0,
                                      [0.30, 0.24, 0.52]));
    efx.graphics.drawMesh(shipGlass, { transform: glass });

    const fin = efx.math.mat4.multiply(
        base, efx.math.mat4.transform([0, 0.52, 0.95], 0, 0, 0,
                                      [0.08, 0.62, 0.55]));
    efx.graphics.drawMesh(shipBody, { transform: fin });
}

function render() {
    const camZ = CAM_START_Z - t * PATH_SPEED;
    const camX = pathX(camZ);
    const camY = 2.45 + Math.sin(t * 1.6) * 0.12;
    const lookZ = camZ - 13;
    efx.graphics.setCamera3D(
        [camX, camY, camZ],
        [pathX(lookZ), 1.75 + Math.sin(t * 1.2) * 0.15, lookZ],
        66);

    // a cool fill follows the flight; the warm directional sun does the shadows
    efx.graphics.setLight(0, {
        pos: [camX + 3, 6, camZ - 4],
        color: [0.26, 0.40, 0.60, 1],
        range: 60,
    });

    const vw = efx.window.width || 640;
    const vh = efx.window.height || 480;
    efx.graphics.setCamera2D({ frame: [vw, vh] });
    efx.graphics.drawQuad(skyTex, 0, 0, { size: [vw, vh] });

    efx.graphics.drawMesh(ground, {
        transform: efx.math.mat4.transform(
            [camX, -0.05, camZ - 40], 0, 0, 0, [180, 0.1, 220]),
    });

    for (let i = 0; i < tiles.length; i++) {
        const tl = tiles[i];
        if (tl.z > camZ + 10) tl.z -= FOREST_SPAN;
        drawTile(tl, camZ);
    }
    for (let i = 0; i < trees.length; i++) {
        const tr = trees[i];
        if (tr.z > camZ + 12) tr.z -= FOREST_SPAN;
        drawTree(tr, camZ, t);
    }
    for (let i = 0; i < rocks.length; i++) {
        const r = rocks[i];
        if (r.z > camZ + 10) r.z -= FOREST_SPAN;
        drawRock(r, camZ);
    }

    const ship = shipState(t, camZ);
    drawShip(ship);
}
