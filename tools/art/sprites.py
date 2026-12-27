"""Draws the new sprites that are not made from the player's ROM: swords, hearts, coins,
smoke, the mace and flames. Writes src/game/sprite_art.c. One letter per pixel, as src/game/art.c explains.
Light comes from the upper left, so a turned picture is drawn again, not mirrored."""
import math
import os

HEART = """
................
................
................
................
...kkk...kkk....
..krrrk.krrrk...
.krccrrkrrrrrk..
.krcrrrrrrrrrk..
.krrrrrrrrrrrk..
..krrrrrrrrrk...
...krrrrrrrk....
....krrrrrk.....
.....krrrk......
......krk.......
.......k........
................""".split()

RING = """
.....kkkkkk.....
...kkccccggkk...
..kccggggggggk..
.kcggkkggkkggrk.
.kcgkrrkkrrkgrk.
kcgkrccrrrrrkgrk
kcgkrcrrrrrrkgrk
kcgkrrrrrrrrkgrk
kcggkrrrrrrkggrk
kcgggkrrrrkgggrk
kgggggkrrkgggrrk
.kgggggkkggggrk.
.kggggggggggrrk.
..kggggggggrrk..
...kkgrrrrrkk...
.....kkkkkk.....""".split()

CHEST = """
................................
................................
....kkkkkkkkkkkkkkkkkkkkkkkk....
..kkkcgggkccccccccccckcgggkrkk..
.krgkcgggkggggggggggrkcgggkrrrk.
.kgrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kgrkcgkgkrrrrrrrrrrrkcgkgkrrgk.
.kgrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kgkkcgggkkkkkkkkkkkkkcgggkkkgk.
.kgrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kgrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kgrkcgkgkrrrkkkkkkrrkcgkgkrrgk.
.kcccccccccckccccggkcccccccccck.
.kgggggggggkcggggggrkgggggggggk.
.kkkkkkkkkkkcgkkkkgrkkkkkkkkkkk.
.kccccccccckcgkkkkgrkccccccccck.
.kgggggggggkcggkkggrkgggggggggk.
.kkkkkkkkkkkcggkkggrkkkkkkkkkkk.
.kcrkcgggkrkcggggggrkkcgggkrrgk.
.kcrkcgkgkrrkrrrrrrkrkcgkgkrrgk.
.kckkcgggkkkkkkkkkkkkkcgggkkkgk.
.kcrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kcrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kcrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kcrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kckkcgggkkkkkkkkkkkkkcgggkkkgk.
.kcrkcgggkrrrrrrrrrrrkcgggkrrgk.
.kcrkcgkgkrrrrrrrrrrrkcgkgkrrgk.
.kckkcgggkkkkkkkkkkkkkcgggkkkgk.
.kcgggggggggggggggggggggggggggk.
.kkkkkkkkkkkkkkkkkkkkkkkkkkkkkk.
................................""".split()


def coin(w, h, size, light="c", face="g", dark="r"):
    """A standing coin w by h, w shrinking as it turns."""
    g = [["."]*size for _ in range(size)]
    middle = size/2-.5
    def inside(x, y, d=0):
        a, b = w/2-d, h/2-d
        return a > 0 and b > 0 and ((x-middle)/a)**2+((y-middle)/b)**2 <= 1.02
    for y in range(size):
        for x in range(size):
            if not inside(x, y): continue
            if not inside(x, y, 1): g[y][x] = "k"
            elif w >= 6 and not inside(x, y, 2): g[y][x] = light if x+y < 2*middle else dark
            else: g[y][x] = face if w >= 6 else light if x <= middle else dark
    return g


# The sign on each coin, and a narrower one for when it has turned a little.
CENT = ["..#. .### #.#. #.#. .### ..#.", ".. ## #. #. ## .."]
DOLLAR = ["..##.. .##### ##.... #####. .##### ....## #####. ..##..", ".##. .### #... ###. .### ...# ###. .##."]
BRONZE = [DOLLAR[1], ".#. ### #.. ### ..# ..# ### .#."]
BIG_DOLLAR = ["...##... ...##... .######. ##.##.## ##.##... .#####.. ..#####. ...##.## ##.##.## .######. ...##... ...##...",
              "..##.. ..##.. .####. ##..## ##.... .###.. ..###. ....## ##..## .####. ..##.. ..##.."]


