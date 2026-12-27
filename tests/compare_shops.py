"""Compare the goods of every shop with the original's.

usage: compare_shops.py REFERENCE_EXE WORLD ROM

WORLD is the built tests/world.c. The original is made to open each of its eight
shops at each of the three stages and to buy each thing there. The item he gets and
what he pays must be ours.
"""
import os
import subprocess
import sys

from compare_mazes import MAZE_ROOM, START, Original, poke

LENGTH = 200
SHOP_ROOM = 0x3D
STAND = (0x54, 0x78, 0x9C)  # under each thing on the counter
COINS = 250


def main():
    exe, world, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    original = Original(exe, rom)
    bad = total = 0
    for line in subprocess.run([world, rom, "--shops"], capture_output=True, text=True, check=True).stdout.splitlines():
        w = line.split()
        shop, stage, place, item, price = int(w[1]), int(w[3]), int(w[5]), int(w[7], 16), int(w[9])
        # In a dungeon, the cell picks the shop: see MazeCell.shop.
        room = {0x55: SHOP_ROOM, 0x18: 0x80 + shop, 0x58: 2, 0x59: 0x94, 0x5A: 0x94, 0x50: 2}
        lines = [f"{START} HOLD 00A9 {stage:02X}", *poke(START, room), *poke(START + 60, {0x9B: COINS}),
                 *(f"{START + 60} HOLD {a:04X} {v:02X}" for a, v in ((0x703, STAND[place]), (0x707, STAND[place]))), f"{START + 80} A", f"{START + 84} -"]
        before = last = None
        for n, ram, _ in original.run(lines, LENGTH):
            if n == START + 75:
                before = bytes(ram[0x170:0x17F])
            last = ram
        got = [a for a, b in zip(last[0x170:0x17F], before) if a != b]
        paid = COINS - last[0x9B]
        total += 1
        if got != [item] or paid != price:
            bad += 1
            print(f"FAIL {line}: original gave {got}, took {paid}")
    print(f"{total - bad} of {total} goods match")
    return bad > 0 or not total


if __name__ == "__main__":
    raise SystemExit(main())
