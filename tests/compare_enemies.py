"""Play through rooms full of enemies in the original and the new rules together.

usage: compare_enemies.py REFERENCE_EXE SIM ROM [-n RUNS] [--sword N] [LINK_NAME ...]

Works like compare_links.py, but the enemies are live. The original's random
numbers are recorded and given to the new rules, so that everything else can be
compared at each step: the prince, his health and coins, and every enemy.
"""
import argparse
import os
import subprocess
import tempfile

from compare_links import START, exits, schedule
from compare_reference import frames

LENGTH = 1500
ROOMS = [*range(0x0F), *range(0x16, 0x26), *range(0x26, 0x30)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("reference")
    ap.add_argument("sim")
    ap.add_argument("rom")
    ap.add_argument("names", nargs="*")
    ap.add_argument("-n", type=int, default=1, help="runs for each link, with different input")
    ap.add_argument("--sword", type=int, default=0, help="0 to 3; with a better sword more enemies die")
    ap.add_argument("--bells", type=int, default=0, help="how many are burned; at 3 and at 5 other enemies move in")
    a = ap.parse_args()
    burned = (1 << a.bells) - 1
    ref, sim, rom = map(os.path.abspath, (a.reference, a.sim, a.rom))
    tmp = tempfile.mkdtemp()
    log, route = os.path.join(tmp, "log.bin"), os.path.join(tmp, "route.txt")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    failed = runs = total = 0
    seen = {"hits taken": 0, "enemies slain": 0, "pickups": 0, "hearts": 0}
    for number, (name, room, y, x, screen, kind) in enumerate(exits()):
        if a.names and name not in a.names:
            continue
        for run in range(a.n):
            pokes = {0x55: room, 0x700: y, 0x704: y - 16, 0x703: x, 0x707: x, 0x52: screen, 0x31F: kind or 0, 0x1B7: a.sword << 6,
                     0x97: a.bells, 0xA9: 0 if a.bells < 3 else 1 if a.bells < 5 else 2}
            lines = ["300 START", "310 -", "500 START", "510 -"]
            lines += [f"{START} POKE {at:04X} {v:02X}" for at, v in pokes.items()]
            lines += [f"{START} POKE 0050 {4 if kind is None else 9:02X}", *schedule(number * 100 + run, LENGTH)]
            open(route, "w").write("\n".join(lines) + "\n")
            subprocess.run([ref, rom, "--headless", "--frames", str(START + LENGTH), "--input", route, "--frame-log", log,
                            "--frame-log-frames", f"{START}:{START + LENGTH - 1}", "--frame-log-at", "vblank"],
                           env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            result = compare(sim, rom, log, (room, y, x, screen, kind), burned, seen)
            if result is None:
                break
            ok, text, count = result
            runs += 1
            total += count
            failed += not ok
            print(f"{'ok  ' if ok else 'FAIL'} {name} #{run}: {text}", flush=True)
    print(f"{runs - failed} of {runs} runs match, {total} steps compared; {seen}")
    return failed > 0


def prince(ram):
    tall, sword = ram[0x58] == 1, ram[0x4A0]
    return (ram[0x52] * 256 + ram[5 if tall else 3], ram[0x703], ram[0x700], ram[0x57], ram[0x701], ram[0x705], sword,
            ram[0x70B] if sword else 0, ram[0x708] if sword else 0)


def enemy(ram, i):
    """hidden, view x, view y, frame, stun, health, drop, screen, x, page, y, timer, heading"""
    at, hidden = 0x710 + i * 4, ram[0x382 + i] != 0
    return (int(hidden), 0 if hidden else ram[at + 3], 0 if hidden else ram[at], ram[at + 1], ram[at + 2], ram[0x521 + i], ram[0x542 + i],
            ram[0x302 + i], ram[0x322 + i], ram[0x342 + i], ram[0x362 + i], ram[0x4C2 + i], ram[0x4E2 + i])


def compare(sim, rom, log, source, burned, seen):
    room, y, x, screen, kind = source
    steps, want, prev, first = [], [], None, None
    for n, ram, _ in frames(log):
        playing = ram[0x50] == 3
        if not first:
            if playing and prev and prev[0x50] != 3:
                if ram[0x55] not in ROOMS:
                    return None
                first = ram
                steps = [f"bells {burned:x}", f"where {room:x} {screen:x} {x:x} {y:x} {'fall' if kind is None else f'{kind:x}'}", f"clock {ram[9]:x}", f"sword {ram[0x1B7] >> 6:x}", f"shot {ram[0x56E]:x} {ram[0x56D]:x}",
                         "carry " + " ".join(f"{ram[a]:x}" for a in (0x569, 0x56A, 0x4B4, 0x4BB, 0x4B5, 0x4A8, 0x4A6))]
        elif not playing:
            break
        elif ram[9] != prev[9]:
            want.append((n, prince(ram), (ram[0x99] * 256 + ram[0x9A], ram[0x1B2] * 256 + ram[0x1B3], ram[0x9B], ram[0xA2]), ram))
            steps.append(f"{prev[0x0A]:x} {prev[0x08]:x}")
        prev = ram
    if not want:
        return None
    here = f"room {first[0x55]:02X} screen {first[0x52]} at {first[0x703]},{first[0x700]}"
    # The recording is taken just before the original's random counter may tick once
    # more, so where the two part ways, that step's number may be one higher.
    nudged = 0
    while True:
        out = subprocess.run([sim, rom, "--enemies"], input="\n".join(steps) + "\n", capture_output=True, text=True).stdout.splitlines()
        if out[0] != f"room {first[0x55]:02X} mode {first[0x58]} screen {first[0x52]} at {first[0x703]},{first[0x700]}":
            return False, f"{here}, but the new game went to {out[0]}", 0
        bad = difference(out, want)
        if not bad:
            break
        i, text = bad
        n, ram = want[i][0], want[i][3]
        pad, roll = steps[6 + i].split()[:2]
        end = excuse(want[i - 1][3] if i else first, ram, out[2 + i * 2])
        if end:
            want = want[:i]
            here += f" (up to {end})"
            break
        if steps[6 + i].endswith("+"):
            return False, f"{here}: step {i} of {len(want)} (frame {n}, clock {(ram[9] - 1) & 255:02X}, input {pad}, roll {roll}), {text}", i
        steps[6 + i] = f"{pad} {(int(roll, 16) + 1) & 255:x} +"
        nudged += 1
    for (_, _, _, before), (_, _, state, ram) in zip(want, want[1:]):
        seen["hits taken"] += state[3] == 1
        seen["hearts"] += state[1] > before[0x1B2] * 256 + before[0x1B3]
        seen["enemies slain"] += sum(ram[0x3C2 + k] > before[0x3C2 + k] for k in range(18))
        seen["pickups"] += sum(before[0x542 + k] > 0 and ram[0x542 + k] == 0 and ram[0x402 + k] == 0 and before[0x402 + k] < 0xEF for k in range(18))
    return True, f"{here}: {len(want)} steps, {nudged} random numbers one higher", len(want)


def excuse(before, ram, line):
    """Why the two may rightly part ways at this step, if they may."""
    built = {int(part.split()[0]) for part in line.split(" | ")[1:]}
    near = lambda a, b: -8 <= a - b < 8
    def unbuilt_at(x, y):
        return any(i not in built and not before[0x382 + i] and near(before[0x710 + i * 4], y) and near(before[0x713 + i * 4], x) for i in range(20))
    if ram[0xA2] == 1 and unbuilt_at(before[0x703], before[0x700]):
        return "the touch of a kind not built yet"
    if before[0x4A0] and (not ram[0x4A0] or ram[0x4DC]):  # the mace is back at once
        if unbuilt_at(before[0x70B], before[0x708]):
            return "a hit on a kind not built yet"
        if sum(not before[0x382 + i] and not before[0x3C2 + i] and near(before[0x710 + i * 4], before[0x708]) and near(before[0x713 + i * 4], before[0x70B])
               for i in range(18)) > 1:
            return "a hit on two at once, where the original hurts the wrong one"
    return None


def difference(out, want):
    for i, (n, who, state, ram) in enumerate(want):
        parts = out[2 + i * 2].split(" | ")
        for part in parts[1:]:
            f = part.split()
            got, ref = tuple(map(int, f[2:])), enemy(ram, int(f[0]))
            if got[0] == ref[0] == 1:
                if f[1] in ("FE", "FF"):
                    continue  # no shot in the air, or a heart taken or off the screen
                got, ref = got[:3] + got[4:], ref[:3] + ref[4:]  # which picture doesn't matter
            if f[1] == "06":
                got, ref = got[:4], ref[:4]  # scenery
            if got != ref:
                return i, f"enemy {f[0]} of kind {f[1]}: original {ref}, new {got}"
        mine = tuple(map(int, out[1 + i * 2].split()))[:9]
        if mine != who:
            return i, f"prince: original {who}, new {mine}"
        got = tuple(map(int, parts[0].split()))
        if got != state:
            return i, f"health, most health, coins, hurt: original {state}, new {got}"
    return None


if __name__ == "__main__":
    raise SystemExit(main())
