"""Draws the world map and writes it as src/game/worldmap_art.c.

    python tools/art/worldmap.py [preview.png]

The picture scrolls: it is 400 lines tall. It keeps to what the NES can show: one bank of 256
background tiles, font included, and four palettes of three colors over a shared
black, chosen for each 16x16 block. Rooms, doors, walls and dungeons are read from the
game's own tables in map.c and ways.c. Each dungeon is a patch of tiles over
the picture, so the game can show any of them or none. The preview needs Pillow; the
C file does not.
"""
import math
import os
import re
import sys

W, H = 256, 400
STONE, ROOF, CASTLE, GOLD = range(4)
PALETTES = [
    [0x0F, 0x01, 0x00, 0x10],
    [0x0F, 0x06, 0x16, 0x27],
    [0x0F, 0x07, 0x27, 0x30],
    [0x0F, 0x17, 0x27, 0x30],
]

px = [[0] * W for _ in range(H)]
block = [[STONE] * 16 for _ in range(H // 16)]

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")


def source(name):
    with open(os.path.join(ROOT, "src/game", name)) as f:
        return f.read()


# room: (sheet, column, row, width, height, walls after screens)
PLANS = {int(m[0], 16): tuple(map(int, m[1:])) for m in re.findall(
    r"\[0x(\w\w)\] = \{ (\d+), (-?\d+), (-?\d+), (\d+), (\d+), (\d+) \}", source("map.c"))}
# room, screen, tile column, tile row, side, kind, when, exit, to room, to screen
WAYS = [m.split(", ") for m in re.findall(r"^ *\{ (0x\w\w, .*?) \},", re.sub(r" +", " ", source("ways.c")), re.M)]
WAYS = [[int(w[0], 16)] + [int(v) for v in w[1:4]] + w[4:7] + [int(v, 0) for v in w[7:]] for w in WAYS]
COURTYARD, HALL, BRIDGE = 0x00, 0x26, 0x1C  # the bridge joins the first and fifth towers
# The entrances that lead to a shop until the bells are burned, numbered from 0.
SHOPS = [int(m) for m in re.findall(r"\{ 0x\w\w, (\d+) \}", re.search(r" SHOPS\[2\] = (.*);", source("map.c"))[1])]
assert len(SHOPS) == 2
CASTLE_ROOMS = [room for room, plan in PLANS.items() if plan[0] == 0 and room != COURTYARD]
assert len(CASTLE_ROOMS) == 9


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


# Heights in the picture.
BASE = 128  # the courtyard, where the towers stand
CASTLE_X, ROOM_W, FLOOR, HALL_Y = 56, 24, 24, 352  # a castle screen is three tiles square


# ---- sky, moon and far mountains ----

def sky():
    for x, y in [(60, 12), (92, 4), (132, 4), (204, 12), (236, 20), (244, 52), (4, 60), (180, 4)]:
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
    paint(0, 0, 48, 48, GOLD)
    for y in range(cy - r, cy + r):
        for x in range(cx - r, cx + r):
            d = math.hypot(x + .5 - cx, y + .5 - cy)
            if d < r:
                px[y][x] = 3 if math.hypot(x + .5 - cx + 3, y + .5 - cy + 3) < r - 1.5 else 2
    for x, y, w, h in [(-5, -4, 4, 3), (1, 2, 3, 2), (-3, 4, 2, 2), (3, -5, 2, 2)]:
        box(cx + x, cy + y, w, h, 2)


# ---- the seven towers ----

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


def bridge():
    """The passage between the first and fifth towers, behind the ones between."""
    left, right = (world_tower(next(w[8] for w in WAYS if w[0] == BRIDGE and w[4] == side)) for side in ("SIDE_LEFT", "SIDE_RIGHT"))
    for x in range(32 * left, 32 * right):
        for y in range(104, 112):
            px[y][x] = 3 if y == 104 else 1 if y > 109 else 0 if 106 <= y < 109 and x % 4 < 2 else 2


def world_tower(room):
    return PLANS[room][0]


# ---- courtyard, castle and earth ----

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

def ladder(x, top, bottom):
    """Four dots wide, from its first line to just before its last."""
    for y in range(top, bottom):
        for i in range(4):
            dot(x + i, y, 3 if i in (0, 3) or y % 4 == 1 else 0)


def screen_col(room, screen):
    """The tile column where a castle screen begins."""
    return (CASTLE_X + ROOM_W * (PLANS[room][1] + screen)) // 8


def floor_y(room):
    return HALL_Y - FLOOR * PLANS[room][2]


def third(column):
    """Which of its three tiles a door lies in; doors are four tiles wide."""
    return min((column + 2) * 3 // 32, 2)


def storey(room):
    """A floor in cutaway, with a wall only where one really stops him."""
    _, _, row, width, _, walls = PLANS[room]
    x0, y = screen_col(room, 0) * 8, floor_y(room)
    x1 = x0 + width * ROOM_W
    box(x0, y, x1 - x0, FLOOR, 0)
    for x in range(x0, x1, 24):  # dim windows
        for at in (x + 2, x + 10, x + 18):
            box(at, y + 4, 4, 4, 1)
            box(at + 1, y + 3, 2, 1, 1)
    box(x0, y + FLOOR - 2, x1 - x0, 2, 2)
    for screen in range(width):  # a roof where no floor lies above
        x = x0 + screen * ROOM_W
        if row < 8 and not any(p[2] == row + 1 and p[1] * ROOM_W <= x - CASTLE_X < (p[1] + p[3]) * ROOM_W for p in map(PLANS.get, CASTLE_ROOMS)):
            box(x, y, ROOM_W, 2, 2)
    for wall in range(width + 1):
        x = x0 + wall * ROOM_W
        if wall == 0:
            box(x, y, 2, FLOOR, 2)
        elif wall == width:
            box(x - 2, y, 2, FLOOR, 2)
        elif walls >> (wall - 1) & 1:
            box(x - 1, y, 2, FLOOR, 2)


def ladders():
    """Every way up from one floor to the next."""
    for way in WAYS:
        room, screen = way[0], way[1]
        if room not in CASTLE_ROOMS or way[4] != "SIDE_UP" or way[6] != "WHEN_ALWAYS":
            continue
        x, y = (screen_col(room, screen) + third(way[2])) * 8 + 2, floor_y(room)
        top = y - 2 if way[8] != COURTYARD else y - 12
        box(x - 1, top, 6, y + FLOOR - 2 - top, 0)
        ladder(x, top, y + FLOOR - 2)
        if way[8] == COURTYARD:  # he comes out farther along: a passage in the wall leads there
            assert way[9] == 1
            y = BASE + 19
            box(50, y - 1, x + 5 - 50, 4, 0)
            box(50, BASE, 4, y - BASE, 0)
            box(51, y, x + 4 - 51, 2, 3)
            box(51, BASE, 2, y - BASE, 3)


def castle():
    paint(0, BASE, 256, H - BASE, CASTLE)
    for y in range(BASE + 32, H):
        for x in range(W):
            px[y][x] = min(int(EARTH[y % 16][x % 16]), 1)
    # The courtyard: a walk past every tower's door, on a wall with arches.
    box(0, BASE, W, 1, 3)
    box(0, BASE + 1, W, 1, 0)
    box(0, BASE + 2, W, 1, 2)
    box(0, BASE + 3, W, 21, 1)
    for y in range(BASE + 24, BASE + 32):
        for x in range(W):
            d = abs(x % 16 - 7.5)
            px[y][x] = 0 if d < 6 and y - BASE - 25 > (d * d) / 7 else 1
    for number in range(1, 8):
        letter_at(32 * number - 4, BASE + 8, str(number), 3)
    for room in CASTLE_ROOMS:
        storey(room)
    final_gate(False)
    ladders()


def final_gate(is_open):
    """The gate to the final tower, shut until the bells are burned."""
    gate = next(w for w in WAYS if w[6] == "WHEN_BELLS_BURNED")
    x, y = (screen_col(gate[0], gate[1]) + 1) * 8, floor_y(gate[0])
    box(x, y + 4, 16, 18, 2)
    box(x + 1, y + 3, 14, 1, 2)
    box(x + 2, y + 6, 12, 16, 0)
    if is_open:
        return
    for at in range(x + 4, x + 13, 3):
        box(at, y + 6, 1, 16, 2)
    for at in range(y + 9, y + 22, 4):
        box(x + 2, at, 12, 1, 2)


# ---- the dungeons ----

# The tile column of each cave. It lies level with the entrance, except the last,
# whose way runs along the courtyard's wall and down.
CAVES = [27, 1, 22, 27, 1, 6, 1, 27, 1, 26]
LAST_CAVE_ROW = 19

# Three tiles high: its left end, one digit's width of middle, and its right end.
CAVE = [
    ("........", "..222222", "........"),
    ("......22", "22200002", "222....."),
    ("....2220", "00000000", "0022...."),
    ("...22000", "00000000", "000222.."),
    ("..220000", "00000000", "0000022."),
    ("..200000", "00000000", "0000002."),
    (".2200000", "00000000", "0000002."),
    (".2000000", "00000000", "00000022"),
] + [
    (".2000000", "00000000", "00000002"),
] * 8 + [
    (".2200000", "00000000", "00000002"),
    ("..200000", "00000000", "00000022"),
    ("..200000", "00000000", "0000002."),
    ("..220000", "00000000", "0000022."),
    ("...22200", "00000000", "000222.."),
    (".....222", "00000000", "02220..."),
    (".......2", "22222222", "22......"),
    ("........", "........", "........"),
]


# In the cave's right end, beside the number, once he has done the dungeon.
CHECK = [
    ".......",
    "......3",
    ".....33",
    "3...33.",
    "33.33..",
    ".333...",
    "..3....",
    ".......",
]


def letter_at(x, y, ch, color):
    for j, row in enumerate(glyph(ch)):
        for i, c in enumerate(row):
            if c:
                dot(x + i, y + j, color)


def line(x0, x1, y):
    box(x0, y + 2, x1 - x0, 4, 0)
    box(x0, y + 3, x1 - x0, 2, 2)


def dungeon(number, shop=False):
    """A cave with its number, and the way to it from the room he falls out of. A shop is
    only the way, to the middle of where the cave would be: worldmap.c puts the house there."""
    room, screen = next((w[0], w[1]) for w in WAYS if w[5] == "WAY_DUNGEON" and w[8] == number)
    text = str(number + 1)
    col, width = CAVES[number], len(text) + 2
    if room == COURTYARD:
        assert screen == 4
        row, x, y = LAST_CAVE_ROW, 128, BASE + 16
        line(x + 2, col * 8 + 18, y)
        box(col * 8 + 14, y + 2, 4, 20, 0)
        box(col * 8 + 15, y + 3, 2, 14, 2)
    else:
        row = floor_y(room) // 8
        left = col < screen_col(room, screen)
        x, y = (screen_col(room, screen) + (0 if left else 2)) * 8, (row + 1) * 8
        if left:
            line(col * 8 + width * 4 if shop else (col + width) * 8 - 1, x + 4, y)
        else:
            line(x + 4, col * 8 + (width * 4 if shop else 2), y)
    box(x + 2, y + 2, 4, 4, 2)  # a small dot where he falls
    if shop:
        assert room != COURTYARD
        return ladders()
    for j, (a, b, c) in enumerate(CAVE):
        for i, color in enumerate(a + b * len(text) + c):
            at = col * 8 + i, row * 8 + j
            if color != '.':
                dot(*at, int(color))
    if room == COURTYARD:
        box(col * 8 + 15, row * 8, 2, 3, 2)
    for i, ch in enumerate(text):
        letter_at((col + 1 + i) * 8, (row + 1) * 8, ch, 2)
    ladders()


def check_mark(number):
    stamp((CAVES[number] + len(str(number + 1)) + 1) * 8, (CAVE_ROWS[number] + 1) * 8, CHECK)


# ---- the panel with the name of the place, which does not scroll ----

PANEL = (48, 207)  # room for 18 letters


def panel():
    """Drawn on its own, four tiles high."""
    (x0, x1), y0, y1 = PANEL, 11, 28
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
    '^': "00100 01110 11111 00100 00100 00000 00000", 'v': "00000 00000 00100 00100 11111 01110 00100",
}
FONT_ORDER = " '-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ^v"  # ^ and v are the arrows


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

def tiles_of(rows=H // 8):
    return [tuple(tuple(px[row * 8 + y][col * 8:col * 8 + 8]) for y in range(8)) for row in range(rows) for col in range(32)]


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


def write(path, tiles, frame, names, patches):
    chr_bytes = []
    for t in tiles:
        for plane in (0, 1):
            chr_bytes += [sum((t[y][x] >> plane & 1) << (7 - x) for x in range(8)) for y in range(8)]
    flat = [(d, cell, tile) for d, patch in patches.items() for cell, tile in patch]
    caves = [((col + 1) * 8 + 4 * len(str(d + 1)), CAVE_ROWS[d] * 8 + 12) for d, col in enumerate(CAVES)]
    with open(path, "w", newline="\n") as f:
        f.write('/* Made by tools/art/worldmap.py: change the drawing there, not here. */\n#include "worldmap_art.h"\n\n')
        f.write("const uint8_t worldmap_palette[16] = {\n%s};\n\n" % table(sum(PALETTES, []), 16, "0x%02X"))
        f.write("const uint8_t worldmap_block[WORLDMAP_ROWS / 2 * 16] = {\n%s};\n\n" % table(sum(block, []), 16, "%d"))
        f.write("const uint8_t worldmap_panel[WORLDMAP_PANEL_ROWS * 32] = {\n%s};\n\n" % table(frame, 32, "%d"))
        f.write("const uint8_t worldmap_name[WORLDMAP_ROWS * 32] = {\n%s};\n\n" % table(names, 32, "%d"))
        f.write("const WorldmapCave worldmap_cave[DUNGEON_COUNT] = {\n%s};\n\n" % table(caves, 5, "{ %d, %d }"))
        f.write("const WorldmapPatch worldmap_patch[] = {\n%s};\n" % table(flat, 6, "{ %d, %d, %d }"))
        f.write("const int worldmap_patch_count = %d;\n\n" % len(flat))
        f.write("const uint8_t worldmap_tile[][16] = {\n%s};\n" % "".join(
            "    { %s },\n" % ", ".join("0x%02X" % b for b in chr_bytes[i:i + 16]) for i in range(0, len(chr_bytes), 16)))


CAVE_ROWS = [LAST_CAVE_ROW if w[0] == COURTYARD else floor_y(w[0]) // 8
             for w in sorted((w for w in WAYS if w[5] == "WAY_DUNGEON"), key=lambda w: w[8])]


def preview(path):
    from PIL import Image
    rgb = {0x0F: 0, 0x01: 0x001FB2, 0x00: 0x626262, 0x10: 0xABABAB, 0x06: 0x730B00, 0x16: 0xC72E00, 0x27: 0xFA9E00,
           0x07: 0x522800, 0x17: 0x9D5400, 0x30: 0xFFFFFF}
    im = Image.new("RGB", (W, H))
    for y in range(H):
        for x in range(W):
            v = rgb[PALETTES[block[y // 16][x // 16]][px[y][x]]]
            im.putpixel((x, y), (v >> 16, v >> 8 & 255, v & 255))
    im.resize((W * 3, H * 3), 0).save(path)


def main():
    bank = Bank()
    panel()
    frame = [bank.number(t) for t in tiles_of(4)]
    box(0, 0, W, 32, 0)

    sky()
    bridge()
    for n in sorted(range(7), key=lambda n: TOWERS[n][1]):  # the towers behind first
        tower(n)
    moon(28, 30, 14)
    castle()
    bare = tiles_of()
    names = [bank.number(t) for t in bare]
    patches, taken, clean = {}, {}, [row[:] for row in px]
    gate = len(CAVES)  # as WORLDMAP_OPEN_GATE; the shops follow it
    for d in [*range(gate + 1), *(gate + 1 + n for n in SHOPS)]:
        for y in range(H):
            px[y][:] = clean[y]
        if d < gate:
            dungeon(d)
        elif d == gate:
            final_gate(True)
        else:
            dungeon(d - gate - 1, shop=True)
        tiles = tiles_of()
        changed = [cell for cell in range(len(bare)) if bare[cell] != tiles[cell]]
        for cell in changed:
            if d > gate and taken.get(cell) == d - gate - 1:  # a shop takes its dungeon's place
                continue
            assert cell not in taken, "patches %d and %d share a tile" % (taken[cell] + 1, d + 1)
            taken[cell] = d
        patches[d] = [(cell, bank.number(tiles[cell])) for cell in changed]
    done = []  # laid over the dungeon's own tiles
    for d in range(gate):
        for y in range(H):
            px[y][:] = clean[y]
        dungeon(d)
        before = tiles_of()
        check_mark(d)
        after = tiles_of()
        done += [(gate + 1 + gate + d, cell, bank.number(after[cell])) for cell in range(len(after)) if before[cell] != after[cell]]
    assert len(done) == gate
    patches.update({part: [(cell, tile)] for part, cell, tile in done})
    print(len(bank.tiles), "tiles")
    if len(sys.argv) > 1:
        for cell, d in taken.items():
            tile = bank.tiles[dict(patches[d])[cell]]
            for y in range(8):
                px[cell // 32 * 8 + y][cell % 32 * 8:cell % 32 * 8 + 8] = tile[y]
        preview(sys.argv[1])
    if len(bank.tiles) > 256:
        sys.exit("too many tiles for one bank")
    write(os.path.join(ROOT, "src/game/worldmap_art.c"), bank.tiles, frame, names, patches)


main()
