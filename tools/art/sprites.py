"""Draws the new sprites that are not made from the player's ROM: swords, hearts and
coins. Writes src/game/sprite_art.c. One letter per pixel, as src/game/art.c explains.
Light comes from the upper left, so a turned picture is drawn again, not mirrored."""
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


def coin(w, h, mark=()):
    """A standing coin w by h, w shrinking as it spins."""
    g = [["."]*16 for _ in range(16)]
    cx, cy = 7.5 if w % 2 == 0 else 7, 7.5 if h % 2 == 0 else 7
    def inside(x, y, d=0):
        a, b = w/2-d, h/2-d
        return a > 0 and b > 0 and ((x-cx)/a)**2+((y-cy)/b)**2 <= 1.02
    for y in range(16):
        for x in range(16):
            if not inside(x, y): continue
            if not inside(x, y, 1): g[y][x] = "k"
            elif w >= 6 and not inside(x, y, 2): g[y][x] = "c" if (x-cx)+(y-cy) < 0 else "r"
            else: g[y][x] = "g" if w >= 6 else "c" if x <= cx else "r"
    for j, row in enumerate(mark):
        for i, c in enumerate(row):
            if c != ".": g[int(cy-len(mark)/2+1)+j][int(cx-len(row)/2+1)+i] = c
    return ["".join(r) for r in g]


def spin(w, h, mark): return [coin(w, h, mark), coin(w-4, h), coin(4, h), coin(w-4, h)]


COINS = [spin(9, 12, ["c..", "c..", "c..", "ccc"]), spin(12, 14, ["..cc..", "cccccc", ".cccc.", ".c..c."])]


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


def picture(rows, indent):
    assert len(rows) == 16 and all(len(r) == 16 and set(r) <= set(".klbrgc") for r in rows)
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
        f.write(f"const char coin_art[2][4][16][ART_ROW] = {group([group([picture(p, 8) for p in c], 4) for c in COINS], 0)};\n\n")
        f.write(f"const char sword_art[4][8][16][ART_ROW] = {group([group([picture(sword(k, w), 8) for w in range(8)], 4) for k in range(4)], 0)};\n")


if __name__ == "__main__":
    main()
