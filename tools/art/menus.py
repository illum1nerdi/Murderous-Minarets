"""Draws the pause screen's pages and its buttons (Royal ledger) and the merchant's (Shop counter) for src/game/menu_art.c.

    python tools/art/menus.py [PREVIEW_FOLDER]

It keeps to what the NES can show with an MMC5 cartridge: 8x8 tiles of four colors, and
one of four palettes for each tile. menu_ledger.c puts the text, the items, the merchant
and the highlight on top. The merchant himself is not here: his shape is in the ROM, and
tools/art/merchant.py makes only what turns it into his new colors.
"""
import math
import os
import sys

from status import BELL, BELL_OUT, FLAME, FONT as BASE, listing, planes, sword

FONT = dict(BASE)
def F(ch, s): FONT[ch] = s
F('A', "0011100 0110110 1100011 1100011 1111111 1100011 1100011")
F('B', "1111110 1100011 1100011 1111110 1100011 1100011 1111110")
F('C', "0011110 0110011 1100000 1100000 1100000 0110011 0011110")
F('F', "1111111 1100000 1100000 1111110 1100000 1100000 1100000")
F('G', "0011111 0110000 1100000 1100111 1100011 0110011 0011111")
F('I', "0111111 0001100 0001100 0001100 0001100 0001100 0111111")
F('J', "0011111 0000110 0000110 0000110 1100110 1100110 0111100")
F('K', "1100011 1100110 1101100 1111000 1111100 1101110 1100111")
F('M', "1100011 1110111 1111111 1111111 1101011 1100011 1100011")
F('N', "1100011 1110011 1111011 1111111 1101111 1100111 1100011")
F('O', "0111110 1100011 1100011 1100011 1100011 1100011 0111110")
F('Q', "0111110 1100011 1100011 1100011 1101111 1100110 0111101")
F('S', "0111110 1100011 1100000 0111110 0000011 1100011 0111110")
F('T', "0111111 0001100 0001100 0001100 0001100 0001100 0001100")
F('V', "1100011 1100011 1100011 1110111 0111110 0011100 0001000")
F('W', "1100011 1100011 1101011 1111111 1111111 1110111 1100011")
F('X', "1100011 1110111 0111110 0011100 0111110 1110111 1100011")
F('Y', "0110011 0110011 0110011 0011110 0001100 0001100 0001100")
F('Z', "1111111 0000111 0001110 0011100 0111000 1110000 1111111")
F('a', "0000000 0000000 0111110 0000011 0111111 1100011 0111111")
F('b', "1100000 1100000 1111110 1100011 1100011 1100011 1111110")
F('c', "0000000 0000000 0111110 1100011 1100000 1100011 0111110")
F('d', "0000011 0000011 0111111 1100011 1100011 1100011 0111111")
F('e', "0000000 0000000 0111110 1100011 1111111 1100000 0111110")
F('f', "0001111 0011000 0111110 0011000 0011000 0011000 0011000")
F('g', "0000000 0000000 0111111 1100011 1100011 0111111 0000011 0111110")
F('h', "1100000 1100000 1111110 1100011 1100011 1100011 1100011")
F('i', "0001100 0000000 0011100 0001100 0001100 0001100 0011110")
F('j', "0000110 0000000 0000110 0000110 0000110 1100110 0111100")
F('k', "1100000 1100000 1100110 1101100 1111000 1101100 1100110")
F('l', "0011100 0001100 0001100 0001100 0001100 0001100 0011110")
F('m', "0000000 0000000 1110110 1111111 1101011 1101011 1101011")
F('n', "0000000 0000000 1111110 1100011 1100011 1100011 1100011")
F('o', "0000000 0000000 0111110 1100011 1100011 1100011 0111110")
F('p', "0000000 0000000 1111110 1100011 1100011 1111110 1100000 1100000")
F('q', "0000000 0000000 0111111 1100011 1100011 0111111 0000011 0000011")
F('r', "0000000 0000000 1101111 1111000 1100000 1100000 1100000")
F('s', "0000000 0000000 0111111 1100000 0111110 0000011 1111110")
F('t', "0011000 0011000 0111110 0011000 0011000 0011000 0001111")
F('u', "0000000 0000000 1100011 1100011 1100011 1100011 0111111")
F('v', "0000000 0000000 1100011 1100011 0110110 0011100 0001000")
F('w', "0000000 0000000 1101011 1101011 1101011 1111111 0110110")
F('y', "0000000 0000000 1100011 1100011 1100011 0111111 0000011 0111110")
F('z', "0000000 0000000 1111111 0001110 0011100 0111000 1111111")
F('x', "0000000 0000000 1100011 0110110 0011100 0110110 1100011")
F('.', "0000000 0000000 0000000 0000000 0000000 0110000 0110000")
F(',', "0000000 0000000 0000000 0000000 0110000 0110000 1100000")
F("'", "0011000 0011000 0110000 0000000 0000000 0000000 0000000")
F('!', "0011000 0011000 0011000 0011000 0000000 0011000 0011000")
F('?', "0111110 1100011 0000011 0001110 0001100 0000000 0001100")
F('-', "0000000 0000000 0000000 0111110 0000000 0000000 0000000")
F(':', "0000000 0110000 0110000 0000000 0110000 0110000 0000000")
F('+', "0000000 0001100 0001100 0111111 0001100 0001100 0000000")
F('>', "0110000 0111000 0111100 0111110 0111100 0111000 0110000")
F('<', "0000110 0001110 0011110 0111110 0011110 0001110 0000110")
F('%', "1100011 1100110 0001100 0011000 0110000 1100110 1000110")


