"""Draws the picture behind the title and writes it as src/game/title_art.c.

    python tools/art/title.py [preview.png]

Seven bell towers before the moon, and a lake whose water has four pictures. The logo, the
letters and the prince are not here: title.c paints them from the player's ROM. The picture
keeps to 8x8 tiles, each with one of four palettes of three colors over black. The palettes
change twice on the way down, at the lines in BANDS, and it takes the MMC5 for so many tiles.
Needs numpy; the preview needs Pillow too.
"""
import math
import os
import re
import sys

import numpy as np

W, H, K = 256, 216, 0x0F
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")
FRAMES = 4
# The first line of each part, the line after it, and its palettes.
BANDS = [
    (0, 96, [(0x27, 0x11, 0x31), (0x00, 0x10, 0x30), (0x01, 0x00, 0x10), (0x17, 0x27, 0x37)]),
    (96, 184, [(0x17, 0x27, 0x37), (0x01, 0x00, 0x10), (0x06, 0x16, 0x27), (0x01, 0x00, 0x27)]),
    (184, 216, [(0x01, 0x11, 0x21), (0x01, 0x27, 0x37), (0x01, 0x06, 0x27), (0x01, 0x11, 0x37)]),
]
with open(os.path.join(ROOT, "src/game/colors.c")) as f:
    RGB = np.array([(c >> 16, c >> 8 & 255, c & 255) for c in (int(x, 16) for x in re.findall(r"0x([0-9A-F]{6})", f.read()))], float)
rng = np.random.default_rng(7)
# Below, colors are the NES's numbers in decimal: 0 and 16 gray, 1 and 17 blue, 6 and 22 red,
# 23, 39 and 55 brown, gold and cream.

SHORE = 184
MOON = (128, 137, 32)


