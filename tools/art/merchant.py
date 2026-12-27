"""Makes src/game/merchant_art.c: the new colors for the original's merchant.

    python tools/art/merchant.py ROM_PICTURES PAINT

His shape stays the original's, and that is only in the ROM. So this writes, for each
pixel, what has to be added to the original's color to get the new one; without the ROM
it shows nothing. PAINT is the repainted sprite as Python (REPAINT in it), which is kept
out of the repository with the other mockups. ROM_PICTURES is what "menu_check ROM
--merchant" prints: his two pictures as the original has them, one digit a pixel.
"""
import os
import runpy
import sys

COLORS = '.kmprgc'


def main():
    original = open(sys.argv[1]).read().split()
    paint = runpy.run_path(sys.argv[2])['REPAINT']
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src/game/merchant_art.c')
    with open(path, 'w', newline='\n') as f:
        f.write('/* Made by tools/art/merchant.py: change the drawing there, not here. */\n#include "menu_art.h"\n\n')
        f.write('const uint8_t merchant_color[MERCHANT_COLORS] = { 0, 0x0F, 0x13, 0x23, 0x16, 0x27, 0x37 };\n\n')
        f.write('const char merchant_change[2][32][17] = {\n')
        for n, picture in enumerate(paint):
            f.write('    {\n')
            for y, row in enumerate(picture):
                old = original[n*32+y]
                assert all((o == '0') == (c == '.') for o, c in zip(old, row)), 'the outline must stay the same'
                f.write('        "' + ''.join(str((COLORS.index(c)-int(o)) % len(COLORS)) for o, c in zip(old, row)) + '",\n')
            f.write('    },\n')
        f.write('};\n')


if __name__ == '__main__':
    main()
