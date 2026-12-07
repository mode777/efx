# Design

## Context

See `proposal.md` for motivation. The relevant current state:

- The 2D pipeline is one `TRIANGLE_STRIP` draw over an interleaved
  `pos(3f) + uv(2f) + color(ub4n)` vertex, sampled with the white texture for
  solid quads (`src/platform/pipeline.c`, `shaders/quad.glsl`, ADR 0021).
- Quads, sprites, and text all record `EFX_RECORD_QUAD` and batch by adjacent
  texture + blend; meshes and render-target boundaries break runs
  (`src/render/render_records.c`).
- The display list is frame-transient; camera, lights, and blend state are
  value-snapshotted at record time (ADR 0019, ADR 0054).
- Cold option bags are validated once in the shared prelude; native wires
  marshal normalized values (ADR 0049). Mid-level 2D drawing (text) lives in C.
- The 3D procedural primitives return `MeshData` because 3D geometry is a
  reusable GPU resource. 2D shapes are a few vertices and are not.

## Goals / Non-Goals

**Goals:**

- Fill rectangles, circles, and simple concave polygons in 2D frame pixels.
- Reuse the existing 2D shader, pipeline, strip, blend path, and display-list
  ordering.
- Make the API additive for tier 2: adding `mode: 'line'` later must not change
  any tier-1 call.
- Keep geometry deterministic and cross-runtime identical, with no new
  resource lifecycle or dependency.

**Non-Goals:**

- Strokes, line width, miter joins, caps, and `drawLine` (tier 2).
- Anti-aliasing, SDF shaders, gradients, arcs, ellipses, rounded rectangles,
  dashes, and textured shapes.
- A public raw-triangle API, a `Shape` resource, or a new fixed bank.

## Decisions

### D1 — Fill shapes are a triangle-batch record on the existing quad strip

A new `EFX_RECORD_TRIANGLES` record stores frame-space triangle vertices and a
blend. The existing 2D run builder is extended so consecutive quad and
triangle records that share texture + blend form one run; the playback path
emits both into the same strip vertex buffer, bridging primitives with the
same degenerate-vertex pattern used for consecutive quads.

Why:

- `quad.glsl` already multiplies a white texture by a per-vertex color; a
  flat-colored triangle needs no new shader.
- The pipeline is a strip with culling off and depth always/no-write; it
  already accepts arbitrary triangles.
- Painter's order and render-target segmentation stay record-local.
- A shape can batch with adjacent white-textured quads, so HUDs do not pay a
  draw call per shape.

Rejected alternatives:

- **A separate triangle-list pipeline/buffer.** More renderer surface for no
  visual benefit; the strip already draws triangles.
- **An SDF shape shader.** Adds a shader, a shape record, and AA-specific
  rules for capabilities tier 1 does not need; it does not generalize to
  arbitrary polygons.
- **Baking shapes into textures with `drawQuad`.** Resolution-dependent,
  requires a texture allocation/cache, and cannot express concave polygons
  cleanly.
- **A `MeshData`/`Mesh` per shape.** Adds GPU resources and destroy/GC
  lifecycle for a handful of vertices; contradicts the resource-minimization
  rule.

### D2 — Geometry in C, option bags in the shared prelude

`drawRect`, `drawCircle`, and `drawPolygon` are mid-level drawing functions.
Their option bags are validated once in `src/prelude/prelude.js`; a private
native wire receives normalized values and produces the geometry. The web
bridge calls the same C functions.

Why:

- 2D text is already mid-level C; shapes are the same class of work.
- C geometry is identical on desktop and WASM, avoiding JS-engine trig and
  triangulation drift in goldens.
- ADR 0049 keeps the validation/error catalog shared rather than duplicated
  between the desktop C parser and the web JS bridge.

Rejected alternatives:

- **Tessellate in the shared prelude.** Faster to write and share, but makes
  hot per-frame geometry run through quickjs and gives up exact cross-target
  vertex streams.
- **Validate independently in desktop C and web JS.** Duplicates the mode,
  anchor, and error semantics exactly where parity is most fragile.

### D3 — Polygon fill is deterministic ear clipping

`drawPolygon` accepts absolute frame-space points, rejects fewer than three or
more than 4096 points, drops zero-area/degenerate input, normalizes winding,
and ear-clips a simple polygon. Concave polygons are supported; self-
intersecting input is documented as unsupported.

Why:

- A fan only works for convex polygons; a star is a normal UI/game shape.
- Ear clipping is small, deterministic, and sufficient for simple polygons.
- The 4096-point cap bounds O(n²) worst-case work and the display-list
  footprint; ordinary HUD polygons are far below it.

Rejected alternatives:

- **Convex-only fan.** Simple, but arbitrary user points that look concave
  would silently fill the wrong region.
- **Full polygon boolean/self-intersection support.** Out of scope and a much
  larger algorithm than this tier needs.

### D4 — Circle tessellation is pinned

