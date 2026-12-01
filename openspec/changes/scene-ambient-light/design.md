# Design

## Context

See `proposal.md` for motivation and the spec deltas for required behaviour.

Today the ambient term is the only light-like value carried inside
`efx_material`; the point lights, directional light, and fog live in
`efx_light_set` / `efx_fog`, and `efx_mesh_record` value-snapshots the light
bank and fog at `drawMesh` time (ADR 0019, ADR 0026). The mesh pipeline copies
the surface material's ambient into `fs_params.ambient` per surface before
`sg_apply_uniforms`; the shader then computes
`ambient.rgb × M_ambient × albedo`.

The material wire is a 20-float block plus five map handles, marshalled by the
shared prelude and mirrored on the web. Omitted ambient currently becomes
black there and in `efx_material_default`, so "no ambient" and "ambient black"
are indistinguishable. The default material and glTF-converted materials both
leave ambient black.

Most existing content sets ambient explicitly — 37 files across `tests/goldens`,
`gallery/samples`, and `examples` — often as a per-material tint rather than a
neutral environment fill. The design therefore treats material ambient as an
override, preserves it, and keeps the scene ambient default black so existing
output is unchanged.

## Goals / Non-Goals

**Goals:**

- Add one persistent scene ambient colour with the same record-snapshot
  semantics as the light bank and fog.
- Make it the default ambient for lit mesh surfaces while letting a material
  supply its own colour, including black as an explicit opt-out.
- Allow an ambient map with an inherited scene colour, without duplicating the
  scene value into the material.
- Keep the shader and generated `shaders/mesh.h` untouched; resolve the
  effective ambient on the CPU, as the pipeline already does per surface.
- Preserve every existing golden and every existing explicit-ambient scene.

**Non-Goals:**

- No additive scene-plus-material model, no environment grouping, and no
  ambient contribution to unlit, 2D, billboard, or particle draws.
- No shader change, no new GPU resource, no new slot bank, and no new
  script-visible class.
- No automatic ambient from the clear colour, fog colour, or script-drawn
  skybox.

## Decisions

### D1 — Scene ambient lives in the light bank

Add `float ambient[4]` to `efx_light_set` rather than adding a separate field
to `efx_mesh_record`. `efx_light_set` is already memset to zero by
`apply_default_state`, value-snapshotted into every mesh record, passed to the
CPU reference, and replayed with transparent records. The scene ambient
therefore inherits all of that for free; the record grows by 16 bytes inside an
existing snapshot, and `efx_render_reset_state()` already clears the bank.

Alternatives considered:

- **New `efx_mesh_record` field** — duplicates the snapshot machinery and
  leaves the CPU reference needing a separate parameter. Rejected.
- **A separate `efx_environment` struct** — clean on paper but creates a second
  scene-state container for one colour, and the light bank is already the
  natural home for a light term. Rejected.
- **Read `R.lights.ambient` at playback** — violates the value-snapshot
  display-list contract (ADR 0019) and changes already-recorded draws when a
  script calls `setAmbientLight` mid-frame. Rejected.

### D2 — Precedence is replacement, not addition

For a lit surface the effective ambient colour is the material's ambient colour
when the material supplied one; otherwise it is the scene ambient captured in
the record. The material's ambient map, if any, multiplies that effective
colour. This gives an exact per-surface opt-out (`ambient: { color: [0,0,0,1] }`)
and keeps the existing "material ambient is the surface's ambient" meaning.

Alternatives considered:

- **Additive (`scene + material`)** — simpler and retrofits existing content
  without edits, but cannot cancel the scene ambient for a surface except by
  rendering it unlit or binding a black ambient map. It also changes the
  meaning of an explicit material ambient once a scene ambient is set. Rejected
  for this change; it remains the natural option if the product intent changes
  to "environment fill for everything".
- **Scene-only (retire material ambient)** — the cleanest conceptual model, but
  it removes a channel named by `vision.md` and breaks per-surface tints used
  by the curated samples. Rejected.
- **Multiplicative** — cannot preserve both the black default material and the
  existing explicit ambient colours without changing defaults or output.
  Rejected.

### D3 — A presence bit, not a black sentinel

Add `has_ambient_color` to `efx_material` and a 21st float to the material block
(at index 20). The flag records whether the JS material supplied an ambient
`color`; `ambient_map` already has its own presence through a non-zero handle.
`efx_material_default` leaves the flag clear, so the engine default material and
glTF-converted materials inherit the scene ambient.

The block grows from 20 to 21 floats. The known copies that must change
together (also called out in `AGENTS.md`) are:

- `src/prelude/prelude.js` `__efxMaterialWire`
- `src/web/js/core.js` `__efxMaterial`
- `src/api/api_3d.c` `wire_mat_from_block`
- `src/web/bridge_render3d.c` `bridge_mat_from_wire`
- `src/web/js/audio.js` `createMeshData` material stride (`20` → `21`)

Alternatives considered:

- **Use the ambient colour alpha as the flag** — alpha is documented as ignored
  and a script can legitimately pass any alpha; overloading it is a hidden
  sentinel. Rejected.
