"""Draws the world map and writes it as src/game/worldmap_art.c.

    python tools/art/worldmap.py [preview.png]

The picture keeps to what the NES can show: one bank of 256 background tiles, font
included, and four palettes of three colors over a shared black, chosen for each
16x16 block. The castle's floors, doors and dungeon entrances are read from the
game's own tables in map.c and ways.c. Each dungeon is a patch of tiles over the
picture, so the game can show any of them or none. The preview needs Pillow; the
C files do not.
"""
import math
import os
import re
import sys

W, H = 256, 240
STONE, ROOF, CASTLE, GOLD = range(4)
PALETTES = [
    [0x0F, 0x01, 0x00, 0x10],
    [0x0F, 0x06, 0x16, 0x27],
    [0x0F, 0x07, 0x17, 0x27],
    [0x0F, 0x17, 0x27, 0x30],
]

px = [[0] * W for _ in range(H)]
block = [[STONE] * 16 for _ in range(15)]


ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")


def source(name):
    with open(os.path.join(ROOT, "src/game", name)) as f:
        return f.read()


# room: (column, row, width, walls after screens), for the rooms on the castle's sheet
PLANS = {int(m[0], 16): (int(m[1]), int(m[2]), int(m[3]), int(m[4])) for m in
         re.findall(r"\[0x(\w\w)\] = \{ 0, (-?\d+), (-?\d+), (\d+), 1, (\d+) \}", source("map.c"))}
# room, screen, tile column, tile row, side, kind, when, exit, to room, to screen
WAYS = [m.split(", ") for m in re.findall(r"^    \{ (0x\w\w, .*?) \},", re.sub(r" +", " ", source("ways.c")).replace("\n ", "\n    "), re.M)]
WAYS = [[int(w[0], 16)] + [int(v) for v in w[1:4]] + w[4:7] + [int(v, 0) for v in w[7:]] for w in WAYS]
COURTYARD, HALL = 0x00, 0x26


def dot(x, y, c):
    if 0 <= x < W and 0 <= y < H:
        px[y][x] = c


def box(x, y, w, h, c):
    for j in range(y, y + h):
        for i in range(x, x + w):
            dot(i, j, c)


