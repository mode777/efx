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
import { Orbit, type OrbitSpec } from './lib/orbit';
import { materialFor, palette, type PaletteName } from './lib/palette';
import sceneJson from './data/scene.json';

interface MoonSpec extends OrbitSpec {
  palette: PaletteName;
}

/** The shape of `data/scene.json`, named so the rest of the file is typed. */
interface Scene {
  background: Color;
  camera: { pos: Vec3; target: Vec3; fov: number };
  keyLight: PointLightOptions;
  fillLight: DirectionalLightOptions;
  coreSize: number;
  moonRadius: number;
  coreSpin: number;
  orbits: MoonSpec[];
}

// JSON modules are parsed values, so their inferred shape is widened; name
// the contract once here and let the compiler check every use below.
const scene = sceneJson as unknown as Scene;

efx.graphics.setClearColor(scene.background);
efx.graphics.setCamera3D(scene.camera.pos, scene.camera.target, scene.camera.fov);
efx.graphics.setLight(0, scene.keyLight);
efx.graphics.setDirectionalLight(scene.fillLight);

const core = efx.graphics.createMesh(efx.graphics.makeCube({ size: scene.coreSize }));
core.setSurfaceMaterial(0, materialFor(palette.core));

interface Moon {
  mesh: EfxMesh;
  orbit: Orbit;
}

const moons: Moon[] = scene.orbits.map((spec) => {
  const mesh = efx.graphics.createMesh(
    efx.graphics.makeSphere({ radius: scene.moonRadius, segments: 16 }),
  );
  mesh.setSurfaceMaterial(0, materialFor(palette[spec.palette]));
  return { mesh, orbit: new Orbit(spec) };
});

let t = 0;

export function update(_dt: number): void {
  t = efx.time.now;
}

export function render(): void {
  const coreTransform = efx.math.mat4.rotate(
    efx.math.mat4.identity(),
    t * scene.coreSpin,
    [0, 1, 0],
  );
  efx.graphics.drawMesh(core, { transform: coreTransform });

  for (const moon of moons) {
    const transform = efx.math.mat4.translate(
      efx.math.mat4.identity(),
      moon.orbit.position(t),
    );
    efx.graphics.drawMesh(moon.mesh, { transform });
  }
}