CAPS, FLAT, DIM = (3, 3, 3, 3, 2, 2, 2, 2), (3,)*8, (1,)*8

# ---- items: 1 is the item's own color, 2 gold, 3 cream ----

def mirror(half): return [r+r[::-1] for r in half]
class Grid:
    def __init__(s): s.p = [['.']*16 for _ in range(16)]
    def dot(s, x, y, c):
        if 0 <= x < 16 and 0 <= y < 16: s.p[y][x] = str(c)
def blade(n):
    g = Grid(); sword(g, 0, 0, n); return [''.join(r) for r in g.p]

# Double Shot throws a second sword after the first, so one flies above and behind the other.
# Parallel Shot throws two side by side.
UPRIGHT = ["..3.."]+[".331."]*8+["22222", "..2..", "..1..", "..2.."]
DOUBLE = [
 "................",
 "................",
 ".....2..........",
 "111..233333.....",
 "....22333333....",
 ".11..211111.....",
 ".....2..........",
 "................",
 "................",
 ".........2......",
 "1111111..233333.",
 "........22333333",
 "...1111..211111.",
 ".........2......",
 "................",
 "................",
]
PARALLEL = ['.'*16]+['.'+r+'....'+r+'.' for r in UPRIGHT]+['.'*16]*2

G, R, B = 0, 1, 2   # gold, red, blue
# The other items are painted from the original's own shapes, in src/game/item_art.c.
ICON = {
 'Short Sword': (blade(0), B), 'Normal Sword': (blade(1), B), 'Dragon Slayer': (blade(2), R), 'Splendor': (blade(3), B),
 'Double Shot': (DOUBLE, B), 'Parallel Shot': (PARALLEL, B),
}
for k, (r, p) in ICON.items():
    assert len(r) == 16 and all(len(x) == 16 for x in r), (k, len(r), [len(x) for x in r])

# By the original's number, as in items.h.
ITEMS = [None]*13+['Short Sword', 'Normal Sword', 'Dragon Slayer', 'Splendor']+[None]*8+['Double Shot', 'Parallel Shot']+[None]*20
STONE = 4
PALETTES = [(0x0F, 0x17, 0x27, 0x37), (0x0F, 0x16, 0x27, 0x37), (0x0F, 0x21, 0x27, 0x37), (0x0F, 0x1A, 0x27, 0x37), (0x0F, 0x0C, 0x1C, 0x37)]

