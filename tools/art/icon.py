"""Draws the app's icon: a bell tower whose belfry burns like a torch.

    python tools/art/icon.py

Writes the sizes to assets/icon, the Windows icon beside them, and src/platform/icon_art.c, which
is the window's icon where the program file carries none. All in NES colors, and all drawn here:
nothing comes from the ROM. Shapes are laid on a fine grid in units of 1/64 of the icon, and each
dot takes the color that covers most of it; so 24, 32, 48 and 64 dots are drawings of their own.
At 16 every dot is placed by hand. The Android layers have no border, as each phone cuts its own shape. Larger sizes repeat the dots of a small one, never blur them.
Needs numpy and Pillow.
"""
import io
import os
import re
import struct

import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")
OUT = os.path.join(ROOT, "assets/icon")
with open(os.path.join(ROOT, "src/game/colors.c")) as f:
    RGB = np.array([(c >> 16, c >> 8 & 255, c & 255) for c in (int(x, 16) for x in re.findall(r"0x([0-9A-F]{6})", f.read()))], np.uint8)
S, K, CLEAR = 768, 0x0F, 255
Y, X = (np.mgrid[0:S, 0:S] + 0.5) * 64 / S
# Dark to light.
STONE = (0x0C, 0x00, 0x10, 0x30)
TRIM = (0x17, 0x27, 0x27, 0x37)
BRASS = (0x07, 0x17, 0x27, 0x37, 0x30)
FIRE = (0x06, 0x16, 0x27, 0x37)


def curve(*parts):
    """A smooth line through the points of each part, with a corner where two parts meet."""
    out = []
    for part in parts:
        p = np.array([part[0], *part, part[-1]], float)
        for i in range(1, len(p) - 2):
            a, b, c, d = p[i - 1:i + 3]
            for t in np.linspace(0, 1, 8, endpoint=False):
                out.append(tuple(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3)))
    return out


BLAZE = curve([(32, 62), (17, 60), (7, 50), (5, 37), (9, 18)], [(9, 18), (11, 26), (17, 30)], [(17, 30), (20, 24), (20, 14), (28, 1)],
              [(28, 1), (31, 11), (39, 17), (44, 26)], [(44, 26), (47, 21), (47, 12)], [(47, 12), (55, 23), (60, 37), (57, 51), (47, 60), (32, 62)])


def inside(pts):
    m = np.zeros(X.shape, bool)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        if y0 != y1:
            m ^= (Y > min(y0, y1)) & (Y <= max(y0, y1)) & (X < x0 + (Y - y0) * (x1 - x0) / (y1 - y0))
    return m


def grow(m, d):
    """m made wider by d units on every side."""
    k = int(d * S / 64)
    m = np.pad(m, k)
    o = m.copy()
    for a in np.linspace(0, 2 * np.pi, 16, endpoint=False):
        o |= np.roll(m, (round(k * np.sin(a)), round(k * np.cos(a))), (0, 1))
    return o[k:k + S, k:k + S]


def solid(a, dot, y0, y1, half, ramp):
    """Something round about the middle, lit from the upper left, with a black line around it."""
    h = half(Y) if callable(half) else np.full(X.shape, float(half))
    x = X - 32
    a[(Y >= y0 - dot) & (Y < y1 + dot) & (np.abs(x) < h + dot)] = K
    m = (Y >= y0) & (Y < y1) & (np.abs(x) < h)
    u = x / h
    a[m] = ramp[1]
    a[m & (u > .38)] = ramp[0]
    a[m & (u < -.15)] = ramp[2]
    a[m & (u < -.5) & (u > -.82)] = ramp[3]
    return m