def scene(a):
    for _ in range(60):
        x, y = (int(rng.integers(0, W)), int(rng.integers(2, 140)))
        a[y, x] = [16, 0, 48, 1][int(rng.integers(0, 4))]
    for y in range(120, SHORE):
        k = (y - 120) / (SHORE - 120)
        on = y % 8 == 0 if k < 0.2 else y % 4 == 0 if k < 0.42 else y % 2 == 0 if k < 0.7 else y % 4 != 3
        if on:
            a[y] = 1
    cx, cy, r = MOON
    yy, xx = np.mgrid[0:H, 0:W]
    d = np.hypot(xx + 0.5 - cx, yy + 0.5 - cy)
    m = d < r
    a[(d >= r) & (d < r + 3)] = K
    a[m] = 55
    lit = np.hypot(xx + 0.5 - cx + 5, yy + 0.5 - cy + 6) < r - 3
    a[m & ~lit] = 39
    for ex, ey, er in [(-19, -10, 6), (18, -14, 5), (-22, 8, 4), (21, 6, 5), (-15, -23, 3)]:
        c = np.hypot(xx + 0.5 - cx - ex, (yy + 0.5 - cy - ey) * 1.25)
        a[m & (c < er)] = 39
        a[m & (np.abs(c - er) < 0.8) & (yy < cy + ey)] = 23
    crag = []
    for x in range(W):
        u = abs(x - 127.5)
        base = np.interp(u, [0, 20, 38, 58, 72, 90, 104, 122, 128], [168, 168, 168, 168, 172, 173, 177, 178, 179])
        crag.append(int(base + (1 if x // 5 % 3 == 0 and u > 40 else 0)))
    rock(a, crag)
    for tx, eave in [(48, 136), (208, 136), (16, 152), (240, 152), (80, 144), (176, 144)]:
        tower(a, tx, eave, crag)
    wall(a, crag)
    keep(a, crag)


def rock(a, crag):
    """Ribs that run down and outward; the side toward the moon is lit."""
    for x in range(W):
        o = x - 127.5
        s = 1 if o < 0 else -1
        for y in range(crag[x], SHORE):
            v = y - crag[x]
            u = abs(o) - v * 0.55 + 3 * math.sin(v * 0.35 + abs(o) * 0.05)
            p = u % 15 / 15
            q = (u * 1.0 + v * 1.5) % 7 / 7
            c = K
            if p < 0.3:
                c = 0 if v < 14 or p < 0.15 else 1
            elif p < 0.62:
                c = 1 if q < 0.6 else K
            elif p < 0.72 and q < 0.4:
                c = 1
            if v == 0:
                c = 16 if x // 7 % 3 else 0
            elif v == 1:
                c = 0
            a[y, x] = c


def tower(a, cx, eave, crag):
    side = 1 if cx < 128 else -1

    def cols(n, w):
        return [(x, (x + w + 0.5) / (2 * w) if side > 0 else 1 - (x + w + 0.5) / (2 * w)) for x in range(-n, n)]
    R = 24
    for y in range(R):
        w = max(1, round(10.5 * ((y + 1) / R) ** 1.2))
        for x, u in cols(w, w):
            c = 39 if u > 0.86 and y > 5 else 22 if u > 0.52 else 6 if u > 0.14 else K
            if y % 4 == 3 and c == 22:
                c = 6
            elif y % 4 == 3 and c == 6:
                c = K
            a[eave - R + y, cx + x] = c
    a[eave - R - 7:eave - R + 1, cx - 1:cx + 1] = 39
    a[eave - R - 4:eave - R - 2, cx - 2:cx + 2] = 39
    a[eave - R - 7, cx] = K
    for x in range(-13, 13):
        if a[eave - 1, cx + x] in (1,):
            a[eave - 1, cx + x] = K

    def row(y, w, f):
        for x, u in cols(w, w):
            a[y, cx + x] = f(u)
    warm = lambda u: 39 if u > 0.84 else 0 if u > 0.5 else 1 if u > 0.12 else K
    stone = lambda u: 16 if u > 0.78 else 0 if u > 0.45 else 1 if u > 0.1 else K
    step = {39: 0, 16: 0, 0: 1, 1: K, K: K}
    row(eave, 10, warm)
    row(eave + 1, 9, lambda u: step[warm(u)])
    for q in range(2, 14):
        row(eave + q, 8, warm)
    for q in range(3, 14):
        hw = 5 if q > 5 else q
        a[eave + q, cx - hw:cx + hw] = K
    for j, s in enumerate(['..77..', '.7777.', '.7777.', '.7777.', '777777', '..11..']):
        for i, c in enumerate(s):
            if c != '.':
                a[eave + 6 + j, cx - 3 + i] = 39 if c == '7' else 0
    row(eave + 14, 10, warm)
    row(eave + 15, 9, lambda u: step[warm(u)])
    foot = max(crag[cx - 8], crag[cx + 7]) + 5
    for y in range(eave + 16, foot):
        k = y - eave - 16
        row(y, 8, (lambda u: step[stone(u)]) if k % 4 == 3 else stone)
        if k % 4 != 3:
            for x in range(-8, 8):
                if (x + k // 4 % 2 * 4) % 8 == 0:
                    a[y, cx + x] = step[a[y, cx + x]]


def keep(a, crag):
    """The middle tower, black before the moon."""
    cx = 128
    eave = 128
    for y in range(28):
        w = max(1, round(14 * ((y + 1) / 28) ** 1.25))
        for x in range(-w, w):
            e = x + w if x < 0 else w - 1 - x
            a[eave - 28 + y, cx + x] = 23 if e == 0 and y > 2 else K
    a[eave - 34:eave - 27, cx - 1:cx + 1] = K
    for y in range(eave, 160):
        w = 14 if y < eave + 2 else 10
        for x in range(-w, w):
            a[y, cx + x] = 23 if y == eave or x in (-w, w - 1) else K
    for y in range(eave + 3, eave + 16):
        hw = min(6, 1 + (y - eave - 3) * 2)
        a[y, cx - hw:cx + hw] = 39 if y < eave + 4 else 55
    for j, s in enumerate(['...00...', '..0000..', '..0000..', '..0000..', '..0000..', '.000000.', '00000000', '...00...']):
        for i, c in enumerate(s):
            if c != '.':
                a[eave + 6 + j, cx - 4 + i] = K
    y0 = 160
    for y in range(y0, crag[128] + 12):
        w = 13 if y < y0 + 2 else 11
        for x in range(-w, w):
            u = abs(x + 0.5) / w
            c = 0 if u > 0.86 else 1 if u > 0.55 else K
            if y == y0:
                c = 16 if u > 0.5 else 0
            if (y - y0) % 4 == 3:
                c = 1 if c == 0 else K
            a[y, cx + x] = c
    for y in range(164, 180):
        hw = min(6, 2 + (y - 164) * 2)
        a[y, cx - hw - 2:cx + hw + 2] = 0 if y % 4 != 3 else 1
        a[y, cx - hw:cx + hw] = 39
        for x in range(-hw, hw):
            if x % 3 == 0 or (y - 164) % 4 == 3:
                a[y, cx + x] = K


def wall(a, crag):
    for x in range(14, 242):
        if min((abs(x + 0.5 - c) for c in (16, 48, 80, 176, 208, 240))) < 8 or abs(x - 127.5) < 12:
            continue
        y = crag[x] - 8
        y += 0 if x % 6 < 3 else 2
        for q in range(y, crag[x] + 2):
            k = q - y
            a[q, x] = 16 if k == 0 else 0 if k < 2 else 1 if q % 3 and (x + q // 3 % 2 * 3) % 6 else K


def lake(a, t=0, end=208):
    src = a.copy()
    for y in range(SHORE, end):
        k = y - SHORE
        sy = SHORE - 1 - int(k * 2.7)
        amp = 1 + k * 0.09
        for x in range(W):
            o = int(round(amp * math.sin(k * 1.1 + t * math.pi / 2 + math.sin(x * 0.05))))
            c = src[max(sy, 104), (x + o) % W]
            c = {55: 55, 39: 39, 23: 23, 16: 17, 0: 1, 1: 1, 22: 6, 6: 6, 48: 17}.get(c, K)
            if (k + t) % 4 == 3 and c != K and (c not in (55,)):
                c = K
            a[y, x] = c
        if k % 3 != 2:
            w = 5 + k * 0.55
            for x in range(W):
                if abs(x - 128 + 3 * math.sin(k * 1.7 + t * 1.57)) < w * (0.55 + 0.45 * math.sin(k * 2.3 + t * 1.57)):
                    a[y, x] = 55 if abs(x - 128) < w * 0.5 else 39
    for y in range(SHORE, end):
        k = y - SHORE
        for x in range(W):
            if a[y, x] == K and (y * 3 + int(6 * math.sin(x * 0.11 + y))) % 7 == 0 and ((x // 5 + y + t) % 6 < 2 + k // 12):
                a[y, x] = 1 if k < 18 else 17
    a[SHORE] = K


def bank(a):
    """The near shore, where he stands."""
    for x in range(0, 92):
        t = int(203 + max(0, x - 58) ** 1.5 * 0.045 + (x % 7 == 0) + 1.2 * math.sin(x * 0.5))
        a[max(t - 1, 0):216, x] = K
        if t < 212:
            a[t, x] = 1 if x % 9 not in (3, 4) else 17
            for y in range(t + 2, 212):
                if (x * 3 + y * 5) % 23 < 4 and (x + y) % 2 == 0:
                    a[y, x] = 1


def fit(a):
    """Gives each tile the palette that errs least: the colors 0 to 3, and the palettes."""
    dots, palette = np.zeros_like(a), np.zeros((H // 8, W // 8), int)
    for first, end, palettes in BANDS:
        for row in range(first // 8, end // 8):
            for col in range(W // 8):
                t = a[row * 8:row * 8 + 8, col * 8:col * 8 + 8]
                best = None
                for n, p in enumerate(palettes):
                    d = ((RGB[t][:, :, None] - RGB[[K, *p]][None, None]) ** 2).sum(-1)
                    if best is None or d.min(-1).sum() < best - 1:
                        best = d.min(-1).sum()
                        palette[row, col] = n
                        dots[row * 8:row * 8 + 8, col * 8:col * 8 + 8] = d.argmin(-1)
    return dots, palette


def main():
    global rng
    tiles, cells = {}, []
    for t in range(FRAMES):
        rng = np.random.default_rng(7)
        a = np.full((H, W), K)
        scene(a)
        lake(a, t)
        a[209:] = K
        bank(a)
        dots, palette = fit(a)
        if t == 0:
            first = dots, palette
        for row in range(0 if t == 0 else SHORE // 8, H // 8):
            for col in range(W // 8):
                d = dots[row * 8:row * 8 + 8, col * 8:col * 8 + 8]
                tile = tuple(int(sum((int(v) >> plane & 1) << 7 - x for x, v in enumerate(line))) for plane in (0, 1) for line in d)
                cells.append(tiles.setdefault(tile, len(tiles)) | int(palette[row, col]) << 14)
    print(len(tiles), "tiles")
    out = ["/* Made by tools/art/title.py; change that instead. */", '#include "title_art.h"', "",
           "const uint8_t title_palette[TITLE_BANDS][4][3] = {"]
    for _, _, palettes in BANDS:
        out.append("    { " + ", ".join("{ " + ", ".join("0x%02X" % c for c in p) + " }" for p in palettes) + " },")
    out += ["};", "", "const uint16_t title_cell[TITLE_CELLS] = {"]
    out += ["    " + ", ".join("0x%04X" % c for c in cells[i:i + 16]) + "," for i in range(0, len(cells), 16)]
    out += ["};", "", "const uint8_t title_tile[][16] = {"]
    out += ["    { " + ", ".join("0x%02X" % b for b in t) + " }," for t in tiles]
    out += ["};", ""]
    with open(os.path.join(ROOT, "src/game/title_art.c"), "w", newline="\n") as f:
        f.write("\n".join(out))
    if len(sys.argv) > 1:
        from PIL import Image
        dots, palette = first
        color = np.full((H, W), K)
        for first_line, end, palettes in BANDS:
            for y in range(first_line, end):
                for x in range(W):
                    color[y, x] = [K, *palettes[palette[y // 8, x // 8]]][dots[y, x]]
        Image.fromarray(RGB[color].astype(np.uint8)).resize((W * 3, H * 3), 0).save(sys.argv[1])


main()
