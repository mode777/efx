"use strict";
var __importDefault = (this && this.__importDefault) || function (mod) {
    return (mod && mod.__esModule) ? mod : { "default": mod };
};
Object.defineProperty(exports, "__esModule", { value: true });
exports.update = update;
exports.render = render;
/*
 * TypeScript authoring sample.
 *
 * This file is the source. The committed `main.js` beside it is the
 * CommonJS output of `tsc` (`module: "CommonJS"`); the player runs that
 * JavaScript. The gallery shows this TypeScript and compiles edits in the
 * browser. Regenerate the committed output with
 * `npm --prefix gallery run build:ts-samples` and verify drift with
 * `npm --prefix gallery run check:ts-samples`.
 */
const orbit_1 = require("./lib/orbit");
const palette_1 = require("./lib/palette");
const scene_json_1 = __importDefault(require("./data/scene.json"));
// JSON modules are parsed values, so their inferred shape is widened; name
// the contract once here and let the compiler check every use below.
const scene = scene_json_1.default;
efx.graphics.setClearColor(scene.background);
efx.graphics.setCamera3D(scene.camera.pos, scene.camera.target, scene.camera.fov);
efx.graphics.setLight(0, scene.keyLight);
efx.graphics.setDirectionalLight(scene.fillLight);
const core = efx.graphics.createMesh(efx.graphics.makeCube({ size: scene.coreSize }));
core.setSurfaceMaterial(0, (0, palette_1.materialFor)(palette_1.palette.core));
const moons = scene.orbits.map((spec) => {
    const mesh = efx.graphics.createMesh(efx.graphics.makeSphere({ radius: scene.moonRadius, segments: 16 }));
    mesh.setSurfaceMaterial(0, (0, palette_1.materialFor)(palette_1.palette[spec.palette]));
    return { mesh, orbit: new orbit_1.Orbit(spec) };
});
let t = 0;
function update(_dt) {
    t = efx.time.now;
}
function render() {
    const coreTransform = efx.math.mat4.rotate(efx.math.mat4.identity(), t * scene.coreSpin, [0, 1, 0]);
    efx.graphics.drawMesh(core, { transform: coreTransform });
    for (const moon of moons) {
        const transform = efx.math.mat4.translate(efx.math.mat4.identity(), moon.orbit.position(t));
        efx.graphics.drawMesh(moon.mesh, { transform });
    }
}
