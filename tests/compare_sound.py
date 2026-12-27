"""Play the music and effects in the original and with the new player, and compare.

usage: compare_sound.py REFERENCE_EXE TUNE ROM [STEPS]

Each piece is started in the original's first room, some with an effect over it, and
both must write the same to the sound chip on every step until the end of the run.
(The original forgets to tidy up after the piece before, which upsets some that follow;
the new player gets the same leftovers here, but the game itself starts each piece clean.)
"""
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

from compare_reference import frames

START, ROOM, PIECES = 900, 0x26, 0x28
MUSIC, EFFECT, STATE, CLOCK = 0x7E3, 0x7F3, 0x780, 9
PLAYS = 0xFF


def original(exe, rom, folder, steps, piece, effect, at):
    script, log = (os.path.join(folder, f"{piece:02X}{effect:02X}{end}") for end in (".txt", ".bin"))
    lines = ["300 START", "310 -", "500 START", "510 -", f"{START} POKE {MUSIC:04X} {piece:02X}"]
    if effect:
        lines.append(f"{START + at} POKE {EFFECT:04X} {effect:02X}")
    with open(script, "w") as f:
        f.write("\n".join(lines) + "\n")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    subprocess.run([exe, rom, "--headless", "--frames", str(START + steps), "--input", script, "--frame-log", log,
                    "--frame-log-frames", f"{START - 2}:{START + steps - 1}", "--frame-log-at", "vblank"],
                   env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
    result, clock, begun, second, left = [], None, False, 0, ""
    for _, ram, _ in frames(log):
        if clock is None or ram[CLOCK] == clock:  # a frame the original dropped
            clock = ram[CLOCK]
            continue
        clock = ram[CLOCK]
        if not begun:
            # Nothing has been read yet: the piece begins on this step.
            begun = ram[MUSIC] == PLAYS and ram[0x7C1] == PLAYS and ram[0x7C0] == 0
            if not begun:
                continue
            left = " ".join(f"{int(ram[0x7A2 + v] == 0x2A):x} {ram[0x7A0 + v] + ram[0x7A1 + v] * 256:x} {ram[0x7E0 + v]:x}" for v in range(0, 16, 4))
        if effect and not second and ram[EFFECT] == PLAYS:
            second = len(result)
        notes = {}
        for block in 0, 16:
            for voice in range(4):
                if ram[0x7A3 + block + voice * 4]:
                    for i in range(4):
                        notes[voice * 4 + i] = ram[STATE + block + voice * 4 + i]
        result.append((notes, ram[MUSIC] == PLAYS, ram[EFFECT] == PLAYS))
    os.remove(log)
    return result, second, left


def main():
    exe, tune, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    steps = int(sys.argv[4]) if len(sys.argv) > 4 else 3600
    cases = [(p, 0, 0) for p in range(1, PIECES)]
    cases += [(0x18, e, 200) for e in (4, 5, 7, 8, 9, 0x0A, 0x0C)] + [(0x20, 8, 333), (0x0F, 4, 90)]

    def check(case):
        piece, effect, at = case
        want, second, left = original(exe, rom, folder, steps, piece, effect, at)
        args = [f"{effect:X}", str(second)] if effect else []
        out = subprocess.run([tune, rom, str(len(want)), f"{piece:X}", *args], input=left, capture_output=True, text=True, check=True).stdout
        notes = 0
        for n, (line, (writes, music, more)) in enumerate(zip(out.splitlines(), want)):
            words = line.split()
            got = {int(w[0], 16): int(w[2:], 16) for w in words[1:-2]}
            notes += bool(writes)
            if got != writes or bool(int(words[-2])) != music or bool(int(words[-1])) != more:
                return case, f"step {n}: original {writes} {music} {more}, new {got} {words[-2:]}", notes, len(want)
        return case, None if len(want) > steps // 2 else "the original did not play it", notes, len(want)

    failed = 0
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(6) as pool:
        for (piece, effect, _), problem, notes, length in pool.map(check, cases):
            failed += problem is not None
            print(f"piece {piece:02X}{f' with {effect:02X}' if effect else ''}: {length} steps, {notes} with notes: {problem or 'the same'}")
    print(f"{len(cases) - failed} of {len(cases)} pieces the same")
    return failed != 0


if __name__ == "__main__":
    sys.exit(main())
