# 0074 — 2D shape fills are flat-colored triangle batches on the quad strip

Status: Accepted (2026-12, change `add-2d-shape-fills`)

Supports: `vision.md` — raylib-like immediate mode, PS2-era graphics; ADR 0015
(fixed-function consumer contract); ADR 0019 (display-list record semantics);
ADR 0021 (canned shader); ADR 0049 (shared option validation); ADR 0050
(graphics namespace); ADR 0060 (frame-space input). Full process record:
`openspec/changes/add-2d-shape-fills/`.

## Context

The 2D layer could draw textured quads, sprites, and text, but no shape
primitive. Solid HUD elements were written as `drawQuad(whiteTexture, ...)`,
and the curated samples accumulated local `bar`, `rect`, and stacked-rectangle
`disc` helpers. The 3D primitives return reusable `MeshData` because 3D
geometry is large and GPU-resident; a HUD circle is a few frame-transient
vertices. Tier 1 of the 2D-shape stack adds filled rectangles, circles, and
simple concave polygons.

## Decision

- **Three fill-only verbs.** `efx.graphics.drawRect(x, y, w, h, opts?)`,
  `drawCircle(x, y, radius, opts?)`, and `drawPolygon(points, opts?)` record
  solid fills. The shared bag is `color`, `rotation`, `scale`, `origin`, and
  `blend`; `drawCircle` additionally accepts `segments` (default 32).
  Rotation/scale pivot on the rectangle's top-left, the circle's center, or
  the polygon's bounding-box center unless `origin` overrides it.
- **One triangle-batch record on the existing 2D strip.** `EFX_RECORD_TRIANGLES`
  stores frame-space `{ x, y, packed_rgba }` vertices in a frame-transient
  pool. The 2D run builder batches adjacent quad and shape records that share
  texture + blend, and playback emits both into the existing
  `TRIANGLE_STRIP` buffer using degenerate bridges. `quad.glsl` and the quad
  pipeline are unchanged; there is no new shader, pipeline, vertex-buffer
  architecture, or GPU resource.
- **Geometry in C, options in the shared prelude.** A rectangle is two
  triangles, a circle is a pinned triangle fan, and a polygon is
  deterministic ear clipping (first-valid-ear, winding-normalized) for simple
  concave input. The prelude validates the bag once on both runtimes; the
  desktop and web wires marshal normalized values into the same C geometry.
  No JS tessellation can drift across engines.
- **No shape resource.** Shapes are records, not native-backed classes: no
  handle, slot bank, `destroy()`, or GC finalizer. Shape vertex bytes and
  record bytes share the existing display-list budget.
- **Aliased edges are accepted.** Shape edges are hard, like raylib's basic
  shapes. Anti-aliasing/SDF shape rendering is a separate future feature; the
  existing render-scale/post path remains the quality option.
- **Tier boundary.** This ADR covers fills only. `mode: 'line'`, line width,
  miter joins, caps, and multi-point `drawLine` are tier 2
  (`add-2d-shape-strokes`); sample migrations are tier 3.

## Consequences

- A shape can batch with adjacent white-textured quads, so a HUD does not pay
  one draw call per shape. Textured quads still break the run.
- Painter's order, 2D camera snapshots, blend state, render-target
  segmentation, and the surface-less `--script` path are inherited unchanged.
- Adding strokes later reuses the same triangle record and strip; only the
  stroke tessellator and option fields are new.
- Shape geometry is regenerated per call. Static concave polygons pay ear
  clipping each frame; a future cached shape resource would be an additive
  optimization, not a change to this record contract.
- A future gradient/textured shape needs a wider per-vertex payload; the
  record's `texture` field and the pool layout leave room, but this ADR does
  not promise the current 12-byte vertex format forever.

## Rejected alternatives

- **An SDF shape shader.** Adds a shader, a shape-specific record, and AA
  rules for a fill-only tier; it also does not generalize to arbitrary simple
  polygons. Kept as a future quality path.
- **Baking shapes into textures drawn with `drawQuad`.** Resolution-dependent,
  needs texture allocation/cache management, and cannot express concave
  polygons cleanly.
- **A `MeshData`/`Mesh`/`Shape` GPU resource per shape.** Adds lifecycle and
  VRAM for a handful of frame-transient vertices, contradicting ADR 0011/0012
  and the "minimum managed resources" rule.
- **Tessellating in the shared prelude.** Faster to write, but makes hot shape
  geometry JS-engine-dependent and gives up exact cross-target vertex streams.
- **A separate triangle-list pipeline and buffer.** More renderer surface for
  no visual benefit; the existing strip already accepts arbitrary triangles.
- **Separate `drawRectOutline`/`drawCircleOutline` verbs in tier 1.** Lines are
  a separate mode/geometry tier; shipping fill verbs now keeps the surface
  and the risk smaller.
