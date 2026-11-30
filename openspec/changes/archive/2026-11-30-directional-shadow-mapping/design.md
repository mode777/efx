# Design

## Context

See `proposal.md` for motivation. The relevant current state:

- `src/render` owns the frame-transient display list and is Sokol-free; GPU
  work goes through the sink. Mesh records snapshot the camera, light bank,
  fog, material binding, alpha route, `depthWrite`, and `skinned` flag.
- `src/platform/pipeline.c` owns pass playback, pipelines, samplers, the
  engine white texture, and the post targets. It already walks the record list
  and can draw a mesh surface from either its bind-pose or posed vertex buffer.
- Mesh draws are frustum-culled at record time (ADR 0065); a culled draw never
  reaches the display list.
- Two backend conventions are already engine-owned: the ADR 0025 depth-range
  fold (`origin_top_left`: z `[-1,1] → [0,1]`) and the ADR 0028 render-target
  y-flip on GL-family backends. Shadow matrices must obey both.
- Sokol supports the required primitives without a new dependency: depth
  images, depth-only render passes (`color_count == 0`), comparison samplers,
  and sokol-shdc's `@sampler_type … comparison` / `sampler2DShadow` support.

## Goals / Non-Goals

**Goals:**

- One automatic directional shadow map per frame, generated from the display
  list, with no new scene graph and no script-visible resource.
- Correct and identical behavior on GLCORE, D3D11, Metal, and WebGL2, with all
  backend differences folded into CPU-composed matrices.
- Shadow only the directional-light term; keep ambient, emissive, point
  lights, fog, alpha routing, and the unlit path unchanged.
- Default off, so existing goldens and scripts are untouched.
- Deterministic fit/sampling logic that can be unit-tested headlessly.

**Non-Goals:**

- Point-light cube shadows, cascades, cached/static maps, PCSS, or any
  configurable shadow quality.
- Per-object cast/receive flags or per-record shadow state.
- Exposing the shadow map or a shadow camera as a render target, texture, API
  object, or shader hook.
- Shadowing 2D quads, billboards, particles, `'blend'` surfaces, or
  `depthWrite: false` draws.

## Decisions

### D1 — Frame-global state, one map, canonical view from the first lit mesh

`setShadows(enabled)` stores a single `render_state` flag. `efx_pipeline_play`
reads it once and treats shadowing as a frame-level effect, like the post
chain. It is not snapshotted per mesh record. The canonical shadow camera and
directional light are the snapshots carried by the **first mesh record whose
directional light is enabled**; that record's camera defines the fitted view.
The shadow pass then re-traverses all recorded mesh draws, not just that one.

If no mesh record has an enabled directional light, no map is generated and no
fragment is shadowed. A frame that changes camera or light mid-frame gets one
best-effort map; the engine does not allocate a second.

Why: a shadow map is a single depth image and cannot represent per-record
camera/light snapshots. Making the toggle a post-like frame effect avoids
record-layout growth and keeps the documented one-camera / one-directional-
light model coherent. Using the first lit mesh record (rather than the final
global state) keeps the map tied to the recorded frame.

Alternatives rejected:

- **Per-record `shadows` bool plus the same map** — deferred; it would not fix
  the one-map/one-light problem and adds record bytes for no v1 need.
- **Map from the final `R.camera3d` / `R.lights` at playback** — a late
  `setCamera3D` or `setDirectionalLight` would change the shadow view of
  already-recorded draws, weakening ADR 0019's snapshot contract.
- **Per-record matrices or per-record maps** — a map cannot serve multiple
  light projections; per-record maps multiply passes and memory for a feature
  whose fixed limit is one directional light.

### D2 — Platform-private shadow map; no sink or resource-model change

The GPU depth image, attachment/view pair, comparison sampler, caster shader,
and caster pipeline live in `pipeline.c` as a `pipe_shadow` block. The render
module exposes only the global enable state and a pure-C fit/matrix helper for
unit tests. No shadow-map handle, class, `destroy()`, or sink operation reaches
scripts. The map is a lazily allocated, engine-owned fixed resource (like the
post targets and the white texture), released with the renderer.

Alternatives rejected:

- **Reuse the script-visible RenderTarget registry** — would consume a target
  slot, require a depth-sampling API, and create a resource with no script
  owner; the RT lifecycle (handles, ref counts, deferred destroy) is the wrong
  model for an internal fixed resource.
- **Add a depth-sampling operation to `efx_render_sink`** — unnecessary; the
  shadow pass is platform playback, not a render-module resource operation.