`drawCircle` uses a triangle fan with `segments` in `3..4096` (default 32).
The first rim point is on the `+x` axis and advances clockwise in the y-down
frame. `radius <= 0` is a no-op.

Why:

- Pinned defaults make the golden reproducible.
- 32 is smooth for HUD sizes and remains cheap for many circles; users can
  raise it for large radar/minimap circles.
- A clockwise y-down rim matches the 2D frame convention.

Rejected alternatives:

- **Adaptive tessellation from screen radius.** More code and non-local
  results; a camera zoom change would alter recorded geometry.
- **raylib's fixed 36.** No benefit over a power-of-two default; the segment
  count is exposed anyway.

### D5 — Frame-transient vertex pool, no new resource

Shape records reference vertices in a frame-transient pool of
`{ float x, y; uint32_t rgba; }`. The pool resets at frame begin and its bytes
count toward the existing display-list budget. No shape handle, class,
`destroy()`, slot bank, or GC finalizer is exposed.

Why:

- Shape geometry is small and only needs to live until playback.
- This keeps the resource taxonomy unchanged (ADR 0011/0012/0014).
- Budget accounting stays visible and bounded.

Rejected alternatives:

- **Inline vertices in the record union.** A circle or polygon can be large;
  a small inline cap would either truncate or split records.
- **Immediate GPU upload at record time.** Couples recording to the sink,
  breaks the surface-less mode, and complicates deferred playback.

### D6 — Anchors and `origin`

The natural anchor is part of the verb:

- `drawRect`: `x`/`y` is the top-left; `origin` is quad-local, default
  `[w/2, h/2]`, matching `drawQuad`.
- `drawCircle`: `x`/`y` is the center; `origin` is relative to the center,
  default `[0, 0]`.
- `drawPolygon`: points are absolute frame pixels; the default pivot is the
  point-set bounding-box center, and `origin` is a local offset from that
  center, default `[0, 0]`.

Why: the anchor users already expect from each shape stays the anchor, while
rotation/scale use the shape's visual center by default.

Rejected alternative: **`drawPolygon(x, y, points)` with points local to an
explicit position.** More consistent with `drawQuad` but forces users to
rebase absolute polygon data; the bounding-box pivot is the lower-friction
immediate-mode choice.

### D7 — Error and degenerate policy

- Finite `width`/`height`/`radius` ≤ 0: no-op, no throw (same health-bar rule
  as `drawQuad`).
- Non-numeric values: `TypeError`; non-finite values: `RangeError`.
- Structural errors (fewer than three polygon points, malformed point tuples,
  >4096 points, invalid `segments`): throw.
- `scale <= 0` or non-finite: throw; `rotation` non-finite: throw.
- Unknown option fields: `TypeError`.

Why: values that can legitimately animate to zero stay guard-free; malformed
data fails loudly.

### D8 — API is fill-only and additive

Tier 1 exposes exactly `drawRect`, `drawCircle`, and `drawPolygon`, with a
shared option bag but no `mode`, `lineWidth`, `join`, `miterLimit`, or
`drawLine`. Tier 2 adds those as optional fields and a new verb; every tier-1
call keeps its meaning.

Rejected alternatives:

- **Ship the `mode` field in tier 1 but reject `'line'`.** Exposes a dead
  value and complicates validation.
- **Expose a raw `drawTriangles` now.** Commits the public surface to a
  vertex-array contract before the vocabulary is proven; `drawPolygon` is
  the general shape primitive users need.

### D9 — No anti-aliasing in tier 1

Shape edges are rasterized aliased, like raylib's basic shapes. Render scale
and post supersampling remain the existing quality options; an SDF/AA shape
path is a separate future feature.

## Risks / Trade-offs

- **Run-builder regression** → frames with no triangle records must take the
  exact old code path and vertex output; existing 2D goldens are the net.
- **Ear-clipping correctness** (holes, self-intersection, duplicate points) →
  restrict to simple polygons, dedupe consecutive duplicates, cap points,
  and cover convex/concave/winding/zero-area cases in unit tests and a
  golden.
- **Cross-target float drift in tessellation** → geometry is C; use the same
  deterministic vertex order on all targets and the existing golden tolerance.
- **Budget accounting** → charge both record bytes and shape-vertex bytes;
  test overflow with synthetic geometry.
- **Exact graphics-membership drift** → update the `js-api` requirement, the
  exact-membership unit test, and the generated reference together; this
  change also reconciles the pre-existing `setFog` omission.
- **API surface creep** → exactly three fill verbs; no descriptor API, raw
  triangles, resource, or shader.

## Migration Plan

Tier 1 of the three-change stack. Apply in order:

1. `add-2d-shape-fills` (this change).
2. `add-2d-shape-strokes`.
3. `adopt-2d-shapes-in-samples`.

No existing sample or golden is required to change in tier 1; existing frames
are unaffected when no shape records exist. Rollback is a revert of the
tier-1 change before tier 2/3 are applied.
