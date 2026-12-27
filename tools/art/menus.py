"""Draws the status screen (Armory) and the merchant's (Shop counter) for src/game/menu_art.c.

    python tools/art/menus.py [PREVIEW_FOLDER]

It keeps to what the NES can show with an MMC5 cartridge: 8x8 tiles of four colors, and
one of four palettes for each tile. menu_armory.c puts the text, the items, the merchant
and the highlight on top. The merchant himself is not here: his shape is in the ROM, and
tools/art/merchant.py makes only what turns it into his new colors.
"""
import math
import os
import sys

from PIL import Image, ImageDraw

from status import FONT as BASE, listing, planes, sword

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
STONE, TEAL = 4, 5     # teal takes the place of green above line 126, where no item is green
PALETTES = [(0x0F, 0x17, 0x27, 0x37), (0x0F, 0x16, 0x27, 0x37), (0x0F, 0x21, 0x27, 0x37), (0x0F, 0x1A, 0x27, 0x37), (0x0F, 0x0C, 0x1C, 0x37), (0x0F, 0x1C, 0x2C, 0x27)]

# ---- the prince in teal armor: his sprite's colors and gear, drawn anew at this size ----

def prince():
    """64x112, front view, lit from the left. Two layers: his armor (1 teal, 2 bright teal,
    3 gold) in the background, and skin, horns, gold and red (1 red, 2 gold, 3 cream) as sprites."""
    armor, over = Image.new('L', (64, 112), 0), Image.new('L', (64, 112), 0)
    a, o = ImageDraw.Draw(armor), ImageDraw.Draw(over)
    flip = lambda p: [(63-x, y) for x, y in p]
    def both(p, c, right=None):
        a.polygon(p, c)
        a.polygon(flip(p), c if right is None else right)
    def rivets(d, c, *at):
        for x, y in at: d.rectangle([x, y, x+1, y+1], c)
    # boots and legs
    both([(17, 82), (29, 82), (29, 102), (18, 102)], 1)
    a.polygon([(18, 83), (21, 83), (22, 101), (19, 101)], 2)
    a.polygon([(36, 83), (38, 83), (38, 101), (36, 101)], 2)
    both([(17, 99), (29, 99), (30, 110), (11, 110), (12, 105)], 0)
    both([(17, 101), (29, 101), (29, 110), (11, 110), (13, 105)], 1)
    a.polygon([(17, 102), (22, 102), (19, 105), (14, 107)], 2)
    a.polygon([(36, 102), (40, 102), (39, 105), (35, 107)], 2)
    both([(16, 87), (30, 87), (30, 93), (16, 93)], 0)       # knee plates
    both([(16, 85), (29, 85), (30, 89), (23, 94), (15, 89)], 1)
    a.polygon([(17, 86), (24, 86), (18, 89)], 2)
    a.polygon([(36, 86), (42, 86), (37, 89)], 2)
    rivets(a, 3, (22, 89), (40, 89))
    a.rectangle([30, 80, 33, 111], 0)
    # skirt of plates under the belt
    for i in range(5):
        x = 13+i*8
        a.polygon([(x, 71), (x+6, 71), (x+6, 80), (x+3, 83), (x, 80)], 1)
        a.line([(x, 71), (x, 79)], 2)
        if i < 2: a.line([(x+1, 71), (x+1, 78)], 2)
        rivets(a, 3, (x+3, 78))
    # arms, elbow plates and gloves
    both([(4, 50), (12, 50), (12, 70), (5, 70)], 1)
    a.polygon([(5, 52), (7, 52), (7, 69), (6, 69)], 2)
    a.polygon([(52, 52), (53, 52), (53, 69), (52, 69)], 2)
    both([(2, 58), (13, 58), (13, 64), (2, 64)], 0)
    both([(3, 59), (12, 59), (12, 62), (3, 62)], 1)
    a.line([(3, 59), (10, 59)], 2)
    a.line([(51, 59), (56, 59)], 2)
    for p in ([(4, 72), (11, 72), (12, 77), (9, 81), (5, 81), (3, 77)],):
        o.polygon(p, 3)
        o.polygon(flip(p), 3)
        o.line([(10, 73), (11, 77), (9, 80)], 2)
        o.line([(58, 73), (59, 77), (57, 80)], 2)
        o.line([(56, 80), (59, 78)], 2)
    for x in (7, 56): o.line([(x, 77), (x, 80)], 0)
    # breastplate
    both([(14, 45), (32, 45), (32, 66), (17, 66), (14, 56)], 1)
    a.polygon([(16, 47), (27, 47), (22, 51), (19, 58), (16, 55)], 2)
    a.line([(36, 47), (42, 47)], 2)
    a.line([(31, 47), (31, 65)], 0)
    a.line([(32, 48), (32, 64)], 2)
    a.line([(16, 58), (24, 62), (39, 62), (47, 58)], 0)
    a.line([(17, 60), (24, 63), (30, 63)], 2)
    rivets(a, 3, (18, 48), (44, 48))
    # shoulder plates
    for x0, right in ((1, 0), (45, 1)):
        a.ellipse([x0-1, 41, x0+18, 58], 0)
        a.ellipse([x0, 48, x0+16, 57], 1)
        a.arc([x0, 48, x0+16, 57], 20, 160, 2)
        a.ellipse([x0-1, 41, x0+18, 54], 0)
        a.ellipse([x0, 42, x0+17, 52], 1)
        a.ellipse([x0+3, 43, x0+(8 if right else 10), 46], 2)
        rivets(a, 3, (x0+8, 49))
    # belt
    a.rectangle([13, 66, 50, 70], 0)
    o.rectangle([15, 67, 48, 69], 1)
    o.rectangle([27, 66, 36, 70], 2)
    o.rectangle([28, 67, 35, 67], 3)
    o.rectangle([30, 68, 33, 69], 1)
    # head: helmet with cheek guards around his face
    a.ellipse([13, 2, 50, 46], 0)
    a.ellipse([15, 4, 48, 42], 1)
    a.ellipse([19, 6, 29, 14], 2)
    a.polygon([(17, 14), (21, 11), (20, 20), (17, 22)], 2)
    a.polygon([(20, 22), (43, 22), (43, 37), (38, 42), (25, 42), (20, 37)], 0)   # behind the face
    a.line([(16, 26), (16, 34), (20, 40)], 2)
    a.rectangle([30, 4, 33, 21], 0)                         # the ridge
    a.rectangle([31, 3, 32, 20], 2)
    a.polygon([(14, 17), (31, 21), (32, 21), (49, 17), (49, 22), (32, 26), (31, 26), (14, 22)], 0)  # brow
    a.polygon([(15, 18), (31, 22), (32, 22), (48, 18), (48, 20), (32, 24), (31, 24), (15, 20)], 1)
    a.line([(15, 18), (31, 22)], 2)
    a.line([(32, 22), (40, 20)], 2)
    rivets(a, 3, (18, 25), (44, 25), (18, 32), (44, 32))
    o.polygon([(22, 24), (31, 27), (32, 27), (41, 24), (41, 36), (37, 41), (26, 41), (22, 36)], 3)
    o.polygon([(41, 24), (39, 25), (39, 35), (36, 41), (37, 41), (41, 36)], 2)
    o.line([(23, 25), (31, 28), (32, 28), (40, 25)], 2)     # the shadow of the brow
    for x in (25, 35):                                      # eyes
        o.rectangle([x, 29, x+3, 29], 2)
        o.rectangle([x, 30, x+3, 32], 0)
        o.rectangle([x, 31, x, 31], 3)
    o.line([(33, 30), (33, 34)], 2)                         # nose
    o.line([(31, 35), (33, 35)], 2)
    o.line([(28, 38), (35, 38)], 0)                         # mouth
    o.line([(30, 40), (34, 40)], 2)
    for side in (0, 1):                                     # horns, bone with a shaded lower edge
        turn = flip if side else (lambda p: p)
        a.polygon(turn([(17, 8), (17, 18), (12, 18), (5, 13), (2, 0), (7, 0), (11, 7)]), 0)
        o.polygon(turn([(16, 10), (16, 16), (12, 16), (7, 12), (4, 6), (3, 1), (8, 7), (12, 9)]), 3)
        o.line(turn([(16, 16), (12, 16), (7, 12), (5, 8)]), 2)
        o.line(turn([(14, 10), (14, 15)]), 2)
    grid = lambda im: [[im.getpixel((x, y)) for x in range(64)] for y in range(112)]
    return grid(armor), grid(over)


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
    def icon(s, name, x, y):
        art, p = ICON[name]
        s.tiles(x//8, x//8+1, y//8, y//8+1, p)
        s.art(x, y, art)
    def tile(s, c, r): return tuple(tuple(s.px[r*8+y][c*8:c*8+8]) for y in range(8))


PRINCE_TOP = 8


def armory():
    s = Picture()
    for grow, c in ((3, 1), (0, 3), (-1, 2)):              # a niche with rounded corners, and a stone to stand on
        r = 18+grow
        for a in range(0, 91):
            dx, dy = r*math.cos(math.radians(a)), r*math.sin(math.radians(a))
            s.dot(round(99-dx), round(22-dy), c)
            s.dot(round(156+dx), round(22-dy), c)
        s.rect(99, 22-r, 156, 22-r, c)
        s.rect(99-r, 22, 99-r, 119, c)
        s.rect(156+r, 22, 156+r, 119, 2 if c == 3 else c)
    s.rect(76, 120, 179, 122, 2)
    s.rect(76, 120, 179, 120, 3)
    for r, row in enumerate(prince()[0]):
        for c, v in enumerate(row):
            if v:
                s.dot(96+c, PRINCE_TOP+r, v)
                s.attr[(PRINCE_TOP+r)//8][12+c//8] = TEAL
    for x, start in ((32, 51), (208, 179)):                # what he wears, joined to him by dotted lines
        for y in (8, 40, 72):
            s.box(x, y)
            for q in range(0, 26):
                if q % 3 != 2: s.dot(start+q, y+8, 1)
    s.panel(8, 129, 247, 158)
    s.panel(8, 161, 247, 231)
    return s


def bricks(s, x0, y0, x1, y1):
    for y in range(y0, y1+1):
        for x in range(x0, x1+1):
            k, j = (x+(y//8 % 2)*8) % 16, y % 8
            s.dot(x, y, 0 if j == 7 or k == 15 else 2 if (j == 0 or k == 0) and (x//16+y//8*3) % 4 else 1)


STOCK = {(8, 48): ['Red Drink', 'Orange Scroll', 'Green Drink', 'Figure', 'Orange Drink'], (8, 96): ['Shield', 'Chain Helmet', 'Cup', 'Leather Armor', 'Gauntlets'],
         (168, 48): ['Green Crystal', 'Red Drink', 'Orange Crystal', 'Green Scroll', 'Red Crystal'], (168, 96): ['Hyper Armor', 'Magic Key', 'Evil Bell', 'Hyper Boots', 'Green Drink']}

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
    for (x0, y), names in STOCK.items():                   # shelves
        s.rect(x0-4, y-6, x0+83, y+15, 0)
        for i, name in enumerate(names): s.icon(name, x0+i*16, y)
        for j, c in enumerate((3, 2, 1, 1, 0)): s.rect(x0-6, y+16+j, x0+85, y+16+j, c)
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
    screens = {'armory': armory(), 'counter': counter()}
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
    over = prince()[1]
    layer = [number(cut(over, x, y)) for y in range(0, 112, 8) for x in range(0, 64, 8)]
    assert max(sum(t != 0 for t in layer[i:i+8]) for i in range(0, 112, 8)) <= 6, 'too many sprites on a line'
    bracket = number(cut(grid(BRACKET), 0, 0))
    byte = lambda v: f'0x{v:02X}'
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src/game/menu_art.c')
    with open(path, 'w', newline='\n') as f:
        f.write('/* Made by tools/art/menus.py: change the drawing there, not here. */\n#include "menu_art.h"\n\n')
        f.write('const uint8_t menu_palette[6][4] = {\n' + ''.join('    { ' + ', '.join(map(byte, p)) + ' },\n' for p in PALETTES) + '};\n\n')
        for k, s in screens.items():
            f.write(f'const uint16_t menu_{k}_name[30 * 32] = {{\n' + listing(names[k], 32) + '};\n\n')
            f.write(f'const uint8_t menu_{k}_block[30 * 32] = {{\n' + listing(sum(s.attr, []), 32) + '};\n\n')
        f.write('const uint16_t menu_font[2][96] = {\n' + ''.join('    {\n' + listing(t, 24) + '    },\n' for t in fonts) + '};\n\n')
        f.write('const MenuIcon menu_icon[ITEM_COUNT] = {\n' + ''.join(f'    {{ {p}, {{ ' + ', '.join(map(str, t)) + ' } },\n' for p, t in icons) + '};\n\n')
        f.write('const uint16_t menu_prince[14 * 8] = {\n' + listing(layer, 8) + '};\n\n')
        f.write(f'const uint16_t menu_bracket = {bracket};\n\n')
        f.write(f'const uint8_t menu_tile[{len(tiles)}][16] = {{\n' + ''.join('    { ' + ', '.join(map(byte, planes(t))) + ' },\n' for t in tiles) + '};\n')
    print(len(tiles), 'tiles in all')


if __name__ == '__main__':
    main()