- **Use a negative component or `NaN`** — hidden sentinel, leaks into the
  shader if not sanitised, and is hostile to debugging. Rejected.
- **Copy the scene ambient into the material at bind time** — makes the value
  stale when the scene changes and makes binding order matter. Rejected.
- **A separate boolean field in the material object** — the script API already
  expresses presence by whether `ambient.color` was supplied; a second flag
  would be redundant. Rejected.

### D4 — Ambient colour is optional when an ambient map is present

The ambient channel accepts `{ color?, map? }` and at least one of the two.
`has_ambient_color` distinguishes inheritance from an override; `ambient_map`
distinguishes map presence. This lets a material use the scene colour with an
ambient/AO map, and keeps the future glTF occlusion mapping cheap: the importer
can bind the map and leave the colour unset.

`ambient: {}` is rejected as an almost-certain authoring mistake. The other
three channels keep their existing `color` requirement.

Alternatives considered:

- **Require `color` whenever `ambient` is present** — forces a material that
  wants an ambient map to duplicate the scene colour, and the duplicated value
  stops following scene changes. Rejected.
- **A separate material-level `ambientMap` field** — splits one channel across
  two locations and complicates validation. Rejected.

### D5 — Resolve in the pipeline, leave the shader alone

`mesh_record_surface` already receives the record and the per-surface material,
and already writes `fs->ambient` before applying uniforms. It will select
`mat.has_ambient_color ? mat.ambient : mr->lights.ambient`. The GLSL expression
`ambient.rgb * m_amb * albedo` and the generated `shaders/mesh.h` stay
unchanged; the web build shares the same C pipeline. The CPU reference reads
`lights->ambient` and applies the same precedence.

The ambient map multiplies the effective colour, including the scene portion.
That is the desired behaviour for an AO-style map; if the product later wants
the scene term unmodulated by a material map, that becomes an explicit shader
change with its own delta.

### D6 — Persistent state, positional colour setter, black default

`efx.graphics.setAmbientLight(color)` takes a `Color` positionally and `null`
disables it, mirroring `setClearColor` and the "required inputs positional"
convention. There is no options bag because there is only one required value.
The state persists across frames like the light bank and fog, rather than the
frame-local default rule that applies to `setBlendMode`; `docs/js-api.md`
records it in the persistent-state list.

The startup default is black, so a script that never calls the setter sees the
current behaviour and all existing goldens stay byte-identical. A non-zero
default would change every scene and every baseline. `efx_render_reset_state()`
clears it with the rest of the light bank, so a game swap starts black.

### D7 — Resource classification

Scene ambient is plain fixed-value engine state inside the pre-allocated light
bank: no handle, no `destroy()`, no GC finalizer, and no new class. It does not
change the "lights are the only slot-based bank" rule because it is a single
scene value, not an indexed slot.

### D8 — Documentation and ADR

`docs/js-api.md` gains the persistent-state entry, the material override rule,
and the map-only ambient form. `gallery/src/api/efx.d.ts` gains
`setAmbientLight`, the ambient-channel shape, and the updated material docs;
`docs/api/` is regenerated from it. A new ADR
`docs/decisions/0068-scene-ambient-light.md` records D1/D2/D4 (light-bank
ownership, replacement precedence, and map-only ambient) and is indexed in
`docs/decisions/README.md`.

## Risks / Trade-offs

- **Existing explicit-ambient content ignores the scene ambient** → This is the
  chosen replacement semantics, not a bug. Document it and migrate curated
  samples selectively; an author who wants the fill keeps the material ambient,
  and one who wants the scene default removes it.
- **The 20 → 21 float material block has five copies** → Update all five in one
  change and add a cross-runtime material-wire test; `AGENTS.md` already lists
  the sites. A missed stride would misread maps or flags on web.
- **C-side materials built without the flag silently inherit** → Update every
  unit test and importer that writes `.ambient`; keep `efx_material_default`
  clearing the flag and consider a small test helper if the construction sites
  grow.
- **A strong scene ambient washes out directional shadows** → Ambient is
  deliberately unshadowed, so it is the shadow fill; content tunes the colour.
  No engine cap is added.
- **The ambient map modulates the scene term as well as a material override** →
  Intended for AO-style maps and documented; a different composition would need
  a shader change.
- **Record budget grows by 16 bytes per mesh record** → The light bank already
  grows the record and the byte-based budget absorbs it (ADR 0026). No capacity
  change is expected, but the record-budget test must confirm it.
- **Default black makes the feature invisible until used** → Intentional for
  backward compatibility; the new golden and sample documentation show the
  opt-in.

## Migration Plan

No content, data, or save-format migration is required. Scene ambient defaults
to black, material ambient remains an override, and the engine default and glTF
materials inherit a black scene ambient until a script calls
`setAmbientLight`. Existing goldens should stay byte-identical; the new golden
is additive. Rollback is a revert of the change (the state is per-frame
transient and has no persisted form).

## Open Questions

None that affect the specs or the task breakdown.
