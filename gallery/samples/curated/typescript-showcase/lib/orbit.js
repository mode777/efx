"use strict";
Object.defineProperty(exports, "__esModule", { value: true });
exports.Orbit = void 0;
/** A typed orbit: angle and position are the only operations the sample needs. */
class Orbit {
    constructor(spec) {
        this.spec = spec;
    }
    angle(t) {
        return this.spec.phase + t * this.spec.speed;
    }
    position(t) {
        const angle = this.angle(t);
        return [
            Math.cos(angle) * this.spec.radius,
            this.spec.height + Math.sin(angle * 2) * this.spec.bob,
            Math.sin(angle) * this.spec.radius,
        ];
    }
}
exports.Orbit = Orbit;
