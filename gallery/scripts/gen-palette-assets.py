#!/usr/bin/env python3
"""Regenerate the indexed palette-showcase pixel-art PNG.

The 128x96 "palette cove" illustration is authored in-repo as a genuine
indexed-color PNG (color type 3, bit depth 8, non-interlaced, 32-entry PLTE)
so `loadIndexedImage` preserves its palette indices. Indices are grouped into
semantic families (0-5 sky, 6-7 celestial, 8-9 clouds, 10-13 far mountains,
14-17 near cliffs/land, 18-23 water, 24-27 glints, 28-31 aurora) so the
showcase can swap palette rows without re-uploading texels.

Everything is deterministic (stdlib `struct` + `zlib`, no Pillow, no RNG,
no timestamps): the PNG bytes are a pure function of this script.

Regenerate after editing:
    python3 gallery/scripts/gen-palette-assets.py
Verify the committed PNG is current (CI/humans):
    python3 gallery/scripts/gen-palette-assets.py --check
"""
import math
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "samples" / "curated" / "palette-showcase" / "palette.png"

W, H = 128, 96

# 32 semantic palette families; the demo themes recolour these same indices.
PALETTE = [
    # 0-5 sky: zenith -> horizon
    (7, 10, 28), (14, 20, 54), (29, 34, 86),
    (62, 46, 110), (124, 64, 116), (224, 108, 108),
    # 6-7 celestial glow / halo & stars
    (255, 238, 190), (255, 206, 158),
    # 8-9 clouds: light / shadow
    (244, 160, 148), (128, 76, 120),
    # 10-13 far mountains: shadow -> rim light
    (38, 30, 68), (62, 42, 92), (96, 58, 114), (154, 84, 128),
    # 14-17 near cliffs / lighthouse / land
    (18, 16, 42), (32, 28, 62), (58, 46, 86), (108, 76, 112),
    # 18-23 water: horizon light -> foreground deep
    (176, 96, 130), (112, 68, 122), (76, 54, 112),
    (48, 40, 91), (29, 28, 68), (16, 18, 44),
    # 24-27 reflections / glints: dim -> peak
    (118, 106, 160), (174, 150, 190), (232, 200, 210), (255, 246, 224),
    # 28-31 aurora: faint -> hot core
    (24, 86, 92), (36, 148, 128), (88, 220, 170), (190, 255, 214),
]
assert len(PALETTE) == 32

BAYER4 = (
    (0, 8, 2, 10),
    (12, 4, 14, 6),
    (3, 11, 1, 9),
    (15, 7, 13, 5),
)


def _chunk(tag, body):
    return (
        struct.pack(">I", len(body))
        + tag
        + body
        + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)
    )


def _bayer(x, y):
    return (BAYER4[y & 3][x & 3] + 0.5) / 16.0


def _lcg(seed):
    state = seed & 0xFFFFFFFF

    def nxt():
        nonlocal state
        state = (state * 1664525 + 1013904223) & 0xFFFFFFFF
        return state / 4294967296.0

    return nxt


def _put(px, x, y, idx):
    if 0 <= x < W and 0 <= y < H:
        px[y * W + x] = idx


def _draw_sky(px):
    # 6 band colors with ordered dithering across the 56-row sky.
    for y in range(56):
        t = (y / 55.0) * 5.0
        base = min(4, int(t))
        frac = t - base
        for x in range(W):
            b = _bayer(x, y)
            # bias toward upper band near top, lower band only as frac grows
            idx = base + 1 if frac > b else base
            px[y * W + x] = idx


def _draw_stars(px):
    rng = _lcg(0x5EEDC0DE)
    for _ in range(88):
        x = 2 + int(rng() * (W - 4))
        y = 2 + int(rng() * 34)
        if (x - 98) ** 2 + (y - 17) ** 2 < 16 ** 2:
            continue
        _put(px, x, y, 7)
        if rng() < 0.18:  # small cross for brighter stars
            _put(px, x - 1, y, 7)
            _put(px, x + 1, y, 7)
            _put(px, x, y - 1, 7)
            _put(px, x, y + 1, 7)


