"""Draws the stones and the furniture of the rooms in the new graphics, all from nothing.
Writes src/game/scenery_art.c. src/game/scenery.c lays them over the shapes of the
player's rooms. A digit is a shade, 0 (black) to 3, of whatever palette the picture is
drawn with. In furniture '.' is clear and 'd' darkens what is behind it.
Light comes from the upper left. Needs numpy."""
import os
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
pictures = {}

# ---- stonework that repeats ----
def bevel(ids):
    """Lit blocks from a map of block numbers, where -1 is mortar. It wraps."""
    up, left, down, right = np.roll(ids, 1, 0), np.roll(ids, 1, 1), np.roll(ids, -1, 0), np.roll(ids, -1, 1)
    on = ids >= 0; out = np.where(on, 2, 0)
    out[on & ((down != ids) | (right != ids))] = 1
    out[on & ((up != ids) | (left != ids))] = 3
    out[on & (up != ids) & (right != ids)] = 2
    out[on & (left != ids) & (down != ids)] = 2
    out[on & (down != ids) & (right != ids)] = 0
    return out

def blocks(w, h, course, widths, seed, tones=(0,), grit=.03, crack=.12):
    """Rows of cut blocks; a tone is how much lighter or darker one is than the next."""
    r = np.random.default_rng(seed); ids = np.full((h, w), -1); tone = []; n = 0
    for c in range(h // course):
        x = int(r.integers(0, 8)) if c % 2 else 4 + int(r.integers(0, 6)); end = x + w
        while x < end:
            wide = int(r.choice(widths))
            if end - x - wide < min(widths): wide = end - x
            for y in range(c * course, c * course + course - 1): ids[y, np.arange(x, x + wide - 1) % w] = n
            tone.append(int(r.choice(tones))); n += 1; x += wide
    v = bevel(ids); inner = v == 2; g = r.random((h, w))
    v[inner & (g < grit)] = 1; v[inner & (g > 1 - grit * .6)] = 3
    for k in range(n):
        if r.random() >= crack: continue
        ys, xs = np.where(ids == k); x = xs[0] + int(r.integers(2, 6))
        for y in range(ys.min(), ys.max() + 1):
            if ids[y, x % w] == k:
                v[y, x % w] = 0
                if ids[y, (x + 1) % w] == k: v[y, (x + 1) % w] = 3
            x += int(r.integers(-1, 2))
    shift = np.array(tone + [0])[ids]
    return np.where(ids < 0, 0, np.clip(v + shift, 0, 3)), ids

def rubble(w, h, gx, gy, seed, tones, stretch=1.5, gap=1.1, jitter=.38):
    """Rounded field stones."""
    r = np.random.default_rng(seed); points = []
    for j in range(h // gy):
        for i in range(w // gx):
            points.append(((i + .5 * (j % 2) + r.uniform(-jitter, jitter)) * gx, (j + .5 + r.uniform(-jitter, jitter) * .7) * gy, int(r.choice(tones))))
    y, x = np.mgrid[0:h, 0:w] + .5
    first = np.full((h, w), 1e9); second = first.copy(); who = np.zeros((h, w), int); ox = np.zeros((h, w)); oy = ox.copy()
    for k, (px, py, _) in enumerate(points):
        dx = ((x - px + w / 2) % w - w / 2) / stretch; dy = (y - py + h / 2) % h - h / 2; d = np.hypot(dx, dy); near = d < first
        second = np.where(near, first, np.minimum(second, d)); ox = np.where(near, dx, ox); oy = np.where(near, dy, oy)
        who = np.where(near, k, who); first = np.where(near, d, first)
    edge = second - first; light = -(ox * .6 + oy); v = np.full((h, w), 2)
    v[(light > gy * .16) & (edge > gap + .1)] = 3; v[light < -gy * .14] = 1; v[edge < gap] = 0
    return np.where(v == 0, 0, np.clip(v + np.array([p[2] for p in points])[who], 1, 3))

pictures['courses'] = blocks(64, 64, 8, (11, 14, 17, 9), 21, (0, 0, -1), .05, .15)[0]
pictures['side_wall'] = blocks(64, 32, 8, (13, 16, 19), 5, (0, 0, -1))[0]
pictures['big_side_wall'] = blocks(64, 32, 16, (21, 24, 19), 5, (0, 0, -1))[0]
pictures['foundation'] = blocks(64, 32, 16, (21, 32, 24), 9, (-1,), .02, .2)[0]
pictures['tower_wall'] = blocks(128, 64, 8, (12, 16, 20, 14), 31, (0, 0, 0, -1), .02, .04)[0]
pictures['tower_side'] = blocks(64, 32, 8, (13, 16, 19), 5, (0,), .03, .05)[0]
pictures['yard_wall'] = blocks(128, 64, 16, (21, 32, 27, 24), 41, (0,), .025, .12)[0]
pictures['cliff'] = rubble(64, 64, 11, 8, 13, (0, 0, -1))
pictures['small_rubble'] = rubble(64, 64, 8, 6, 8, (0, -1))

ids = blocks(128, 32, 8, (16, 24, 20), 2, grit=0, crack=0)[1]; g = np.random.default_rng(2).random(ids.shape)
v = np.where(ids < 0, 1, 2); v[(ids >= 0) & (np.roll(ids, 1, 0) < 0) & (g < .3)] = 3; v[(ids >= 0) & (g > .985)] = 1
pictures['slabs'] = v
ids = blocks(96, 32, 8, (12, 16, 20), 12, grit=0, crack=0)[1]; g = np.random.default_rng(5).random(ids.shape)
v = np.where(ids < 0, 1, 2); v[(ids >= 0) & (np.roll(ids, 1, 0) < 0)] = 3; v[(ids >= 0) & (np.roll(ids, 1, 0) >= 0) & (g > .97)] = 1
pictures['flagstones'] = v

r = np.random.default_rng(6); v = np.full((32, 64), 2)
for k in range(17):
    x, y = int(r.integers(0, 64)), int(r.integers(0, 32))
    for a, b, c in [((0, 0, 3), (1, 1, 3), (2, 2, 1), (3, 1, 3), (4, 0, 3), (1, 2, 1), (3, 2, 1)), ((0, 0, 3), (0, 1, 1), (2, -1, 3), (2, 0, 3), (2, 1, 1)),
                    ((0, 0, 1), (1, 0, 1), (2, 0, 1)), ((0, 0, 3), (1, 0, 3), (1, 1, 1))][k % 4]: v[(y + b) % 32, (x + a) % 64] = c
pictures['grass'] = v
r = np.random.default_rng(4); v = np.ones((32, 64), int)
for row in range(0, 32, 4):
    for k in range(3):
        x = int(r.integers(0, 64)); n = int(r.integers(5, 13))
        for i in range(n):
            y = row + (i in (0, 1, n - 2, n - 1)); v[y, (x + i) % 64] = 2; v[(y + 1) % 32, (x + i) % 64] = 2 if v[(y + 1) % 32, (x + i) % 64] == 2 else 0
pictures['water'] = v
v = np.zeros((32, 32), int)
for y in range(32):
    for x in range(32):
        e = min(x, y, 31 - x, 31 - y); lit = x + y < 31; k = abs(x - 15.5) + abs(y - 15.5)
        c = 0 if e in (0, 5) else ((3 if e == 1 else 2) if lit else (1 if e == 1 else 2)) if e <= 4 else (1 if lit else 2) if e <= 7 else 1
        if e > 7 and k <= 7: c = 0 if k >= 7 else 2 if k <= 2 else 3 if x + y < 30 else 2 if x + y < 33 else 1
        v[y, x] = c
v[3, 3] = v[3, 28] = v[28, 3] = v[28, 28] = 0
pictures['panel'] = v

# ---- furniture ----
def blank(w, h): return [['.'] * w for _ in range(h)]
def draw(out, x, y, rows):
    for j, row in enumerate(rows):
        for i, c in enumerate(row):
            if c != '.' and 0 <= y + j < len(out) and 0 <= x + i < len(out[0]): out[y + j][x + i] = c
def mirror(rows): return [row + row[::-1] for row in rows]

def doorway(h, opening, ring):
    """An arch of stones around the dark, 32 wide."""
    w = 32; out = blank(w, h); cx = w / 2 - .5; top = h - 38 if h >= 48 else 0; cy = top + ring + opening - (4 if h >= 48 else 0)
    for y in range(h):
        for x in range(w):
            dx, dy = x - cx, y - cy; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
            if d <= opening: out[y][x] = '1' if d > opening - 2 and dx > 0 else '0'
            elif d <= opening + ring:
                if dy < 0: joint = np.degrees(np.arctan2(-dy, dx)) % 22.5 * np.pi / 180 * d < 1.1
                else: joint = int(dy) % 8 == 7
                e = d - opening
                v = 0 if e > ring - .7 or joint else 1 if (e < 1 and dx < 0) or (dx > 0 and e > ring - 2) else 3 if e > ring - 1.6 or (dx > 0 and e < 1.2) else 2
                out[y][x] = str(v)
            elif y >= top // 8 * 8: out[y][x] = 'd'
    draw(out, int(w / 2 - 3.5), int(cy - opening - ring), ["0333330", "0322210", "0322210", ".02210.", ".02210.", "..000.."])
    return out
pictures['door'] = doorway(48, 10, 6)
pictures['low_door'] = doorway(32, 11, 5)

FLAMES = [["...1....", "...12...", "..122...", "..1221..", ".12321..", ".123321.", ".1233321", ".1233321", "..123321", "...1221."],
          ["....1...", "...21...", "...221..", "..1221..", "..12321.", ".123321.", "1233321.", "1233321.", "123321..", ".1221..."],
          ["..1.....", "..1.1...", "..121...", ".1221...", ".12321..", "..12321.", ".1233321", ".1233321", ".123321.", "..1221.."],
          ["........", "...1.1..", "...21...", "..1221..", "..12321.", ".123321.", ".1233321", "1233321.", ".123321.", "..1221.."]]
for i, flame in enumerate(FLAMES): pictures['torch%d' % i] = flame + [".033330.", ".012210.", "..0220..", "..0120..", "..0210..", ".002200.", ".032210.", "..0000.."]

def window(h):
    """Arched, with leaded panes."""
    out = blank(16, h)
    for y, x in np.ndindex(h, 16):
        dx, dy = x - 7.5, y - 8; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
        if d > 7.6: continue
        if d > 6.6 or y >= h - 1: v = 0
        elif d > 5.2 or y >= h - 3: v = 3 if (dx < 0 and dy < h * .3) or dy < -4 else 1
        else: v = 0 if (x + y) % 6 == 0 or (x - y) % 6 == 0 else 3 if (x + y) % 12 < 5 and y < h * .55 else 2
        out[y][x] = str(v)
    return out
pictures['window'] = window(32); pictures['low_window'] = window(24)
def slit(h):
    out = blank(16, h)
    for y in range(h):
        for x in range(2, 14):
            e, t = min(x - 2, 13 - x), min(y, h - 1 - y); k = min(e, t)
            if e + t < 2 and y < 4: continue
            out[y][x] = str(0 if k == 0 else (3 if (x < 6 or y < 4) and k == 1 else 1) if k <= 2 else 0 if x > 9 or x < 6 else 3 if y < h * .4 else 2)
    return out
pictures['slit'] = slit(32); pictures['low_slit'] = slit(24)
def leaning(lean):
    """A window in a side wall, sheared with it. Drawn from 4 lines above its place."""
    out = blank(16, 44)
    for y in range(-4, 40):
        for x in range(2, 14):
            yy = y + (x - 8) * lean * .5 - 4; dx, dy = x - 7.5, yy - 6; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
            if d > 5.8 or yy > 27: continue
            out[y + 4][x] = str(0 if d > 4.6 or yy > 25.6 else (3 if dx < 0 else 1) if d > 3.4 or yy > 24 else 0 if x == 8 or int(yy) % 7 == 3 else 3 if yy < 9 else 2)
    return out
pictures['left_window'] = leaning(1); pictures['right_window'] = leaning(-1)

DEMON = mirror(["0000000000000000", "0333300000000333", "0222330000333322", "0112233003322222", "0011222332222211", "0001122222211112", "0000112211100011", "0000011100333001",
                "0000012100013301", "0000122110001112", "0000122211111222", "0001220003000222", "0001203033303000", "0001100300030333", "0000110000000300", "0000001111111000"])
FACE = mirror(["000000000000", "030000000000", "033000000333", "023300033322", "012230332222", "011223322222", "001122222211", "001222211112", "001221100012", "001210333011", "001211003301", "000221110111",
               "000122221122", "000112222122", "000011221012", "000012220000", "000122000303", "000120303333", "000110300300", "000011000030", "000001103033", "000000113333", "000000011222", "000000000111"])
pictures['demon'] = DEMON
out = blank(32, 32)
for y in range(32):
    for x in range(32): e = min(x, y, 31 - x, 31 - y); out[y][x] = '0' if e == 0 or e >= 3 else '3' if x + y < 31 else '1'
draw(out, 4, 4, FACE); pictures['framed_face'] = out
for name, barred in (('gateway', False), ('barred_gateway', True)):
    out = blank(32, 64); draw(out, 0, 0, DEMON)
    for y in range(48):
        for x in range(32):
            e = min(x, 31 - x, y + 2); v = (3 if x < 16 or y < 3 else 1) if e in (1, 2) and not (y % 12 == 11) else 0
            if barred and e > 4: v = {1: 3, 2: 2, 3: 1}.get((x - 5) % 6, {4: 2, 5: 1}.get(y % 10, 0))
            out[16 + y][x] = str(v)
    pictures[name] = out
out = [list("0123132122121110") for _ in range(96)]        # the hall's clustered column
for y, rows in ((82, ["0333333333322210", "0222222222221110", "0000000000000000"]), (8, ["0333333333322210", "0222222222221110", "0000000000000000"]),
                (90, ["0333333333322210", "0333333333222110", "0222222222211110", "0222222222111110", "0000000000000000"])): draw(out, 0, y, rows)
pictures['hall_column'] = out
pictures['foot'] = ["0333322110", "0222222110", "0000000000", "0333322110", "0322221110", ".00000000."]   # of a thin column

ARMOR = ["......0000......", ".....032210.....", "....03222210....", "....03222110....", "....00000010....", "....02020210....", "....01212110....", ".0000121110000..",
         "0332001110033210", "0322203332022110", "0221032222102110", "0110322222210110", ".020322222110200", ".030032221100310", ".032003211003210", ".021033222100210",
         ".0110022210.0110", "..00033222100000", "...0322022100...", "...0321012110...", "...0321002110...", "...0221002110...", "...0330003310...", "..00000000000..."]
out = blank(32, 32)                                        # a suit of armor in a niche
for y in range(32):
    for x in range(32):
        dx, dy = x - 15.5, y - 14; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
        if d > 14.5: continue
        joint = np.degrees(np.arctan2(-dy, dx)) % 30 < 5 if dy < 0 else y % 8 == 6
        out[y][x] = str(0 if d > 13.5 or d < 10 or joint else 3 if dx < 0 and d > 12.2 or dx > 0 and d < 11 or dy < 0 and d > 12.4 and dx < 6 else 1 if dx > 0 and d > 12.2 else 2)
draw(out, 8, 6, ARMOR); draw(out, 6, 29, ["03333333333333333210", "02222222222222222110", "00000000000000000000"])
pictures['armor'] = out
pictures['pillar'] = ["0133322222221110"] * 7 + ["0123322222221110"]
pictures['pillar_foot'] = ["0000000000000000", "3333333222222211", "3222222222211110", "0000000000000000", ".0322222222110..", "..00000000000...", "................", "................"]
pictures['frieze'] = ["33333333", "22222222", "00000000", "03330222", "03210211", "01110111", "00000000", "22222221"]

pictures['boulder'] = ["......0000......", "....00121200....", "...0122112110...", "..012212211210..", "..022122121110..", ".01221212110110.", ".02212121211010.", "0121221121101010",
                       "0212112110110110", "0121211211011010", ".01212101010010.", ".00110110100100.", "..001101010010..", "...0000101000...", "....00000000....", "................"]
STUMP = ["....00000000....", "..003333332200..", ".03222222222210.", ".03221111122210.", ".02221333122210.", "..022111112220..", ".00002222220000.", ".03200000000210.",
         ".03223212122110.", ".03222212121110.", ".03223212122110.", ".02222212121110.", ".03222212112110.", "0322221221211110", "02200221001100110"[:16], "00..000..00..00."]
pictures['stump'] = STUMP
pictures['well'] = ["..000000000000..", ".03333333332210.", "0322222222221110", "0320000000000210", "0200000000000010", "0200000000000010", "0200000000000010", "0320000000000210",
                    "0333333333322110", "0222022222022210", "0211021111021110", "0000000000000000", "0222222022222110", "0111111011111110", ".00000000000000.", "................"]
out = blank(16, 24)                                        # an unglazed window with bars
for y, x in np.ndindex(24, 16):
    dx, dy = x - 7.5, y - 8; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
    if d > 7.6: continue
    out[y][x] = str(0 if d > 6.6 or y >= 23 else (3 if dx < 0 or dy < -5 else 1) if d > 5.4 or y >= 21 else {4: 3, 5: 1, 7: 3, 8: 1, 10: 3, 11: 1}.get(x, 0) if y % 8 != 3 else 2)
pictures['bars'] = out
out = blank(32, 32)                                        # a wooden door with iron bands
for y, x in np.ndindex(32, 32):
    dx, dy = x - 15.5, y - 15; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
    if d > 15.6: out[y][x] = 'd'; continue
    band = y in (13, 14, 25, 26); joint = y % 8 == 7 if dy >= 0 else np.degrees(np.arctan2(-dy, dx)) % 22.5 < 4
    out[y][x] = str(0 if d > 14.6 or 11.2 < d <= 12 else (0 if joint else 3 if dx < 0 or dy < -9 else 2) if d > 12 else (3 if y % 2 and x % 4 != 2 else 2 if y % 2 == 0 else 0) if band
                    else 0 if x % 5 == 3 or y in (15, 27) else 2 if x % 5 == 4 else 1)
pictures['wooden_door'] = out
out = blank(32, 32)                                        # a big bush
LEAVES = ["123321", "123221", "122221", "112211"]; r = np.random.default_rng(9); wave = r.integers(-1, 2, 16)
for y, x in np.ndindex(32, 32):
    d = np.hypot(x - 15.5, (y - 15) * 1.05) + wave[int((np.arctan2(y - 15, x - 15.5) + np.pi) / (2 * np.pi) * 15.99)] * .7
    if d > 15: continue
    v = int(LEAVES[y % 4][(x + y // 4 * 3 + y // 8) % 6]); shade = x + 2 * y
    v = 0 if d > 14 else max(v - 1, 0) if shade > 62 else min(v, 2) if shade > 46 else max(v, 2) if shade < 26 else v
    out[y][x] = str(v)
pictures['bush'] = out
def niche(h):
    """A dark niche with a stone rim, 16 wide, to put something in."""
    out = blank(16, h)
    for y, x in np.ndindex(h, 16):
        dx, dy = x - 7.5, y - 8; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
        if d <= 7.9: out[y][x] = '0' if d < 6 or y < h - 2 and d > 7.2 else '3' if y >= h - 2 or dx < 0 or dy < -4 else '1'
    return out
def into(out, x0, y0, rows):
    for j, row in enumerate(rows):
        for i, dot in enumerate(row):
            if dot != '.': out[y0 + j][x0 + i] = dot
    return out
pictures['statue'] = into(niche(32), 3, 5, ["...0330...", "..033220..", "..030010..", "..032210..", "...0210...", ".03322210.", "0333322211", "0320322021", "0320322021", "0320222011", "0332332210", ".033222110",
                          "..0322210.", "..0322210.", "..0322010.", "..0322010.", "..0322010.", ".03322010.", ".03322011.", ".03222011.", ".03222011.", "0332220111", "0322221111", "3333333322", "2222222111"])
pictures['idol'] = into(niche(16), 4, 3, ["..0330..", "..0321..", "...021..", ".033221.", ".320212.", ".032211.", "..0221..", ".032221.", ".322221.", "33333322", "22222211"])
pictures['skull'] = into(niche(16), 3, 4, ["..33332..", ".3333322.", ".3003002.", ".3003002.", ".3330322.", "..33322..", "..32321..", "..20201..", "33333332.", "2222221.."])
LINK = [".0330.", "032230", "030030", "030020", "030020", "022220", ".0210.", "..32..", "..32..", "..21.."]
pictures['chain'] = into(into(into(into(niche(32), 5, 2, LINK), 5, 10, LINK), 5, 18, LINK[:7]), 3, 24, ["32..32...3"[:10], "332..32.33", ".33222233.", "..322221.."])
pictures['iron_ring'] = into(niche(16), 4, 2, ["..3332..", "..3221..", "..0210..", ".033320.", "032..210", "03....10", "03....10", "032..210", ".022110."])
for i in range(4): pictures['wall_fire%d' % i] = into(niche(32), 4, 7, pictures['torch%d' % i])
out = blank(8, 32)                                         # an arrow loop
for y, x in np.ndindex(32, 8): out[y][x] = '3' if x == 0 and 1 <= y < 31 or y == 0 and 1 <= x < 7 else '1' if x == 7 and 1 <= y < 31 or y == 31 and 1 <= x < 7 else '.' if y in (0, 31) else '2' if x in (1, 6) or y in (1, 30) else '0'
pictures['loophole'] = out
def side_arch(right):
    """A doorway in a wall that runs back at 45 degrees; the floor cuts it off."""
    out = blank(32, 72)
    for y, x in np.ndindex(72, 32):
        if y > (x if right else 31 - x) + 40: continue
        dx, dy = x - 15.5, y - 16; d = np.hypot(dx, dy) if dy < 0 else abs(dx)
        if d > 16: continue
        joint = np.degrees(np.arctan2(-dy, dx)) % 22.5 < 4 if dy < 0 else y % 8 == 7
        out[y][x] = str(0 if d > 15 or d <= 10.4 or joint else (3 if dx < 0 or dy < -9 else 2) if d > 12 else 1)
    return out
pictures['left_arch'], pictures['right_arch'] = side_arch(False), side_arch(True)
pictures['cross'] = [".....000000.....", "....03333330....", "....03000010....", "....03000010....", "0000030000100000", "0333330000333330", "0300000000000010", "0300000000000010",
                     "0311110000111110", "0000030000100000"] + ["....03000010...."] * 12 + ["....01111110....", ".....000000....."]
pictures['hole'] = ["......0000......", "...00001000.0...", "..0100000000.1..", ".00000000000003.", ".0000000000000..", "1000000000000002", ".00000000000003.", "0000000000000002",
                    ".0000000000000.3", "1000000000000033", ".00000000000003.", ".3000000000033..", "..330000000333..", "...333000333....", ".....33333......", "................"]
out = blank(32, 32)
for y in range(32):
    for x in range(32): e = min(x, 31 - x, y); out[y][x] = str((3 if x < 16 else 1) if e == 1 else 0 if e < 3 else {1: 3, 2: 2, 3: 1}.get(x % 7, 0))
pictures['grate'] = out
pictures['roots'] = ["0112332232212110322322112121110.", ".0123.0122110.01232210.0121100..", "..000..01110...012110...0000....", "........000.....0110............", "................000............."]
pictures['ladder'] = ["0320000000000320", "0320000000000320", "0333333333333320", "0322222222222210", "0311111111111210", "0320000000000210", "0320000000000210", "0320000000000210"]
pictures['parapet'] = ["33333333", "22222222", "11111111", "00000000", "00000000", "00000000", "dddddddd", "dddddddd"]
pictures['parapet_post'] = ["33333333", "22222222", "11111111", "00000000", "00023000", "00023000", "00320000", "00000000"]

# The Holy Flame: an angel of white marble in a niche, whose arms and wings are spread over the fire.
# The dots of the fire's palette are 10 to 13 here. Its fire is over the original's 48 by 16 ring.
Y, X = np.mgrid[0:88, 0:160].astype(float)
ANGEL_X = 79.5
class Scene:
    def __init__(s): s.a = np.full(X.shape, -1)
    def put(s, where, level, gold=False):
        level = np.broadcast_to(level, X.shape); s.a[where] = level[where] + 10 * gold
    def limb(s, x0, y0, r0, x1, y1, r1, rim=1.):
        """A rounded limb from one point to another, with a dark rim unless it is 0."""
        dx, dy = x1 - x0, y1 - y0; t = np.clip(((X - x0) * dx + (Y - y0) * dy) / (dx * dx + dy * dy or 1), 0, 1)
        ox, oy = X - (x0 + t * dx), Y - (y0 + t * dy); r = r0 + t * (r1 - r0); d = np.hypot(ox, oy); light = -(ox * .6 + oy * .8) / np.maximum(r, .1)
        s.put(d <= r + rim, 0); s.put(d <= r, np.where(light > .25, 3, np.where(light > -.45, 2, 1)))
    def inside(s, points):
        m = np.zeros(X.shape, bool)
        for (xi, yi), (xj, yj) in zip(points, points[-1:] + points[:-1]): m ^= ((yi > Y) != (yj > Y)) & (X < (xj - xi) * (Y - yi) / ((yj - yi) or 1e-9) + xi)
        return m
    def wing(s, arm, ways, lengths, n, r, thick):
        """Feathers along an arm of three points; their direction (degrees, 90 is down, 180 left) and length change along it."""
        at = lambda t: [(1 - t) ** 2 * p + 2 * t * (1 - t) * q + t * t * u for p, q, u in zip(*arm)]
        for share, wide in (1, 1), (.62, .95), (.34, .9):
            for k in range(n + 1):
                t = k / n; x, y = at(t); g = np.radians(np.interp(t, [0, .5, 1], ways)); length = np.interp(t, [0, .5, 1], lengths) * share
                dx, dy = np.cos(g), np.sin(g); q = max(length - 3, 1)
                s.limb(x, y, r * wide, x + dx * q, y + dy * q, r * wide, .95)
                s.limb(x + dx * q, y + dy * q, r * wide, x + dx * length, y + dy * length, .6, .8)
                s.limb(x, y, r * wide - .1, x + dx * q, y + dy * q, r * wide - .1, 0)
        d = np.min([np.hypot(X - x, Y - y) for x, y in map(at, np.linspace(0, 1, 60))], 0); s.put(d <= thick + .8, 0)
        for k in range(9): s.limb(*at(k / 9), thick, *at((k + 1) / 9), thick - .1 * (k > 6), 0)
    def robe(s, x, top, foot, w0, w1, fold):
        shape = lambda e: s.inside([(x - w0 - e, top), (x + w0 + e, top), (x + w0 + .5 + e, top + (foot - top) * .4), (x + w1 + e, foot), (x - w1 - e, foot), (x - w0 - .5 - e, top + (foot - top) * .4)])
        m = shape(0); s.put(shape(1), 0); u = (X - x) / (w0 + (w1 - w0) * np.clip((Y - top) / (foot - top), 0, 1)); q = np.mod(u * w1 / fold + 40 + np.sin(Y / 9) * .15, 1)
        s.put(m, np.where(q < .24, 1, np.where(q < .55, 3, 2))); s.put(m & (u > .6), 1); s.put(m & (u > .6) & (q > .3) & (q < .6), 2)
ANGEL_FACE = ["....00000000....", "..003333332200..", ".03333222232210.", ".03322333222210.", "0332333332222110", "0323333333222110", "0323113331122110", "0323333332222110", "0323333232222110",
              "0223333222221110", "0223331122221110", "0322333322211110", "0321033221101110", "0321000000001110", "0321100000011100", ".00000000000000."]

def altar(s, frame):
    """White marble with a gold front, and the fire on it."""
    m = (X >= 56) & (X <= 103) & (Y >= 72); wide = m & (X > 56) & (X < 103); s.put(m, 0)
    s.put(wide & (Y >= 73) & (Y <= 74), np.where(Y == 73, 3, 2)); s.put(wide & (Y >= 80), np.where(Y == 80, 3, np.where(Y >= 86, 1, 2)), True)
    p = (X - 56) % 8; s.put(m & (Y >= 82) & (Y <= 85) & (X > 57) & (X < 102), np.where(p < 1, 0, np.where(p == 3, 3, np.where((p > 1) & (p < 6) & (Y > 82), 2, 1))), True)
    s.put(m & (Y >= 74) & (Y < 80) & (X >= 62) & (X <= 97), 0)
    for x in range(64, 96):
        w = 1 - abs(x - ANGEL_X) / 17; h = int((5 + 4 * np.sin(x * .9 + frame * 1.57) + 3 * np.sin(x * .37 - frame * 1.57)) * (.35 + .65 * w)) + (x * 7 + frame * 3) % 3
        for k in range(max(0, min(h, 8))): s.a[79 - k, x] = 13 if k < h * .45 and w > .2 else 12 if k < h * .75 else 11

def angel(frame):
    s = Scene(); x = ANGEL_X
    wall = Y < 64; niche = ((X - x) / 70) ** 2 + ((Y - 66) / 62) ** 2 < 1; stones = ((X - x) / 74) ** 2 + ((Y - 66) / 66) ** 2 < 1
    s.put(stones & wall, np.where(np.degrees(np.arctan2(66 - Y, X - x)) % 9 < 1.2, 0, np.where(X < x, 2, 1))); s.put(niche & wall, 0)
    s.put(stones & (np.abs(np.abs(X - x) - 15) < 1), 0)            # the keystones over its head are gold
    s.wing(((72, 38), (50, 14), (30, 24)), (100, 128, 165), (26, 33, 20), 15, 2.3, 2.7)
    s.put((X >= 56) & (Y >= 64) & (Y < 72), 0)
    s.robe(x, 35, 72, 9, 19, 5)
    s.limb(x, 30, 3.4, x, 38, 3.6); s.limb(72, 37.5, 2.6, x, 37, 2.4)
    s.limb(70, 38, 3, 61, 47, 2.3); s.limb(61, 47, 2.2, 58.5, 57, 1.5); s.limb(58.5, 58, 1.5, 60, 61, 1.1)
    s.a[:, 80:] = s.a[:, 79::-1]
    d = np.hypot(X - x, Y - 22); ray = np.degrees(np.arctan2(Y - 22, X - x)); by_head = (X >= 64) & (X < 96) & (Y >= 2) & (Y < 24)
    s.put(by_head & (d < 17.6), 0); s.put(by_head & (d > 10.4) & (d < 13.4), np.where(d > 11.5, 3, 2), True)
    s.put(by_head & (d > 14.4) & (d < 17.4 + frame % 2) & (np.mod(ray + 7.5, 15) < 6), 3 if frame % 2 else 2, True)
    for j, row in enumerate(ANGEL_FACE):
        for i, dot in enumerate(row):
            if dot != '.': s.a[16 + j, 72 + i] = int(dot)
    altar(s, frame); s.a[(Y >= 64) & ((X < 56) | (X > 103))] = -1
    return s.a

def holy_flame():
    """The marble, and in four moments the 8x8 tiles that take the fire's palette, which are whole or clear."""
    moments = [angel(i) for i in range(4)]; tiles = [(y, x) for y in range(0, 88, 8) for x in range(0, 160, 8)]
    cut = lambda a, y, x: a[y:y + 8, x:x + 8]
    moves = lambda t: any((cut(a, *t) != cut(moments[0], *t)).any() for a in moments)
    gold = [t for t in tiles if moves(t) or (cut(moments[0], *t) > 10).sum() > ((cut(moments[0], *t) > 0) & (cut(moments[0], *t) < 10)).sum()]
    letters = lambda a: [['.' if v < 0 else str(v % 10) for v in row] for row in a]
    fires = []
    for a in moments:
        fire = np.full(a.shape, -1)
        for t in gold: cut(fire, *t)[:] = np.maximum(cut(a, *t), 0)
        fires.append(fire)
    marble = moments[0].copy()
    for t in gold: cut(marble, *t)[:] = -1
    return letters(marble), [letters(f) for f in fires]
pictures['angel'], moments = holy_flame()
for i in range(4): pictures['holy_fire%d' % i] = moments[i]

# the throne room of the ending
def lion():
    """A lion's head in a frame, for the throne room: the left half of its face, and a mane of locks all around."""
    face = ["........", "022330..", "021122000", "021022233", ".00222333", "..0222333", "..0002233", "..0300223", "..0230023", "..0222023", "..0122233", "...012233",
            "...012333", "...023000", "...022300", "..0233330", "..0233230", "..0123330", "...003000", "...003000", "...001000", "....01222", "....01112", ".....0000"]
    out = blank(32, 32)
    for y, x in np.ndindex(32, 32):
        e = min(x, y, 31 - x, 31 - y); out[y][x] = '0' if e != 1 else '3' if x + y < 31 else '1'
        dx, dy = abs(x - 15.5), y - 14.6; d = np.hypot(dx, dy * .95); lock = np.cos(np.arctan2(dx, -dy) * 11 + .35 * np.sin(d * .8))
        if e < 3 or d > 13 + 1.1 * lock: continue
        v = (1 if lock < .3 else 2) if d < 9 else 3 if lock > .3 else 2 if lock > -.55 else 0 if lock < -.8 and d > 11 else 1
        if x > 15 and (y > 6 or v == 3) or x < 16 and y > 21: v = max(v - 1, min(v, 1))
        out[y][x] = str(v)
    for y, row in enumerate(face):
        for x, v in enumerate(row):
            if v == '.': continue
            out[y + 4][x + 7] = v; out[y + 4][24 - x] = '2' if v == '3' and y < 18 and x < 7 else v
    return out
pictures['lion'] = lion()
out = blank(64, 96)                                        # curtains, drawn aside from the throne
for y, x in np.ndindex(96, 64):
    dx = abs(x - 31.5); top = 9 + 14 * (dx / 17) ** 1.6 if dx < 17 else 24 + (dx - 17) ** 1.5 * .6 if dx < 25 else 99
    if y > top: out[y][x] = '0'; continue
    fold = (dx * 1.15 + max(0, 30 - y) * (.35 if dx > 5 else 0) + np.sin(y / 9) * 1.2) % 8
    v = 3 if fold < 1 else 2 if fold < 4 else 1 if fold < 6.6 else 0
    if y > top - 1.5 or dx < 25.5 and y > 34: v = 0
    elif y > top - 4 or 25 <= dx < 27 and y > 32: v = 3 if (x + y) % 3 else 1
    if y < 3: v = max(v - 1, 0)
    if 58 <= y <= 61 and dx > 25: v = 0 if y == 61 else 3 if y == 58 else 2   # tied back
    out[y][x] = str(v)
pictures['curtain'] = out
pictures['curtain_rod'] = ["0" * 64, "3" * 64, ("3222" * 16), ("2322" * 16), "1" * 64, "0" * 64, ("0110" * 16), "0" * 64]
def mirrored(rows): return [row + row[::-1] for row in rows]
pictures['throne'] = mirrored(["......00........", ".....0330.......", ".....0320......0", "......020....003", ".....03320.00332", ".....0322003221.", ".....03222222100", ".....03211111000"]
    + [".....0321......."] * 21 + ["..0000321.......", ".033330321......"[:16], ".032222021......"] + [".032111021......", ".000000021......"] + [".00320.021......"] * 3 + [".00320.021......", ".00320.021......", ".00320.021......"]
    + ["..0333333333333"+"3", "..0322222222222"+"2", "..0321212121212"+"1", "..0111111111111"+"1", "..0000000000000"+"0", "..03210000000000", "..03210000000000", ".033221000000000"])
out = blank(16, 32)                                        # its cushions
for y, x in np.ndindex(32, 16):
    e = min(x, 15 - x)
    if y < 24: v = 0 if e == 0 else 3 if e == 1 or y < 2 else 0 if y % 8 == 5 and x in (4, 11) else 1 if (x + y) % 8 == 1 or (x - y) % 8 == 6 else 2
    else: v = 0 if y == 24 else 3 if y < 27 else 2 if y < 30 else 1
    out[y][x] = str(v)
pictures['cushion'] = out
pictures['table'] = ["." * 64] * 8 + [".......0333333210.......0......."[:0] + ("....003222100..." + "." * 16) * 2] * 1 + [("....000000000..." + "." * 16) * 2, "0" * 64, "3" * 64, "2322222232222222" * 4, "1" * 64, "0" * 64, "1010" * 16] \
    + [(".....0321110...." + "." * 16) * 2] * 13 + [("....032221100..." + "." * 16) * 2, ("...0322222110..." + "." * 16) * 2, ("...0000000000..." + "." * 16) * 2]
pictures['bottle'] = [".......00.......", ".......020......", "......0310......", ".....032210.....", "....03322210....", "...0333222210...", "...0332222110...", "....00000000...."]
pictures['orb'] = ["................", ".....000000.....", "...0033332200...", "..033333222210..", "..033322222210..", ".03332222222110.", ".03322222221110.", ".03222222221110.", ".02222222211110.", ".02222222111120.", "..022221111120..", "..021111111220..", "...0011122200...", ".....000000.....", "................", "................"]

def main():
    rows = lambda p: [''.join(str(c) for c in row) for row in p]
    c = open(os.path.join(HERE, '../../src/game/scenery_art.c'), 'w', newline='\n'); h = open(os.path.join(HERE, '../../src/game/scenery_art.h'), 'w', newline='\n')
    c.write('/* Made by tools/art/scenery.py; change that instead. */\n#include "scenery_art.h"\n')
    h.write('/* Made by tools/art/scenery.py, which says what the letters mean. */\n#pragma once\n\n#include <stdint.h>\n\ntypedef struct { uint8_t w, h; const char *dots; } Picture;\n\n')
    done = set()
    for name, p in pictures.items():
        base = name.rstrip('0123456789'); frames = [pictures[base + str(i)] for i in range(4)] if base != name else [p]
        if base in done: continue
        done.add(base); text = []
        for f in frames:
            f = rows(f); assert len({len(q) for q in f}) == 1, name
            text.append('{ %d, %d,\n%s }' % (len(f[0]), len(f), '\n'.join('    "%s"' % q for q in f)))
        size = '[4]' if base != name else ''; body = '{ ' + ', '.join(text) + ' }' if size else text[0]
        c.write('\nconst Picture %s_art%s = %s;\n' % (base, size, body)); h.write('extern const Picture %s_art%s;\n' % (base, size))

if __name__ == '__main__': main()
