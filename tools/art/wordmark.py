"""Writes the name Murderous Minarets as assets/wordmark.png, for the readme.

    python tools/art/wordmark.py

The letters are drawn here as strokes of a broad pen, in NES colors: gold, with the M of each word
in red. Nothing comes from the ROM; the title screen inside the game has the original's name.
Needs numpy and Pillow.
"""
import os
import re

import numpy as np
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")
with open(os.path.join(ROOT, "src/game/colors.c")) as f:
    RGB = np.array([(c >> 16, c >> 8 & 255, c & 255) for c in (int(x, 16) for x in re.findall(r"0x([0-9A-F]{6})", f.read()))], np.uint8)
K = 0x0F
Q = 8
def bez(*p):
    p = np.array(p, float); t = np.linspace(0, 1, 60)[:, None]
    if len(p) == 2: return p[0] + (p[1] - p[0]) * t
    if len(p) == 3: return (1-t)**2*p[0] + 2*t*(1-t)*p[1] + t*t*p[2]
    return (1-t)**3*p[0] + 3*t*(1-t)**2*p[1] + 3*t*t*(1-t)*p[2] + t**3*p[3]
# Strokes from the baseline up (y grows upward), and the width of each letter.
X = 17
G = {
 "u": (16, [((1,X-1),(3,X)), ((3,X),(3,3)), ((3,3),(4,-.5),(8,0),(11,4)), ((11,X),(11,2)), ((11,2),(12,0),(14,1.5))]),
 "r": (13, [((1,X-2),(3,X)), ((3,X),(3,0)), ((3,0),(5,0)), ((3,11),(6,X+1),(9,X),(11,X-2))]),
 "d": (15, [((11,14),(7,X+2),(2,X-2),(2,8)), ((2,8),(2,0),(7,-1.5),(11,3)), ((11,27),(11,2)), ((9,26),(11,27)), ((11,2),(12,0),(13.5,1.5))]),
 "e": (14, [((2.5,8.5),(11,11)), ((11,11),(11,X+1),(6,X+1),(3.5,14)), ((3.5,14),(1,10),(1.5,0),(7,0)), ((7,0),(10,0),(11.5,3))]),
 "o": (15, [((7,X),(1,X-1),(1,1),(7,0)), ((7,0),(13,1),(13,X-1),(7,X))]),
 "s": (13, [((10.5,14),(8,X+1.5),(2,X),(2.5,12.5)), ((2.5,12.5),(3,9),(11,9),(10.5,4)), ((10.5,4),(10,-1),(3,-.5),(1.5,3))]),
 "i": (8, [((1.5,X-1),(3.5,X)), ((3.5,X),(3.5,2)), ((3.5,2),(4.5,0),(6.5,1.5)), ((3,23.5),(4.5,22.5))]),
 "n": (16, [((1,X-2),(3,X)), ((3,X),(3,0)), ((3,12),(7,X+2),(11,X+1),(11,11)), ((11,11),(11,2)), ((11,2),(12,0),(14,1.5))]),
 "a": (15, [((3,14),(6,X+1),(11,X+1),(11,11)), ((11,11),(11,2)), ((11,2),(12,0),(14,1.5)), ((11,9),(3,9),(1,4),(3,1)), ((3,1),(6,-1.5),(9,1),(11,4))]),
 "t": (12, [((5,24),(5,4)), ((5,4),(5.5,-1),(8.5,-.5),(10.5,2.5)), ((1.5,X-1),(9.5,X-.2))]),
}
class Word:
    def __init__(s, w, h):
        s.w, s.h = w, h
        s.Y, s.X = (np.mgrid[0:h*Q, 0:w*Q] + .5) / Q
        s.ink = np.zeros((h*Q, w*Q), bool); s.red = s.ink.copy(); s.over = np.full((h, w), 255, np.uint8)
    def pen(s, pts, long=2.45, thin=1.0, ang=-38):
        c, d = np.cos(np.radians(ang)), np.sin(np.radians(ang))
        for x, y in pts:
            x0, x1 = int((x-4)*Q), int((x+4)*Q); y0, y1 = int((y-4)*Q), int((y+4)*Q)
            u = s.X[y0:y1, x0:x1] - x; v = s.Y[y0:y1, x0:x1] - y
            s.ink[y0:y1, x0:x1] |= (np.abs(u*c + v*d) < long) & (np.abs(-u*d + v*c) < thin)
    def write(s, text, x, base):
        for ch in text:
            if ch == "M": x = s.big_m(x, base); continue
            w, st = G[ch]
            for q in st: s.pen(bez(*q) * [1.25, -1.12] + [x + 1.5, base - 1])
            x += round(w * 1.25)
        return x
    def big_m(s, x, base):
        """A tall capital with a pointed middle, serifs at the feet and flags at the shoulders."""
        old = s.ink; s.ink = np.zeros_like(old)
        for q in ([(4, 27), (7, 28.5)], [(7, 28), (6.4, 14), (6, 1)], [(3, .8), (9.5, 1)],
                  [(7.5, 27.5), (12, 18), (17.5, 5)], [(17.5, 5), (22, 17), (27, 27.5)],
                  [(27, 28.5), (27.6, 14), (28, 1)], [(27, 28.5), (31, 27.5)], [(25, .8), (31.5, 1)]):
            s.pen(bez(*q) * [1, -1] + [x, base - 1], 2.75, 1.25)
        s.red |= s.ink; s.ink |= old
        return x + 34
    def color(s):
        m = s.ink.reshape(s.h, Q, s.w, Q).mean((1, 3)) > .5
        a = np.full((s.h, s.w), 255, np.uint8)
        def grow(q, diag=True):
            p = np.pad(q, 1); o = np.zeros_like(q)
            for dy in (-1,0,1):
                for dx in (-1,0,1):
                    if diag or not (dx and dy): o |= p[1+dy:1+dy+s.h, 1+dx:1+dx+s.w]
            return o
        g1 = grow(m); g2 = grow(g1, False); g3 = grow(g2)
        a[g3] = K; a[g2] = 0x06; a[g1] = K
        yy, xx = np.mgrid[0:s.h, 0:s.w]
        for b in s.bases:
            r = m & (yy <= b + 6) & (yy > b - 45)
            r &= (a == K) | (a == 0x06)
            k = b - yy
            a[r & (k > 11)] = 0x37; a[r & (k <= 11)] = 0x27; a[r & (k <= 4)] = 0x17
            a[r & (k == 12)] = 0x27; a[r & (k == 13)] = 0x37; a[r & (k == 5)] = 0x17; a[r & (k == 6)] = 0x27
        # lit upper-left edges
        e = m & ~np.pad(m, 1)[:-2, 1:-1]
        a[e & np.isin(a, (0x27, 0x17))] = 0x37
        red = s.red.reshape(s.h, Q, s.w, Q).mean((1, 3)) > .3
        red &= m
        for b in s.bases:              # mostly plain red, a light band only at the very top
            k = b - yy; r = red & (k > -5) & (k < 34)
            a[r] = 0x16; a[r & (k > 25)] = 0x26; a[r & (k <= 4)] = 0x06
        a[red & e & (a != 0x06)] = 0x26
        return a
def picture(a):
    rgb = np.dstack([RGB[a & 63], np.where(a == 255, 0, 255).astype(np.uint8)]).astype(np.uint8)
    return Image.fromarray(rgb, "RGBA")
def two_lines():
    w = Word(200, 104); w.bases = (47, 86)
    w.write("Murderous", 5, 47); w.write("Minarets", 24, 86)
    return picture(w.color())
if __name__ == "__main__":
    os.makedirs(os.path.join(ROOT, "assets"), exist_ok=True)
    im = two_lines()
    im = im.crop(im.getbbox())
    im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(os.path.join(ROOT, "assets/wordmark.png"), optimize=True)
