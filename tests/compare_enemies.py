"""Play through rooms full of enemies in the original and the new rules together.

usage: compare_enemies.py REFERENCE_EXE SIM ROM [-n RUNS] [--sword N] [LINK_NAME ...]

Works like compare_links.py, but the enemies are live. The original's random
numbers are recorded and given to the new rules, so that everything else can be
compared at each step: the prince, his health and coins, and every enemy.
"""
import argparse
import os
import random
import subprocess
import tempfile

from compare_links import START, exits, schedule
from compare_reference import frames

LENGTH = 1500
HEAD = 10  # lines before the first step
WEAKEN, TO_BELL, AT_BELL, TO_FLAME = 300, LENGTH, 400, 120
ROOMS = [*range(0x30), 0x39, 0x3A, 0x3B, 0x3C]
SCENES = (3, 0x13, 0x14, 0x15)  # playing; the boss is beaten; he holds up its bell; it burns
BELL_X = {0x0F: 0x78, 0x10: 0x78, 0x11: 0x78, 0x12: 0x58, 0x13: 0x98, 0x14: 0x58, 0x15: 0x58}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("reference")
    ap.add_argument("sim")
    ap.add_argument("rom")
    ap.add_argument("names", nargs="*")
    ap.add_argument("-n", type=int, default=1, help="runs for each link, with different input")
    ap.add_argument("--sword", type=int, default=0, help="0 to 3; with a better sword more enemies die")
    ap.add_argument("--bells", type=int, default=0, help="how many are burned; at 3 and at 5 other enemies move in")
    ap.add_argument("--health", type=int, default=100, help="up to 299, to last longer against the bosses")
    ap.add_argument("--beat", action="store_true", help="leave a boss one blow from its end, and later take him to the bell")
    ap.add_argument("--burn", action="store_true", help="in the courtyard, take him to the Holy Flame with two bells of three left to burn")
    a = ap.parse_args()
    if a.burn:
        a.bells = 3
    burned = (1 << a.bells) - 1
    ref, sim, rom = map(os.path.abspath, (a.reference, a.sim, a.rom))
    tmp = tempfile.mkdtemp()
    log, route = os.path.join(tmp, "log.bin"), os.path.join(tmp, "route.txt")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    failed = runs = total = 0
    seen = {"hits taken": 0, "enemies slain": 0, "pickups": 0, "hearts": 0, "bells": 0, "bells burned": 0}
    for number, (name, room, y, x, screen, kind) in enumerate(exits()):
        if a.names and name not in a.names:
            continue
        for run in range(a.n):
            pokes = {0x55: room, 0x700: y, 0x704: y - 16, 0x703: x, 0x707: x, 0x52: screen, 0x31F: kind or 0, 0x1B7: a.sword << 6,
                     0x97: a.bells, 0xA9: 0 if a.bells < 3 else 1 if a.bells < 5 else 2,
                     0x99: a.health >> 8, 0x9A: a.health & 255, 0x1B2: a.health >> 8, 0x1B3: a.health & 255}
            lines = ["300 START", "310 -", "500 START", "510 -"]
            lines += [f"{START} POKE {at:04X} {v:02X}" for at, v in pokes.items()]
            lines += [f"{START} POKE 0050 {4 if kind is None else 9:02X}", *(fight(number * 100 + run, LENGTH - 130) if a.beat else [f"{START + TO_FLAME} UP"] if a.burn else schedule(number * 100 + run, LENGTH))]
            length = LENGTH + (AT_BELL if a.beat else 0)
            bell_x = BELL_X.get(room + 7, 0x78)
            if a.burn:
                at = START + TO_FLAME
                lines += [f"{START} POKE 01B1 0D", f"{START} POKE 01B6 02", f"{START} POKE 01B4 01", f"{at} POKE 0703 58", f"{at} POKE 0707 58",
                          f"{at} POKE 0700 50", f"{at} POKE 0704 40"]
            if a.beat:
                lines += [f"{START} HOLD 0185 FF", f"{START + WEAKEN} POKE 0521 00", f"{START + TO_BELL} POKE 0703 {bell_x:02X}", f"{START + TO_BELL} POKE 0707 {bell_x:02X}",
                          f"{START + TO_BELL} POKE 0700 60", f"{START + TO_BELL} POKE 0704 50", f"{START + TO_BELL - 25} -", f"{START + TO_BELL + 20} UP"]
            open(route, "w").write("\n".join(lines) + "\n")
            subprocess.run([ref, rom, "--headless", "--frames", str(START + length), "--input", route, "--frame-log", log,
                            "--frame-log-frames", f"{START}:{START + length - 1}", "--frame-log-at", "vblank"],
                           env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            result = compare(sim, rom, log, (room, y, x, screen, kind), burned, seen, "beat" if a.beat else "burn" if a.burn else "")
            if result is None:
                break
            ok, text, count = result
            runs += 1
            total += count
            failed += not ok
            print(f"{'ok  ' if ok else 'FAIL'} {name} #{run}: {text}", flush=True)
    print(f"{runs - failed} of {runs} runs match, {total} steps compared; {seen}")
    return failed > 0


def fight(seed, length):
    """Stays near the foot of the room and throws up at the boss."""
    rng = random.Random(seed)
    frame, lines = START + 90, [f"{START + 60} UP"]
    while frame < START + length:
        way = rng.choice(["LEFT", "RIGHT"])
        back = "RIGHT" if way == "LEFT" else "LEFT"
        for buttons, steps in ((way, rng.randint(2, 24)), ("UP", 2), ("A", 3), ("-", 20), ("A", 3), ("-", 20), (back, rng.randint(2, 24)), ("DOWN", 2)):
            lines.append(f"{frame} {buttons}")
            frame += steps
    return lines


def prince(ram):
    tall, sword = ram[0x58] == 1, ram[0x4A0]
    return (ram[0x52] * 256 + ram[5 if tall else 3], ram[0x703], ram[0x700], ram[0x57], ram[0x701], ram[0x705], sword,
            ram[0x70B] if sword else 0, ram[0x708] if sword else 0)


def enemy(ram, i):
    """hidden, view x, view y, frame, stun, health, drop, screen, x, page, y, timer, heading"""
    at, hidden = 0x710 + i * 4, ram[0x382 + i] != 0
    return (int(hidden), 0 if hidden else ram[at + 3], 0 if hidden else ram[at], ram[at + 1], ram[at + 2], ram[0x521 + i], ram[0x542 + i],
            ram[0x302 + i], ram[0x322 + i], ram[0x342 + i], ram[0x362 + i], ram[0x4C2 + i], ram[0x4E2 + i])


def compare(sim, rom, log, source, burned, seen, scene):
    room, y, x, screen, kind = source
    steps, want, prev, first, sounds, pieces = [], [], None, None, [0, 0], pieces_of(rom)
    for n, ram, _ in frames(log):
        playing = ram[0x50] in SCENES
        if first:
            sounds = [asked(ram, prev, at, pieces) or sounds[at == 0] for at in (16, 0)]
        if not first:
            if ram[0x50] == 3 and prev and prev[0x50] != 3:
                if ram[0x55] not in ROOMS:
                    return None
                first = ram
                steps = [f"defense {ram[0x185]:x}", "health " + f"{ram[0x99] * 256 + ram[0x9A]:x} {ram[0x1B2] * 256 + ram[0x1B3]:x}", f"bells {burned:x}", f"burned {1 if scene == 'burn' else 0}", f"where {room:x} {screen:x} {x:x} {y:x} {'fall' if kind is None else f'{kind:x}'}", f"clock {ram[9]:x}", f"sword {ram[0x1B7] >> 6:x}", f"shot {ram[0x56E]:x} {ram[0x56D]:x}",
                         "carry " + " ".join(f"{ram[a]:x}" for a in (0x569, 0x56A, 0x4B4, 0x4BB, 0x4B5, 0x4A8, 0x4A6)),
                         homes(ram) if ram[0x55] == 0x3C else ""]
        elif not playing:
            seen[f"left for state {ram[0x50]:02X}"] = seen.get(f"left for state {ram[0x50]:02X}", 0) + 1
            break
        elif ram[9] != prev[9]:
            want.append((n, prince(ram), (ram[0x99] * 256 + ram[0x9A], ram[0x1B2] * 256 + ram[0x1B3], ram[0x9B], ram[0xA2], *sounds), ram))
            sounds = [0, 0]
            steps.append(f"{prev[0x0A]:x} {prev[0x08]:x}")
            if scene == "burn" and n - 1 < START + TO_FLAME <= n:
                steps[-1] += f" at 58 50 life {prev[0x521]:x}"
            if scene == "beat" and n - 1 < START + WEAKEN <= n:
                steps[-1] += f" at {prev[0x703]:x} {prev[0x700]:x} life 0"
            if scene == "beat" and n - 1 < START + TO_BELL <= n:
                steps[-1] += f" at {BELL_X.get(first[0x55], 0x78):x} 60 life {prev[0x521]:x}"
        prev = ram
    if not want:
        return None
    assert len(steps) == HEAD + len(want)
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
        pad, roll, *more = steps[HEAD + i].split()
        end = excuse(want[i - 1][3] if i else first, ram, out[2 + i * 2])
        if end:
            want = want[:i]
            here += f" (up to {end})"
            break
        if steps[HEAD + i].endswith("+") and i and not steps[HEAD - 1 + i].endswith("+"):
            # it may show only a step later
            steps[HEAD + i] = " ".join([pad, f"{(int(roll, 16) - 1) & 255:x}", *more[:-1]])
            i -= 1
            pad, roll, *more = steps[HEAD + i].split()
        elif steps[HEAD + i].endswith("+"):
            return False, f"{here}: step {i} of {len(want)} (frame {n}, clock {(ram[9] - 1) & 255:02X}, input {pad}, roll {roll}), {text}", i
        steps[HEAD + i] = " ".join([pad, f"{(int(roll, 16) + 1) & 255:x}", *more, "+"])
        nudged += 1
    for (_, _, _, before), (_, _, state, ram) in zip(want, want[1:]):
        seen["hits taken"] += state[3] == 1
        seen["hearts"] += state[1] > before[0x1B2] * 256 + before[0x1B3]
        seen["enemies slain"] += sum(ram[0x3C2 + k] > before[0x3C2 + k] for k in range(18))
        seen["bells"] += ram[0x1B1] != before[0x1B1]
        seen["bells burned"] += ram[0x1B4] > before[0x1B4]
        seen["pickups"] += sum(before[0x542 + k] > 0 and ram[0x542 + k] == 0 and ram[0x402 + k] == 0 and before[0x402 + k] < 0xEF for k in range(18))
    return True, f"{here}: {len(want)} steps, {nudged} random numbers one higher", len(want)


def asked(ram, prev, at, pieces):
    """The sound asked for since the last picture. In a slow step it may play already."""
    sound, before = ram[0x7E3 + at], prev[0x7E3 + at]
    if sound == 0xFF:
        fresh = ram[0x7C1 + at] == 0xFF and ram[0x7C0 + at] == 0
        return pieces.get(tuple(ram[0x7E1 + at + i] for i in PLACES), 0) if fresh and before in (0, 0xFF) else 0
    return sound if sound != before or ram[9] != prev[9] else 0


PLACES = (0, 1, 4, 5, 8, 9, 12, 13)


def pieces_of(rom):
    """Which piece it is, by where its voices begin."""
    data = open(rom, "rb").read()[16 + 0x10000 + 0x4B73:]
    return {tuple(data[voice * 80 + n * 2 + i] for voice in range(4) for i in range(2)): n for n in range(39, 0, -1)}


def homes(ram):
    """The original's last boss starts from the corner instead of its place, as something
    in the loading of its room runs over the list of places."""
    return "homes " + " ".join(f"{b:x}" for b in (*ram[0x5C2:0x5D4], *ram[0x5E2:0x5F4]))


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
            if f[1] in ("32", "34", "36", "39") and ref[12] == 2:
                got = got[:3] + ref[3:4] + got[4:]  # just thrown, with whatever picture was there before
            if f[1] == "19" and got[0] == ref[0] == 1:
                continue
            if f[1] == "FC":
                got, ref = got[:3], ref[:3] if ref[2] < 240 else (1, 0, 0)
            if f[1] == "19":
                got = got[:5] + ref[5:6] + got[6:]  # part of another, whose health counts
            if got[0] == ref[0] == 1:
                if f[1] in ("FE", "FF"):
                    continue  # no shot in the air, or a heart taken or off the screen
                got, ref = got[:3] + got[4:], ref[:3] + ref[4:]  # which picture doesn't matter
            if f[1] == "06":
                got, ref = got[:4], ref[:4] if ref[2] < 240 else (1, 0, 0, got[3])  # scenery
            if got != ref:
                return i, f"enemy {f[0]} of kind {f[1]}: original {ref}, new {got}"
        mine = tuple(map(int, out[1 + i * 2].split()))[:9]
        if mine != who:
            return i, f"prince: original {who}, new {mine}"
        got = tuple(map(int, parts[0].split()))
        if got != state:
            return i, f"health, most health, coins, hurt, effect, music: original {state}, new {got}"
    return None


if __name__ == "__main__":
    raise SystemExit(main())
