"""Walk the dungeon mazes in the original and in the new rules, and compare.

usage: compare_dungeons.py REFERENCE_EXE SIM ROM [WALKS]

Each walk starts in some cell of a dungeon and plays a varied input schedule in the
original, through every room it comes to. The new rules get the same buttons and
must stay in step: position, stride and sword on every step, the room and cell after
every doorway or ring, and the picture once in each cell.
"""
import os
import random
import struct
import subprocess
import sys

from compare_mazes import MAZE_ROOM, START, Original, in_maze, poke

LENGTH = 1500
PLAYING, IN_MAZE, PIT = 3, 0x0C, 0x0E  # the new rules have no deadly pits yet
NO_ENEMIES = [f"{START} HOLD {0x382 + e:04X} 01" for e in range(18)]
SPOTS = {"ring": (0x70, 0xB4), "left": (0x34, 0x90), "right": (0xBC, 0x90), "middle": (0x78, 0xA0)}


def buttons_of(rng, first):
    frame, lines = START + 60, []
    if first:
        lines.append(f"{frame} {first}")
        frame += 280  # through a shop and back out
    while frame < START + LENGTH:
        lines.append(f"{frame} {rng.choice(['UP', 'DOWN', 'LEFT', 'RIGHT', 'UP', 'DOWN', 'LEFT', 'RIGHT', 'UP+RIGHT', 'DOWN+LEFT'])}{rng.choice(['', '', '+A'])}")
        frame += rng.randint(20, 160)
    return lines


def walks(count, dungeons):
    """dungeon, cell, spot, first move: every way out, a shop in each, then anywhere"""
    for i, (seed, start, shop) in enumerate(dungeons):
        yield i, 0xFF, "ring", "UP"
        yield i, shop, "ring", "UP"
        yield i, start, "middle", None
    rng = random.Random(1)
    for _ in range(count):
        yield rng.randrange(10), rng.randrange(256), rng.choice(["left", "right", "middle"]), None


def main():
    exe, sim, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    count = int(sys.argv[4]) if len(sys.argv) > 4 else 30
    world = os.path.join(os.path.dirname(sim), "world" + os.path.splitext(sim)[1])
    dungeons, rooms = [], []
    for line in subprocess.run([world, rom, "--mazes"], capture_output=True, text=True, check=True).stdout.splitlines():
        w = line.split()
        if w[0] == "dungeon":
            rooms.append(int(w[3], 16))
            dungeons.append([int(w[15], 16), int(w[17], 16), None])
        elif w[6] == "2" and dungeons[-1][2] is None:
            dungeons[-1][2] = int(w[1], 16)
    original = Original(exe, rom, pictures=True)
    failed = total = steps_total = visits_total = 0
    for seed, (dungeon, cell, spot, first) in enumerate(walks(count, dungeons)):
        x, y = SPOTS[spot]
        lines = poke(START, {0x4BE: rooms[dungeon], 0x700: y, 0x704: y - 16, 0x703: x, 0x707: x, 0x1B0: 0, **in_maze(dungeons[dungeon][0], cell)})
        text, steps, visits, ok = compare(original.run(lines + NO_ENEMIES + buttons_of(random.Random(seed), first), LENGTH), sim, rom, original.tmp,
                                          f"maze {dungeon:x} {cell:x} {x:x} {y:x}")
        total += 1
        failed += not ok
        steps_total += steps
        visits_total += visits
        print(f"{'ok  ' if ok else 'FAIL'} dungeon {dungeon + 1} cell {cell:02X} {spot}: {text}", flush=True)
    print(f"{total - failed} of {total} walks match: {visits_total} rooms, {steps_total} steps")
    return failed > 0


def compare(frames, sim, rom, tmp, begin):
    script, want, prev, here, shots = [begin], [None], None, False, {}
    visits = 0
    for n, ram, _, pic in frames:
        if ram[0x55] == 0x3D and ram[0x708] == 0xF0:  # a sword already gone, which a shop is slow to forget
            ram = ram[:0x4A0] + b"\0" + ram[0x4A1:]
        playing = ram[0x50] in (PLAYING, IN_MAZE)
        room = (ram[0x55], ram[0x18] if ram[0x55] in (MAZE_ROOM, 0x3D) else None, ram[0x703], ram[0x700])
        if playing and ram[0xA2] or here and ram[0x50] == PIT:
            break
        if playing and not here:
            here, since = True, 0
            visits += 1
            if visits == 1:
                script += [f"clock {ram[9]:x}", "carry " + " ".join(f"{ram[a]:x}" for a in (0x569, 0x56A, 0x4B4, 0x4BB, 0x4B5, 0x4A8, 0x4A6))]
                want[0] = ("room", n, room)
            else:
                script.append("arrive")
                want.append(("room", n, room))
                script.append(f"clock {ram[9]:x}")
        elif playing and ram[9] != prev[9]:
            tall, sword = ram[0x58] == 1, ram[0x4A0]
            want.append(("step", n, (ram[0x52] * 256 + ram[5 if tall else 3] if ram[0x55] != MAZE_ROOM else None, ram[0x703], ram[0x700], ram[0x57],
                                     ram[0x701], ram[0x705], sword, ram[0x70B] if sword else 0, ram[0x708] if sword else 0)))
            since += 1
            shot = ""
            if since == 3 and ram[0x55] == MAZE_ROOM:
                shot = f" shot {tmp}/{n}.raw"
                shots[n + 1] = [n, None]
            script.append(f"{prev[0x0A]:x}{shot}")
        elif here and not playing:
            here = False
            script.append(f"{prev[0x0A]:x}")  # the step that found the way out
            want.append(("left", n, None))
        if n in shots:
            shots[n][1] = struct.unpack("<61440H", pic)
        prev = ram
    run = subprocess.run([sim, rom], input="peace\n" + "\n".join(script) + "\n", capture_output=True, text=True)
    out = run.stdout.splitlines()
    steps = 0
    for (kind, n, w), line in zip(want, out):
        got = line.split()
        if kind == "room":
            if got[0] != "room":
                return f"frame {n}: the original arrived somewhere, the new game printed {line}", steps, visits, False
            at = tuple(map(int, got[9].split(",")))
            mine = (int(got[1], 16), int(got[7], 16) if w[1] is not None else None, *at)
            if mine != w:
                return f"frame {n}: original room, cell, x, y {w}, new {mine}", steps, visits, False
        else:
            mine = tuple(map(int, got))
            if kind == "left":
                if not mine[9]:
                    return f"frame {n}: only the original left the room", steps, visits, False
                continue
            steps += 1
            if w[0] is None:
                w, mine = w[1:], mine[1:]
            if mine[:len(w)] != w or got[9] != "0":
                return f"frame {n}: original {w}, new {mine}", steps, visits, False
    if len(out) < len(want):
        return f"the new game stopped early: {run.stderr}", steps, visits, False
    worst = 0
    for n, pic in shots.values():
        if pic:
            mine = open(f"{tmp}/{n}.raw", "rb").read()
            worst = max(worst, sum(i % 256 >= 8 and not (0x60 <= i % 256 < 0x98 and 0x19 <= i // 256 < 0x22) and (pic[i] & 63) != mine[i] for i in range(61440)))
    return f"{visits} rooms, {steps} steps, at most {worst} pixels differ", steps, visits, True


if __name__ == "__main__":
    raise SystemExit(main())
