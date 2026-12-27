"""Replay a recorded run of the original through the new rules and compare.

usage: compare_reference.py SIM ROM FRAME_LOG [--shot-every N]

FRAME_LOG comes from the reference build's --frame-log option. The comparison
covers normal play in the first room, up to the first hit, menu or exit. The
original blanks the leftmost 8 pixels of the picture and shows the health at the
top, so those are not compared.
"""
import argparse
import os
import struct
import subprocess
import tempfile


def frames(path):
    with open(path, "rb") as f:
        f.read(12)
        while len(head := f.read(36)) == 36:
            n, _, _, ram, ciram, cart, chr_, pic, audio = struct.unpack("<9I", head)
            f.read(32 + 256)
            memory = f.read(ram)
            f.read(ciram + cart + chr_)
            yield n, memory, f.read(pic)
            f.read(audio)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("sim")
    ap.add_argument("rom")
    ap.add_argument("log")
    ap.add_argument("--shot-every", type=int, default=50)
    a = ap.parse_args()

    steps, want, prev, pictures = [], [], None, {}
    for n, ram, pic in frames(a.log):
        if ram[0x50] == 3 and ram[0x55] == 0x26 and ram[0xA2] == 0:
            # Until 0x40 the room is fading in. A clock that stands still marks a
            # frame the original dropped because it ran out of time.
            if prev and prev[0x50] == 3 and prev[0x39F] == 0x40 and ram[9] != prev[9]:
                if not steps:
                    steps.append(f"clock {prev[9]:x}")
                sword = ram[0x4A0]
                want.append((n, (ram[0x52] * 256 + ram[3], ram[0x703], ram[0x700], ram[0x57], ram[0x701], ram[0x705], sword,
                                 ram[0x70B] if sword else 0, ram[0x708] if sword else 0)))
                steps.append(f"{prev[0x0A]:x}")
                pictures[n] = pic if (n - 1) % a.shot_every == 0 else None
        elif want:
            break
        prev = ram

    tmp = tempfile.mkdtemp()
    shots = {}
    for i, (n, _) in enumerate(want):
        if pictures.get(n + 1):
            shots[n] = os.path.join(tmp, f"{n}.raw")
            steps[i + 1] += f" shot {shots[n]}"
    out = subprocess.run([os.path.abspath(a.sim), a.rom], input="\n".join(steps) + "\n", capture_output=True, text=True, check=True).stdout
    got = [tuple(map(int, line.split())) for line in out.splitlines()]
    bad = next((i for i, (g, w) in enumerate(zip(got, want)) if g[:9] != w[1]), None)
    fields = "scroll x y dir bottom top sword sword_x sword_y"
    if bad is None:
        print(f"state: {len(want)} steps identical (frames {want[0][0]}-{want[-1][0]})")
    else:
        print(f"state: first difference at frame {want[bad][0]}, step {bad} of {len(want)}\n  {fields}")
        for i in range(max(0, bad - 2), bad + 2):
            print(f"  {want[i][0]} input {steps[i + 1]} original {want[i][1]} new {got[i][:9]}")

    for n, path in shots.items():
        mine = open(path, "rb").read()
        ref = struct.unpack("<61440H", pictures[n + 1])
        diff = [i for i in range(61440) if i % 256 >= 8 and not (0x60 <= i % 256 < 0x98 and 0x19 <= i // 256 < 0x22) and (ref[i] & 63) != mine[i]]
        where = ""
        if diff:
            xs, ys = [i % 256 for i in diff], [i // 256 for i in diff]
            where = f" in x {min(xs)}-{max(xs)}, y {min(ys)}-{max(ys)}"
        print(f"picture {n}: {len(diff)} pixels differ{where}")
    return bad is not None


if __name__ == "__main__":
    raise SystemExit(main())
