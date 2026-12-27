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
    for x, y in [(60, 4), (92, 4), (180, 4), (236, 20), (244, 52), (4, 60), (212, 12), (148, 4)]:
        dot(x, y, 3)
    for y in range(80, 112):
        for x in range(W):
            shade = (y - 80) // 8
            on = [x % 4 == 0 and y % 4 == 0 or x % 4 == 2 and y % 4 == 2, (x + y) % 2 == 0, (x + y) % 2 == 0 or y % 2 == 0, True][shade]
            if on:
                px[y][x] = 1
    # Black peaks against the glow, snow on the side the moon lights.
    for x in range(W):
        peak = min((0, 48, 112, 176, 248), key=lambda p: abs(x - p))
        top = 88 + abs(x - peak)
        for y in range(top, 112):
            px[y][x] = 0
        if x <= peak:
            dot(x, top, 3 if abs(x - peak) < 9 else 2)


def moon(cx, cy, r):
    for y in range(cy - r, cy + r):
        for x in range(cx - r, cx + r):
            d = math.hypot(x + .5 - cx, y + .5 - cy)
            if d < r:
                px[y][x] = 3 if math.hypot(x + .5 - cx + 3, y + .5 - cy + 3) < r - 1.5 else 2
    for x, y, w, h in [(-5, -4, 4, 3), (1, 2, 3, 2), (-3, 4, 2, 2), (3, -5, 2, 2)]:
        box(cx + x, cy + y, w, h, 2)


# ---- the seven towers ----

BASE = 112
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
    # Its number, then windows where there is room.
    box(cx - 5, y0 + 6, 9, 10, 0)
    for gy, row in enumerate(glyph(str(number + 1))):
        for gx, c in enumerate(row):
            if c:
                dot(cx - 5 + gx, y0 + 8 + gy, 3)
    for y in range(y0 + 22, BASE - 14, 16):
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

CASTLE_X = 80  # the castle's first column; a screen is 16 dots wide
FLOOR = 12     # and a floor this high
HALL_Y = 216


def screen_x(room, screen):
    if room == COURTYARD:
        return 48 if screen == 1 else 32 + 32 * max(screen - 1, 0)
    return CASTLE_X + 16 * (PLANS[room][0] + screen) + 8


def floor_y(room):
    """The top of a room; the courtyard's is its wall."""
    return BASE if room == COURTYARD else HALL_Y - FLOOR * PLANS[room][1]


def storey(room):
    """A floor in cutaway: dark rooms, with a wall only where one really stops him."""
    col, row, width, walls = PLANS[room]
    x0, x1, y = CASTLE_X + 16 * col, CASTLE_X + 16 * (col + width), floor_y(room)
    box(x0, y, x1 - x0, FLOOR, 0)
    box(x0, y, x1 - x0, 1, 1)
    box(x0, y + FLOOR - 2, x1 - x0, 2, 2)
    for wall in range(width + 1):
        if wall in (0, width) or walls >> (wall - 1) & 1:
            left, right = max(x0 + wall * 16 - 1, x0), min(x0 + wall * 16 + 1, x1)
            if wall == 0:
                right += 1
            if wall == width:
                left -= 1
            box(left, y, right - left, FLOOR, 2)


def ladders():
    """Every way up from one floor to the next, where its door is in the room."""
    for way in WAYS:
        room, screen, column = way[0], way[1], way[2]
        if room == COURTYARD or room not in PLANS or way[4] != "SIDE_UP" or way[6] != "WHEN_ALWAYS":
            continue
        x = CASTLE_X + 16 * (PLANS[room][0] + screen) + (2 if column < 16 else 10)
        y = floor_y(room)
        top = y - 2 if way[8] != COURTYARD else BASE + 5
        box(x - 1, top, 6, y + FLOOR - 2 - top, 0)
        box(x, top, 1, y + FLOOR - 2 - top, 3)
        box(x + 3, top, 1, y + FLOOR - 2 - top, 3)
        for rung in range(y + FLOOR - 4, top - 1, -3):
            box(x, rung, 4, 1, 3)
        if way[8] == COURTYARD:  # he comes out farther along: a passage in the wall leads there
            out = screen_x(COURTYARD, way[9])
            box(out - 2, BASE + 4, x + 6 - out, 4, 0)
            box(out - 1, BASE + 5, x + 5 - out, 2, 3)
            box(out - 2, BASE, 4, 5, 0)
            box(out - 1, BASE, 2, 6, 3)


