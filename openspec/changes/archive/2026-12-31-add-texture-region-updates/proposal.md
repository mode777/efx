# Proposal

## Why

Dynamic textures currently support only full-size replacement:
`texture.update(imageData)` requires an exact size match and reuploads every
texel. After `update-sokol`, dynamic textures are persistent
`usage.copy_dst` images and `sg_copy_buffer_to_image` supports destination
sub-rectangles, so partial updates no longer need a CPU shadow or full-frame
uploads. Games and tools can patch tiles, sprites, or dirty regions with
bandwidth proportional to the changed area while preserving the rest of the
texture.

## What Changes

- **Region update overload.** `Texture.update(imageData, x, y, opts?)` places
  the whole `imageData` (or the `opts.sourceRect` crop of it) at destination
  pixel `(x, y)` on a dynamic texture and preserves every texel outside the
  written rectangle. The existing `update(imageData)` exact-size full
  replacement is unchanged.
- **Pixel-rectangle contract.** Destination and source coordinates/extents
  are integer pixels; destination placement and source crop must fit their
  respective bounds. Validation is atomic and identical on desktop and web:
  `RangeError` for non-integer/out-of-bounds/empty rectangles, `TypeError` for
  wrong argument types, unknown option fields, non-dynamic/destroyed
  textures, and pixel-format mismatches. Both `rgba8` and `indexed8` dynamic
  textures are supported.
- **Playback and ordering semantics.** Updates are staged and flushed before
  playback, so every draw played in the frame samples the frame's final
  texture state. Multiple updates to the same texture in one frame execute in
  call order (overlapping writes are last-write-wins); updates still require
  `{ dynamic: true }` and remain single-level.
- **Platform upload path.** Extend the render sink and platform staging from
  full-image copies to region copies through `sg_copy_buffer_to_image` with
  `dst.x/y` and `size.width/height`; stage only the region bytes, using a
  4-byte-aligned padded row pitch where needed (especially odd-width
  `indexed8` crops). No CPU shadow is introduced.
- **Reference and docs.** Update `gallery/src/api/efx.d.ts`, regenerate
  `docs/api/` and `llms*`, update `docs/js-api.md`'s resource table, add ADR
  0086 (amending ADR 0061's no-sub-rectangle scope to record direct region
  copies and no shadow), and update the `2d-layer` and `js-api` specs.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `2d-layer`: dynamic texture updates gain the region overload with source
  cropping, preserved texels, atomic pixel-rectangle validation, call-order
  overlap semantics, and playback visibility.
- `js-api`: `Texture.update` gains the typed region overload and optional
  `sourceRect` bag; the reference and declaration must document and type both
  call forms and keep desktop/web validation identical.

## Impact

- **Code**: `src/render/render.h`, `src/render/render_texture.c`,
  `src/platform/pipeline.c` (region staging descriptor and copy rects),
  `src/api/api.c`, `src/web/bridge_render2d.c`, `src/web/js/core.js`.
- **Tests**: render unit tests for region staging/sink calls and ordering;
  JS API validation tests; error-catalog desktop/web entries; a new
  native/web golden scene proving a patched region and preserved surroundings
  (including an indexed8 region with a non-4-byte-multiple width).
- **Script API**: additive overload
  `update(imageData, x, y, opts?: TextureUpdateOptions)` with
  `TextureUpdateOptions { sourceRect?: SourceRect }`; one-argument behavior,
  errors, and existing scripts are unchanged. No new resource class or
  property.
- **Docs/records**: `gallery/src/api/efx.d.ts`, regenerated `docs/api/` and
  `llms*.txt`, `docs/js-api.md` resource note, new ADR
  `docs/decisions/0086-region-texture-updates.md` + `docs/decisions/README.md`
  row, capability deltas under this change. No `AGENTS.md` change expected.
- **Dependencies**: no vendor or build-dependency changes; uses the existing
  post-`update-sokol` staging arena and `sg_copy_buffer_to_image` region
  support.
- **Verification**: local headless ctest, `npx openspec validate --strict`,
  `npm --prefix gallery run docs:check`, SSH server verification
  (`tools/verify_remote.py all`), and the four-target CI gate including the
  new native/web golden.

## Non-goals

- No CPU shadow texture or software-side pixel mirror; the GPU image is
  authoritative.
- No mip-level, sub-mip, or compressed-texture region updates; dynamic
  textures remain single-level.
- No region updates for immutable/non-dynamic textures, render targets, or
  `Textures` used as attachment views; no readback/pixel query API.
- No change to `createTexture` options, `Texture.update(imageData)`
  exact-size behavior, or texture formats.
- No virtual-texturing page table, sparse textures, tile residency, or
  automatic dirty-rect bubbling from other subsystems.
- No virtual/texture-related Sokol vendor change, shader change, or new
  dependency.
