"""The statue behind the Holy Flame: a guardian angel of white marble with a sword, in a niche.
It is modeled as a relief, with a height for every dot, and lit from the upper left; the head
and the hair are drawn by hand below. scenery.py adds the altar and writes the pictures: the
four shades of the NES, and the 16-bit graphics' own, which has far more. Needs numpy."""
import numpy as np

W, H = 160, 88
MIDDLE = 79.5
FINE = 4                                                   # dots of the relief to one of the game, each way
NICHE, MARBLE, GOLD, ARCH = range(4)                       # what a dot is made of
BACK = -24                                                 # how deep the niche is
yy, xx = np.mgrid[0:H * FINE, 0:W * FINE]; X = (xx + .5) / FINE - .5; Y = (yy + .5) / FINE - .5
def unit(v): return v / np.sqrt((v * v).sum(0))
SUN = unit(np.array([-.50, -.62, .60]))

class Relief:
    def __init__(s):
        s.z = np.full(X.shape, -60.); s.normal = np.zeros((3,) + X.shape); s.normal[2] = 1
        s.part = np.zeros(X.shape, int); s.matter = np.zeros(X.shape, int); s.feathers = np.zeros(X.shape, bool); s.parts = 0
    def add(s, z, where, matter=MARBLE, same=False, feather=False):
        """What is nearer than all before it. Same: no line between it and the part before."""
        if not same: s.parts += 1
        gy, gx = np.gradient(z, 1 / FINE); n = unit(np.stack([-gx, -gy, np.ones_like(z)])); m = where & (z > s.z)
        s.z[m] = z[m]; s.normal[:, m] = n[:, m]; s.part[m] = s.parts; s.matter[m] = matter; s.feathers[m] = feather
    def ball(s, x, y, z, rx, ry, rz, **k):
        q = ((X - x) / rx) ** 2 + ((Y - y) / ry) ** 2; s.add(z + rz * np.sqrt(np.maximum(1 - q, 0)), q < 1, **k)
    def limb(s, a, b, **k):
        """From one point to another, each with x, y, z and its thickness there."""
        (x0, y0, z0, r0), (x1, y1, z1, r1) = a, b; dx, dy = x1 - x0, y1 - y0; t = np.clip(((X - x0) * dx + (Y - y0) * dy) / (dx * dx + dy * dy), 0, 1)
        r = r0 + t * (r1 - r0); d = np.hypot(X - x0 - t * dx, Y - y0 - t * dy); s.add(z0 + t * (z1 - z0) + np.sqrt(np.maximum(r * r - d * d, 0)), d < r, **k)
    def feather(s, x, y, z, way, length, wide):
        """With a round tip and a quill; its way is in degrees, 90 is down."""
        c, q = np.cos(np.radians(way)), np.sin(np.radians(way)); t = ((X - x) * c + (Y - y) * q) / length; v = -(X - x) * q + (Y - y) * c
        half = wide / 2 * np.where(t < .72, 1, np.sqrt(np.maximum(1 - ((t - .72) / .28) ** 2, 0))) * np.clip(.75 + t, 0, 1)
        s.add(z - t + 1.9 * (1 - (v / (wide / 2)) ** 2) - .45 * np.exp(-(v / .35) ** 2) * (t < .9), (t > -.02) & (t < 1) & (np.abs(v) < half), feather=True)
    def wings(s, arm, ways, lengths, count, wide, thick):
        """Feathers along an arm, a curve of three points, in rows of which the shorter ones lie in front; then the arm."""
        at = lambda t: [(1 - t) ** 2 * p + 2 * t * (1 - t) * q + t * t * u for p, q, u in zip(*arm)]
        fifths = [0, .25, .5, .75, 1]
        for side in 1, -1:
            place = (lambda x: x) if side > 0 else (lambda x: 2 * MIDDLE - x)
            for row, (share, width) in enumerate([(1, 1), (.58, 1.15 * .92), (.30, 1.1 * .92)]):
                n = int(count * (1 + .1 * row)) if row else count
                for k in range(n + 1):
                    x, y = at(k / n); way = np.interp(k / n, fifths, ways); length = np.interp(k / n, fifths, lengths) * share
                    s.feather(place(x), y, -14 + row * 2.2 + k / n * 3, way if side > 0 else 180 - way, length, wide * width)
            points = [at(t) for t in np.linspace(0, 1, 15)]
            for i, ((x0, y0), (x1, y1)) in enumerate(zip(points, points[1:])):
                s.limb((place(x0), y0, -6, thick * (1 - .5 * i / 14)), (place(x1), y1, -6, thick * (1 - .5 * (i + 1) / 14)), same=i > 0)

