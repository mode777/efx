"use strict";
Object.defineProperty(exports, "__esModule", { value: true });
exports.palette = void 0;
exports.materialFor = materialFor;
/** Named colors keep the JSON scene data free of material plumbing. */
exports.palette = {
    core: [0.98, 0.56, 0.22, 1],
    amber: [1.0, 0.74, 0.28, 1],
    cyan: [0.28, 0.84, 1.0, 1],
    magenta: [1.0, 0.36, 0.74, 1],
};
/** Build the Phong material used by every mesh in the scene. */
function materialFor(color, shininess = 48) {
    const channel = (value, scale) => value * scale;
    return {
        ambient: {
            color: [channel(color[0], 0.14), channel(color[1], 0.14), channel(color[2], 0.14), 1],
        },
        diffuse: { color },
        specular: { color: [1, 1, 1, 1], shininess },
        emissive: {
            color: [channel(color[0], 0.06), channel(color[1], 0.06), channel(color[2], 0.06), 1],
        },
    };
}