- **Let `src/render` own the GPU image** — violates the ADR 0003 module wall.

### D3 — Compose the light matrices on the CPU; shaders see only a lookup matrix

Let `L` be the GL-convention light view-projection from the fit. The platform
builds two matrices:

- **Raster matrix** for the shadow pass: `L` with the ADR 0025 depth fold on
  `origin_top_left` backends, and the ADR 0028 y-flip on GL-family backends
  (the shadow map is an offscreen target).
- **Lookup matrix** for receivers: maps world space to shadow `uvz` with
  `x' = 0.5x + 0.5`, `y' = 0.5 - 0.5y`, and `z' = 0.5z + 0.5` on GL (window
  depth) or `z' = z` on D3D11/Metal (already folded to 0..1).

The shader consumes `world → uvz` and never branches on backend. This is the
same discipline as ADR 0025: platform conventions are folded into matrices,
not GLSL.

Alternatives rejected:

- **Backend `#ifdef`s or a y-flip uniform in the shader** — violates the
  single-GLSL-source rule (ADR 0021) and hides a platform concern in shader
  code (ADR 0025).
- **Per-backend shader flavors** — multiplies the maintenance surface ADR 0021
  exists to prevent.
- **Sample a color R32F depth target instead of a depth texture** — a viable
  fallback if a backend misbehaves with depth comparison, but it costs extra
  bandwidth and memory for no expected benefit.

### D4 — Camera-frustum fit with scene-depth coverage and texel snapping

The fit is computed per frame from the canonical camera:

1. Reconstruct the 8 world-space corners of the perspective frustum.
2. Build a light-space basis from `normalize(dir)` with a `+Z` fallback up
   vector when the light is near-vertical.
3. Fit x/y to the frustum corners; use the larger axis to form a square box
   (with a small margin) so the square map has uniform texels.
4. Fit z to the union of the frustum corners and the world AABBs of all
   shadow-casting mesh records, transformed into light space. A caster behind
   the camera can still shadow a visible receiver; x/y need not include
   off-screen casters because a caster along a light ray through a visible
   receiver shares that receiver's light-space x/y.
5. Snap the box center to whole shadow texels. The resulting world-units-per-
   texel value drives the receiver normal offset.
6. Compose the orthographic projection and both matrices from D3.

The fit is recomputed every frame; there is no script-facing shadow distance,
bounds, or resolution. If shimmering is visible under an orbiting camera,
quantize the square extent to a coarse step (the texel snap already removes
translation crawl).

Alternatives rejected:

- **Fixed world box around the origin** — breaks as soon as the play area
  moves away from the origin.
- **Fixed box around the camera** — stable, but needs a magic distance and
  clips distant receivers; the API deliberately has no distance knob.
- **Fit to all scene bounds only** — a large ground plane dominates the map and
  wastes resolution on invisible areas.
- **Cascaded shadow maps** — the correct long-term answer for large worlds but
  a much larger feature; deferred.

### D5 — Fixed 1024² D32F map, comparison sampler, 3×3 PCF, normal-offset bias

The map is an `SG_PIXELFORMAT_DEPTH` (D32F) image with a depth-attachment view
and a texture view, cleared to 1.0. The caster pipeline is depth-only
(`color_count == 0`) with `LESS_EQUAL`, depth writes on, no face culling, and
a uint32 index type. The receiver uses a comparison sampler (`LESS_EQUAL`,
`NEAREST` filters, clamp-to-edge). `NEAREST` avoids WebGL2's D32F
filterability limits; the shader performs a fixed 3×3 PCF tap pattern with a
1-texel step manually.

Bias is receiver-side and backend-independent: a world-space normal offset of
about `1.5 × texel_world` before projecting, plus a small normalized-depth
bias derived from the fit's depth span. The caster pass does not rely on
backend depth-bias units. It is two-sided: a single-sided or posed quad can
face away from the light while still needing to cast (observed with the
skinned-quad golden), and the normal/depth bias handles the extra near/far
depth pair on closed meshes. Front-face culling would silently drop some
casters, so it is not used.

A 1×1 depth image is created at install and bound as the shader's shadow view
whenever shadows are off or the map is not allocated, so the mesh shader has
valid bindings without a pipeline permutation.

Alternatives rejected:

- **LINEAR comparison filtering** — not reliably filterable for D32F on
  WebGL2; manual PCF with `NEAREST` is portable and deterministic.
