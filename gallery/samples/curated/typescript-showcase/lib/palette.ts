export type PaletteName = 'core' | 'amber' | 'cyan' | 'magenta';

/** Named colors keep the JSON scene data free of material plumbing. */
export const palette: Record<PaletteName, Color> = {
  core: [0.98, 0.56, 0.22, 1],
  amber: [1.0, 0.74, 0.28, 1],
  cyan: [0.28, 0.84, 1.0, 1],
  magenta: [1.0, 0.36, 0.74, 1],
};

/** Build the Phong material used by every mesh in the scene. */
export function materialFor(color: Color, shininess: number = 48): Material {
  const channel = (value: number, scale: number): number => value * scale;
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
