"""Use every item in the original and in the new rules, and compare what it does.

usage: compare_items.py REFERENCE_EXE SIM ROM [ITEM ...]

Each item (in hex, as in items.h) is put in the prince's hands and used from the
original's own item screen, in rooms with live enemies. Play goes on from there with
varied input, and must stay in step as in compare_enemies.py: the prince, his health
and coins, both swords, the enemies, the spells and his defense. The scrolls that
take him away and the ones for the dungeons must bring him to the same place.
"""
import os
import random
import subprocess
import sys

from compare_enemies import enemy, excuse, prince
from compare_mazes import START, Original, in_maze, poke

LENGTH = 1500
PLAYING, LOADING, IN_MAZE = 3, 2, 0x0C
OPEN, USE, CLOSE, GO_ON = START + 90, START + 150, START + 210, START + 240
ITEMS = range(0x02, 0x2F)
UNWORN = (5, 9)  # the original's numbers for no shield and no armor
FAR = (0x20, 0x21)
DUNGEON = (0x1E, 0x1F)
# name, and what the original is told so that he arrives there: see compare_links.py
ROOMS = [("28 from 26", dict(room=0x26, y=80, x=80, screen=0, kind=5)), ("29 from 28", dict(room=0x28, y=80, x=80, screen=0, kind=5)),
         ("26 from 28", dict(room=0x28, y=200, x=80, screen=1, kind=5))]
# The Magic Key's gates, coming in between them and from the side, with the key used there or before.
KEY = 0x11
GATES = [(f"2C from {name}{', used before' if key else ''}", dict(way, key=key)) for key in (0, 1) for name, way in [
    ("2D", dict(room=0x2D, y=200, x=80, screen=0, kind=5)), ("2B", dict(room=0x2B, y=80, x=80, screen=0, kind=5))]]
SPELLS = (0x4DA, 0x4DB, 0x4DC, 0x578, 0x4FB)


def use(item):
    return [f"{START + 80} -", f"{START + 85} POKE 0176 {item:02X}", f"{OPEN} SELECT", f"{OPEN + 4} -", f"{USE} A", f"{USE + 4} -",
            f"{CLOSE} SELECT", f"{CLOSE + 4} -"]


def play(seed):
    rng, frame, lines = random.Random(seed), GO_ON, []
    while frame < START + LENGTH:
        way = rng.choice(["UP", "DOWN", "LEFT", "RIGHT", "UP+RIGHT", "UP+LEFT", "DOWN+RIGHT", "DOWN+LEFT"])
        lines.append(f"{frame} {way}{rng.choice(['', '+A', '+A', '+B'])}")
        frame += rng.randint(4, 40)
    return lines


def state(ram):
    second = ram[0x4A1]
    return (ram[0x99] * 256 + ram[0x9A], ram[0x1B2] * 256 + ram[0x1B3], ram[0x9B], ram[0xA2]), (
        second, ram[0x70F] if second else 0, ram[0x70C] if second else 0, ram[0x185], *(ram[a] for a in SPELLS))


def follow(original, sim, rom, item, way, seed):
    pokes = {0x55: way["room"], 0x700: way["y"], 0x704: way["y"] - 16, 0x703: way["x"], 0x707: way["x"], 0x52: way["screen"], 0x31F: way["kind"], 0x50: 9}
    if way.get("key"):
        pokes[0x1B5] = 1
    lines = [*poke(START, pokes), *use(item), *play(seed)]
    steps, want, prev, first, paused, ended = [], [], None, None, False, "the end"
    for n, ram, _ in original.run(lines, LENGTH):
        playing = ram[0x50] == PLAYING
        if not first:
            if playing and prev and prev[0x50] != PLAYING:
                first = ram
                steps = [*([f"item {KEY:x}"] if way.get("key") else []), f"where {way['room']:x} {way['screen']:x} {way['x']:x} {way['y']:x} {way['kind']:x}", f"clock {ram[9]:x}",
                         "carry " + " ".join(f"{ram[a]:x}" for a in (0x569, 0x56A, 0x4B4, 0x4BB, 0x4B5, 0x4A8, 0x4A6)),
                         f"mace {ram[0x149]:x} {ram[0x14D]:x}"]
        elif not playing:
            if 0x0F <= ram[0x50] <= 0x12:
                paused = True
            else:
                ended = f"state {ram[0x50]:02X}"
                break
        elif paused:
            if ram[9] == prev[9] or prev[0x50] != PLAYING:
                prev = ram
                continue  # the first tick after the item screen is an empty one
            paused = False
            steps += [f"item {item:x}", f"clock {ram[9]:x}"]
        elif ram[9] != prev[9]:
            want.append((n, prince(ram), *state(ram), ram))
            steps.append(f"{prev[0x0A]:x} {prev[0x08]:x}")
        prev = ram
    given = [i for i, s in enumerate(steps) if s[0] not in "wcmi"]
    nudged = set()
    while True:
        out = subprocess.run([sim, rom, "--items"], input="\n".join(steps) + "\n", capture_output=True, text=True).stdout.splitlines()[1:]
        bad = difference(out, want)
        if not bad:
            break
        i, text = bad
        ram = want[i][-1]
        end = excuse(want[i - 1][-1] if i else first, ram, out[i * 3 + 1])
        if not end and i and want[i - 1][-1][0x578] and ram[0xA2] == 1:
            end = "a weak hit with the green necklace, deadly in the original"
        if not end and text.startswith("enemy") and want[i - 1][-1][0x713 + 4 * int(text.split()[1])] >= 0xF3:
            end = "an enemy at the edge of the picture, where the original looks for walls at the other edge"
        if end:
            want, ended = want[:i], end
            break
        if i in nudged:
            return False, f"step {i} of {len(want)} (frame {want[i][0]}, input {steps[given[i]]}), {text}"
        nudged.add(i)
        pad, roll = steps[given[i]].split()
        steps[given[i]] = f"{pad} {(int(roll, 16) + 1) & 255:x}"
    return True, f"{len(want)} steps, up to {ended}"


