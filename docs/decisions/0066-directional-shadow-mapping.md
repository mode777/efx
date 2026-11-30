# 0066 — Directional shadow mapping is one frame-global, platform-private map with CPU-composed light matrices

Status: Accepted (2026-11, change `directional-shadow-mapping`)

## Context

EFX lights meshes with one directional light but had no occlusion, so floating
geometry lacked ground contact and the gallery used a painted blob-shadow
billboard. The display list already contains every mesh draw with its model
transform, material alpha route, `depthWrite` flag, pose state, camera, and
light snapshot, so a light-space pass can be built by re-traversing it. The
open questions were ownership (one map cannot be per-record), the fitting rule
(the directional light has only a direction), and the two backend conventions
already owned by the engine: ADR 0025's depth-range fold and ADR 0028's
render-target y-flip. Full process record:
`openspec/changes/directional-shadow-mapping/`.

## Decision

- **Frame-global state, one map per frame.** `efx.graphics.setShadows(enabled)`
  is a plain value toggle, default off, persisted until changed and reset by a
  game swap. It is read once at playback, like the post chain, not snapshotted
  per mesh record. When enabled and the frame has a directional light, exactly
  one shadow map is generated before the scene pass.
- **Canonical shadow view.** The camera and directional light snapshotted in
  the first mesh record whose directional light is enabled define the shadow
  view. A frame that changes camera or light mid-frame gets one best-effort
  map; the engine never allocates a second map for it.
- **Camera-frustum fit.** The orthographic light camera fits x/y to the
  canonical camera's frustum corners, uses a square extent, snaps its center
  to whole shadow texels, and takes its z range from the frustum plus the world
  AABBs of eligible casters. The fit is recomputed per frame; scripts have no
  shadow camera, distance, resolution, or bias parameter.
- **Platform-private ownership.** `src/platform/pipeline.c` owns a 1024²
  `SG_PIXELFORMAT_DEPTH` image, its attachment/texture views, a comparison
  sampler, a depth-only caster pipeline, and a 1×1 dummy depth view for the
  shadows-off binding. The render module owns only the enable flag and the
  pure-C fit helper (`src/render/render_shadow.c`). No shadow-map handle,
  class, `destroy()`, or new sink operation reaches scripts.
- **CPU-composed matrices.** The caster matrix carries the ADR 0025 depth fold
  on `origin_top_left` backends and the ADR 0028 y-flip on GL-family render
  targets. The receiver matrix maps world space to `uvz` with
  `x' = 0.5x + 0.5`, `y' = 0.5 - 0.5y`, and `z' = 0.5z + 0.5`; the raster-side
  folds make it agree on every backend. Shaders never branch on backend.
- **Routing.** Opaque and alpha-mask mesh surfaces with `depthWrite: true`
  cast (skinned draws use the posed buffer; unlit opaque geometry still casts).
  `'blend'` surfaces, `depthWrite: false` draws, quads, billboards, and
  particles do not cast. The caster pass is two-sided: a single-sided or posed
  quad can face away from the light while still needing to cast. Lit mesh
  surfaces receive; the PCF shadow factor multiplies only the directional
  light's diffuse/specular term. Ambient, emissive, point lights, fog, and the
  unlit path are unchanged.
- **Fixed quality.** A `NEAREST` comparison sampler plus a fixed 3×3 PCF
  kernel (manual taps; D32F is not guaranteed filterable on WebGL2), a
  world-space normal offset of about `1.5 × texel_world`, and a small
  normalized-depth bias. No backend depth-bias units and no script-facing
  quality knobs. The depth-only pass explicitly sets
  `SG_STOREACTION_STORE`: Metal's default store action is DontCare, which
  leaves the sampled shadow map undefined after the pass (the macOS golden
  showed an almost fully shadowed scene until this was set).

## Consequences

- Existing frames are byte-identical while shadows are disabled, so the F1–F14
  golden baseline is unaffected. A shadows-enabled frame is a new visual
  contract pinned by a dedicated golden.
- The display list remains the single scene description. There is no retained
  caster list or scene graph; a future shadow-aware cull can extend record-time
  frustum culling without changing the map ownership.
- The one-map assumption matches the fixed one-directional-light limit. Point
  lights, cube maps, cascades, cached maps, per-object cast/receive flags, and
  configurable quality are future changes against this record.
- Record-time culling still applies: a caster outside the camera frustum is not
  in the display list and cannot cast unless the draw uses `cull: false`.
- Render-target segments share the canonical map. A mask that is itself a
  render target is sampled from its pre-frame state because the shadow pass
  runs before RT segments; static mask textures are the supported case.
- Shadow-edge stability across software rasterizers is a verification concern;
  the fixed kernel may be widened to 5×5 during verification, but remains an
  engine constant rather than an API option.

## Rejected alternatives

- **Per-record shadow enable/matrix or per-record maps** — one depth image
  cannot represent different light projections; per-record maps multiply
  passes and memory for a feature whose fixed limit is one directional light.
- **Map from final playback-time camera/lights** — a late `setCamera3D` or
  `setDirectionalLight` would change the shadow view of already-recorded draws,
  weakening ADR 0019's snapshot contract.
- **Fixed world or camera-centered box** — a fixed world box fails when the
  play area moves; a fixed camera box needs a magic distance and clips distant
  receivers, while the API deliberately has no distance knob.
- **Reuse the script-visible RenderTarget registry** — would consume a target
  slot, require a depth-sampling API, and create an engine resource with no
  script owner; the RT lifecycle is the wrong model.
- **Face culling in the shadow pass** — back-face culling drops a single-sided
  or posed quad facing away from the light; front-face culling removes
  single-sided planes, heightfields, and terrain. Two-sided casting plus
  receiver bias is robust for both.
- **LINEAR comparison filtering** — not reliably filterable for D32F on
  WebGL2; manual PCF over `NEAREST` comparisons is portable and deterministic.
- **A color R32F shadow target** — a viable fallback if a backend mishandles
  depth comparison, but it costs extra bandwidth and memory for no expected
  benefit.