def metal(w, size, signs, ring=False):
    """A coin's four pictures as it turns. Letters: light c, face g, dark r, sign i; art.c
    gives them each metal's colors. A ring is a second rim."""
    def turned(w, sign=None):
        g = coin(w, h, size)
        if ring and sign:
            inner = coin(w-4, h-4, size, "r", "g", "c")
            g = [[i if i not in ".k" else o for i, o in zip(a, b)] for a, b in zip(inner, g)]
        rows = sign.split() if sign else []
        for j, row in enumerate(rows):
            for i, c in enumerate(row):
                if c == "#": g[(size-len(rows))//2+j][(size-len(row))//2+i] = "i"
        return ["".join(r) for r in g]
    h = w
    half = turned(w-4, signs[1])
    return [turned(w, signs[0]), half, turned(4), half]


COINS = [metal(10, 16, CENT), metal(12, 16, BRONZE), metal(14, 16, DOLLAR), metal(16, 16, DOLLAR)]
BIG_COIN = metal(20, 24, BIG_DOLLAR, ring=True)  # it needs a third sprite each way


def sword(kind, way):
    """kind as in sword_kind; way is right, left, up, down, up-right, up-left, down-right,
    down-left. Every part is measured from the middle line, so both edges meet at the tip."""
    shade = ["clb", "clb", "cgr", "ccl"][kind]
    grip = "g" if kind == 2 else "r"
    flip_x, flip_y = way in (1, 5, 7), way in (3, 6, 7)
    dim = -1 if way in (6, 7) else 1                       # which edge the light falls on
    def side(d): return shade[1] if d == 0 else shade[0] if d*dim < 0 else shade[2]
    def straight(x, y):
        wide, arms, tip = [(1, 2, 12), (1, 3, 13), (1, 4, 14), (1, 4, 14)][kind]
        start, d = 6 if kind == 0 else 5, y-7
        if start <= x <= tip and abs(d) <= min(wide, tip-x): return side(d)
        if x == start-1 and abs(d) <= arms: return "c" if d < 0 else "g"
        if x == 1 and abs(d) <= (kind < 2): return "c" if d < 0 else "g"
        if 2 <= x < start-1 and d == 0: return grip
    def slanted(x, y):
        wide, arms = [(1, 3), (1, 4), (1, 5), (1, 5)][kind]
        tip, guard, end = [(8, -3, -10), (11, -3, -11), (13, -5, -13), (13, -5, -13)][kind]
        s, d = x-y, x+y-15
        if s > guard+1 and abs(d) <= min(wide, tip-s, 2): return side(d)
        if s in (guard, guard+1) and abs(d) <= arms: return "c" if d*dim < -1 else "g"
        if end+2 < s < guard and abs(d) <= 1: return grip
        if end <= s <= end+2 and abs(d) <= 1: return "c" if d*dim < 0 else "g"
    def what(x, y):
        if not (0 <= x < 16 and 0 <= y < 16): return None
        if way >= 4: return slanted(15-x if flip_x else x, 15-y if flip_y else y)
        if way >= 2: return straight(y if flip_y else 15-y, x)
        return straight(15-x if flip_x else x, y)
    near = ((1, 0), (-1, 0), (0, 1), (0, -1))
    return ["".join(what(x, y) or ("k" if any(what(x+a, y+b) for a, b in near) else ".") for x in range(16)) for y in range(16)]


def edged(what, corners=False):
    """what(x, y) gives a letter or None; everything gets a black edge."""
    near = [(1, 0), (-1, 0), (0, 1), (0, -1)]+([(1, 1), (1, -1), (-1, 1), (-1, -1)] if corners else [])
    inside = lambda x, y: what(x, y) if 0 <= x < 16 and 0 <= y < 16 else None
    return ["".join(inside(x, y) or ("k" if any(inside(x+a, y+b) for a, b in near) else ".") for x in range(16)) for y in range(16)]


def smoke(step):
    """A slain enemy: a fireball bursts into puffs, which drift apart and thin out."""
    if step == 0:
        def what(x, y):
            u, v = x-7.5, y-7.5
            r, reach = math.hypot(u, v), 6.1+.9*math.cos(8*math.atan2(v, u))
            return None if r > reach else "c" if r < 3.2 else "g" if r < 5 else "r"
        return edged(what)
    if step == 3:
        dots = [(7, 1), (12, 4), (12, 10), (7, 13), (2, 10), (2, 4)]
        return edged(lambda x, y: "c" if (x, y) in dots else "g" if (x-1, y) in dots or (x, y-1) in dots else "r" if (x-1, y-1) in dots else None)
    apart, size = [(4.4, 2.7), (5.4, 1.9)][step-1]
    puffs = [(7.5+apart*math.sin((i+(step == 2)/2)*math.tau/6), 7.5-apart*math.cos((i+(step == 2)/2)*math.tau/6)) for i in range(6)]
    def what(x, y):
        near = sorted((math.hypot(x-px, y-py), px, py) for px, py in puffs)
        d, px, py = near[0]
        if d > size: return None
        if near[1][0]-d < .9 and near[1][0] < size+.6: return "k"  # a line between two puffs
        light = (x-px)+(y-py)
        return "c" if light < -.3 else "g" if light < size*.75 else "r"
    return edged(what)


# An iron ball with gold spikes, which turn an eighth from one picture to the next.
MACE = ["""
.......kk.......
......kcgk......
..kk..kcgk..kk..
..kckkkkkkkkgk..
...kkkllllkkk...
...kklccllbkk...
.kkkllccllbbkkk.
kccklllllbbbkggk
kggkllllbbbbkggk
.kkklllbbbbbkkk.
...kklbbbbbkk...
...kkkbbbbkkk...
..kgkkkkkkkkgk..
..kk..kcgk..kk..
......kcgk......
.......kk.......""".split(), """
................
.kkk........kkk.
.kcckk.kk.kkggk.
.kccckkkkkkgggk.
..kckkllllkkgk..
...kklccllbkk...
..kkllccllbbkk..
.kcklllllbbbkgk.
.kgkllllbbbbkgk.
..kklllbbbbbkk..
...kklbbbbbkk...
..kckkbbbbkkgk..
.kccckkkkkkgggk.
.kcckk.kk.kkggk.
.kkk........kkk.
................""".split()]

# A tower's bell.
BELL = """
................
.......kk.......
......kcgk......
.....kkkkkk.....
....kcccggrk....
....kccgggrk....
....kccgggrk....
...kcccggggrk...
...kccgggggrk...
...krrrrrrrrk...
..kcccggggggrk..
..kccggggggrrk..
.kcccggggggggrk.
.kkkkkkkkkkkkkk.
......kcgrk.....
.......kkk......""".split()

FLAMES = ["""
................
.......k........
......krk.......
......krrk......
.....krrrk..k...
..k..krggrkkrk..
.krkkrrggrrkrk..
.krrkrgggrrrrk..
.krrrrggggrrrk..
.krrrggccggrrrk.
krrrggccccggrrk.
krrggcccccggrrk.
krrggcccccggrk..
.krrggccccggrk..
..krrrgggggrk...
...kkkkkkkkk....""".split(), """
................
.........k......
........krk.....
....k..krrk.....
...krkkrrrk.....
...krrkrggrk.k..
..krrrrrggrrkrk.
..krrgrrgggrrrk.
.krrrggggggrrrk.
.krrggggccggrrk.
krrrggccccggrrk.
krrggcccccgggrk.
.krrgcccccggrrk.
.krrggccccggrk..
..krrgggggrrk...
...kkkkkkkkk....""".split()]


def flame(step): return [r[::-1] for r in FLAMES[step & 1]] if step & 2 else FLAMES[step & 1]


# The shields he raises, all as he faces right or toward us: bronze, lion and king's.
FRONT = [  # toward us, 12 x 14
"""....kkkk....
..kkggggkk..
.kggccrrggk.
.kgccrrrrgk.
kgccrrrrrrgk
kgcrrggrrrgk
kgrrgccgrrgk
kgrrgcggrrgk
kgrrrggrrrgk
kgrrrrrrrrgk
.kgrrrrrrgk.
.kggrrrrggk.
..kkggggkk..
....kkkk....""",
"""kkkk.kk.kkkk
kggkkggkkggk
kggggccggggk
kgllbbbbbbgk
kglbgbbgbbgk
kglggggggbgk
kgbgkggkgbgk
kgbggccggbgk
kgbbgccgbbgk
kgbbbggbbbgk
.kgbbbbbbgk.
.kggbbbbggk.
..kkggggkk..
....kkkk....""",
"""kkkk.kk.kkkk
kggkkggkkggk
kcgggccggggk
kgcccrrccggk
kgcccrrcccgk
kgcrrrrrrcgk
kgcrrrrrrcgk
kgcccrrcccgk
kgcccrrccggk
kggccrrccggk
.kgccrrccgk.
.kggccccggk.
..kkggggkk..
....kkkk...."""]
TURNED = [  # turned to the right, 9 x 14
"""...kkkk..
..kgggkk.
.kgccrgk.
.kgcrrrgk
kgccrrrgk
kgcrrggrk
kgrrgcggk
kgrrgcggk
kgrrrggrk
kgrrrrrgk
.kgrrrrgk
.kggrrgk.
..kgggkk.
...kkkk..""",
"""kkk.kkkk.
kggkggkgk
kgggccggk
kgllbbbgk
kglbgbgbk
kglgggggk
kgbggkgkk
kgbgggcck
kgbbggcgk
kgbbbggbk
.kgbbbbgk
.kggbbgk.
..kkggkk.
....kk...""",
"""kkk.kkkk.
kggkggkgk
kcggccggk
kgcccrrgk
kgcccrrck
kgcrrrrrk
kgcrrrrrk
kgcccrrck
kgcccrrgk
kggccrrgk
.kgccrrgk
.kggccgk.
..kkggkk.
....kk..."""]
EDGE = [  # from the side, 6 x 14, the front to the right
"""kkk...
kggk..
kgrgk.
kgcrk.
kgcrk.
kgcgk.
kgrggk
kgrggk
kgrgk.
kgrrk.
kgrrk.
kgrgk.
kggk..
kkk...""",
"""kkk...
kggk..
kgggk.
kglbk.
kglbk.
kglgk.
kgbggk
kgbggk
kgbgk.
kgbbk.
kgbbk.
kgbgk.
kggk..
kkk...""",
"""kkk...
kggk..
kgggk.
kgcck.
kgcrk.
kgcrk.
kgcrk.
kgcrk.
kgcrk.
kgcck.
kgcck.
kgcgk.
kggk..
kkk..."""]
FRONT, TURNED, EDGE = ([p.split("\n") for p in ps] for ps in (FRONT, TURNED, EDGE))


def inside(p):
    """Its back: the same outline and rim, bare within, with a strap."""
    h, w = len(p), len(p[0]); out = []
    at = lambda x, y: p[y][x] if 0 <= x < w and 0 <= y < h else '.'
    for y in range(h):
        o = ''
        for x in range(w):
            c = at(x, y)
            edge = c != '.' and any(at(x+a, y+b) == '.' for a, b in ((1,0),(-1,0),(0,1),(0,-1)))
            rim = not edge and any(at(x+a, y+b) == '.' for a in (-2,-1,0,1,2) for b in (-2,-1,0,1,2) if abs(a)+abs(b) <= 2)
            o += '.' if c == '.' else 'k' if edge else 'g' if rim else 'k' if y in (5, 9) else 'r'
        out.append(o)
    return out


def raised(kind):
    """As he faces right, away, toward us, away to the right, and toward us to the right."""
    turned = [r[::-1] for r in TURNED[kind]]
    return [EDGE[kind], inside(FRONT[kind]), FRONT[kind], inside(turned), TURNED[kind]]


def shield_picture(rows, indent):
    assert len(rows) == 14 and all(set(r) <= set(".klbrgc") for r in rows)
    pad = " "*indent
    return "{\n" + "".join(f'{pad}    "{r.ljust(12, ".")}",\n' for r in rows) + pad + "}"


def picture(rows, indent, size=16):
    assert len(rows) == size and all(len(r) == size and set(r) <= set(".klbrgci") for r in rows)
    pad = " "*indent
    return "{\n" + "".join(f'{pad}    "{r}",\n' for r in rows) + pad + "}"


def group(items, indent):
    pad = " "*indent
    return "{\n" + "".join(f"{pad}    {i},\n" for i in items) + pad + "}"


def main():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../src/game/sprite_art.c")
    with open(path, "w", newline="\n") as f:
        f.write('/* Made by tools/art/sprites.py: change the drawing there, not here. */\n#include "sprite_art.h"\n\n')
        f.write(f"const char heart_art[16][ART_ROW] = {picture(HEART, 0)};\n\n")
        f.write(f"const char heart_ring_art[16][ART_ROW] = {picture(RING, 0)};\n\n")
        f.write(f"const char bell_art[16][ART_ROW] = {picture(BELL, 0)};\n\n")
        f.write(f"const char coin_art[4][4][16][ART_ROW] = {group([group([picture(p, 8) for p in c], 4) for c in COINS], 0)};\n\n")
        f.write(f"const char chest_art[CHEST_ART][CHEST_ART + 1] = {picture(CHEST, 0, 32)};\n\n")
        f.write(f"const char big_coin_art[4][BIG_ART][BIG_ART + 1] = {group([picture(p, 4, 24) for p in BIG_COIN], 0)};\n\n")
        for name, pictures in (("smoke", [smoke(i) for i in range(4)]), ("mace", MACE), ("flame", [flame(i) for i in range(4)])):
            f.write(f"const char {name}_art[{len(pictures)}][16][ART_ROW] = {group([picture(p, 4) for p in pictures], 0)};\n\n")
        f.write(f"const char sword_art[4][8][16][ART_ROW] = {group([group([picture(sword(k, w), 8) for w in range(8)], 4) for k in range(4)], 0)};\n\n")
        f.write(f"const char shield_art[3][5][SHIELD_ART_H][SHIELD_ART_W + 1] = {group([group([shield_picture(p, 8) for p in raised(k)], 4) for k in range(3)], 0)};\n")


if __name__ == "__main__":
    main()