def difference(out, want):
    for i, (_, who, health, more, ram) in enumerate(want):
        mine, parts, extra = tuple(map(int, out[i * 3].split()))[:9], out[i * 3 + 1].split(" | "), tuple(map(int, out[i * 3 + 2].split()))
        if mine != who:
            return i, f"prince: original {who}, new {mine}"
        for part in parts[1:]:
            f = part.split()
            got, ref = tuple(map(int, f[2:])), enemy(ram, int(f[0]))
            if got[0] == ref[0] == 1:
                if f[1] in ("FE", "FF"):
                    continue  # as in compare_enemies.py
                got, ref = got[:3] + got[4:], ref[:3] + ref[4:]
            if got != ref:
                return i, f"enemy {f[0]} of kind {f[1]}: original {ref}, new {got}"
        if tuple(map(int, parts[0].split())) != health:
            return i, f"health, most health, coins, hurt: original {health}, new {parts[0]}"
        if extra != more:
            return i, f"second sword, defense, spells: original {more}, new {extra}"
    return None


def place(ram):
    return f"room {ram[0x55]:02X} mode {ram[0x58]} screen {ram[0x52]}", f"at {ram[0x703]},{ram[0x700]}"


def travel(original, sim, rom, item, begin, dungeon):
    """Where the original ends up, and where we do."""
    lines = [*poke(START, begin), *use(item)]
    last = None
    for n, ram, _ in original.run(lines, 500):
        if n > CLOSE + 9 and (ram[0x50] in (PLAYING, IN_MAZE)) and last and last[0x50] not in (PLAYING, IN_MAZE) and (last[0x50] == LOADING or dungeon):
            last = ram
            break
        last = ram
    script = [f"maze 0 {begin[0x18]:x} {last[0x703]:x} {last[0x700]:x}"] if dungeon else []
    out = subprocess.run([sim, rom], input="\n".join([*script, f"clock {last[0x18]:x}", f"item {item:x}", "arrive"]) + "\n", capture_output=True, text=True).stdout.splitlines()
    want = " ".join([place(last)[0], f"cell {last[0x18]:02X}" if dungeon else out[-1][out[-1].index("cell"):][:7], place(last)[1], "leaving 0"])
    return out[-1] == want, f"original {want}, new {out[-1]}"


def main():
    exe, sim, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    items = [int(a, 16) for a in sys.argv[4:]] or ITEMS
    original = Original(exe, rom, safe=False)
    failed = total = 0
    for item in items:
        results = []
        if item in FAR:
            results.append(("from the hall", *travel(original, sim, rom, item, {}, False)))
            results.append(("from a dungeon", *travel(original, sim, rom, item, in_maze(0x40, 0x35), False)))
        elif item in DUNGEON:
            results.append(("in a dungeon", *travel(original, sim, rom, item, in_maze(0x40, 0x35), True)))
        elif item not in UNWORN:
            for i, (name, way) in enumerate(ROOMS + (GATES if item == KEY else [])):
                results.append((name, *follow(original, sim, rom, item, way, item * 10 + i)))
        for name, ok, text in results:
            total += 1
            failed += not ok
            print(f"{'ok  ' if ok else 'FAIL'} item {item:02X} {name}: {text}", flush=True)
    print(f"{total - failed} of {total} match")
    return failed > 0


if __name__ == "__main__":
    raise SystemExit(main())