- **Face culling in the shadow pass** — back-face culling drops a single-sided
  or posed quad when it faces away from the light (observed with the skinned
  golden); front-face culling silently removes single-sided ground/terrain
  casters. Two-sided casting plus receiver bias is the robust choice.
- **Backend depth-bias settings** — constant/slope units differ across APIs;
  a shader-space bias is easier to keep within golden tolerance.
- **A color R32F shadow target** — kept as a fallback, not the default.

### D6 — Shadow pass as a second display-list traversal

`efx_pipeline_play` runs `shadow_play(records, count)` before `play_records`
opens the default/scene pass. `shadow_play`:

1. Finds the canonical record and fits/composes the matrices (D1/D4).
2. Allocates or reuses the map; begins a depth-only pass and clears depth.
3. Iterates every record of type `EFX_RECORD_MESH` whose surface route is not
   `'blend'`, whose record has `depthWrite`, and whose mesh is live.
4. For each eligible surface: bind the caster pipeline, the surface's vertex
   buffer or posed buffer, its index buffer, and the alpha mask (white
   fallback); upload a new pose revision when needed; set the caster's
   `light_mvp = light_vp × model`; draw.
5. End the pass and publish the lookup matrix plus the enabled state for the
   receiver uniforms.

Skinned casters use the same `posed_vbuf` and `pose_revision` mechanism as the
main pass, so the pose upload happens once and the main pass skips it.
Alpha-mask casters sample the mask and discard below `0.5`; opaque casters use
the engine white texture and never discard. Unlit opaque meshes still cast.

Records in render-target segments are eligible under the same rules; the frame
still has one canonical map. A mask that is itself a render target written
earlier in the same frame is a documented ordering limitation: the shadow pass
runs before the RT segment, so casters should use static textures for masks.

Alternatives rejected:

- **Generate the map from a separate shadow-caster list** — a second scene
  representation would drift from the display list; re-traversing the records
  is the whole architectural advantage here.
- **Reuse the lit mesh shader for casters** — pulls in lighting, material,
  map, and fog uniforms and does per-fragment work that a depth-only pass does
  not need.
- **Run the shadow pass after the transparent replay** — the map must exist
  before any receiver draws, so it cannot be deferred.

### D7 — Receiver shader and caster shader

`shaders/mesh.glsl` gains:

- VS: a `world → light clip` matrix and a normal-offset scalar; compute
  `shadow_pos = light_vp × vec4(world_pos + n × offset, 1)` and pass it to the
  fragment stage.
- FS: a `shadow_params` block (enabled flag, depth bias, texel size), the
  shadow depth texture, and a comparison sampler. In the lit path only, after
  the directional light is found, compute `S` with the 3×3 PCF taps and
  multiply the directional term. Out-of-map coordinates and `S` when disabled
  resolve to `1`.

`shaders/shadow.glsl` is a new depth-only caster shader: VS transforms by
`light_vp × model`; FS samples the optional alpha mask and discards below
`0.5`. It declares only the attributes the depth pass consumes (`a_pos`,
`a_uv`), and the caster pipeline layout is the matching two-slot subset of the
48-byte mesh vertex. That avoids a GL "attribute not found in shader" warning
while still covering every input the shader signature uses (D3D11 rejects
partial coverage, not extra stride).

`pipeline.c` always binds the shadow view/sampler for mesh draws (real map or
the 1×1 dummy), so there is one mesh pipeline family, not a shadow-on/off
permutation. Shader headers are regenerated with the pinned sokol-shdc and
committed; the existing drift check applies.

Alternatives rejected:

- **Compute shadow coordinates in the fragment shader from world position** —
  one extra matrix multiply per fragment; the vertex path is cheaper and
  already has the normal matrix for the offset.
- **Two mesh shader variants (shadow on/off)** — an internal permutation for a
  single uniform branch; ADR 0026 prefers the uniform-driven single shader.
- **No alpha-mask support in casters** — cutout foliage would cast solid
  rectangular shadows; the main shader's mask path is cheap to mirror.

### D8 — API and binding plumbing

- `src/render/render.h`: `efx_render_set_shadows(int enabled)` and
  `efx_render_shadows(void)`; state in `render_state`; default `0` and reset in
  `apply_default_state` so a game swap turns shadows off.
- `src/platform/pipeline.c`: `pipe_shadow` lifecycle; `shadow_play`; receiver
  uniform/binding changes; shutdown cleanup.
- `src/prelude/prelude.js`: `efx.graphics.setShadows(enabled)` validates the
  boolean and calls `natives.setShadows(enabled ? 1 : 0)`.
