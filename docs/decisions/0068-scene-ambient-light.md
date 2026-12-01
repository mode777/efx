# 0068 — Scene ambient is light-bank state; a material ambient colour overrides it

Status: Accepted (2026-12, change `scene-ambient-light`)

## Context

Ambient was the only light term carried inside `efx_material`; the point lights,
directional light, and fog are scene state snapshotted into each mesh record at
`drawMesh` time (ADR 0019, ADR 0026). That forced every material to repeat the
environment fill, left default and glTF-imported materials black unless rebound,
and made a mid-frame ambient change impossible. The material channel still has a
legitimate creative use as a per-surface tint, so the fix is a scene default
with an explicit per-surface override rather than removing the channel
(`vision.md` names it).

## Decision

- **Scene ambient lives in the light bank.** `efx_light_set` carries
  `ambient[4]`; `setAmbientLight(color | null)` writes it, zero/black disables,
  and the existing light-bank reset clears it on a game swap. It is plain
  persistent state, not a frame-local default, and it consumes the existing
  per-record snapshot rather than adding a second scene-state container.
- **A supplied material colour replaces the scene colour.** For each lit mesh
  surface the effective ambient is `material.ambient` when the material
  supplied a colour, otherwise the record's scene ambient. The presence is
  explicit (`efx_material.has_ambient_color`, the 21st float in the material
  wire); omitted and explicit black are different states. The material's
  ambient map multiplies the effective colour, so a map-only channel inherits
  the scene colour and can act as an AO-style mask.
- **Resolution is CPU-side per surface.** `mesh_record_surface` selects the
  effective colour before uploading `fs_params.ambient`; `shaders/mesh.glsl`
  and the generated shader header are unchanged. The CPU lighting reference
  reads the scene ambient from the same light set and applies the same
  precedence.
- **Mesh lit path only.** Unlit materials, 2D quads, billboards, and particles
  ignore scene ambient. Ambient stays unshadowed and is applied before fog;
  the startup default is black, so existing scenes and goldens are unchanged.

## Consequences

- `efx_material` grows one presence field and the marshalled block grows from
  20 to 21 floats; every material-wire copy and the web `createMeshData` stride
  must move together (`docs/js-api.md` records the list). A C-side material
  built without the flag inherits scene ambient.
- Existing materials that set `ambient: { color }` keep their exact look and
  ignore the scene value; content that wants the environment fill omits the
  channel. This is replacement semantics, not addition.
- The mesh record grows by 16 bytes inside the light snapshot; the byte-based
  record budget absorbs it and the budget tests pin the exact capacity.
- Future AO/occlusion work can bind an ambient map without a colour and follow
  scene changes. Future hemisphere/sky ambient would require a shader and delta,
  not a change to this ownership rule.

## Rejected alternatives

- **Additive `scene + material`** — retrofits existing content without edits,
  but cannot cancel the environment fill per surface except by rendering
  unlit or binding a black ambient map, and changes what an explicit material
  ambient means once a scene value is set. Kept as the alternative if the
  product intent becomes "one fill for everything".
- **Scene-only ambient (retire material ambient)** — cleanest model, but removes
  a channel named by `vision.md` and breaks per-surface tints in the curated
  samples.
- **Multiplicative `scene × material`** — cannot preserve both the black default
  material and existing explicit ambient colours without changing defaults or
  output.
- **Copy the scene value into each material at bind time** — goes stale on a
  later scene change and makes binding order matter.
- **Use ambient alpha or a sentinel component as the presence flag** — hidden
  sentinel, conflicts with the documented "channel alpha ignored" rule, and can
  leak into shading.
- **Read `R.lights.ambient` at playback** — violates the value-snapshot display
  list (ADR 0019) and changes already-recorded draws.
