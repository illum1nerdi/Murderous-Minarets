"""Send the original through every link between rooms and compare arrivals.

usage: compare_links.py REFERENCE_EXE SIM ROM [LINK_OR_ROOM_NAME ...]

With WALK=n in the environment the input schedules are other ones.

For each way out, this pokes the reference build's memory so that it believes the
prince just used that exit, then plays a varied input schedule in the room he
arrives in. The new rules start from the same arrival and must stay in step.
"""
import os
import random
import struct
import subprocess
import sys
import tempfile

from compare_reference import frames

START = 700
FALLING, DEAD, PLUNGE = 0x0E, 6, 7  # the original's state when he steps off a deadly edge, and our two
IN_MAZE, MAZE_ROOM = 0x0C, 0x38  # the original's state while in a dungeon, and the room we count it as
ENEMY_FLAGS = (0x382,)  # nonzero: swords pass through this enemy
KNOWN = {
    (0x1C, 160): "fixed on purpose: the original's door leads back into the same room, ours goes on to 05",
    (0x05, 0x40): "not comparable: the original restarts when sent through this door",
}
SEEN = 900  # frames after START to compare


def exits():
    """name, room, y, x, screen, kind"""
    for room in [*range(0x00, 0x0F), *range(0x16, 0x26), 0x27, *range(0x30, 0x38), 0x39, 0x3A, 0x3B]:
        yield f"{room:02X}", room, 0x50, 0x40, 0, 5
    for room, y, x, screen, kind in [
        (0x1C, 80, 160, 0, 5), (0x1F, 80, 160, 0, 5), (0x26, 80, 80, 0, 5), (0x26, 80, 80, 4, 5),
        (0x28, 200, 80, 1, 5), (0x28, 80, 80, 0, 5), (0x28, 80, 80, 1, 6), (0x28, 80, 80, 1, 5),
        (0x29, 80, 80, 1, 6), (0x29, 80, 80, 1, 5), (0x29, 200, 80, 1, 5), (0x29, 200, 80, 0, 8), (0x29, 200, 80, 1, 8),
        (0x2A, 80, 80, 0, 5), (0x2A, 200, 80, 0, 5), (0x2A, 200, 80, 0, 8), (0x2B, 80, 80, 0, 5), (0x2B, 200, 80, 0, 5),
        (0x2C, 200, 80, 0, 5), (0x2C, 80, 80, 0, 5), (0x2C, 80, 80, 1, 5), (0x2D, 200, 80, 0, 5), (0x2D, 200, 80, 0, 8),
        (0x2D, 80, 80, 0, 6), (0x2D, 80, 80, 0, 5), (0x2D, 80, 80, 3, 5), (0x2E, 80, 80, 0, 5), (0x2E, 200, 80, 0, 5),
        (0x2E, 200, 80, 0, 8), (0x2E, 200, 80, 3, 8), (0x2F, 80, 80, 0, 5), (0x2F, 200, 80, 0, 5), (0x00, 184, 80, 0, 5),
        (0x29, 80, 80, 0, 7), (0x2E, 80, 80, 0, 7),
    ]:
        yield f"{room:02X} y{y} x{x} s{screen} k{kind}", room, y, x, screen, kind
    for room in range(0x00, 0x08):  # falls
        for screen in range(8) if room == 0 else (0, 3):
            for y in (0x50, 0xA0) if room == 0 else (0xA0,):
                yield f"fall {room:02X} s{screen} y{y}", room, y, 80, screen, None
    for room in range(0x08, 0x16):
        for screen in (0, 3) if room < 0x0F else (0,):
            yield f"fall {room:02X} s{screen}", room, 0xA0, 80, screen, None


def schedule(seed, length=SEEN):
    rng = random.Random(seed)
    moves = ["UP", "DOWN", "LEFT", "RIGHT", "UP+RIGHT", "UP+LEFT", "DOWN+RIGHT", "DOWN+LEFT"]
    frame, lines = START + 60, []
    while frame < START + length:
        lines.append(f"{frame} {rng.choice(moves)}{rng.choice(['', '+A'])}")
        frame += rng.randint(8, 70)
    return lines


