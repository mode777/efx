# Design

## Context

See `proposal.md` for motivation. After `update-sokol`, dynamic textures are
single-slot persistent images created with `.usage.copy_dst` and initial
pixels. `src/platform/pipeline.c` already owns a growable transient staging
buffer arena and flushes pending uploads with `sg_copy_buffer_to_image`
before playback, but every upload record currently assumes a full mip-0
copy. Sokol supports a destination rectangle (`dst.x`, `dst.y`,
`size.width`, `size.height`) and source row/slice pitch, so no shadow image or
vendor change is required. The JS update validation lives on the native hot
path (`src/api/api.c`) with a mirrored web path
(`src/web/js/core.js` + `src/web/bridge_render2d.c`), per ADR 0049.

## Goals / Non-Goals

**Goals:**

- Add the additive region overload on existing `Texture` instances while
  keeping one-argument exact-size `update(imageData)` byte-for-byte compatible.
- Stage and copy only the changed region with correct stride handling for
  source crops and odd-width `indexed8` data; preserve untouched texels.
- Keep validation atomic and error classes/messages identical across desktop
  and web; keep CPU-only (`--script`) runs validating and succeeding.
- Keep the change self-contained: no shadow memory, no new resource class,
  no new property, no Sokol/vendor update, no shader change.

**Non-Goals:**

- No mip-level/sub-mip updates, compressed formats, render-target updates,
  immutable texture updates, readback, or virtual texturing.
- No change to `createTexture` options, texture formats, sampler state, or the
  `{ dynamic: true }` create-time opt-in.
- No automatic dirty-rect propagation or coalescing across updates; each
  region call produces one staging record and copy in call order.
- No new ADR for dependency/Sokol behavior; ADR 0086 only records the region
  update rule and amends ADR 0061's no-sub-rectangle scope.

## Decisions

### D1 — Direct staged region copies, no CPU shadow

The dynamic `copy_dst` image remains authoritative across frames. A region
update stages only its bytes into the existing transient staging arena and
emits `sg_copy_buffer_to_image` with the destination rectangle at the frame
flush before any render pass. Untouched destination texels are never rewritten.

- *Rejected:* keeping a CPU shadow and re-uploading the full texture. Sokol's
  old double-buffered `dynamic_update` path forced that workaround; the
  current persistent copy model does not, and a shadow would add per-texture
  CPU memory plus full-texture bandwidth for small patches.
- *Rejected:* `sg_write_image_transient` + `sg_copy_image_to_image`. Sokol's
  own guidance prefers a staging buffer + `sg_copy_buffer_to_image`, and the
  platform arena already has that machinery.
- *Rejected:* direct GL/native sub-image calls or a vendored Sokol patch; the
  engine relies on Sokol's four-target copy path (ADR 0006/0015).

### D2 — API shape: positional destination, optional crop bag

Add an overload on `EfxTexture`:

```ts
update(imageData: EfxImageData): void;
update(imageData: EfxImageData, x: number, y: number,
       opts?: TextureUpdateOptions): void;

interface TextureUpdateOptions {
  sourceRect?: SourceRect;
}
```

`x`/`y` are required region inputs, so they are positional; the only optional
input, the source crop, stays in one all-optional trailing bag (js-api
argument convention). `update(imageData)` remains the exact-size full
replacement path, avoiding a breaking semantic change for smaller images.

- *Rejected:* a separate `updateRegion(imageData, x, y, opts?)` method. It is
  convention-clean but splits one operation across two names; the overload
  keeps `update` as the sole mutator and is straightforward to type via
  overloads.
- *Rejected:* `update(imageData, { x, y, sourceRect })`. Required fields in an
  options bag violate the argument convention and make partial omission
  ambiguous.
- *Rejected:* allowing a smaller ImageData in the one-argument call. That
  silently changes the existing exact-size error contract; callers must opt
  into placement by supplying `x` and `y`.

### D3 — Validation, integer pixels, and atomicity

Coordinates and `sourceRect` fields are integer pixels (unlike float sampling
`sourceRect` on draws). Validation happens before any staging write so a
throwing call changes nothing:

- `TypeError`: receiver not a live `Texture`, argument not an `ImageData`,
  non-number/non-finite coordinates, non-object options, unknown option
  fields, malformed/non-finite `sourceRect` fields, non-dynamic texture,
  destroyed texture, or pixel-format mismatch.
- `RangeError`: non-integer coordinates/`sourceRect` fields, non-positive
  `sourceRect` width/height, destination or source rectangle outside bounds.
- The one-argument form keeps its current exact-size `TypeError` behavior.
- Desktop implementation validates in `src/api/api.c`; the web binding
  mirrors the same checks and codes in `src/web/js/core.js`/the bridge so
  both runtimes throw identical classes and byte-identical messages, pinned in
  `tests/scripts/s_error_catalog.{js,expected.txt}`.

`sourceRect` defaults to the whole `imageData`; destination width/height are
the crop's (or imageData's) dimensions. Source rectangle bounds are checked
against the source ImageData; destination bounds are checked against the
texture. Options reject unknown fields (typo protection). A `sourceRect` with
missing or non-number fields throws `TypeError`; fractional values throw
`RangeError`.

### D4 — Internal sink and staging representation

Extend the render seam with a region-aware update (full update becomes the
region covering the whole texture):

```c
typedef struct efx_texture_update_region {
    int x, y;          /* destination top-left in texture pixels */
    int src_x, src_y;  /* source top-left in ImageData pixels */
    int w, h;          /* copied width/height in pixels */
    int src_w, src_h;  /* source ImageData size for row stride */
} efx_texture_update_region;
```

