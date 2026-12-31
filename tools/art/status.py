"""Draws the status bar and writes it as src/game/status_art.c.

    python tools/art/status.py

It keeps to what the NES can show: 8x8 tiles of four colors, and one of three
palettes for each 16x16 block; the icons of spells have one for their own tile, which
takes the MMC5. Lines 0 to 2 stay black, which is when the console
would change from the room's palettes to these. status.c puts the numbers, the life
gauge, the sword and the bells on top by changing tiles.
"""
import os

FONT = {  # 7x7, drawn for this game
 '0': "0111110 1100111 1101011 1101011 1110011 1100011 0111110",
 '1': "0011100 0111100 0011100 0011100 0011100 0011100 0111110",
 '2': "0111110 1100011 0000011 0011110 0110000 1100011 1111111",
 '3': "0111110 1100011 0000011 0011110 0000011 1100011 0111110",
 '4': "0001110 0011110 0110110 1100110 1111111 0000110 0001111",
 '5': "1111111 1100000 1111110 0000011 0000011 1100011 0111110",
 '6': "0011110 0110000 1100000 1111110 1100011 1100011 0111110",
 '7': "1111111 1100011 0000110 0001100 0011000 0011000 0011000",
 '8': "0111110 1100011 1100011 0111110 1100011 1100011 0111110",
 '9': "0111110 1100011 1100011 0111111 0000011 0000110 0111100",
 '/': "0000011 0000110 0000110 0001100 0011000 0011000 0110000",
 'D': "1111100 1100110 1100011 1100011 1100011 1100110 1111100",
 'E': "1111111 1100000 1100000 1111110 1100000 1100000 1111111",
 'H': "1100011 1100011 1100011 1111111 1100011 1100011 1100011",
 'L': "1100000 1100000 1100000 1100000 1100000 1100000 1111111",
 'P': "1111110 1100011 1100011 1111110 1100000 1100000 1100000",
 'R': "1111110 1100011 1100011 1111110 1101100 1100110 1100011",
 'U': "1100011 1100011 1100011 1100011 1100011 1100011 0111110",
}


