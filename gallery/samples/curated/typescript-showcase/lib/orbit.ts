export interface OrbitSpec {
  radius: number;
  height: number;
  speed: number;
  phase: number;
  bob: number;
}

/** A typed orbit: angle and position are the only operations the sample needs. */
export class Orbit {
  constructor(private readonly spec: OrbitSpec) {}

  angle(t: number): number {
    return this.spec.phase + t * this.spec.speed;
  }

  position(t: number): Vec3 {
    const angle = this.angle(t);
    return [
      Math.cos(angle) * this.spec.radius,
      this.spec.height + Math.sin(angle * 2) * this.spec.bob,
      Math.sin(angle) * this.spec.radius,
    ];
  }
}
