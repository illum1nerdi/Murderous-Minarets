"""Make the Japanese release's cyc_seeds.txt from the USA one's.

usage: japanese_seeds.py cyc_seeds.txt OUT

The code is the same but for a few places, only lower in bank 0; src/game/rom.c has the
same table for the data. Seeds in the places that differ are left out.
"""
import sys

# up to this address in the USA release: how much lower it is in the Japanese one
LOWER = [(0xA23E, 0), (0xA254, None), (0xA2DE, -19), (0xA556, None), (0xE5C1, 66), (0xE5EB, None), (0xF2C0, 76),
         (0xF2C4, None), (0xF576, 75), (0xF596, None), (0xFBEC, 102), (0x10000, 0)]


def main():
    with open(sys.argv[1]) as f, open(sys.argv[2], "w") as out:
        for line in f:
            if line.startswith("4k:0") and int(line[3:5], 16) < 8:
                _, _, rest = line.split(":")
                at = int(rest[:4], 16)
                lower = next(by for end, by in LOWER if at < end)
                if lower is None:
                    continue
                at -= lower
                line = f"4k:{at - 0x8000 >> 12:02X}:{at:04X}{rest[4:]}"
            out.write(line)


main()
