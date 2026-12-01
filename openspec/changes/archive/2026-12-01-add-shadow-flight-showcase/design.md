# Design

## Context

See `proposal.md`. The sample uses only the public `efx` API. The shadow
renderer already has a moving-camera path: `setShadows(true)` re-fits one
bounded near map per frame from the canonical camera. This sample exercises it
with a fast, banked flight through a forest corridor.

## Goals / Non-Goals

**Goals:**

- Read instantly as a Star Fox-style low flight through a stylized wood.
- Make moving tree/ship shadows the visual focus without a golden baseline.
- Stay deterministic, allocation-light, and cheap enough for WebGL/SwiftShader.

**Non-Goals:**

- Gameplay, collision, shooting, audio, or input.
- New assets, textures, or engine features.
- A fixed-camera golden (the flight is time-driven).

## Decisions

### D1 — Endless winding corridor, recycled props

The camera follows `pathX(z)` (two low-frequency sines) and moves toward `-Z`
at a constant speed. The ground is one large flattened cube that follows the
camera, so the forest floor always covers the view and its shadow-caster AABB
stays small. Trees, rocks, and path tiles are fixed-count slots; when a slot
falls behind the camera it is moved ahead by the corridor span. The camera
therefore flies forever without a reset, and the shadow map keeps seeing fresh
near casters.

Why: a static 1000-unit corridor would eventually end or need a hard reset; a
recycled window keeps the sample short and self-contained. The ground follows
the camera because a uniform moss floor has no visible sliding cue.

### D2 — Low-poly forest kit

- Trunk: one cube mesh scaled tall and thin, brown material.
- Canopy: one low-segment sphere scaled into a blob, green material; per-tree
  tint variation gives the wood depth without new meshes.
- Rock: one low-segment sphere flattened, grey material.
- Path tile: one flattened cube with a dirt material, yawed along the path.
- Ground: one flattened cube, moss green.
All meshes are created once; per-frame draws use `mat4.transform` and a tint.
Trees within ~60 units ahead are drawn with `cull: false` so side/behind
casters still contribute to the near shadow map; farther slots are skipped.

### D3 — Starfighter and camera

A small ship is assembled from a stretched body cube, two wing cubes, a
canopy sphere, and an additive engine-glow billboard. It flies ~7 units ahead
of the camera, yaws with the corridor tangent, and banks into turns. The
camera looks a little farther down the path and bobs vertically; `setCamera3D`
has no roll, so the ship carries the visible bank.

The ship is close enough to cast a moving shadow on the ground; the trees
provide the long diagonal shadows. A cool point light near the camera fills
the shadowed side of the wood, proving that only the directional term is
shadowed.

### D4 — Shadow and atmosphere settings

`setShadows(true)`; warm directional sun (`dir` down/left/back), cool point
fill, `setFog` with a green-teal exp2 density, deep teal clear color. No post
chain: the shadows and fog are the effect. The near 30-unit shadow fit follows
the camera, so the visible contact shadows stay crisp as the view moves.

### D5 — Determinism and cost

A tiny seeded LCG picks tree offsets/scales/rotations and rock placement; no
`Math.random`. All motion is a function of `efx.time.now`. About 30 near tree
draws + ship + ground/path/rocks per frame; the shadow pass re-renders the same
opaque casters once. No per-frame allocations beyond option bags and the
display-list records.

## Risks / Trade-offs

- **Recycled props can pop** → recycling happens behind the camera; only
  slots within 60 units ahead are drawn, so the moved slot is off-screen.
- **Camera path and tree path can intersect** → tree side offsets start at
  6 units and the corridor half-width is larger than the ship; the center
  lane stays clear.
- **Web/SwiftShader cost** → low-poly meshes, one 2048 shadow map, no post
  chain; the existing gallery smoke is the gate.
- **No golden** → intentional; the shadow renderer is pinned by the committed
  shadow goldens, and the sample is a content showcase.

## Migration Plan

None. The sample is additive; existing catalog entries and goldens are
unchanged. Rollback is removing the directory and manifest entry.
