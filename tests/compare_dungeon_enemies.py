"""Fight in the dungeons' cells in the original and in the new rules together.

usage: compare_dungeon_enemies.py REFERENCE_EXE SIM ROM [-n CELLS] [--sword N] [--kind KIND] [--peace] [--item ITEM]

Works like compare_enemies.py: the original's random numbers are given to the new
rules, and every step compares the prince and every enemy. For each kind of enemy it
takes some cells of any dungeon. compare_mazes.py checks where the enemies start.
In its first steps in a cell the original's enemies look at the floor of the last
one, so the two are compared from the enemies' places a few steps in.
"""
import argparse
import os
import random
import subprocess
import tempfile

from compare_enemies import asked, difference, enemy, excuse, pieces_of, prince
from compare_mazes import MAZE_ROOM, START, frames, in_maze, poke

LENGTH, HEALTH, IN_MAZE, SETTLED = 900, 500, 0x0C, 3
# What using an item does to the original: the place of its bit, the bit, the place of its clock.
SPELLS = {0x15: (0x1B5, 0x10, 0x4FB), 0x1C: (0x1B7, 0x10, 0x4DA), 0x23: (0x1B7, 0x20, 0x4DB), 0x24: (0x1B5, 0x04, 0x578)}
SHOT, SLAIN, FLYING, WORM = 19, 0x3C2, 0xB8, 0x1C


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("reference")
    ap.add_argument("sim")
    ap.add_argument("rom")
    ap.add_argument("-n", type=int, default=3, help="cells for each kind")
    ap.add_argument("--sword", type=int, default=0, help="0 to 3; with a better sword more enemies die")
    ap.add_argument("--kind", type=lambda s: int(s, 16), help="only this one")
    ap.add_argument("--peace", action="store_true", help="never swing the sword")
    ap.add_argument("--item", type=lambda s: int(s, 16), choices=SPELLS, help="used as he comes in: 15 Figure, 1C Green Crystal, 23 and 24 the necklaces")
    a = ap.parse_args()
    ref, sim, rom = map(os.path.abspath, (a.reference, a.sim, a.rom))
    world = os.path.join(os.path.dirname(sim), "world" + os.path.splitext(sim)[1])
    seeds, cells = [], {}
    for line in subprocess.run([world, rom, "--mazes"], capture_output=True, text=True, check=True).stdout.splitlines():
        w = line.split()
        if w[0] == "dungeon":
            seeds.append(int(w[15], 16))
        else:
            cells.setdefault(int(w[10], 16), []).append((len(seeds) - 1, int(w[1], 16)))
    failed = runs = total = 0
    seen = dict.fromkeys(("hits taken", "enemies slain", "pickups", "shots"), 0)
    for kind in sorted(cells) if a.kind is None else [a.kind]:
        rng = random.Random(kind * 10 + a.sword)
        for dungeon, cell in rng.sample(cells[kind], min(a.n, len(cells[kind]))):
            ok, text, count = compare(ref, sim, rom, seeds[dungeon], dungeon, cell, kind, a.sword, a.peace, a.item, rng, seen)
            runs += 1
            total += count
            failed += not ok
            print(f"{'ok  ' if ok else 'FAIL'} kind {kind:02X}, dungeon {dungeon + 1} cell {cell:02X}: {text}", flush=True)
    print(f"{runs - failed} of {runs} cells match, {total} steps compared; {seen}")
    return failed > 0


def schedule(rng, peace):
    """Mostly swinging the sword about the middle, so that he stays in the cell."""
    frame, lines = START + 30, []
    while frame < START + LENGTH:
        way = rng.choice(["UP", "DOWN", "LEFT", "RIGHT", "UP+RIGHT", "DOWN+LEFT", "UP+LEFT", "DOWN+RIGHT"])
        swing, stand = rng.choice(["", "+A"]), rng.choice(["-", "A"])
        lines += [f"{frame} {way}{'' if peace else swing}", f"{frame + rng.randint(8, 40)} {'-' if peace else stand}"]
        frame += rng.randint(42, 70)
    return lines


