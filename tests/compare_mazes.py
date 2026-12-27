"""Compare the ten dungeon mazes with the original's.

usage: compare_mazes.py REFERENCE_EXE WORLD ROM

WORLD is the built tests/world.c. Four checks:
- entrances: the original is sent through each dungeon entrance, and must pick the
  same starting number and cell
- cells: it is made to draw all 256 cells of each dungeon, and the doors and
  furniture in the picture must be the ones maze_cell gives
- enemies: once drawn, the kind, places and colors of the cell's enemies must be the
  ones maze_enemies gives
- ways out: from the last cell of each dungeon the prince steps on the ring, and
  must come up in the room the map says
"""
import os
import subprocess
import sys
import tempfile

import struct

START = 700
STEP = 36  # frames allowed for drawing one cell
MAZE_ROOM = 0x38


def frames(path, pictures=False):
    with open(path, "rb") as f:
        f.read(12)
        while len(head := f.read(36)) == 36:
            n, _, _, ram, ciram, cart, chr_, pic, audio = struct.unpack("<9I", head)
            f.read(32 + 256)
            memory, names = f.read(ram), f.read(ciram)
            f.seek(cart + chr_, 1)
            if pictures:
                yield n, memory, names, f.read(pic)
                f.seek(audio, 1)
            else:
                yield n, memory, names
                f.seek(pic + audio, 1)


class Original:
    def __init__(self, exe, rom, pictures=False, safe=True):
        self.pictures = pictures
        self.safe = [f"{START - 10} HOLD 01B7 20"] if safe else []  # nothing can hurt him
        self.exe, self.rom, self.tmp = exe, rom, tempfile.mkdtemp()

    def run(self, lines, length):
        log, route = os.path.join(self.tmp, "log.bin"), os.path.join(self.tmp, "route.txt")
        with open(route, "w") as f:
            f.write("\n".join(["300 START", "310 -", "500 START", "510 -", *self.safe, *lines]) + "\n")
        subprocess.run([self.exe, self.rom, "--headless", "--frames", str(START + length), "--input", route, "--frame-log", log,
                        "--frame-log-frames", f"{START}:{START + length - 1}", "--frame-log-at", "vblank"],
                       env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        yield from frames(log, self.pictures)
        os.remove(log)


def poke(frame, values):
    return [f"{frame} POKE {a:04X} {v:02X}" for a, v in values.items()]


def in_maze(seed, cell):
    return {0x55: MAZE_ROOM, 0x58: 2, 0x16: seed, 0x18: cell, 0x50: 0x0B}


def picture(names):
    """The doors (up, right, down, left) and furniture drawn in a name table."""
    at = lambda row, col: names[row * 32 + col]
    doors = (at(11, 15) == 0x24, any(at(r, 28) == 0x24 or at(r, 27) == 0x24 for r in range(14, 21)), at(24, 14) == 0x24,
             any(at(r, 3) == 0x24 or at(r, 4) == 0x24 for r in range(14, 21)))
    if at(19, 13) == 0x30:
        return doors, "ring"
    tiles = set(names[5 * 32:23 * 32])
    return doors, "pillars" if 0x88 in tiles else "windows" if 0xF4 in tiles else "plain"


def enemies_match(ram, enemies):
    """Whether these are the enemies on the screen, before their first move."""
    kind, spots, helpers_from, helpers, colors = enemies
    spot = lambda i: (ram[0x322 + i], ram[0x362 + i])
    long = helpers and helpers_from == len(spots)
    marks = len(spots) + (len(helpers) if long else 0)  # the slots after the enemies, for the fires of ITEM_FIRE_MAGIC
    return (ram[0x121:0x121 + len(spots)] == bytes([kind] * len(spots)) and ram[0x121 + marks] == 0x1B and ram[0x45:0x48] == colors
            and [spot(i) for i in range(len(spots))] == spots
            and (long or [spot(helpers_from + i) for i in range(len(helpers))] == helpers))


def main():
    exe, world, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    original = Original(exe, rom)
    dungeons = []
    for line in subprocess.run([world, rom, "--mazes"], capture_output=True, text=True, check=True).stdout.splitlines():
        w = line.split()
        if w[0] == "dungeon":
            to_room, to_screen = w[13].split(".")
            dungeons.append(dict(room=int(w[3], 16), screen=int(w[5]), to=(int(to_room, 16), int(to_screen)), seed=int(w[15], 16),
                                 start=int(w[17], 16), cells=[], enemies=[]))
        else:
            e = w.index("enemies")
            h = w.index("helpers")
            spots = lambda part: [tuple(map(int, s.split(","))) for s in part]
            dungeons[-1]["enemies"].append((int(w[e + 1], 16), spots(w[e + 5:h]), int(w[h + 1]), spots(w[h + 2:]), bytes.fromhex(w[e + 3])))
            dungeons[-1]["cells"].append((tuple(c == "1" for c in w[2]), "ring" if w[6] != "0" else ["plain", "pillars", "windows"][int(w[4])]))
    bad = 0
    for i, d in enumerate(dungeons, 1):
        problems = []

        # The entrance, with all seven bells burned so that none leads to a shop.
        kind, y = (7, 0x90) if d["room"] >= 0x28 else (5, 0x90)
        lines = poke(START, {0x1B4: 7, 0x55: d["room"], 0x700: y, 0x704: y - 16, 0x703: 0x60, 0x707: 0x60, 0x52: d["screen"], 0x31F: kind, 0x50: 9})
        got = next(((ram[0x16], ram[0x18]) for n, ram, _ in original.run(lines, 60) if ram[0x55] == MAZE_ROOM and ram[0x50] in (0x0B, 0x0C)), None)
        if got != (d["seed"], d["start"]):
            problems.append(f"entrance: original {got}, new {d['seed'], d['start']}")

        lines = [x for cell in range(256) for x in poke(START + cell * STEP, in_maze(d["seed"], cell))]
        wrong = seen = 0
        settled = set()  # cells whose enemies were seen where we put them
        for n, ram, names in original.run(lines, 256 * STEP):
            cell, step = divmod(n - START, STEP)
            if cell < 256 and ram[0x18] == cell and enemies_match(ram, d["enemies"][cell]):
                settled.add(cell)
            if step == STEP - 1 and cell < 256:
                seen += 1
                if ram[0x18] != cell or picture(names) != d["cells"][cell]:
                    wrong += 1
                    if wrong <= 3:
                        problems.append(f"cell {cell:02X}: original {picture(names)}, new {d['cells'][cell]}")
        if wrong or seen != 256:
            problems.append(f"{wrong} of {seen} cells differ")

        if len(settled) != 256:
            problems.append(f"enemies differ in {256 - len(settled)} cells, such as {next(c for c in range(256) if c not in settled):02X}")

        # Onto the ring in the last cell.
        lines = poke(START, {0x4BE: d["room"], 0x700: 0xB4, 0x704: 0xA4, 0x703: 0x70, 0x707: 0x70, **in_maze(d["seed"], 0xFF)})
        lines += [f"{START + 60} UP"] + [f"{START} HOLD {0x382 + e:04X} 01" for e in range(18)]
        got = next(((ram[0x55], ram[0x52]) for n, ram, _ in original.run(lines, 500) if ram[0x55] != MAZE_ROOM and ram[0x50] == 3 and n > START + 60), None)
        if got != d["to"]:
            problems.append(f"way out: original {got}, new {d['to']}")
        bad += bool(problems)
        print(f"dungeon {i}: " + ("; ".join(problems) or "entrance, 256 cells, their enemies and way out identical"), flush=True)
    return bad > 0


if __name__ == "__main__":
    raise SystemExit(main())