def main():
    ref, sim, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    wanted = sys.argv[4:]
    tmp = tempfile.mkdtemp()
    log, route = os.path.join(tmp, "log.bin"), os.path.join(tmp, "route.txt")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    failed = total = steps_total = 0
    for seed, (name, room, y, x, screen, kind) in enumerate(exits()):
        if wanted and name not in wanted:
            continue
        pokes = {0x55: room, 0x700: y, 0x704: y - 16, 0x703: x, 0x707: x, 0x52: screen, 0x31F: kind or 0}
        lines = ["300 START", "310 -", "500 START", "510 -", f"{START - 10} HOLD 01B7 20",
                 *(f"{START} HOLD {a + i:04X} 01" for a in ENEMY_FLAGS for i in range(18))]  # nothing can hurt him, and nothing stops his sword
        if room == 0x3B:
            lines.append(f"{START} HOLD 0121 FF")  # play waits for the last boss, so leave him out
        lines += [f"{START} POKE {a:04X} {v:02X}" for a, v in pokes.items()]
        lines += [f"{START} POKE 0050 {4 if kind is None else 9:02X}", *schedule(seed + 1000 * int(os.environ.get("WALK", 0)))]
        open(route, "w").write("\n".join(lines) + "\n")
        subprocess.run([ref, rom, "--headless", "--frames", str(START + SEEN), "--input", route, "--frame-log", log,
                        "--frame-log-frames", f"{START}:{START + SEEN - 1}", "--frame-log-at", "vblank"],
                       env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        total += 1
        ok, text, count = compare(sim, rom, log, tmp, (room, y, x, screen, kind))
        steps_total += count
        failed += not ok
        print(f"{'ok  ' if ok else 'FAIL'} {name}: {text}", flush=True)
    print(f"{total - failed} of {total} links match, {steps_total} steps compared")
    return failed > 0


def compare(sim, rom, log, tmp, source):
    room, y, x, screen, kind = source
    steps, want, prev, first, pic_at = [], [], None, None, {}
    leaving = then = plunge = None
    if (room, x) in KNOWN:
        return True, KNOWN[room, x], 0
    ask = f"where {room:x} {screen:x} {x:x} {y:x} {'fall' if kind is None else f'{kind:x}'}"
    for n, ram, pic in frames(log):
        playing = ram[0x50] == 3
        if leaving:
            if ram[0x50] == IN_MAZE:
                then = (2, MAZE_ROOM, 0, ram[0x703], ram[0x700], ram[0x18])
                break
            if playing:
                then = (ram[0x58], ram[0x55], ram[0x52], ram[0x703], ram[0x700])
                break
        elif not first:
            if playing and prev and prev[0x50] != 3:
                first = ram
                steps = [ask, "peace", f"clock {ram[9]:x}", "carry " + " ".join(f"{ram[a]:x}" for a in (0x569, 0x56A, 0x4B4, 0x4BB, 0x4B5, 0x4A8, 0x4A6))]
        elif playing:
            if ram[0xA2]:
                break
            if ram[9] != prev[9]:
                tall = ram[0x58] == 1
                sword = ram[0x4A0]
                want.append((n, (ram[0x52] * 256 + ram[5 if tall else 3], ram[0x703], ram[0x700], ram[0x57], ram[0x701],
                                 ram[0x705], sword, ram[0x70B] if sword else 0, ram[0x708] if sword else 0)))
                steps.append(f"{prev[0x0A]:x}")
                pic_at[n] = pic
        elif ram[0x50] == FALLING:
            if plunge is None:
                plunge = len(want)
            if ram[9] != prev[9]:
                sword = ram[0x4A0]
                want.append((n, (ram[0x52] * 256 + ram[3], ram[0x703], ram[0x700], ram[0x57], ram[0x701],
                                 ram[0x705], sword, ram[0x70B] if sword else 0, ram[0x708] if sword else 0)))
                steps.append(f"{prev[0x0A]:x}")
                pic_at[n] = pic
        else:
            if plunge is not None:
                steps += ["0"]
            if ram[0x50] != 0x0D:
                break
            leaving = True
            steps += [f"{prev[0x0A]:x}", *["0"] * 300]
        prev = ram
    if not want:
        return False, f"the original never started playing (state {prev[0x50]:02X}, room {prev[0x55]:02X})", 0
    shot = os.path.join(tmp, "shot.raw")
    at = max(0, min(4, len(want) - 2))
    base = 3
    steps[base + at] += f" shot {shot}"
    run = subprocess.run([sim, rom], input="\n".join(steps) + "\n", capture_output=True, text=True)
    out = run.stdout.splitlines()
    if run.returncode or not out or out[0].startswith("closed"):
        return False, "closed in the new game" if out else f"sim failed: {run.stderr}", 0
    here = f"room {first[0x55]:02X} mode {first[0x58]} screen {first[0x52]} at {first[0x703]},{first[0x700]}"
    if out[0] != here:
        return False, f"original {here}, new {out[0]}", 0
    got = [tuple(map(int, line.split())) for line in out[1:]]
    for i, (g, (n, w)) in enumerate(zip(got, want)):
        if g[:9] != w or g[9] != (PLUNGE if plunge is not None and i >= plunge else 0):
            return False, f"{here}: step {i} of {len(want)}, input {steps[base + i][:2]}, original {w}, new {g[:10]}", i
    mine, ref = open(shot, "rb").read(), struct.unpack("<61440H", pic_at[want[min(at + 1, len(want) - 1)][0]])
    # The health at the top is gone: the new game shows it in the status bar.
    diff = sum(i % 256 >= 8 and not (0x60 <= i % 256 < 0x98 and 0x19 <= i // 256 < 0x22) and (ref[i] & 63) != mine[i] for i in range(61440))
    note = f"{here}: {len(want)} steps, {diff} pixels differ"
    if plunge is not None:
        note += f", falls to his death in {len(want) - plunge}"
        if len(got) > len(want) and got[len(want)][9] != DEAD:
            return False, note + ", but not in the new game", len(want)
    if leaving:
        after = got[len(want):]
        if not after[0][9]:
            return False, note + ", but the original left the room here", len(want)
        landed = next((g for g in after if not g[9]), None)
        mine = landed and (landed[10], landed[11], landed[13], landed[1], landed[2])
        if then and then[1] == MAZE_ROOM and mine:
            mine = (*mine, landed[15])
        if then and mine != then:
            return False, f"{note}, then original went to {then}, new {mine}", len(want)
        note += f", then on to room {then[1]:02X}" if then else ", then left"
    return True, note, len(want)


if __name__ == "__main__":
    raise SystemExit(main())