def _draw_aurora(px):
    ribbons = [
        # y0, amp1, freq1, phase1, amp2, freq2, phase2, thickness
        (11.0, 4.0, 0.10, 0.4, 2.0, 0.23, 0.0, 6.0),
        (21.0, 4.0, 0.08, 2.1, 1.5, 0.19, 1.0, 5.0),
        (31.0, 2.5, 0.12, 4.0, 1.0, 0.27, 0.3, 4.0),
    ]
    for y0, a1, f1, p1, a2, f2, p2, thick in ribbons:
        for x in range(3, W - 3):
            cy = y0 + a1 * math.sin(x * f1 + p1) + a2 * math.sin(x * f2 + p2)
            for dy in range(-int(thick), int(thick) + 1):
                y = int(round(cy + dy))
                if y < 1 or y > 43:
                    continue
                fall = 1.0 - abs(dy) / (thick + 0.5)
                strands = 0.78 + 0.22 * math.sin(x * 0.55 + dy * 0.7 + p1)
                q = fall * strands
                b = _bayer(x, y)
                if q > 0.80:
                    idx = 31
                elif q > 0.60:
                    idx = 30
                elif q > 0.40:
                    idx = 29
                elif q > 0.18 and b < (q - 0.18) * 3.2:
                    idx = 28
                else:
                    continue
                _put(px, x, y, idx)


def _draw_moon(px):
    cx, cy, r = 98, 17, 9
    # dithered halo outside the disk
    for y in range(cy - 15, cy + 16):
        for x in range(cx - 15, cx + 16):
            d = math.hypot(x - cx, y - cy)
            if r < d <= 14:
                fade = 1.0 - (d - r) / 6.0
                if fade > _bayer(x, y) * 0.95:
                    _put(px, x, y, 7)
    # solid disk with a few subtle craters
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            dx, dy = x - cx, y - cy
            if dx * dx + dy * dy <= r * r:
                _put(px, x, y, 6)
    for ox, oy, cr in [(-3, -2, 2), (3, 1, 2), (-1, 4, 1), (4, -4, 1)]:
        for y in range(cy + oy - cr, cy + oy + cr + 1):
            for x in range(cx + ox - cr, cx + ox + cr + 1):
                if (x - (cx + ox)) ** 2 + (y - (cy + oy)) ** 2 <= cr * cr:
                    _put(px, x, y, 7)


def _draw_clouds(px):
    # low cloud banks: overlapping flat ellipses, lit on top, shadowed below
    blobs = [
        (18, 43, 18, 3), (34, 42, 11, 2), (50, 46, 9, 2),
        (78, 38, 13, 2), (94, 38, 12, 2), (111, 39, 14, 3),
        (118, 41, 8, 2),
    ]
    for cx, cy, rx, ry in blobs:
        for y in range(cy - ry, cy + ry + 1):
            for x in range(cx - rx, cx + rx + 1):
                if y < 0 or y > 51:
                    continue
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1.0:
                    _put(px, x, y, 8 if y < cy else 9)


def _tent_ridge(peaks, base):
    out = []
    for x in range(W):
        y = base
        for px, py, pw in peaks:
            d = abs(x - px) / pw
            if d < 1.0:
                v = py + (base - py) * d
                if v < y:
                    y = v
        out.append(y)
    return out


def _draw_ridge(px, ridge, base, shadow, mid, light, rim, light_from_right=True):
    for x in range(W):
        ry = int(round(ridge[x]))
        dy = ridge[min(W - 1, x + 1)] - ridge[max(0, x - 1)]
        lit = dy > 0 if light_from_right else dy < 0
        for y in range(ry, base):
            depth = y - ry
            if lit:
                if depth == 0 and (x % 5 != 0):
                    idx = rim
                elif depth < 3:
                    idx = light
                elif depth < 5 and _bayer(x, y) < 0.5:
                    idx = light
                else:
                    idx = mid
            else:
                if depth < 2 and _bayer(x, y) < 0.35:
                    idx = mid
                else:
                    idx = shadow
            _put(px, x, y, idx)


def _draw_mountains(px):
    back = _tent_ridge(
        [(10, 45, 14), (32, 40, 18), (55, 36, 20), (78, 42, 16),
         (101, 39, 18), (120, 44, 14)],
        55,
    )
    _draw_ridge(px, back, 55, shadow=11, mid=12, light=13, rim=13)
    front = _tent_ridge(
        [(18, 49, 16), (43, 45, 17), (69, 48, 16), (90, 50, 14),
         (112, 47, 16)],
        56,
    )
    _draw_ridge(px, front, 56, shadow=10, mid=11, light=12, rim=12)


