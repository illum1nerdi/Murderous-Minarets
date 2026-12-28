"""Watch the title and the story of the original, and compare them with ours in its look.

usage: compare_title.py REFERENCE_EXE TITLE_CHECK ROM

Every dot of every picture must be the same, from the first line that slides in until the
story is over. Ours counts from that first step.
"""
import os
import struct
import subprocess
import sys
import tempfile
import zlib

FIRST, SIZE = 33, 256 * 240
STEPS = {0x25225C70: 6310, 0x454F371C: 5642}  # by the checksum of the ROM: the Japanese story rises faster
BLACK = {0x0D, 0x0E, 0x0F, 0x1D, 0x1E, 0x1F}


def pictures(log):
    with open(log, "rb") as f:
        f.read(12)
        while len(head := f.read(36)) == 36:
            number, _, _, *sizes = struct.unpack("<9I", head)
            f.seek(32 + 256 + sum(sizes[:4]), 1)
            yield number, bytes(c & 63 for c in f.read(sizes[4])[::2])
            f.seek(sizes[5], 1)


def main():
    exe, check, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    with open(rom, "rb") as f:
        steps = STEPS[zlib.crc32(f.read())]
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
    with tempfile.TemporaryDirectory() as folder:
        script, log, ours = (os.path.join(folder, n) for n in ("keys.txt", "log.bin", "ours.bin"))
        with open(script, "w") as f:
            f.write("1 -\n")
        subprocess.run([exe, rom, "--headless", "--frames", str(FIRST + steps), "--input", script, "--frame-log", log,
                        "--frame-log-frames", f"{FIRST}:{FIRST + steps - 1}", "--frame-log-at", "vblank"],
                       env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True, cwd=folder)
        subprocess.run([check, rom, ours, str(steps)], check=True)
        bad = []
        with open(ours, "rb") as f:
            for number, original in pictures(log):
                new = f.read(SIZE)
                dots = [i for i in range(SIZE) if original[i] != new[i] and not (original[i] in BLACK and new[i] in BLACK)] if original != new else []
                if dots:
                    bad.append((number - FIRST, len(dots), dots[0] % 256, dots[0] // 256))
    print(f"{steps} pictures, {len(bad)} differ")
    for step, count, x, y in bad[:20]:
        print(f"step {step}: {count} dots, the first at {x}, {y}")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