def castle():
    paint(0, BASE, 256, 240 - BASE, CASTLE)
    paint(0, BASE, 256, 16, GOLD)
    for room, (col, row, width, _) in PLANS.items():
        if room != COURTYARD:
            y = floor_y(room) & ~15
            paint(CASTLE_X + 16 * col, y, 16 * width, ((floor_y(room) + FLOOR + 15) & ~15) - y, GOLD)
    for y in range(BASE, 240):
        for x in range(W):
            c = int(EARTH[y % 16][x % 16])
            # The ground beside the castle has to share its bright colors, so it is dark footings.
            px[y][x] = (1 if y % 8 == 0 or (x + y // 8 * 4) % 8 == 0 else 0) if block[y // 16][x // 16] == GOLD else c
    # The courtyard: a walk past every tower's door, on a wall with arches.
    for x in range(W):
        px[BASE][x] = 3
        for y in range(BASE + 1, BASE + 8):
            px[y][x] = 0 if y == BASE + 1 else 2 if y == BASE + 2 else 1
        for y in range(BASE + 8, BASE + 16):
            d = abs(x % 16 - 7.5)
            px[y][x] = 0 if d < 6 and y - BASE - 9 > (d * d) / 7 else 1
    for room in PLANS:
        if room != COURTYARD:
            storey(room)
    # The gate to the last tower, shut until the bells are burned.
    gate = next(w for w in WAYS if w[6] == "WHEN_BELLS_BURNED")
    cx, y = screen_x(gate[0], gate[1]), floor_y(gate[0])
    box(cx - 5, y + 1, 10, 9, 2)
    box(cx - 4, y + 2, 8, 8, 0)
    for x in range(cx - 3, cx + 4, 2):
        box(x, y + 2, 1, 8, 1)
    box(cx - 4, y + 5, 8, 1, 1)
    ladders()


# ---- the dungeons ----

# The upper left corner of each cave, 24 by 16 dots. Each lies level with its
# entrance, except the last, whose way runs along the courtyard wall and down.
CAVES = [(184, 216), (32, 200), (216, 192), (168, 176), (48, 168), (8, 152), (48, 144), (192, 128), (8, 120), (224, 136)]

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


def orange(x, y):
    return 2 if block[y // 16][x // 16] == GOLD else 3


def tunnel(points):
    for edge in (True, False):
        for (xa, ya), (xb, yb) in zip(points, points[1:]):
            grow = 1 if edge else 0
            for y in range(min(ya, yb) - grow, max(ya, yb) + 2 + grow):
                for x in range(min(xa, xb) - grow, max(xa, xb) + 2 + grow):
                    px[y][x] = 0 if edge else orange(x, y)


def dungeon(number):
    """A cave with its number, and the way to it from the room he falls out of."""
    way = next(w for w in WAYS if w[5] == "WAY_DUNGEON" and w[8] == number)
    room, screen = way[0], way[1]
    cave_x, cave_y = CAVES[number]
    right = cave_x > screen_x(room, screen)
    # A small dot on the side of the room that the cave is on.
    x, y = screen_x(room, screen) + (3 if right else -5), floor_y(room) + 5
    if room == COURTYARD:
        tunnel([(x, y), (cave_x + 11, y), (cave_x + 11, cave_y + 2)])
    else:
        assert cave_y <= y < cave_y + 16, "a cave must be level with its entrance"
        tunnel([(x, y), (cave_x + (2 if right else 20), y)])
    box(x - 1, y - 1, 4, 4, orange(x, y))
    ladders()
    for j, row in enumerate(CAVE):
        for i, c in enumerate(row):
            at = cave_x + i, cave_y + j
            if c == '.':  # plain earth, so that all the caves share their tiles
                if px[at[1]][at[0]] == 2 and block[at[1] // 16][at[0] // 16] == CASTLE:
                    dot(*at, 1)
            else:
                dot(*at, int(c) - (1 if c != '0' and block[at[1] // 16][at[0] // 16] == GOLD else 0))
    text = str(number + 1)
    for i, ch in enumerate(text):
        for gy, row in enumerate(glyph(ch)):
            for gx, c in enumerate(row):
                if c:
                    at = cave_x + 12 - 4 * len(text) + 8 * i + gx, cave_y + 4 + gy
                    dot(*at, orange(*at))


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
    moon(28, 34, 12)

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