def _draw_water(px):
    top = 56
    for y in range(top, H):
        t = ((y - top) / (H - 1 - top)) * 5.0
        base = min(4, int(t))
        frac = t - base
        for x in range(W):
            b = _bayer(x, y)
            idx = 18 + base + (1 if frac > b else 0)
            px[y * W + x] = idx

    # moon path: widening, broken horizontal glints
    for y in range(58, H):
        w = 2 + (y - 58) // 6
        cx = 98 + int(round(1.4 * math.sin(y * 0.55)))
        seg = (y // 2) % 3
        for x in range(cx - w, cx + w + 1):
            keep = ((x + y * 3) % 5) < 3 if seg == 0 else ((x * 2 + y) % 4) != 0
            if not keep:
                continue
            d = abs(x - cx)
            if d <= max(1, w // 3):
                idx = 27 if y < 82 else 26
            elif d <= max(2, (2 * w) // 3):
                idx = 26 if y < 78 else 25
            else:
                idx = 25 if y < 72 else 24
            _put(px, x, y, idx)

    # lighthouse glow reflection under the left cliff
    for y in range(58, 84, 2):
        w = 1 + (y - 58) // 10
        cx = 18 + int(round(math.sin(y * 0.8)))
        for x in range(cx - w, cx + w + 1):
            if (x + y) % 3 == 0:
                _put(px, x, y, 26 if y < 70 else 25)
            elif (x + y * 2) % 5 == 0:
                _put(px, x, y, 24)

    # aurora hints reflected as sparse teal/cyan dashes
    for y in range(57, 72):
        for x in range(26, 90):
            if (x * 7 + y * 13) % 29 == 0:
                _put(px, x, y, 29 if (x + y) % 2 else 28)

    # scattered wave crests
    for y in range(61, H, 4):
        for x in range(4, W - 4, 7):
            j = (x * 13 + y * 7) % 11
            if j < 5:
                ln = 2 + (j % 3)
                for k in range(ln):
                    _put(px, x + k, y + ((k + j) % 2 == 0) * 0, 24 if j < 2 else 22)


def _draw_cliffs(px):
    def left_top(x):
        t = max(0.0, min(1.0, x / 30.0))
        return 48 + int(round((t ** 1.35) * 23 + math.sin(x * 0.9) * 1.2))

    def right_top(x):
        if x < 103:
            return H
        t = (x - 103) / 24.0
        return 77 - int(round(t * 23 + math.sin(x * 0.7) * 1.2))

    for x in range(0, 31):
        top = left_top(x)
        for y in range(top, H):
            depth = y - top
            if depth <= 1 and _bayer(x, y) < 0.7:
                idx = 17
            elif depth <= 4:
                idx = 16 if (x + y) % 3 else 17
            elif (y + x // 3) % 9 in (0, 1):
                idx = 15
            else:
                idx = 14 if _bayer(x, y) < 0.62 else 15
            _put(px, x, y, idx)

    for x in range(103, W):
        top = right_top(x)
        for y in range(top, H):
            depth = y - top
            if depth <= 1:
                idx = 17
            elif depth <= 4:
                idx = 16
            elif (y * 2 + x // 2) % 11 == 0:
                idx = 15
            else:
                idx = 14 if _bayer(x, y) < 0.55 else 15
            _put(px, x, y, idx)

    # two small pines on the right cliff
    for tx, base_y, ht in [(114, right_top(114) + 1, 10), (120, right_top(120) + 1, 13)]:
        for row in range(ht):
            half = max(0, (row // 2))
            y = base_y - ht + row
            for dx in range(-half, half + 1):
                idx = 16 if dx < 0 else 15
                if row == ht - 1 and dx == 0:
                    idx = 17
                _put(px, tx + dx, y, idx)
        for row in range(2):
            _put(px, tx, base_y - 1 - row, 14)
    return left_top


def _draw_lighthouse(px, left_top):
    cx = 17
    base = left_top(cx)
    top = base - 23
    # tapered tower with alternating light/shadow bands
    for y in range(top, base):
        row = base - 1 - y
        half = 3 - int(row * 1.6 / 23.0)
        for x in range(cx - half, cx + half + 1):
            band = (row // 4) % 2
            if x == cx - half:
                idx = 14
            elif x == cx + half:
                idx = 17 if band == 0 else 16
            elif band == 0:
                idx = 16 if x >= cx else 15
            else:
                idx = 15 if x >= cx else 14
            _put(px, x, y, idx)
    # gallery / lantern room
    gy = top - 4
    for y in range(gy, top):
        for x in range(cx - 3, cx + 4):
            if x in (cx - 3, cx + 3) or y == gy:
                idx = 14
            elif abs(x - cx) <= 1 and gy < y < top - 1:
                idx = 27 if y == gy + 2 else 26
            else:
                idx = 7 if (x + y) % 2 else 6
            _put(px, x, y, idx)
    # conical roof
    roof_top = gy - 5
    for y in range(roof_top, gy):
        half = (y - roof_top) // 2
        for x in range(cx - half, cx + half + 1):
            idx = 17 if x < cx else 16
            if y == gy - 1:
                idx = 17
            _put(px, x, y, idx)
    # finial
    _put(px, cx, roof_top - 1, 17)


def _draw_sailboat(px):
    # hull sitting on the water around y=68..71
    for y, x0, x1, idx in [
        (67, 64, 82, 16), (68, 62, 84, 15), (69, 64, 82, 14),
        (70, 67, 79, 14),
    ]:
        for x in range(x0, x1 + 1):
            _put(px, x, y, idx)
    # warm rim light on the right bow
    for x in range(78, 83):
        _put(px, x, 67, 17)
    _put(px, 83, 68, 17)
    # mast
    for y in range(53, 67):
        _put(px, 70, y, 14)
        _put(px, 71, y, 15)
    # main sail to the right of the mast (triangle)
    for y in range(55, 66):
        width = 1 + (y - 55)
        for x in range(72, min(82, 72 + width)):
            idx = 8 if x < 79 else 6
            if x == 72 + width - 1 and (y % 2 == 0):
                idx = 27
            _put(px, x, y, idx)
    # smaller jib sail to the left
    for y in range(57, 66):
        width = 1 + (y - 57) * 2 // 3
        for x in range(69 - width, 69):
            idx = 16 if x > 69 - width else 17
            if y >= 63:
                idx = 15
            _put(px, x, y, idx)
    # masthead lantern and a tiny reflection
    _put(px, 70, 52, 27)
    _put(px, 69, 52, 26)
    _put(px, 71, 52, 26)
    for y in range(72, 78, 2):
        for x in range(68, 78):
            if (x * 3 + y) % 7 == 0:
                _put(px, x, y, 25 if y < 75 else 24)


def build_pixels():
    px = bytearray(W * H)
    _draw_sky(px)
    _draw_stars(px)
    _draw_aurora(px)
    _draw_moon(px)
    _draw_clouds(px)
    _draw_mountains(px)
    _draw_water(px)
    left_top = _draw_cliffs(px)
    _draw_lighthouse(px, left_top)
    _draw_sailboat(px)
    return bytes(px)


def indexed_png():
    plte = b"".join(bytes(rgb) for rgb in PALETTE)
    raw = bytearray()
    pixels = build_pixels()
    for y in range(H):
        raw.append(0)  # filter type 0 (None)
        raw += pixels[y * W : (y + 1) * W]
    ihdr = struct.pack(">IIBBBBB", W, H, 8, 3, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + _chunk(b"IHDR", ihdr)
        + _chunk(b"PLTE", plte)
        + _chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + _chunk(b"IEND", b"")
    )


def main():
    data = indexed_png()
    if "--check" in sys.argv[1:]:
        if not OUT.exists() or OUT.read_bytes() != data:
            print(
                f"stale {OUT.relative_to(ROOT)}: "
                "run python3 gallery/scripts/gen-palette-assets.py",
                file=sys.stderr,
            )
            return 1
        print(f"{OUT.relative_to(ROOT)} is current ({len(data)} bytes)")
        return 0
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(data)
    print(f"wrote {OUT.relative_to(ROOT)} ({len(data)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
