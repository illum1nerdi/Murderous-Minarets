"""Draws the status screen (Royal ledger) and the merchant's (Shop counter) for src/game/menu_art.c.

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
F('%', "1100011 1100110 0001100 0011000 0110000 1100110 1000110")


CAPS, FLAT = (3, 3, 3, 3, 2, 2, 2, 2), (3,)*8

# ---- items: 1 is the item's own color, 2 gold, 3 cream ----

def mirror(half): return [r+r[::-1] for r in half]
class Grid:
    def __init__(s): s.p = [['.']*16 for _ in range(16)]
    def dot(s, x, y, c):
        if 0 <= x < 16 and 0 <= y < 16: s.p[y][x] = str(c)
def blade(n):
    g = Grid(); sword(g, 0, 0, n); return [''.join(r) for r in g.p]

CHAIN = mirror([
"........","....1111","..113131","..131313",".1131313",".1313131",".1131222",".132....",
".112....",".132....",".113....",".1311...",".11313..",".1313131","..113131","....1111"])
IRON = mirror([
".......2","....3332","...33112","..331112","..311112",".3311112",".3111112",".3111112",
".2222222",".2......",".311....",".3111..2",".311111.",".311111.","..11111.","...1111."])
HYPER = mirror([
"1....112","31..1112","331.1122",".3322223",".2322223","..222233","..222223",".2222223",
".2333333",".2......",".22.....",".222...3",".222222.","..22222.","..22222.","...2222."])
BUCKLER = mirror([
"........",".....222","...22111","..211113",".2113111",".2131111","21131122","21311223",
"21111223","21111122",".2111111",".2111111","..211111","...22111",".....222","........"])
LION = mirror([
"2.....22","22222233","21111133","21111112","21121222","21122232","21122322","21122222",
"21122322","21112233","2.111223".replace('.','1'),"2111112".rjust(8,'.'),".2111112","..211111","...21111".replace('1111','1112'),".....222"])
KING = mirror([".......2","22...222","23222233","23333331","23333331","23333331","23331111","23331111",
"23331111","23333331",".2333331",".2333331","..233331","...23333","....2233","......22"])
def tunic(collar, body): return mirror(body)
LEATHER = mirror([
"........","...22...","..2112..",".2111122","21111111","21121111","21.21113","...21112",
"...21113","...21112","...22222","...21111","..211112","..211112","..211112","..222222"])
PLATE = mirror([
"........","...33...","..3112..",".3311122","33111133","31131333","1113111.","..131112",
"..111112","...11112","...22222","...31112","..311112","..311112","..311112","...11111"])
HYPERA = mirror([
"..3.....","..23....",".2322...","22322233","23222213","22222113","2..22211","...22221",
"...22222","....2222","...11111","...23222","..232222","..232212","..222.11","..22...1"])
KEY = ["................","..........2222..",".........233322.",".........23..22.",
".........23..22.",".........233322.","........232222..",".......232......","......232.......",".....232........",
"....232.........","...2322.........","..232232........",".232..22........",".22232..........","...22..........."]
EBELL = mirror([
".......2","......2.","......22",".....111","....1113","....1111","...11111","...13311",
"...13011".replace('0','2'),"...11111","..111111","..111313","..111131",".1111111",".2222222","......22"])
TORCH = ["......1.........","......11........",".....111..1.....",".....1131.1.....",
"....113311......","....1133311.....","....1133311.....",".....13331......",
"....2222222.....",".....22222......",".....2322.......","......232.......",
"......232.......","......232.......",".......2........","................"]
BOOTS = ["................","......22222222..","......23333332..","......22222222..",
".......3111111..",".......3111111..",".......3111111..",".......3111112..","......33111112..","....3331111112..",
"..333111111112..",".3311111111112..",".3111111111112..",".2222222222222..",".22222222..222..","................"]
FIGURE = mirror([
"......33",".....333",".....313",".....333","......33","....2233","...22333","..223333",
"..23.333","..23.322","..22.233",".....333",".....333","....2222","...22222","...22222"])
GLOVE = ["................","....33.33.......","...31131133.....","...31131131.33..",
"...31131131311..","...31131131311..","...31131131311..",".33311111111 11..".replace(' ','')[:16],
"3113111111111...","31111111111111..",".3111111111111..","..31111111111...",
"...3111111112...","...2222222222...","...2333333332...","...2222222222..."]
GAUNT = ["....33.33.33....","...322322322....","...322322322.33.","...322322322322.",
"...322322322322.",".33322222222322.","3223222222222222".replace('2222222222','2222222222'),"3222222222222222",
".322221112222222"[:16],"..3221111122222.","...32211122222..","..333333333333..",
"..322222222222..",".32222222222222.",".33333333333333.","................"]
def shots(par):
    g = Grid()
    def arrow(x, y):
        for i in range(9): g.dot(x+i, y, 3); g.dot(x+i, y+1, 1)
        g.dot(x+9, y, 3); g.dot(x+9, y+1, 3)
        for j in (-1, 0, 1, 2): g.dot(x+2, y+j, 2)
        g.dot(x-1, y, 2); g.dot(x-1, y+1, 2)
    if par: arrow(3, 4); arrow(3, 10)
    else:
        for x, y in ((1, 9), (6, 4)): arrow(x, y)
    return [''.join(r) for r in g.p]
CRYSTAL = ["................",".......33.......","......3311......",".....333111.....",
".....333111.....","..3..333111..3..",".331.333111.331.",".331.333111.331.",
".3313333111.3311","33113333111133 1".replace(' ','1'),".331333311113311","..31333311113 1.".replace(' ','1'),
"...222222222222.","..22333333332222"[:16],"...2222222222...","................"]
SCROLL = ["................",".22..........22.",".2333333333332..",".2333333333332..",
"..33311113333...","..33333333333...","..33111111133...","..33333333333...",
"..33111111133...","..333333331113..","..333333311211..","..333333312221..",
".2333333311211..",".2333333331113..",".22......1.1.2..",".........1.1...."]
NECK = mirror(["...22222","..2.....",".3......","2.......","2.......","3.......","2.......",".2......",
".3......","..2..222","...32.31","....2311","....2311","....2111",".....211","......22"])
DRINK = mirror([
"......22","......22",".....333","......3.","......3.","......3.",".....3..","....3...",
"...3....","..3.1111","..311111","..313111","..313111","..311111","...31111","....3333"])
MACE = ["..........3.....","........1.3.1...",".........222....",".......12221 1...".replace(' ','')[:16],
"......3322333...","........22211...","........1221....",".......2.3.1....",
"......232.......",".....232........","....232.........","...232..........",
"..232...........",".322............",".22.............","................"]
CUP = mirror([
"........","..222222","..233333","2.231111".replace('.','2'),"2.223222","2..22322","22.22322",".2222322",
"...22232","....2222","......22","......22","......13","......22","....2322","...22222"])

G, R, B, N = 0, 1, 2, 3   # gold, red, blue, green
SWAP12 = [0, 2, 1, 3]
ICON = {
 'Short Sword': (blade(0), B), 'Normal Sword': (blade(1), B), 'Dragon Slayer': (blade(2), R), 'Splendor': (blade(3), B),
 'Chain Helmet': (CHAIN, G), 'Iron Helmet': (IRON, B), 'Hyper Helmet': (HYPER, R),
 'Shield': (BUCKLER, G), 'Lion Shield': (LION, B), 'Shield of the King': (KING, R),
 'Leather Armor': (LEATHER, G), 'Plate Armor': (PLATE, B), 'Hyper Armor': (HYPERA, R),
 'Gloves': (GLOVE, B), 'Normal Gloves': (GLOVE, G), 'Gauntlets': (GAUNT, R),
 'Double Shot': (shots(0), B), 'Parallel Shot': (shots(1), B),
 'Magic Key': (KEY, G), 'Evil Bell': (EBELL, R), 'Fire Magic': (TORCH, R), 'Hyper Boots': (BOOTS, N), 'Figure': (FIGURE, G),
 'Magic Mace': (MACE, R), 'Cup': (CUP, R),
}
for c, p in (('Blue', B), ('Green', N), ('Orange', G), ('Red', R)):
    ICON[c+' Crystal'] = (CRYSTAL, p); ICON[c+' Scroll'] = (SCROLL, p); ICON[c+' Drink'] = (DRINK, p)
    ICON[('Agate' if c == 'Orange' else c)+' Necklace'] = (NECK, p)
ORANGE = {'1': '2', '2': '1'}                       # the gold palette's items use its bright color
for k in ICON:
    if k.startswith(('Orange', 'Agate')): ICON[k] = ([''.join(ORANGE.get(c, c) for c in r) for r in ICON[k][0]], G)
ICON['Normal Gloves'] = ([''.join({'1': '3', '3': '1'}.get(c, c) for c in r) for r in GLOVE], G)
for k, (r, p) in ICON.items():
    assert len(r) == 16 and all(len(x) == 16 for x in r), (k, len(r), [len(x) for x in r])

# By the original's number, as in items.h.
ITEMS = [None, None, 'Chain Helmet', 'Iron Helmet', 'Hyper Helmet', None, 'Shield', 'Lion Shield', 'Shield of the King', None,
         'Leather Armor', 'Plate Armor', 'Hyper Armor', 'Short Sword', 'Normal Sword', 'Dragon Slayer', 'Splendor', 'Magic Key',
         'Evil Bell', 'Fire Magic', 'Hyper Boots', 'Figure', 'Gloves', 'Normal Gloves', 'Gauntlets', 'Double Shot', 'Parallel Shot',
         *(f'{c} {k}' for k, colors in (('Crystal', 'Blue Green Orange Red'), ('Scroll', 'Blue Green Orange Red'),
           ('Necklace', 'Blue Green Agate Red'), ('Drink', 'Blue Green Orange Red')) for c in colors.split()),
         'Magic Mace', 'Cup', 'Shield', 'Cup']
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


def ledger():
    """Health, Ludder and bells on top, then what he wears and what he carries, then the explanation."""
    s = Picture()
    s.panel(8, 2, 247, 38)
    s.tiles(2, 12, 3, 3, 1)                                # the gauge
    s.tiles(18, 28, 3, 3, 1)                               # and the bells
    s.panel(8, 41, 119, 151)
    s.panel(122, 41, 247, 151)
    for i in range(6): s.box(24+i % 3*32, 64+i//3*32)
    for i in range(9): s.box(144+i % 3*32, 64+i//3*32)
    s.panel(8, 154, 247, 231)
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


def counter():
    """He stands in the opening at 120, 96, seen down to the counter at 128."""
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
    for x in (56, 120, 184):                               # the goods, with room for a price of three digits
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
    screens = {'ledger': ledger(), 'counter': counter()}
    names = {k: [number(s.tile(c, r)) for r in range(30) for c in range(32)] for k, s in screens.items()}
    for k, s in screens.items():
        used = {p for row in s.attr for p in row}
        assert len(used) <= 4, f'{k} uses {len(used)} palettes'
        print(k, len(set(names[k])), 'tiles')
    fonts = [[number(glyph(chr(c), ramp)) for c in range(32, 128)] for ramp in (FLAT, CAPS)]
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
        f.write('const uint16_t menu_font[2][96] = {\n' + ''.join('    {\n' + listing(t, 24) + '    },\n' for t in fonts) + '};\n\n')
        f.write('const MenuIcon menu_icon[ITEM_COUNT] = {\n' + ''.join(f'    {{ {p}, {{ ' + ', '.join(map(str, t)) + ' } },\n' for p, t in icons) + '};\n\n')
        f.write('const uint16_t menu_gauge[3][9] = {\n' + ''.join('    { ' + ', '.join(map(str, t)) + ' },\n' for t in gauges) + '};\n\n')
        f.write('const uint16_t menu_bell[3][3] = {\n' + ''.join('    { ' + ', '.join(map(str, t)) + ' },\n' for t in bell) + '};\n\n')
        f.write('const uint16_t menu_flame[2][4] = {\n' + ''.join('    { ' + ', '.join(map(str, t)) + ' },\n' for t in flames) + '};\n\n')
        f.write(f'const uint16_t menu_bracket = {bracket};\n\n')
        f.write(f'const uint8_t menu_tile[{len(tiles)}][16] = {{\n' + ''.join('    { ' + ', '.join(map(byte, planes(t))) + ' },\n' for t in tiles) + '};\n')
    print(len(tiles), 'tiles in all')


if __name__ == '__main__':
    main()