def bell(a, n, y0, y1, w):
    dot, h, x = 64 / n, y1 - y0, X - 32
    half = w * np.interp((Y - y0) / h, [0, .03, .08, .16, .3, .5, .66, .78, .88, .95, 1], [.12, .3, .4, .47, .52, .57, .65, .76, .9, 1, 1])
    body = (np.abs(x) < half) & (Y >= y0) & (Y < y1)
    r = np.hypot(x, Y - y0 + h * .07)
    loop = (r < h * .15) & (Y < y0 + 1)
    clapper = (np.hypot(x, Y - y1 - h * .02) < h * .13) & (Y > y1 - h * .1)
    a[grow(body | loop | clapper, dot * (.7 if n < 32 else 1))] = K
    a[clapper] = BRASS[1]
    a[clapper & (x < 0)] = BRASS[2]
    a[loop] = BRASS[2]
    a[loop & (x > h * .04)] = BRASS[1]
    if n >= 32:
        a[(r < h * .065) & (Y < y0)] = K
    u = x / np.maximum(half, .1)
    a[body] = BRASS[2]
    a[body & (u > .28)] = BRASS[1]
    a[body & (u > .72)] = BRASS[0]
    a[body & (u < -.28) & (u > -.74)] = BRASS[3]
    if n >= 32:
        a[body & (u < -.42) & (u > -.62) & (Y > y0 + h * .14) & (Y < y0 + h * .6)] = BRASS[4]
    for q in (.8,) if n < 48 else (.2, .72, .84):
        a[body & (np.abs((Y - y0) / h - q) < max(.5 * dot, .45) / h)] = BRASS[0]


def window(y0, y1, w):
    return (np.abs(X - 32) < w) & (Y < y1) & ((Y > y0 + w) | (np.hypot(X - 32, Y - y0 - w) < w))


def night(a, n):
    a[:] = K
    row = np.floor(Y * n / 64).astype(int)
    a[(Y > 30) & (row % 4 == 0)] = 0x01
    a[(Y > 42) & (row % 2 == 0)] = 0x01
    a[(Y > 53) & (row % 4 != 3)] = 0x01


def tower(a, n):
    dot = 64 / n
    small = n < 32
    for q, c, dx in zip((1, .86, .7, .5), FIRE, (0, -.5, .8, 0)):
        k = .7 * q
        a[inside([(32 + dx + (x - 32) * 1.25 * k, 43 - (1 - q) * 3 + (y - 62) * k) for x, y in BLAZE])] = c
    m = solid(a, dot, 40, 65, lambda y: np.interp(y, [40, 65], [12, 15]), STONE)
    if not small:
        course = np.floor((Y - 40) / 5.33)
        a[m & ((Y - 40) % 5.33 < dot)] = 0x0C
        a[m & ((X + course % 2 * 4.5) % 9 < dot)] = 0x0C
    solid(a, dot, 37, 42, 17, TRIM)
    bell(a, n, *((17, 35, 12.8) if small else (18, 35, 11.4) if n < 48 else (19, 35, 10)))
    a[window(47, 58, 3.4) if not small else (np.abs(X - 32) < 5.4) & (Y > 48) & (Y < 61.3)] = K
    a[window(48.6, 58, 2.2) if not small else (np.abs(X - 32) < 2.7) & (Y > 50.6) & (Y < 61.3)] = 0x27


INK = dict(zip(".Bkdrgybwsmn", (K, 0x01, K, 0x06, 0x16, 0x27, 0x37, 0x17, 0x30, 0x10, 0x00, 0x0C)))
BY_HAND = """
.......d........
......dr..d.....
..d..drrd.rd....
..rd.rrkkrrrd...
.drrrgkgbkrrrd..
.drrrkyggbkrrrd.
.drrgkyggbkgrrd.
.drggkyggbkggrd.
.drgkyygggbkgrd.
.ddkyyygggbbkdd.
.dkkkkkkgkkkkkd.
..yyyggggggbbb..
BBkkkkkkkkkkkkBB
...kwsskggnnk...
BBBkwsskggnnkBBB
...kwsskggnnk..."""


def dots(a, n):
    """What covers most of each dot."""
    k = S // n
    b = a.reshape(n, k, n, k).transpose(0, 2, 1, 3).reshape(n * n, -1)
    return np.array([np.bincount(d, minlength=256).argmax() for d in b], np.uint8).reshape(n, n)


def draw(n):
    if n == 16:
        return np.array([[INK[c] for c in row] for row in BY_HAND.split()], np.uint8)
    a = np.zeros((S, S), np.uint8)
    night(a, n)
    tower(a, n)
    return dots(a, n)