Replace the sink's full-only `update_texture(ud, native, pixels, format)` with
one region-aware callback `(ud, native, region, pixels, format)`; both the
existing full core entry and the new region entry route through it.
`src/render/render_texture.c` validates handle, dynamic flag, non-null pixels,
positive region extents, format, and bounds in both texture and source, then
calls the sink. Mock-sink unit tests adapt to the region struct.

Platform staging (`src/platform/pipeline.c`) adds destination `x/y/w/h` and
`row_pitch` to each `pipe_tex_upload` entry:

- **Contiguous rows** (`src_x == 0` and `src_w == w`): stage `w*h*bpp` bytes in
  one `sg_write_buffer_transient` call; `row_pitch = w*bpp`.
- **Cropped rows** (a narrower source column range): stage rows individually
  at `row_pitch = round_up(w*bpp, 4)` using one transient write per row, so
  every row starts at a 4-byte-aligned staging offset; `sg_copy_buffer_to_image`
  receives that padded `bytes_per_row`/`bytes_per_slice`. This covers odd-width
  `indexed8` crops without a temporary CPU copy/allocation.
- All staging writes for the frame happen as update calls arrive; all copies
  are issued at the existing flush point at the start of `efx_pipeline_play`
  (after palette sync, before shadow/scene passes), preserving Sokol's
  write-before-copy rule and ensuring no copy occurs inside a pass. Upload
  records stay in call order, so overlapping copies resolve last-write-wins.
- Region records use the same arena growth/retire path as current full
  uploads; staging offsets remain 4-byte aligned and copies use
  `dst.x/y = region x/y`, `size.width/height = w/h`, source
  `bytes_per_row`/`bytes_per_slice` as above.

### D5 — Web bridge parity

Extend `EfxTexture.update` in `src/web/js/core.js` to accept the overload
arguments and validate/forward destination and source rectangles (and options
fields) to the bridge. Extend `src/web/bridge_render2d.c` to pass the region
through `efx_render_texture_update_region`; the real render/platform code is
shared, so staging/copy behavior is identical to desktop. Error codes and
message strings match the desktop validator and are pinned by the error
catalog and API tests.

### D6 — Reference, docs, and records

- Update `gallery/src/api/efx.d.ts` with the overload, `TextureUpdateOptions`
  (`@hidden @inline`), and TSDoc for integer-pixel validation and error
  classes; document that upload `sourceRect` fields must be integers.
- Regenerate `docs/api/` and `llms*.txt` (`npm --prefix gallery run
  docs:markdown`) and update the Texture row in `docs/js-api.md` to mention
  both update forms.
- Add ADR 0086 (`docs/decisions/0086-region-texture-updates.md`) and its
  `docs/decisions/README.md` row: record direct staging + region copies with
  no CPU shadow; it amends ADR 0061's no-sub-rectangle scope while preserving
  its dynamic opt-in/full-replacement/live-binding rules.
- The new script behavior is carried by the `2d-layer` and `js-api` deltas in
  this change; no new resource class/slot bank is introduced (Texture remains
  an opaque GC-finalized native class with explicit `destroy()`, ADR 0011/0012).

## Risks / Trade-offs

- **[Cropped `sourceRect` row staging and odd-width `indexed8` alignment]** →
  Pad staging row pitch to a multiple of 4, pass the padded pitch to
  `sg_copy_buffer_to_image`, and add a golden/unit case with an odd-width
  indexed crop that proves preserved surrounding texels.
- **[Validation/message drift between desktop and web]** → Implement matching
  checks and error classes in `api.c` and `core.js`/bridge, add catalog cases
  for every new error path, and verify byte-identical outputs in the web
  harness.
- **[Many row writes for a tall crop update]** → Accept the extra Sokol calls
  for non-contiguous crops; contiguous patch-sized ImageData still takes one
  staging write. No per-update heap allocation.
- **[In-place copy ordering / overlap]** → Append upload records in call
  order and issue copies in that order during the existing pre-pass flush;
  test overlapping same-frame updates.
- **[Backend copy stalls or in-flight hazards]** → This is Sokol's supported
  persistent `copy_dst` path; verify the new golden on native and web through
  the standard four-target gate. A stall is correctness-safe.
- **[Accidental change to one-argument update or headless tests]** → Keep the
  existing full entry and its validation path; route it through a full-rect
  region; keep sinkless validation/no-op behavior and run all existing texture
  tests/goldens unchanged.
- **[Staging growth mid-frame retires a buffer referenced by pending copies]** →
  Existing retire-until-flush logic already handles this; extend tests for
  growth followed by multiple region copies.

## Migration Plan

1. Extend the render sink/region API and platform staging/copy metadata, with
   headless mock-sink unit tests; preserve full-update behavior.
2. Add native and web API overloads/validation and bridge forwarding; extend
   error catalog and API tests.
3. Add the region-update golden scene (RGBA8 patch + odd-width indexed crop)
   and capture the canonical golden on the verification server per ADR 0020.
4. Update declaration/docs/ADR, regenerate generated references, and run docs
   checks.
5. Verify locally (`ctest` headless, openspec strict validate), on the SSH
   server (`tools/verify_remote.py all`), then dispatch the four-target gate;
   merge and archive on green.

Rollback is a revert of the implementation commit(s); no data/schema
migration and existing full-update behavior remains the fallback.

## Open Questions

None blocking. Exact error-message wording for the new validation paths is
settled in implementation and pinned identically in the cross-runtime error
catalog.