def niche(s):
    """A pointed arch of cut stones, and ribs on the wall in it. Returns where a dot lies in the niche and in the arch, 1 at their edge, and its angle."""
    pointed = lambda r, half: np.maximum(np.hypot(X - (MIDDLE - half + r), Y - 64), np.hypot(X - (MIDDLE + half - r), Y - 64)) / r
    inner, outer = pointed(92, 70), pointed(99, 77); angle = np.degrees(np.arctan2(66 - Y, X - MIDDLE))
    s.add(BACK - 5 * np.sqrt(np.maximum(1 - inner * inner, 0)) + 2.6 * np.abs(np.sin(np.radians(angle * 15))) * np.clip(inner * 1.3 - .15, 0, 1), (inner < 1) & (Y < 64), matter=NICHE)
    joint = np.abs(np.mod(angle, 9) - 4.5) > 3.9
    s.add(BACK + 4 + np.minimum(np.minimum((inner - 1) * 70, (1 - outer) * 77), 1.2) * 1.2 - 3 * joint, (outer < 1) & (inner >= 1) & (Y < 64), matter=ARCH)
    return inner, outer, angle

def statue():
    s = Relief(); shell = niche(s); x = MIDDLE; d = np.abs(X - x)
    s.wings(((68, 39), (53, 1), (35, 12)), (92, 94, 97, 102, 108), (18, 32, 46, 54, 48), 10, 5.9, 3.2)
    r = np.hypot(X - x, Y - 24) - 12.3; s.add(-9 + 1.2 * np.sqrt(np.maximum(1 - (r / 1.6) ** 2, 0)), (np.abs(r) < 1.5) & (Y < 30.5), matter=GOLD)   # the halo
    down = np.clip((Y - 49) / 26, 0, 1); u = (X - x) / np.interp(down, np.linspace(0, 1, 8), [7, 8, 10, 12.5, 15, 17.5, 19.5, 21])                   # the robe, and its folds
    fold = np.abs(np.sin(np.pi * (u * 3.6 + .3 * np.sin(Y / 7 + u * 2.4) + .12 * np.sin(u * 9 + 1)))) ** .8
    s.add(-4 + 8 * np.sqrt(np.maximum(1 - u * u, 0)) + 2.4 * fold * (.35 + .65 * down), (Y >= 49) & (Y <= 75) & (np.abs(u) < 1))
    u = (X - x) / (11 - 4.2 * np.clip((Y - 36) / 13, 0, 1))                                                                                         # the breastplate
    s.add(-3 + 9 * np.sqrt(np.maximum(1 - u * u, 0)) + 1.5 * np.exp(-((d - 4) / 2.8) ** 2 - ((Y - 41) / 3.2) ** 2) - 1.1 * np.exp(-(d / .6) ** 2) - .9 * (np.abs(Y - 46) < .5),
          (Y > 36 + np.abs(u) ** 3 * 3) & (Y < 49) & (np.abs(u) < 1))
    for k in range(-3, 4):                                                                                                                          # the strips below it
        e = np.abs(X - x - k * 3.1); s.add(4 - .3 * abs(k) + 1.2 * np.sqrt(np.maximum(1 - (e / 1.6) ** 2, 0)), (e < 1.5) & (Y >= 48.5) & (Y < 56 - abs(k) * .5))
    for side in -1, 1:
        at = lambda px, y, z, thick: (x + side * px, y, z, thick)
        s.limb(at(10, 41, 1, 2.7), at(13.5, 49, 4, 2.5)); s.limb(at(13.5, 49, 4, 2.5), at(3.5, 46.5, 10, 1.9)); s.ball(x + side * 10.5, 39, 2, 4.4, 3.9, 4)
    s.add(10 + (1.6 - d) * 1.2, (d < 2.6 * np.clip((74 - Y) / 3, 0, 1)) & (Y > 50) & (Y < 74))                                                       # the sword
    s.limb((x - 8, 49.6, 11, 1.3), (x + 8, 49.6, 11, 1.3), matter=GOLD); s.limb((x, 42, 11, 1.2), (x, 49, 11, 1.2), matter=GOLD); s.ball(x, 40.6, 11, 2, 2, 2, matter=GOLD)
    for y in 44.3, 46.9: s.ball(x, y, 12, 3.1, 1.7, 2.2)                                                                                            # the hands on it
    s.ball(x, 27, 0, 6.3, 7, 6); s.limb((x, 31, -2, 2.4), (x, 37, -2, 2.8))                                                                          # under the drawn head
    return s, shell