def paint(x, y, w, h, palette):
    assert not (x | y | w | h) & 15
    for j in range(y // 16, (y + h) // 16):
        for i in range(x // 16, (x + w) // 16):
            block[j][i] = palette


def stamp(x, y, art):
    """Text art: digits are colors, '.' leaves the picture alone."""
    for j, row in enumerate(art):
        for i, c in enumerate(row):
            if c != '.':
                dot(x + i, y + j, int(c))


# ---- sky, moon and far mountains ----

def sky():
    for x, y in [(60, 12), (92, 6), (134, 4), (204, 10), (236, 20), (244, 52), (6, 60), (180, 4), (12, 84)]:
        dot(x, y, 3)
    for y in range(80, 128):
        for x in range(W):
            shade = (y - 80) // 8
            on = [x % 8 == 0 and y % 8 == 4 or x % 8 == 4 and y % 8 == 0, x % 4 == 0 and y % 4 == 0 or x % 4 == 2 and y % 4 == 2,
                  (x + y) % 2 == 0, (x + y) % 2 == 0 or y % 2 == 0, True, True][shade]
            if on:
                px[y][x] = 1
    # Black peaks against the glow, snow on the side the moon lights.
    for x in range(W):
        top = min(96 + abs(x - 4) * 3 // 4, 104 + abs(x - 48), 98 + abs(x - 112), 104 + abs(x - 176), 92 + abs(x - 250) * 3 // 4)
        for y in range(top, 128):
            px[y][x] = 0
        peak = min((4, 48, 112, 176, 250), key=lambda p: abs(x - p))
        if x <= peak:
            dot(x, top, 3 if abs(x - peak) < 9 else 2)
            if abs(x - peak) < 7:
                dot(x, top + 1, 2)


def moon(cx, cy, r):
    for y in range(cy - r, cy + r):
        for x in range(cx - r, cx + r):
            d = math.hypot(x + .5 - cx, y + .5 - cy)
            if d < r:
                px[y][x] = 3 if math.hypot(x + .5 - cx + 3, y + .5 - cy + 3) < r - 1.5 else 2
    for x, y, w, h in [(-5, -4, 4, 3), (1, 2, 3, 2), (-3, 4, 2, 2), (3, -5, 2, 2)]:
        box(cx + x, cy + y, w, h, 2)


# ---- the seven towers ----

BASE = 128
# Height of the roof's tip and whether the tower stands in front.
TOWERS = [(48, True), (32, False), (48, True), (32, False), (48, True), (32, False), (48, True)]

BELL = [
    "..33..",
    ".3332.",
    ".3332.",
    "333322",
    "..1...",
]


def tower(number):
    top, front = TOWERS[number]
    cx = 32 + number * 32
    paint(cx - 16, top, 32, 32, ROOF)
    # The spire, lit from the left.
    for y in range(18):
        half = 1 + y * 13 // 18
        for x in range(-half, half):
            edge = (x + half) / (2 * half)
            c = 3 if edge < .16 and y > 3 else 2 if edge < .58 else 1
            if y % 4 == 3 and c == 2 and (x + y // 4 * 2) % 4 == 0:
                c = 1
            dot(cx + x, top + y, c)
    box(cx - 14, top + 18, 28, 1, 3)
    box(cx - 14, top + 19, 28, 1, 1)
    # The belfry and its bell.
    box(cx - 10, top + 20, 20, 12, 1)
    box(cx - 10, top + 20, 2, 12, 2)
    box(cx - 6, top + 22, 12, 10, 0)
    box(cx - 5, top + 21, 10, 1, 0)
    stamp(cx - 3, top + 23, BELL)
    box(cx - 6, top + 30, 12, 1, 2)
    # The body.
    half = 11 if front else 9
    y0 = top + 32
    box(cx - half - 2, y0, half * 2 + 4, 2, 3)
    box(cx - half - 2, y0 + 2, half * 2 + 4, 1, 2)
    box(cx - half - 1, y0 + 3, half * 2 + 2, 1, 1)
    for y in range(y0 + 4, BASE):
        for x in range(-half, half):
            edge = (x + half) / (2 * half)
            light, mid, dark = (3, 2, 1) if front else (2, 1, 1)
            c = light if edge < .28 else mid if edge < .75 else dark
            course = y // 4
            if y % 4 == 3 and edge < .75:
                c = mid if c == light else 1 if front else 0
            elif (x + (course % 2) * 4) % 8 == 0 and edge < .75:
                c = mid if c == light else 1 if front else 0
            if x == half - 1 or (not front and edge > .75 and (x + y) % 2):
                c = 0
            dot(cx + x, y, c)
    for y in range(y0 + 10, BASE - 14, 16):
        box(cx - 1, y, 3, 6, 0)
        dot(cx - 1, y, 2)
        dot(cx + 1, y, 2)
        box(cx - 2, y + 6, 5, 1, 3)
    # The way in from the courtyard.
    box(cx - 4, BASE - 10, 8, 10, 3 if front else 2)
    box(cx - 3, BASE - 9, 6, 9, 0)
    dot(cx - 3, BASE - 9, 2)
    dot(cx + 2, BASE - 9, 2)


# ---- courtyard wall, castle and rock ----

EARTH = [
    "1111011111111011",
    "1221011122110111",
    "2111101111111011",
    "1111110011111101",
    "0111111101111110",
    "1000111110001111",
    "1111001111110000",
    "1112110111221111",
    "1121111012111111",
    "1111111011111110",
    "0011110111111101",
    "1100001111110011",
    "1111110111001111",
    "1221110100111221",
    "2111110111112111",
    "1111101111111110",
]

CASTLE_X = 80  # the castle's first column; a screen is 16 dots wide, a floor 8 high


def screen_x(room, screen):
    if room == COURTYARD:
        return 48 if screen == 1 else 32 + 32 * max(screen - 1, 0)
    return CASTLE_X + 16 * (PLANS[room][0] + screen) + 8


def floor_y(room):
    """The top of a room; the courtyard's is its wall."""
    return BASE if room == COURTYARD else 208 - 8 * PLANS[room][1]


def storey(room):
    col, row, width, walls = PLANS[room]
    x0, x1, y, high = CASTLE_X + 16 * col, CASTLE_X + 16 * (col + width), floor_y(room), 16 if room == HALL else 8
    for x in range(x0, x1):
        for j in range(high):
            brick = j % 4 == 0 and x % 8 or j % 4 != 0 and x % 8 == (0 if j < 4 or 8 < j < 12 else 4)
            px[y + j][x] = 3 if j == 0 else 1 if j == 1 or brick else 2
    doors = [w for w in WAYS if w[0] == room and w[4] == "SIDE_UP" and w[6] == "WHEN_ALWAYS"]
    for screen in range(width):
        x = x0 + screen * 16
        door = [w for w in doors if w[1] == screen]
        if door:  # a lit doorway where the stairs go up
            at = x + min(max(door[0][2] // 2, 3), 9)
            box(at - 1, y + high - 7, 6, 7, 3)
            box(at, y + high - 6, 4, 6, 0)
        else:
            for at in (x + 4, x + 10):
                box(at, y + high - 6, 2, 4, 0)
                box(at, y + high - 2, 2, 1, 3)
    for wall in range(width + 1):  # piers only where a wall really stops him
        if wall in (0, width) or walls >> (wall - 1) & 1:
            left, right = max(x0 + wall * 16 - 1, x0), min(x0 + wall * 16 + 1, x1)
            box(left, y, right - left, high, 3)
            box(right if wall < width else left - 1, y + 1, 1, high - 1, 0)


def castle():
    # The courtyard's wall runs the whole width.
    paint(0, 128, 256, 112, CASTLE)
    for x in range(W):
        px[128][x] = 3 if x % 8 < 5 else 0
        for y in range(129, 131):
            px[y][x] = 2 if x % 8 < 5 else 0
        px[131][x] = 3
        for y in range(132, 136):
            px[y][x] = 1 if y == 135 or (x + y // 4 * 4) % 8 == 0 else 2
        for y in range(136, 144):  # arches that carry it
            d = abs(x % 16 - 7.5)
            px[y][x] = 0 if d < 6 and y - 137 > (d * d) / 7 else 1 if d < 7 else 2
        for y in range(144, 240):
            px[y][x] = int(EARTH[y % 16][x % 16])
    for room, (col, row, width, _) in PLANS.items():
        if room != COURTYARD:
            y = floor_y(room) & ~15
            paint(CASTLE_X + 16 * col, y, 16 * width, 16, STONE)
            storey(room)
    # The lower wing's roof.
    for x in range(80, 112):
        for y in range(168, 176):
            px[y][x] = 0 if y < 172 or x % 8 >= 5 else 2 if y > 172 else 3
    # The great gate, shut until the bells are burned.
    gate = next(w for w in WAYS if w[6] == "WHEN_BELLS_BURNED")
    cx = screen_x(gate[0], gate[1])
    for y in range(209, 224):
        for x in range(cx - 8, cx + 8):
            d = math.hypot(x + .5 - cx, max(0, 217 - y))
            if d < 8:
                px[y][x] = 3 if d >= 6.5 else 1 if (x - cx) % 3 == 1 or y % 4 == 0 else 0


# ---- the dungeons ----

# The upper left corner of each cave, 24 by 16 dots. Each lies level with its
# entrance, except the last, whose way runs along the courtyard wall and down.
CAVES = [(184, 208), (32, 200), (216, 192), (168, 176), (48, 176), (8, 168), (48, 152), (192, 144), (8, 144), (224, 152)]

CAVE = [
    "......222222222.........",
    "...2222000000022222.....",
    "..220000000000000022222.",
    ".2200000000000000000002.",
    ".20000000000000000000022",
    "220000000000000000000002",
    "200000000000000000000002",
    "200000000000000000000002",
    "200000000000000000000002",
    "200000000000000000000002",
    "200000000000000000000022",
    "22000000000000000000002.",
    ".3300000000000000000033.",
    "..33330000000000033333..",
    ".....333333300333.......",
    "...........3333.........",
]


def tunnel(points):
    for color, grow in ((0, 1), (3, 0)):
        for (xa, ya), (xb, yb) in zip(points, points[1:]):
            x, y = min(xa, xb), min(ya, yb)
            box(x - grow, y - grow, abs(xa - xb) + 2 + grow * 2, abs(ya - yb) + 2 + grow * 2, color)


def dungeon(number):
    way = next(w for w in WAYS if w[5] == "WAY_DUNGEON" and w[8] == number)
    room, screen = way[0], way[1]
    x, y = screen_x(room, screen), floor_y(room) + (8 if room in (COURTYARD, HALL) else 0)
    cave_x, cave_y = CAVES[number]
    cave_side = cave_x + (2 if cave_x > x else 20)
    if room == COURTYARD:
        tunnel([(x, y + 3), (cave_x + 11, y + 3), (cave_x + 11, cave_y + 2)])
    else:
        assert cave_y <= y < cave_y + 16, "a cave must be level with its entrance"
        tunnel([(x, y + 3), (cave_side, y + 3)])
    stamp(cave_x, cave_y, CAVE)
    text = str(number + 1)
    for i, ch in enumerate(text):
        for gy, row in enumerate(glyph(ch)):
            for gx, c in enumerate(row):
                if c:
                    dot(cave_x + 12 - 4 * len(text) + 8 * i + gx, cave_y + 4 + gy, 3)
    # The hole he falls through.
    stamp(x - 4, y, [".333333.", "33000033", "30000003", "30000003", "30000003", "30000003", "33000033", ".333333."])


# ---- the panel with the name of the place ----

PANEL = (48, 207)  # room for 18 letters


def panel():
    paint(0, 0, 256, 32, GOLD)
    (x0, x1), y0, y1 = PANEL, 11, 28
    box(x0, y0, x1 - x0, y1 - y0, 0)
    for x in range(x0 + 2, x1 - 1):
        dot(x, y0, 3), dot(x, y0 + 1, 2), dot(x, y1 - 1, 2), dot(x, y1, 1)
    for y in range(y0 + 2, y1 - 1):
        dot(x0, y, 3), dot(x0 + 1, y, 2), dot(x1 - 1, y, 2), dot(x1, y, 1)
    for x in (x0 + 1, x1 - 3):
        for y in (y0 + 1, y1 - 3):
            box(x, y, 3, 3, 2)
            dot(x + 1, y + 1, 3)


FONT = {
    'A': "0110 1001 1001 1111 1001 1001 1001", 'B': "1110 1001 1001 1110 1001 1001 1110",
    'C': "0111 1000 1000 1000 1000 1000 0111", 'D': "1110 1001 1001 1001 1001 1001 1110",
    'E': "1111 1000 1000 1110 1000 1000 1111", 'F': "1111 1000 1000 1110 1000 1000 1000",
    'G': "0111 1000 1000 1011 1001 1001 0111", 'H': "1001 1001 1001 1111 1001 1001 1001",
    'I': "111 010 010 010 010 010 111", 'J': "0011 0001 0001 0001 0001 1001 0110",
    'K': "1001 1010 1100 1100 1010 1001 1001", 'L': "1000 1000 1000 1000 1000 1000 1111",
    'O': "0110 1001 1001 1001 1001 1001 0110", 'P': "1110 1001 1001 1110 1000 1000 1000",
    'Q': "0110 1001 1001 1001 1011 1001 0111", 'R': "1110 1001 1001 1110 1010 1001 1001",
    'S': "0111 1000 1000 0110 0001 0001 1110", 'T': "11111 00100 00100 00100 00100 00100 00100",
    'U': "1001 1001 1001 1001 1001 1001 0110", 'V': "10001 10001 10001 01010 01010 01010 00100",
    'X': "1001 1001 1001 0110 1001 1001 1001",
    'Y': "10001 10001 01010 00100 00100 00100 00100", 'Z': "1111 0001 0010 0010 0100 1000 1111",
    '0': "0110 1001 1011 1101 1001 1001 0110", '1': "010 110 010 010 010 010 111",
    '2': "0110 1001 0001 0010 0100 1000 1111", '3': "1110 0001 0001 0110 0001 0001 1110",
    '4': "1001 1001 1001 1111 0001 0001 0001", '5': "1111 1000 1110 0001 0001 1001 0110",
    '6': "0110 1000 1000 1110 1001 1001 0110", '7': "1111 0001 0010 0010 0100 0100 0100",
    '8': "0110 1001 1001 0110 1001 1001 0110", '9': "0110 1001 1001 0111 0001 0001 0110",
    "'": "01 01 10 00 00 00 00", '-': "0000 0000 0000 1111 0000 0000 0000", ' ': "0 0 0 0 0 0 0",
}
FONT_ORDER = " '-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"


# These three would fill up with strokes two dots wide, so they are drawn as they are.
EXACT = {
    'M': "1100011 1110111 1111111 1101011 1100011 1100011 1100011",
    'N': "1100011 1110011 1111011 1101111 1100111 1100011 1100011",
    'W': "1100011 1100011 1100011 1101011 1111111 1110111 1100011",
}


def glyph(ch):
    """Strokes two dots wide, white at the top and gold below."""
    t = [[0] * 8 for _ in range(8)]
    if ch in EXACT:
        return [[(3 if y < 4 else 2) * int(c) for c in row + "0"] for y, row in enumerate(EXACT[ch].split())] + [[0] * 8]
    for y, row in enumerate(FONT[ch].split()):
        x0 = (7 - len(row)) // 2
        for x, on in enumerate(row):
            if on == '1':
                t[y][x0 + x] = t[y][x0 + x + 1] = 3 if y < 4 else 2
    return t


# ---- output ----

def tiles_of():
    return [tuple(tuple(px[row * 8 + y][col * 8:col * 8 + 8]) for y in range(8)) for row in range(30) for col in range(32)]


class Bank:
    """The font first, then every different 8x8 tile in the order it is met."""

    def __init__(self):
        self.tiles = [tuple(map(tuple, glyph(ch))) for ch in FONT_ORDER]

    def number(self, tile):
        if tile not in self.tiles:
            self.tiles.append(tile)
        return self.tiles.index(tile)


def table(values, per_line, form):
    lines = [", ".join(form % v for v in values[i:i + per_line]) for i in range(0, len(values), per_line)]
    return "".join("    %s,\n" % line for line in lines)


def write(path, tiles, names, patches):
    chr_bytes = []
    for t in tiles:
        for plane in (0, 1):
            chr_bytes += [sum((t[y][x] >> plane & 1) << (7 - x) for x in range(8)) for y in range(8)]
    attributes = [block[r][c] for r in range(15) for c in range(16)]
    flat = [(d, cell, tile) for d, patch in enumerate(patches) for cell, tile in patch]
    with open(path, "w", newline="\n") as f:
        f.write('/* Made by tools/art/worldmap.py: change the drawing there, not here. */\n#include "worldmap_art.h"\n\n')
        f.write("const uint8_t worldmap_palette[16] = {\n%s};\n\n" % table(sum(PALETTES, []), 16, "0x%02X"))
        f.write("const uint8_t worldmap_block[15 * 16] = {\n%s};\n\n" % table(attributes, 16, "%d"))
        f.write("const uint8_t worldmap_name[30 * 32] = {\n%s};\n\n" % table(names, 32, "%d"))
        f.write("const uint8_t worldmap_cave[DUNGEON_COUNT][2] = {\n%s};\n\n" % table(CAVES, 5, "{ %d, %d }"))
        f.write("const uint8_t worldmap_tower_top[7] = { %s };\n\n" % ", ".join(str(top) for top, _ in TOWERS))
        f.write("const WorldmapPatch worldmap_patch[] = {\n%s};\n" % table(flat, 6, "{ %d, %d, %d }"))
        f.write("const int worldmap_patch_count = %d;\n\n" % len(flat))
        f.write("const uint8_t worldmap_tile[][16] = {\n%s};\n" % "".join(
            "    { %s },\n" % ", ".join("0x%02X" % b for b in chr_bytes[i:i + 16]) for i in range(0, len(chr_bytes), 16)))


def preview(path):
    from PIL import Image
    rgb = {0x0F: 0, 0x01: 0x001FB2, 0x00: 0x626262, 0x10: 0xABABAB, 0x06: 0x730B00, 0x16: 0xC72E00, 0x27: 0xFA9E00,
           0x07: 0x522800, 0x17: 0x9D5400, 0x30: 0xFFFFFF}
    im = Image.new("RGB", (W, H))
    for y in range(H):
        for x in range(W):
            v = rgb[PALETTES[block[y // 16][x // 16]][px[y][x]]]
            im.putpixel((x, y), (v >> 16, v >> 8 & 255, v & 255))
    im.resize((W * 4, H * 4), 0).save(path)


def main():
    sky()
    for n in sorted(range(7), key=lambda n: TOWERS[n][1]):  # the towers behind first
        tower(n)
    castle()
    panel()
    paint(0, 0, 48, 48, GOLD)
    moon(28, 26, 13)

    bank = Bank()
    bare = tiles_of()
    names = [bank.number(t) for t in bare]
    patches, taken, clean = [], set(), [row[:] for row in px]
    for d in range(len(CAVES)):
        for y in range(H):
            px[y][:] = clean[y]
        dungeon(d)
        changed = [cell for cell, (was, now) in enumerate(zip(bare, tiles_of())) if was != now]
        assert not taken & set(changed), "dungeon %d shares a tile with another" % (d + 1)
        taken |= set(changed)
        tiles = tiles_of()
        patches.append([(cell, bank.number(tiles[cell])) for cell in changed])
    print(len(bank.tiles), "tiles")
    if len(sys.argv) > 1:
        for y in range(H):
            px[y][:] = clean[y]
        for d in range(len(CAVES)):
            dungeon(d)
        preview(sys.argv[1])
    if len(bank.tiles) > 256:
        sys.exit("too many tiles for one bank")
    write(os.path.join(ROOT, "src/game/worldmap_art.c"), bank.tiles, names, patches)


main()