def play(ref, rom, lines):
    with tempfile.TemporaryDirectory() as tmp:
        log, route = os.path.join(tmp, "log.bin"), os.path.join(tmp, "route.txt")
        with open(route, "w") as f:
            f.write("\n".join(["300 START", "310 -", "500 START", "510 -", *lines]) + "\n")
        subprocess.run([ref, rom, "--headless", "--frames", str(START + LENGTH), "--input", route, "--frame-log", log,
                        "--frame-log-frames", f"{START}:{START + LENGTH - 1}", "--frame-log-at", "vblank"],
                       env=dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy"),
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return list(frames(log))


def compare(ref, sim, rom, seed, dungeon, cell, kind, sword, peace, item, rng, seen):
    x, y = (0x50, 0xA0) if kind == WORM else rng.choice([(0x60, 0xA8), (0x90, 0xA8), (0x78, 0xA0)])
    start = {0x700: y, 0x704: y - 16, 0x703: x, 0x707: x, 0x1B7: sword << 6, 0x99: HEALTH >> 8, 0x9A: HEALTH & 255,
             0x1B2: HEALTH >> 8, 0x1B3: HEALTH & 255, **in_maze(seed, cell)}
    if item:
        at, bit, clock = SPELLS[item]
        start.update({at: start.get(at, 0) | bit, clock: 1})
    steps, want, prev, first, count, sounds, pieces = [], [], None, None, 0, [0, 0], pieces_of(rom)
    for n, ram, _ in play(ref, rom, poke(START, start) + schedule(rng, peace)):
        if first:
            sounds = [asked(ram, prev, at, pieces) or sounds[at == 0] for at in (16, 0)]
        if ram[0x50] != IN_MAZE or ram[0x55] != MAZE_ROOM:
            if first:
                break
        elif not first:
            first = ram
            steps = [f"maze {dungeon:x} {cell:x} {x:x} {y:x}", f"clock {ram[9]:x}", f"sword {sword:x}", f"health {HEALTH:x} {HEALTH:x}", *([f"item {item:x}"] if item else []),
                     "carry " + " ".join(f"{ram[a]:x}" for a in (0x569, 0x56A, 0x4B4, 0x4BB, 0x4B5, 0x4A8, 0x4A6))]
        elif ram[9] != prev[9]:
            count += 1
            steps.append(f"{prev[0x0A]:x} {prev[0x08]:x}")
            if want or count > SETTLED:
                want.append((n, prince(ram), (ram[0x99] * 256 + ram[0x9A], ram[0x1B2] * 256 + ram[0x1B3], ram[0x9B], ram[0xA2], *sounds), ram))
            elif count == SETTLED:
                if ram[FLYING] or ram[0x0C] or ram[0xA2]:
                    return True, "the fight began too soon to compare", 0
                settled = ram
                for i in range(20):
                    e = enemy(ram, i)
                    steps.append(f"enemy {i:x} {e[7]:x} {e[8]:x} {e[10]:x} {e[11]:x} {e[12]:x} {e[5]:x} {e[3]:x}")
                steps.append(f"shot {ram[0x56E]:x} {ram[0x56D]:x}")
                head = len(steps)
            sounds = [0, 0]
        prev = ram
    if not want:
        return True, "he left at once", 0
    note, nudged = "", 0
    while True:
        out = subprocess.run([sim, rom, "--enemies"], input="\n".join(steps) + "\n", capture_output=True, text=True).stdout.splitlines()
        out = [out[0], *out[1 + SETTLED * 2:]]
        found = [difference([line if i % 2 else without_shot(line) for i, line in enumerate(out)], want), shots_differ(out, want)]
        if found == [None, None]:
            break
        i, text = min((bad for bad in found if bad), key=lambda bad: bad[0])
        n, ram = want[i][0], want[i][3]
        before = want[i - 1][3] if i else settled
        pad, roll = steps[head + i].split()[:2]
        end = excuse(before, ram, out[2 + i * 2])
        if end:
            want, note = want[:i], f" (up to {end})"
            break
        if steps[head + i].endswith("+"):
            return False, f"step {i} of {len(want)} (frame {n}, clock {(ram[9] - 1) & 255:02X}, input {pad}, roll {roll}), {text}", i
        steps[head + i] = f"{pad} {(int(roll, 16) + 1) & 255:x} +"  # as in compare_enemies.py
        nudged += 1
    for (_, _, _, before), (_, _, state, ram) in zip(want, want[1:]):
        seen["hits taken"] += state[3] == 1
        seen["shots"] += ram[FLYING] > before[FLYING]
        seen["enemies slain"] += sum(ram[SLAIN + k] > before[SLAIN + k] for k in range(18))
        seen["pickups"] += sum(before[0x542 + k] > 0 and ram[0x542 + k] == 0 and before[0x402 + k] < 0xEF for k in range(18))
    return True, f"{len(want)} steps, {nudged} random numbers one higher{note}", len(want)


def without_shot(line):
    return " | ".join(part for part in line.split(" | ") if not part.startswith(f"{SHOT} "))


def shots_differ(out, want):
    for i, (_, _, _, ram) in enumerate(want):
        mine = [tuple(map(int, part.split()[2:6])) + tuple(map(int, part.split()[9:13]))
                for part in out[2 + i * 2].split(" | ") if part.startswith(f"{SHOT} ") and part.split()[9] != "240"]  # 240 is none
        e = enemy(ram, SHOT)
        theirs = [e[:4] + e[7:11]] if ram[FLYING] else []
        if mine != theirs:
            return i, f"shot: original {theirs}, new {mine}"
    return None


if __name__ == "__main__":
    raise SystemExit(main())