# The head and the hair from HEAD_AT: in the shades of the NES, and from 0 to 9 for the 16-bit graphics.
HEAD_AT = 71, 19
HEAD = """......000000......
....0033212200....
...033322122220...
..03332211222210..
..03221133112210..
.0332113333212210.
.0321333333320210.
.0321321331220210.
.0331310330120210.
.0323133332320210.
.0323133312201210.
.0332133333201220.
.0332133112012220.
.0332123321012220.
.0332110110122120.
.0323210221012210.
.0323210321022120.
0332210....0122120
0332100....0122210
0323210....0122210
.032320....022120.
.033210....022120.
..03320....02210..
..03210....02210..
...0320....0210...
...0010....0100...""".split()
RICH_HEAD = """......011110......
....0157546310....
...047664256430...
..05746322356420..
..06453267223530..
.0645228998624630.
.0635489998842530.
.0645755885562630.
.0636741881462540.
.0635689885861530.
.0645689974760630.
.0465378866641350.
.0465267237502450.
.0746526765246470.
.0647325552356460.
.0647236754265460.
.0574247764246350.
0574640....0463540
0674630....0363540
0674750....0536450
.067460....053640.
.057460....046350.
..06640....03540..
..04750....02540..
...0640....0450...
...0030....0200...""".split()

def soften(a, r):
    k = np.exp(-np.linspace(-2, 2, 2 * r + 1) ** 2); k /= k.sum()
    for axis in 0, 1:
        p = np.pad(a, [(r, r) if i == axis else (0, 0) for i in range(2)], mode='edge'); a = np.apply_along_axis(lambda q: np.convolve(q, k, 'valid'), axis, p)
    return a