class Bar:
    def __init__(s, palettes):
        s.pal = palettes
        s.px = [[0]*256 for _ in range(32)]
        s.attr = [[0]*16 for _ in range(2)]
    def cells(s, c0, c1, r0, r1, p):
        """Palette p for tile columns c0-c1 and rows r0-r1 (whole 16x16 cells)."""
        assert c0 % 2 == 0 and c1 % 2 == 1 and r0 % 2 == 0 and r1 % 2 == 1, "not on the 16x16 grid"
        for r in range(r0//2, r1//2+1):
            for c in range(c0//2, c1//2+1): s.attr[r][c] = p
    def dot(s, x, y, c):
        if 0 <= x < 256 and 0 <= y < 32: s.px[y][x] = c
    def rect(s, x0, y0, x1, y1, c):
        for y in range(y0, y1+1):
            for x in range(x0, x1+1): s.dot(x, y, c)
    def art(s, x, y, rows, flip=False):
        for j, row in enumerate(rows.split() if isinstance(rows, str) else rows):
            for i, ch in enumerate(reversed(row) if flip else row):
                if ch != '.': s.dot(x+i, y+j, int(ch))
    def text(s, col, y, str_, ramp=(3,3,3,3,2,2,2)):
        for i, ch in enumerate(str_):
            if ch == ' ': continue
            for j, row in enumerate(FONT[ch].split()):
                for k, b in enumerate(row):
                    if b == '1': s.dot((col+i)*8+k, y+j, ramp[j])
    def tile(s, col, row):
        return tuple(tuple(s.px[row*8+y][col*8:col*8+8]) for y in range(8))


BELL = ["...33...", "..3332..", "..3332..", ".333322.", ".333322.", "33333322", "33333333", "...22..."]
FLAME = ["....1...", "...11...", ".1.111..", ".111111.", "11121111", "11122111", "11222211", ".112211."]
BELL_OUT = ["...22...", "..2..2..", "..2..2..", ".2....2.", ".2....2.", "2......2", "22222222", "...22..."]

# The four swords: name, steel color, tip, guard and pommel places along the
# blade's diagonal, blade half-width, guard half-width.
SWORDS = [("Short Sword", 0x10, 9, -3, -9, 1, 3), ("Normal Sword", 0x21, 11, -5, -13, 1, 4),
          ("Dragon Slayer", 0x16, 15, -5, -15, 2, 6), ("Splendor", 0x2C, 15, -5, -15, 2, 5)]

def sword(b, x, y, n):
    """Point up and to the right. Every part is measured from the center line, so
    both edges meet at the tip: s runs along the blade, d across it."""
    _, _, tip, guard, pommel, wide, arms = SWORDS[n]
    for j in range(16):
        for i in range(16):
            s, d = i-j, i+j-15
            c = 0
            if s > guard+1 and abs(d) <= min(wide, tip-s, 1 if s > tip-4 else 2): c = 1 if d > 0 else 3
            if c and n == 2 and d == 0 and s < tip-4: c = 2                      # gold groove
            if s in (guard, guard+1) and abs(d) <= arms: c = 2 if abs(d) < arms-1 or n < 2 else 3
            if pommel+2 < s < guard and abs(d) <= 1: c = 1 if d else 2
            if s in (pommel, pommel+1, pommel+2) and abs(d) <= 1: c = 3 if d <= 0 else 2
            if c: b.dot(x+i, y+j, c)
    if n == 3:
        for i, j in ((3, 1), (2, 2), (3, 2), (4, 2), (3, 3), (13, 10), (12, 11), (13, 11), (14, 11), (13, 12)): b.dot(x+i, y+j, 3)

def hits(v, m): return f"{v:03d}/{m:03d}"

# A Red Necklace he carries, at the end of a shorter gauge and as high as it is.
NECKLACE = [".222222.", "2......2", "2..11..2", ".213112.", "..1111..", "..1111..", "...11..."]
# The Agate Necklace he has used, beside it: a round, banded stone in brown and gold. A dot
# narrower, so that the two don't touch.
AGATE = ["..333...", ".3...3..", "3.222.3.", ".23212..", ".22112..", ".21122..", "..222..."]

# Half a shield and a red arrow down: 11 wide, so it begins 3 dots left of the others' icons.
CURSE = ["3333.......", "3222..111..", "3222..111..", "3222..111..", "3222..111..", "3222..111..",
         "222.1111111", ".222.11111.", "..22..111..", "...2...1..."]

# The spells that wear off, 8 by 7, each in one palette: the fourth is theirs, with blue,
# green and cream. They keep to one row of tiles, clear of the gold frame.
SPELL_ICONS = [  # as in the enum Spell, then a broken Red Necklace
    (3, ["..2222..", ".222332.", "22223322", "22222222", "22222222", ".222222.", "..2222.."]),   # Green Crystal
    (3, ["..3333..", ".3....3.", "3......3", "3......3", ".331133.", "..1111..", "...11..."]),   # Blue Necklace
    (0, [".2.2..2.", "..3332..", ".333322.", "33333222", ".333221.", "..3221..", ".2..2.2."]),   # Magic Mace
    (3, ["..3333..", ".3....3.", "3......3", "3......3", ".332233.", "..2222..", "...22..."]),   # Green Necklace
    (3, ["..113...", "..113...", ".11113..", ".1.11.3.", "..111...", "..1.3...", ".11.33.."]),   # Figure
    (1, NECKLACE),   # Red Necklace
]

def draw(hp, hp_max, ludder, bells="0200210", weapon=0):
    """Gold frame, the current sword in the middle, and the seven bells.
    bells has one digit per tower, first tower first: 0 still up there, 1 carried, 2 burned."""
    G = (0x27, 0x37)
    b = Bar([(0x0F, 0x17, *G), (0x0F, 0x16, *G), (0x0F, SWORDS[weapon][1], *G), (0x0F, 0x21, 0x2A, 0x37)])
    b.cells(2, 13, 0, 3, 1); b.cells(14, 17, 0, 3, 2); b.cells(18, 31, 2, 3, 1)
    def panel(x0, x1):
        for y in range(3, 30):
            for x in range(x0, x1+1):
                dx, dy = min(x-x0, x1-x), min(y-3, 29-y)
                if dx+dy < 1: continue
                if min(dx, dy) == 0: b.dot(x, y, 3 if y-3 == dy and (x-x0 == dx or dy == 0) else 2)
                elif min(dx, dy) == 1: b.dot(x, y, 2)
        for cx in (x0+2, x1-3):
            for cy in (5, 26): b.rect(cx, cy, cx+1, cy+1, 3)
    panel(8, 111); panel(114, 141); panel(144, 247)
    sword(b, 120, 8, weapon)
    b.text(2, 9, "HP" ); b.text(6, 9, hits(hp, hp_max))
    b.rect(18, 18, 101, 18, 2); b.rect(18, 24, 101, 24, 2); b.rect(17, 19, 17, 23, 2); b.rect(102, 19, 102, 23, 2)
    lit = (hp*82+hp_max-1)//hp_max
    for i in range(82):
        for j in range(4):
            if i < lit: b.dot(19+i, 20+j-0 if j < 3 else 23, 3 if j == 0 else 1)
    b.text(19, 9, "LUDDER"); b.text(27, 9, f"{ludder:03d}")
    for i, state in enumerate(bells): b.art(156+i*12, 18, (BELL_OUT, BELL, FLAME)[int(state)])
    return b


tiles = []


def number(tile):
    if tile not in tiles:
        tiles.append(tile)
    return tiles.index(tile)


def planes(tile):
    return [sum((c >> bit & 1) << (7-x) for x, c in enumerate(row)) for bit in (0, 1) for row in tile]


def listing(values, per_line, form=str):
    values = [form(v) for v in values]
    return "".join("    " + ", ".join(values[i:i+per_line]) + ",\n" for i in range(0, len(values), per_line))


def main():
    blank = draw(0, 100, 0, "0000000", 0)
    names = [number(blank.tile(c, r)) for r in range(4) for c in range(32)]
    digits = [number(draw(0, 100, d, "0000000", 0).tile(29, 1)) for d in range(10)]
    # The gauge starts 3 pixels into column 2 and ends 5 pixels into column 12.
    full = {n: draw(n, 82, 0, "0000000", 0) for n in range(83)}
    gauge = [[number(full[min(n, 5)].tile(2, 2)) for n in range(9)], [number(full[5+n].tile(3, 2)) for n in range(9)],
             [number(full[77+min(n, 5)].tile(12, 2)) for n in range(9)]]
    swords = [number(draw(0, 100, 0, "0000000", w).tile(15+i % 2, 1+i//2)) for w in range(4) for i in range(4)]
    # Bells are 12 pixels apart, so every other one, from the first, straddles two columns.
    bells = [number(draw(0, 100, 0, str(s)*7, 0).tile(19+c, 2+r)) for s in range(3) for r in (0, 1) for c in range(3)]
    # In the bells' place: an icon, then the seconds, one dot to the right and two down.
    bare = draw(0, 100, 0, "", 0)
    empty = [number(bare.tile(22, r)) for r in (2, 3)]
    spells = []
    for palette, rows in SPELL_ICONS:
        b = draw(0, 100, 0, "", 0)
        b.art(152, 17, rows)
        spells.append((palette, number(b.tile(19, 2))))
    b = draw(0, 100, 0, "", 0)
    b.art(22*8, 18, NECKLACE)
    necklace = [number(b.tile(22, r)) for r in (2, 3)]
    b = draw(0, 100, 0, "", 0)
    b.art(22*8, 18, AGATE)
    agate = [number(b.tile(22, r)) for r in (2, 3)]
    curse = []  # first in the row it is beside the panel's frame, and after another spell it isn't
    for col in (19, 23):
        b = draw(0, 100, 0, "", 0)
        b.art(col*8-3, 17, CURSE)
        curse += [number(b.tile(c, r)) for r in (2, 3) for c in (col-1, col)]
    seconds = []
    for red, d in ((red, d) for red in (0, 1) for d in range(10)):
        b = draw(0, 100, 0, "", 0)
        for j, row in enumerate(FONT[str(d)].split()):
            for k, bit in enumerate(row):
                if bit == '1': b.dot(161+k, 18+j, 1 if red else 3 if j < 4 else 2)
        seconds += [number(b.tile(20, r)) for r in (2, 3)]
    byte = lambda v: f"0x{v:02X}"
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../src/game/status_art.c")
    with open(path, "w", newline="\n") as f:
        f.write("/* Made by tools/art/status.py: change the drawing there, not here. */\n#include \"status_art.h\"\n\n")
        f.write("const uint8_t status_palette[4][4] = {\n" + "".join("    { " + ", ".join(map(byte, p)) + " },\n" for p in blank.pal) + "};\n\n")
        f.write("const uint8_t status_steel[4] = { " + ", ".join(byte(w[1]) for w in SWORDS) + " };\n\n")
        f.write("const uint8_t status_block[2 * 16] = {\n" + listing(sum(blank.attr, []), 16) + "};\n\n")
        f.write("const uint8_t status_name[4 * 32] = {\n" + listing(names, 32) + "};\n\n")
        f.write("const uint8_t status_digit[10] = {\n" + listing(digits, 10) + "};\n\n")
        f.write("const uint8_t status_gauge[3][9] = {\n" + "".join("    { " + ", ".join(map(str, g)) + " },\n" for g in gauge) + "};\n\n")
        f.write("const uint8_t status_sword[4 * 4] = {\n" + listing(swords, 4) + "};\n\n")
        f.write("const uint8_t status_bell[3 * 6] = {\n" + listing(bells, 6) + "};\n\n")
        f.write("const uint8_t status_necklace[2] = { " + ", ".join(map(str, necklace)) + " };\n\n")
        f.write("const uint8_t status_agate[2] = { " + ", ".join(map(str, agate)) + " };\n\n")
        f.write("const uint8_t status_empty[2] = { " + ", ".join(map(str, empty)) + " };\n\n")
        f.write("const uint8_t status_spell[6][2] = {\n" + "".join(f"    {{ {p}, {t} }},\n" for p, t in spells) + "};\n\n")
        f.write("const uint8_t status_curse[2 * 4] = {\n" + listing(curse, 4) + "};\n\n")
        f.write("const uint8_t status_second[20][2] = {\n" + "".join(f"    {{ {a}, {b} }},\n" for a, b in zip(seconds[::2], seconds[1::2])) + "};\n\n")
        f.write(f"const uint8_t status_tile[{len(tiles)}][16] = {{\n" + "".join("    { " + ", ".join(map(byte, planes(t))) + " },\n" for t in tiles) + "};\n")
    print(len(tiles), "tiles")


if __name__ == "__main__":
    main()