- Desktop: a native wire function (in `api_lighting.c` or a small
  `api_shadow.c`) registered in `runtime.c`.
- Web: `efx_bridge_set_shadows(int)` in `bridge_render3d.c`, exposed through
  `src/web/js/audio.js`'s `natives` object; the shared prelude does the
  validation.
- `gallery/src/api/efx.d.ts` + regenerated `docs/api/`; `docs/js-api.md`
  records that shadows are a frame-global render state like the post chain,
  not a per-draw option.
- `efx_lighting_shade` gains a `float shadow` parameter (default `1` for
  callers/tests) applied to the directional light's diffuse and specular terms;
  existing CPU-reference tests pass `1` and remain analytically identical.

No unmanaged resource is exposed to scripts: the shadow map is engine-owned
and fixed, so ADR 0011/0012's GC-finalizer/`destroy()` discipline does not
apply — there is nothing for a script to own.

Alternatives rejected:

- **`setDirectionalLight({ shadows: true })`** — ties the toggle to every
  light re-set and makes a persistent global effect awkward; a separate state
  toggle also leaves room for future point-light maps.
- **A per-material or per-draw `castShadow` / `receiveShadow`** — deferred;
  the v1 API is intentionally just the enable switch.
- **A shadow-map options bag in v1** — no quality knobs are wanted yet; the
  signature can grow a trailing options bag later without breaking callers.

### D9 — Verification

- Headless unit tests for the pure-C fit and matrix helper: frustum corners
  inside the ortho box, z coverage of casters, texel snapping, degenerate
  light direction, and known world→uvz results under both backend conventions.
- CPU-reference tests for `shadow = 0 / 0.5 / 1`, proving only the directional
  diffuse/specular terms scale.
- A new committed golden scene (`tests/goldens/shadow_directional`): static
  camera, ground plane, cube/sphere, directional light, `setShadows(true)`.
  It is exercised by the existing native and Emscripten golden jobs.
- The existing golden suite runs with shadows never enabled and must stay
  byte-identical within tolerance.
- Remote verification (`tools/verify_remote.py all <branch>`) before the
  four-target gate; docs check (`docs:check`), prelude regeneration
  (`gen_prelude.py --check`), and the gallery type check.

The main verification risk is shadow-edge stability across software
rasterizers. The 3×3 PCF baseline may be widened to a fixed 5×5 kernel during
verification if edge pixels exceed the ±2/255, 99.5% policy; that is an
engine constant, not an API knob. The golden scene should use a soft enough
penumbra to absorb backend depth-rounding rather than a pathological hard
edge.

## Risks / Trade-offs

- **Depth-comparison sampler + depth texture on all four backends** → Sokol
  and sokol-shdc support the path, but validate it with a small spike before
  the full feature; the R32F color-target fallback remains available.
- **Depth-only pass store action on Metal** → the pass must set
  `SG_STOREACTION_STORE`; Metal defaults an attachment to DontCare, so sampling
  the map after the pass reads undefined memory (observed as a nearly fully
  shadowed macOS golden until fixed).
- **Y-flip/depth-remap sign errors** → pure-C known-point tests plus a golden
  that would show a vertically mirrored or offset shadow; the convention is
  folded once in the platform layer.
- **Golden edge instability** → fixed PCF, 1024² map, soft golden penumbra;
  widen the fixed kernel only if the four-target run demands it.
- **One camera / one directional light per frame** → documented by the
  canonical-view rule; multi-camera frames are best effort.
- **Off-screen casters** → record-time culling still applies; `cull: false`
  is the escape hatch and a future shadow-aware cull can revisit it.
- **Render-target alpha masks** → the shadow pass precedes RT segments, so a
  mask that is a render target is sampled from its pre-frame state; documented
  as a limitation, with static mask textures as the supported case.
- **Performance** → a second geometry traversal and nine comparison taps per
  lit fragment; acceptable at PS2-era scene sizes and the fixed 1024² budget.
- **Mid-frame camera/light changes** → the first lit mesh record wins; a
  second map is deliberately not generated.

## Migration Plan

No data or API migration. Shadow mapping defaults off, so existing scripts,
samples, and goldens are unchanged. Rollback is `setShadows(false)` at runtime
or reverting the change; the engine-owned map is released with the renderer.

## Open Questions

None that affect the specs or task breakdown. The PCF kernel width (3×3 vs a
fixed 5×5) is a verification-time tuning choice within the fixed-filter
requirement.