class Picture:
    def __init__(s):
        s.px = [[0]*256 for _ in range(240)]
        s.attr = [[0]*32 for _ in range(30)]
    def tiles(s, c0, c1, r0, r1, p):
        for r in range(r0, r1+1):
            for c in range(c0, c1+1): s.attr[r][c] = p
    def dot(s, x, y, c):
        if 0 <= x < 256 and 0 <= y < 240: s.px[y][x] = c
    def rect(s, x0, y0, x1, y1, c):
        for y in range(y0, y1+1):
            for x in range(x0, x1+1): s.dot(x, y, c)
    def art(s, x, y, rows):
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch != '.': s.dot(x+i, y+j, int(ch))
    def panel(s, x0, y0, x1, y1):
        """The status bar's gold frame."""
        s.rect(x0+1, y0+1, x1-1, y1-1, 0)
        for y in range(y0, y1+1):
            for x in range(x0, x1+1):
                dx, dy = min(x-x0, x1-x), min(y-y0, y1-y)
                if dx+dy < 1: continue
                if min(dx, dy) == 0: s.dot(x, y, 3 if (y == y0 or x == x0) else 2)
                elif min(dx, dy) == 1: s.dot(x, y, 2)
        for cx in (x0+2, x1-3):
            for cy in (y0+2, y1-3): s.rect(cx, cy, cx+1, cy+1, 3)
    def box(s, x, y):
        """Around a place for a 16x16 picture."""
        for i in range(-2, 18):
            for X, Y in ((x+i, y-3), (x+i, y+18), (x-3, y+i), (x+18, y+i)): s.dot(X, Y, 1)
    def tile(s, c, r): return tuple(tuple(s.px[r*8+y][c*8:c*8+8]) for y in range(8))


DOWN = 24                                                  # the pages start below the row of buttons