def picture(a, corners=True):
    n = len(a)
    out = np.dstack([RGB[a & 63], np.where(a == CLEAR, 0, 255).astype(np.uint8)])
    r = {64: 5, 48: 4, 32: 3, 24: 2, 16: 1}[n] if corners else 0
    for y in range(r):
        for x in range(r):
            if np.hypot(r - x - .5, r - y - .5) > r:
                for i, j in ((y, x), (y, -1 - x), (-1 - y, x), (-1 - y, -1 - x)):
                    out[i, j, 3] = 0
    if corners:
        frame(out)
    return Image.fromarray(out, "RGBA")


def frame(out):
    """A gold border like the status bar's panels: light above and on the left, dark below. The
    largest drawing has room for two rows of it and a black line inside."""
    n = len(out)
    y, x = np.mgrid[0:n, 0:n]
    lit = x + y < n - 1
    left = out[..., 3] > 0
    for light, dark in ((0x37, 0x17), (0x27, 0x27), (K, K)) if n == 64 else ((0x27, 0x17),):
        p = np.pad(left, 1)
        inner = left & p[:-2, 1:-1] & p[2:, 1:-1] & p[1:-1, :-2] & p[1:-1, 2:]
        edge = left & ~inner
        out[edge & lit, :3] = RGB[light]
        out[edge & ~lit, :3] = RGB[dark]
        left = inner


def larger(im, k):
    return im.resize((im.width * k, im.height * k), Image.NEAREST)


def write_ico(path, pictures):
    """Each size as a PNG, so that Windows shows these dots and not its own scaling."""
    files = []
    for im in pictures:
        b = io.BytesIO()
        im.save(b, "PNG", optimize=True)
        files.append(b.getvalue())
    at = 6 + 16 * len(files)
    with open(path, "wb") as f:
        f.write(struct.pack("<3H", 0, 1, len(files)))
        for im, data in zip(pictures, files):
            f.write(struct.pack("<4B2H2I", im.width & 255, im.height & 255, 0, 0, 1, 32, len(data), at))
            at += len(data)
        for data in files:
            f.write(data)


def main():
    os.makedirs(OUT, exist_ok=True)
    art = {n: picture(draw(n)) for n in (16, 24, 32, 48, 64)}
    sizes = dict(art)
    sizes[96] = larger(art[48], 2)
    for n in (128, 192, 256, 512):
        sizes[n] = larger(art[48], 4) if n == 192 else larger(art[64], n // 64)
    for n, im in sizes.items():
        im.save(os.path.join(OUT, f"{n}.png"), optimize=True)
    write_ico(os.path.join(OUT, "MurderousMinarets.ico"), [sizes[n] for n in (16, 24, 32, 48, 64, 128, 256)])

    # Android cuts its own shape out of two layers of 108 units and shows the middle 72; the safe
    # middle is a circle of 66. The tower takes 64 of 108 dots, and stands on the layer's lower edge.
    a = np.full((S, S), CLEAR, np.uint8)
    tower(a, 64)
    t = dots(a, 64)
    front = np.full((108, 108), CLEAR, np.uint8)
    front[20:84, 22:86] = t
    front[84:] = front[83]
    back = np.full((108, 108), K, np.uint8)
    for y in range(50, 108):
        if y % 4 == 0 or y > 62 and y % 2 == 0 or y > 73 and y % 4 != 3:
            back[y] = 0x01
    larger(picture(front, False), 4).save(os.path.join(OUT, "android-foreground.png"), optimize=True)
    larger(picture(back, False), 4).save(os.path.join(OUT, "android-background.png"), optimize=True)

    rows = np.array(art[64]).astype(np.uint32)
    colors = sorted({tuple(p) for p in rows.reshape(-1, 4) if p[3]})
    with open(os.path.join(ROOT, "src/platform/icon_art.c"), "w", newline="\n") as f:
        f.write('/* Written by tools/art/icon.py; do not edit. */\n#include "icon.h"\n\n')
        f.write("const uint32_t icon_color[] = {0x00000000, " + ", ".join(f"0xFF{r:02X}{g:02X}{b:02X}" for r, g, b, _ in colors) + "}; /* ARGB */\n\n")
        f.write("const char icon_dots[ICON_SIZE][ICON_SIZE + 1] = {\n")
        for row in rows:
            f.write('    "' + "".join("ABCDEFGHIJKLMNOPQRSTUVWXYZ"[colors.index(tuple(p)) + 1 if p[3] else 0] for p in row) + '",\n')
        f.write("};\n")


if __name__ == "__main__":
    main()