def small(a): return a.reshape(H, FINE, W, FINE).mean((1, 3))
def pick(a): return a[FINE // 2::FINE, FINE // 2::FINE]

def light(s):
    """How bright each dot is by the sun, with shadows, and by the fire on the altar."""
    flat = np.hypot(SUN[0], SUN[1]); lit = np.ones(X.shape)
    for d in np.arange(1, 15) * .8:
        ox, oy = int(round(SUN[0] / flat * d * FINE)), int(round(SUN[1] / flat * d * FINE))
        lit = np.minimum(lit, 1 - np.clip((np.roll(s.z, (-oy, -ox), (0, 1)) - s.z - d * SUN[2] / flat) / 1.5, 0, 1) * .75)
    z = np.maximum(s.z, -22); open_ = np.clip(1 - np.maximum(soften(z, 10) - z, 0) * .13, .25, 1)
    f = np.stack([MIDDLE - X, 76 - Y, 14 - s.z]); far = np.sqrt((f * f).sum(0))
    fire = .5 * open_ * np.maximum((s.normal * f / far).sum(0) + .15, 0) * np.clip(1 - far / 57.5, 0, 1) ** 1.1
    return small(open_ * (.20 + .95 * np.maximum((s.normal * SUN[:, None, None]).sum(0), 0) * lit)), small(fire)

def edges(s):
    """Lines: behind the edge of something nearer, and between two feathers."""
    z, part, feathers = pick(s.z), pick(s.part), pick(s.feathers); out = np.zeros(z.shape, bool)
    for way in (0, 1), (1, 0), (0, -1), (-1, 0): out |= (np.roll(part, way, (0, 1)) != part) & (np.roll(z, way, (0, 1)) - z > 1.6)
    gaps = np.zeros(z.shape, bool)
    for way in (0, 1), (1, 0): gaps |= feathers & np.roll(feathers, way, (0, 1)) & (np.roll(part, way, (0, 1)) != part)
    return out, gaps

def large(m, least):
    """Only the patches of at least so many dots."""
    out = m.copy(); seen = np.zeros(m.shape, bool)
    for start in zip(*np.nonzero(m)):
        if seen[start]: continue
        seen[start] = True; patch = [start]
        for y, x in patch:
            for n in (y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1):
                if 0 <= n[0] < H and 0 <= n[1] < W and m[n] and not seen[n]: seen[n] = True; patch.append(n)
        if len(patch) < least:
            for p in patch: out[p] = False
    return out

ramp = lambda text: np.array([[int(c[i:i + 2], 16) for i in (0, 2, 4)] for c in text.split()], float)
RAMPS = {MARBLE: ramp('14142c 444870 646c98 949cc0 c0c4d8 e4e4e8 fffcf0'), GOLD: ramp('301018 68281c a85420 d88c28 f4bc40 fce480 fffcdc'), NICHE: ramp('0c0a1c 1a1836 2c2c50 424668 5c6484 7c84a0')}
def color(matter, level):
    r = RAMPS[matter]; v = np.clip(level, 0, 1) * (len(r) - 1); i = np.minimum(v.astype(int), len(r) - 2); f = (v - i)[..., None]; return r[i] * (1 - f) + r[i + 1] * f

def guardian():
    """Shades from 0 to 3, or -1 where the wall shows; which 8x8 tiles are gold; and the 16-bit picture as red, green and blue."""
    s, (inner, outer, angle) = statue(); inner, outer, angle = pick(inner), pick(outer), pick(angle)
    sun, fire = light(s); matter, line, gap = pick(s.matter), *edges(s); y, x = np.mgrid[0:H, 0:W]
    v = sun + fire * .2; shade = np.where(pick(s.feathers), np.digitize(v, [.24, .52, .80]), np.digitize(v, [.27, .58, .87]))
    shade = np.where(matter == GOLD, np.maximum(np.digitize(v, [.1, .35, .62]), 1), shade)
    near = matter != NICHE; near = np.any([np.roll(near, (dy, dx), (0, 1)) for dy in range(-2, 3) for dx in range(-2, 3)], 0)
    ribs = large((matter == NICHE) & (np.abs(np.mod(angle, 12) - 6) < 1.9) & (inner > .42) & (inner < .93) & ~near & (angle > 9) & (angle < 171), 24)
    shade = np.where(matter == NICHE, ribs, shade)
    stones = np.where(np.abs(np.mod(angle, 9) - 4.5) > 3.9, 0, np.where((inner - 1) * 70 < 1.3, 1, np.where(((1 - outer) * 77 < 1.5) & (angle > 75), 3, 2)))
    shade = np.where(matter == ARCH, stones, shade); shade[line | gap] = 0
    rich = color(MARBLE, (sun - .06) * .98) + fire[..., None] * (150, 62, -30)
    rich = np.where((matter == NICHE)[..., None], color(NICHE, sun * .85 - .1) + fire[..., None] * (95, 42, 8), rich)
    rich = np.where((matter == GOLD)[..., None], color(GOLD, sun * .95 + .12), rich)
    rich = np.where((matter == ARCH)[..., None], color(MARBLE, sun * .62 - .03), rich); rich[line] = rich[line] * .22 + (10, 8, 22)
    for j, rows in enumerate(zip(HEAD, RICH_HEAD)):
        for i, (dot, level) in enumerate(zip(*rows)):
            at = HEAD_AT[1] + j, HEAD_AT[0] + i
            if dot != '.': shade[at] = int(dot)
            if level != '.': rich[at] = color(MARBLE, np.array(int(level) / 9)) * (1, .985, .965) if level != '0' else (16, 13, 34)
    clear = pick(s.z) < -50; beside = (x < 56) | (x > 103); dark = (y >= 64) & ~beside & clear
    shade[dark] = 0; rich[dark] = (14, 12, 32); clear = clear & ~dark | (y >= 64) & beside
    # only the halo is gold on the NES, as a tile has one palette; the hilt is marble there
    halo = (matter == GOLD) & (shade > 0) & (y < 24); gold = halo.reshape(H // 8, 8, W // 8, 8).any((1, 3)); gold[:, :8] = gold[:, 12:] = False; gold[2, 9:11] = False
    whole = np.kron(gold, np.ones((8, 8), int)) > 0
    shade[whole & (matter == NICHE) | ~whole & (matter == GOLD) & (y < 40)] = 0
    return np.where(clear, -1, shade), gold, np.where(clear[..., None], -1, np.clip(rich, 0, 252))
