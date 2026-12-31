# 0086 — Region texture updates use direct staged copies on dynamic textures

Status: Accepted (2026-12-31, change `add-texture-region-updates`; amends
ADR 0061's no-sub-rectangle scope)

## Context

ADR 0061 made dynamic textures an explicit `{ dynamic: true }` opt-in with
full-texture `update(imageData)` replacement. After the Sokol re-pin
(`update-sokol`), dynamic textures are persistent `usage.copy_dst` images and
`sg_copy_buffer_to_image` accepts destination sub-rectangles while the
platform already owns a transient staging arena. Partial updates therefore no
longer need the CPU shadow workaround that the old double-buffered
`dynamic_update` API required.

## Decision

- **Additive region overload.** `Texture.update(imageData)` remains the
  exact-size full replacement. `update(imageData, x, y, opts?)` places the
  whole `imageData`, or the optional integer-pixel `opts.sourceRect` crop of
  it, at destination integer pixel `(x, y)` and preserves every texel outside
  that rectangle. `x`/`y` are required positional inputs; `opts` accepts only
  `sourceRect`. The dynamic opt-in, single-level rule, and live-binding
  semantics of ADR 0061 stand.
- **Atomic validation.** Coordinates and crop fields must be finite integers;
  destination and source rectangles must fit their texture/ImageData bounds.
  Wrong types, unknown options, non-dynamic or destroyed textures, and format
  mismatches throw `TypeError`; non-integer, empty, or out-of-bounds
  rectangles throw `RangeError`. Desktop and web validators produce
  byte-identical messages; a throwing call changes nothing.
- **No CPU shadow; region staging copies.** The render seam carries a
  destination rectangle plus source origin/stride. The platform stages only
  the region bytes into its transient staging arena—one write for contiguous
  rows, row-by-row at a 4-byte-aligned padded pitch for narrower source
  crops—and flushes all copies with `sg_copy_buffer_to_image` destination
  rectangles before playback. Upload records stay in call order, so
  overlapping updates in one frame resolve last-write-wins and every draw
  played in the frame samples the final state. The GPU image is the only
  persistent copy of the pixels.
- **Reference/type contract.** `efx.d.ts` exposes the two overloads and a
  single-use `TextureUpdateOptions` bag; the generated reference documents
  the integer-pixel rule and error classes. No new resource class or property
  is added; `Texture` remains an opaque GC-finalized native class with
  `destroy()` (ADR 0011/0012).

## Consequences

- Callers can patch tiles, sprites, or dirty regions at bandwidth proportional
  to the changed area, with no full-texture reupload and no per-texture CPU
  copy. Immutable textures and render targets remain unmodifiable.
- All pixels are validated and staged before playback, so the display list
  keeps live-binding semantics and no partial upload can occur inside a pass.
- Same-frame updates are not merged; each call adds one staging record/copy.
  A future optimization may coalesce overlapping updates or add dirty-rect
  uploads for engine producers, but the public contract is already fixed by
  the call-order last-write-wins rule.
- The Sokol `write_transient`/copy path can incur a backend sync/stall for
  in-place image updates; that is correctness-safe and observable only as a
  performance trade-off. Readback, mip updates, compressed formats, and
  virtual texturing remain separate future concerns.

## Rejected alternatives

- **CPU shadow + full-texture upload.** That was the pre-`update-sokol`
  workaround; it doubles CPU memory and uploads the whole texture for every
  patch. The persistent `copy_dst` image already preserves old texels.
- **A separate `updateRegion(imageData, x, y, opts?)` method.** It is
  convention-clean but splits one mutation operation across two names; the
  overload keeps `update` as the sole mutator and types cleanly.
- **An options bag carrying `{ x, y, sourceRect }`.** Required placement
  fields in an options bag violate the argument-passing convention and make
  partial omission ambiguous.
- **Allowing smaller ImageData in the one-argument call.** That silently
  changes the existing exact-size error contract; placement must be explicit
  with positional `x`/`y`.
- **Direct native GL/Metal/D3D sub-image calls or a vendored Sokol patch.**
  The engine relies on Sokol's four-target copy path (ADR 0006/0015).