def ledger():
    """Health, Ludder and bells on top, then what he wears and what he carries, then the explanation."""
    s = Picture()
    s.panel(8, DOWN+2, 247, DOWN+38)
    s.tiles(2, 12, 6, 6, 1)                                # the gauge
    s.tiles(18, 28, 6, 6, 1)                               # and the bells
    s.panel(8, DOWN+41, 119, DOWN+151)
    s.panel(122, DOWN+41, 247, DOWN+151)
    for i in range(6): s.box(24+i % 3*32, DOWN+64+i//3*32)
    for i in range(9): s.box(144+i % 3*32, DOWN+64+i//3*32)
    s.panel(8, DOWN+154, 247, DOWN+213)
    return s


def plain():
    """A page of text, and the explanation below."""
    s = Picture()
    s.panel(8, DOWN+2, 247, DOWN+151)
    s.panel(8, DOWN+154, 247, DOWN+213)
    return s


TABS = ['Inv', 'Map', 'Opts', 'Save']                      # in the order of PauseTab in pause.h
TAB_X, TAB_Y, TAB_W, TAB_H, TAB_APART = 8, 3, 58, 18, 60   # also in pause.c


def tabs(chosen, lit):
    """The row of buttons with the chosen one bright, or all of gold while the highlight is on it."""
    s = Picture()
    for i, name in enumerate(TABS):
        x0, y0, x1, y1 = TAB_X+i*TAB_APART, TAB_Y, TAB_X+i*TAB_APART+TAB_W-1, TAB_Y+TAB_H-1
        here = i == chosen
        for y in range(y0, y1+1):
            for x in range(x0, x1+1):
                dx, dy = min(x-x0, x1-x), min(y-y0, y1-y)
                if dx+dy < 2: continue
                edge = min(dx, dy) == 0 or dx+dy == 2
                if edge: s.dot(x, y, 3 if here else 1)
                elif here and min(dx, dy) == 1: s.dot(x, y, 0 if lit else 2)
                elif here and lit: s.dot(x, y, 2)
        left = (x0+x1+1-len(name)*8+1)//2
        for k, ch in enumerate(name):
            for j, row in enumerate(FONT[ch].split()):
                for i2, c in enumerate(row):
                    if c == '1': s.dot(left+k*8+i2, TAB_Y+5+j, (0 if lit else 3) if here else 2)
    return s


def gauge(part, lit):
    """A tile of the life gauge: its left end, the middle or its right end, with so many pixels lit."""
    first, last = 3 if part == 0 else 0, 4 if part == 2 else 7
    rows = [[0]*8 for _ in range(8)]
    for x in range(first, last+1):
        for y in (0, 6): rows[y][x] = 2
        if x-first < lit:
            for y in range(2, 5): rows[y][x] = 3 if y == 2 else 1
    for y in range(1, 6):
        if part == 0: rows[y][2] = 2
        if part == 2: rows[y][5] = 2
    return tuple(map(tuple, rows))


def bells(state):
    """Bells are 12 pixels apart: a whole one, and the two halves of the next."""
    art = grid((BELL_OUT, BELL, FLAME)[state])
    row = [r+[0]*4+r+[0]*4 for r in art]
    return [cut(row, x, 0) for x in (0, 8, 16)]


def bricks(s, x0, y0, x1, y1):
    for y in range(y0, y1+1):
        for x in range(x0, x1+1):
            k, j = (x+(y//8 % 2)*8) % 16, y % 8
            s.dot(x, y, 0 if j == 7 or k == 15 else 2 if (j == 0 or k == 0) and (x//16+y//8*3) % 4 else 1)


FLAMES = [["........1.......", ".......11.......", ".......11..1....", "....1.1121......", "......1121.1....", "...1.11221.1....", "....1122211.....", "....11222111....",
           "...112232211....", "...112332211....", "...1123332211...", "...1123333211...", "....112333211...", "....11233211....", ".....112211.....", "......1111......"],
          ["................", "......1.........", "...1...11.......", "......1211......", "...1.11211.1....", ".....12211......", "....1122211.1...", "....11222211....",
           "....112232211...", "....112332211...", "...1122333211...", "...1123333211...", "...112333211....", "....11233211....", ".....112211.....", "......1111......"]]
HOLDER = ["..222222222222..", "..233333333332..", "...1222222221...", "....12222221....", ".....122221.....", "......1221......", "......1221......", "......1221......",
          "......1221......", "......1221......", ".....122221.....", "......1221......", ".......11......."]
TORCHES = [(24, 56), (64, 56), (176, 56), (216, 56)]       # also in menu_ledger.c


def glow(s, x, y):
    """Lights the bricks near a flame, by whole tiles in the gold palette; they shine only close to it."""
    for r in range(16):
        for c in range(32):
            far = math.hypot(c*8+4-x, (r*8+4-y)*1.1)
            if s.attr[r][c] != STONE or far >= 34: continue
            s.attr[r][c] = 0
            for j in range(8):
                for i in range(8):
                    if far > 21: s.px[r*8+j][c*8+i] = min(s.px[r*8+j][c*8+i], 1)


def counter(goods):
    """He stands in the opening at 120, 96, seen down to the counter at 128. The goods lie at these x."""
    s = Picture()
    s.tiles(0, 31, 0, 15, STONE)
    bricks(s, 0, 0, 255, 127)
    s.tiles(12, 19, 7, 15, 0)
    s.rect(96, 56, 159, 127, 0)                            # the opening, with a beam above and a curtain
    for j, c in enumerate((3, 2, 2, 1, 1, 0)): s.rect(96, 58+j, 159, 58+j, c)
    for x, c in ((96, 1), (97, 3), (98, 2), (157, 2), (158, 3), (159, 1)): s.rect(x, 64, x, 127, c)
    s.tiles(12, 19, 8, 9, 1)
    s.rect(99, 64, 156, 65, 2)
    for x in range(99, 157):
        d = min(x-99, 156-x)
        h = 14-min(d, 9) if d < 12 else 5+(x % 6 > 2)
        for y in range(h): s.dot(x, 66+y, 0 if (x-99) % 6 == 5 else 3 if y == h-2 else 2 if y == h-1 else 1)
    for x, y in TORCHES: glow(s, x+8, y+10)
    for x, y in TORCHES:
        s.tiles(x//8, x//8+1, y//8, y//8+1, 1)
        s.tiles(x//8, x//8+1, y//8+2, y//8+3, 0)
        s.rect(x, y, x+15, y+15, 0)
        s.art(x, y, FLAMES[0])
        for j, row in enumerate(HOLDER):                   # with a dark edge against the bricks
            for i, c in enumerate(row):
                if c != '.': s.dot(x+i, y+16+j, int(c))
                elif any(0 <= i+k < 16 and row[i+k] != '.' for k in (-1, 1)): s.dot(x+i, y+16+j, 0)
    s.tiles(0, 31, 16, 29, 0)
    for j, c in enumerate((3, 3, 2, 2, 2, 1)): s.rect(0, 128+j, 255, 128+j, c)
    s.rect(0, 134, 255, 135, 0)
    s.rect(0, 136, 255, 175, 1)
    for x in range(0, 256, 32):
        s.rect(x, 136, x, 172, 0)
        s.rect(x+1, 136, x+1, 172, 2)
    s.rect(0, 172, 255, 239, 0)
    for x in goods:                                        # with room for a price of three digits
        s.rect(x-12, 130, x+27, 171, 0)
        for y in (130, 171): s.rect(x-12, y, x+27, y, 2)
        for X in (x-12, x+27): s.rect(X, 130, X, 171, 2)
    s.panel(8, 0, 71, 31)
    s.tiles(1, 8, 0, 3, 0)
    s.panel(8, 173, 247, 235)
    return s


BRACKET = ["3333333.", "32222222", "322.....", "32......", "32......", "32......", "32......", "2......."]
tiles = []


def number(tile):
    if tile not in tiles: tiles.append(tile)
    return tiles.index(tile)


def grid(rows): return [[0 if c == '.' else int(c) for c in r] for r in rows]
def cut(px, x, y): return tuple(tuple(r[x:x+8]) for r in px[y:y+8])


def glyph(ch, ramp):
    rows = FONT[ch].split() if ch in FONT else []
    return tuple(tuple(ramp[y] if y < len(rows) and x < len(rows[y]) and rows[y][x] == '1' else 0 for x in range(8)) for y in range(8))


def main():
    number(((0,)*8,)*8)
    screens = {'ledger': ledger(), 'counter': counter((56, 120, 184)), 'long_counter': counter((24, 72, 120, 168, 216)), 'plain': plain()}
    names = {k: [number(s.tile(c, r)) for r in range(30) for c in range(32)] for k, s in screens.items()}
    for k, s in screens.items():
        used = {p for row in s.attr for p in row}
        assert len(used) <= 4, f'{k} uses {len(used)} palettes'
        print(k, len(set(names[k])), 'tiles')
    fonts = [[number(glyph(chr(c), ramp)) for c in range(32, 128)] for ramp in (FLAT, CAPS, DIM)]
    pictures = [tabs(i, lit) for i in range(len(TABS)) for lit in (False, True)]
    rows = [[number(s.tile(c, r)) for r in range(DOWN//8) for c in range(32)] for s in pictures]
    icons = []
    for name in ITEMS:
        art, p = ICON[name] if name else (['.'*16]*16, 0)
        icons.append((p, [number(cut(grid(art), x, y)) for y in (0, 8) for x in (0, 8)]))
    gauges = [[number(gauge(part, lit)) for lit in range(9)] for part in range(3)]
    bell = [[number(t) for t in bells(state)] for state in range(3)]
    flames = [[number(cut(grid(f), x, y)) for y in (0, 8) for x in (0, 8)] for f in FLAMES]
    bracket = number(cut(grid(BRACKET), 0, 0))
    byte = lambda v: f'0x{v:02X}'
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src/game/menu_art.c')
    with open(path, 'w', newline='\n') as f:
        f.write('/* Made by tools/art/menus.py: change the drawing there, not here. */\n#include "menu_art.h"\n\n')
        f.write('const uint8_t menu_palette[5][4] = {\n' + ''.join('    { ' + ', '.join(map(byte, p)) + ' },\n' for p in PALETTES) + '};\n\n')
        for k, s in screens.items():
            f.write(f'const uint16_t menu_{k}_name[30 * 32] = {{\n' + listing(names[k], 32) + '};\n\n')
            f.write(f'const uint8_t menu_{k}_block[30 * 32] = {{\n' + listing(sum(s.attr, []), 32) + '};\n\n')
        f.write('const uint16_t menu_font[3][96] = {\n' + ''.join('    {\n' + listing(t, 24) + '    },\n' for t in fonts) + '};\n\n')
        f.write('const uint16_t menu_tabs[4][2][3 * 32] = {\n' + ''.join('    {{\n' + listing(rows[i], 32) + '    }, {\n' + listing(rows[i+1], 32) + '    }},\n' for i in range(0, len(rows), 2)) + '};\n\n')
        f.write('const MenuIcon menu_icon[ITEM_COUNT] = {\n' + ''.join(f'    {{ {p}, {{ ' + ', '.join(map(str, t)) + ' } },\n' for p, t in icons) + '};\n\n')
        f.write('const uint16_t menu_gauge[3][9] = {\n' + ''.join('    { ' + ', '.join(map(str, t)) + ' },\n' for t in gauges) + '};\n\n')
        f.write('const uint16_t menu_bell[3][3] = {\n' + ''.join('    { ' + ', '.join(map(str, t)) + ' },\n' for t in bell) + '};\n\n')
        f.write('const uint16_t menu_flame[2][4] = {\n' + ''.join('    { ' + ', '.join(map(str, t)) + ' },\n' for t in flames) + '};\n\n')
        f.write(f'const uint16_t menu_bracket = {bracket};\n\n')
        f.write(f'const uint8_t menu_tile[{len(tiles)}][16] = {{\n' + ''.join('    { ' + ', '.join(map(byte, planes(t))) + ' },\n' for t in tiles) + '};\n')
    print(len(tiles), 'tiles in all')


if __name__ == '__main__':
    main()
