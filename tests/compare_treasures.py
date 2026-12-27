"""Take every treasure in the original and in the new rules.

usage: compare_treasures.py REFERENCE_EXE SIM ROM

The prince enters each room that has one, by any way that leads there, and the
treasure must lie in the same place in both. Then it is brought to him: with a free
hand he must take it, once and for all, and with full hands it must stay.
"""
import os
import subprocess
import sys

from compare_links import exits
from compare_mazes import START, Original, poke

PLAYING, SLOT = 3, 18
AT = {"screen": 0x302 + SLOT, "x": 0x322 + SLOT, "above": 0x342 + SLOT, "y": 0x362 + SLOT, "item": 0x4C2 + SLOT}
CARRIED, HANDS, TAKEN = 0x176, 9, 0x460
SETTLED, LENGTH, FILLER = START + 150, 220, 0x2A
# Kept from fighting him, so that he stands still: nothing hurts him.
UNHURT = [f"{START - 10} HOLD 01B7 20", f"{START - 10} HOLD 04DB 01"]


def arrival(way):
    name, room, y, x, screen, kind = way
    return {0x55: room, 0x700: y, 0x704: y - 16, 0x703: x, 0x707: x, 0x52: screen, 0x31F: kind or 0, 0x50: 4 if kind is None else 9}


def here(ram):
    """Where the treasure must be to lie at his feet, as the original counts places."""
    x, y, screen, scroll_x, scroll_y = ram[0x703], ram[0x700], ram[0x52], ram[3], ram[5]
    if ram[0x58] == 0:
        return {"screen": (screen + (x + scroll_x >> 8)) & 7, "x": (x + scroll_x) & 255, "above": 0, "y": y}
    if ram[0x58] == 2:
        return {"screen": 0, "x": x, "above": 0, "y": y}
    up = screen * 240 - scroll_y - y
    return {"screen": 0, "x": x, "above": (up + 255) >> 8, "y": -up & 255}


def ways(sim, rom):
    """One way into each room."""
    found = {}
    for way in exits():
        name, room, y, x, screen, kind = way
        script = f"where {room:x} {screen:x} {x:x} {y:x} {'fall' if kind is None else f'{kind:x}'}\n"
        out = subprocess.run([sim, rom], input=script, capture_output=True, text=True).stdout.split()
        if out and out[0] == "room":
            found.setdefault(int(out[1], 16), way)
    return found


def carried(ram):
    return [i for i in ram[CARRIED:CARRIED + HANDS] if i]


def original(run, way, full):
    first = last = None
    for _, ram, _ in run([*UNHURT, *poke(START, arrival(way))], LENGTH):
        first = ram if ram[0x50] == PLAYING else first
    if not first:
        return None
    lies = {k: first[a] for k, a in AT.items()}
    lines = [*UNHURT, *poke(START, arrival(way)), *poke(SETTLED, {AT[k]: v for k, v in here(first).items()})]
    if full:
        lines += poke(SETTLED - 5, {CARRIED + i: FILLER for i in range(HANDS)} | {0x180: 0xFF})
    for _, ram, _ in run(lines, LENGTH):
        last = ram
    room = last[0x55]
    return room, lies, carried(last), bool(last[TAKEN + room // 8] >> room % 8 & 1)


def new(sim, rom, way, full):
    name, room, y, x, screen, kind = way
    script = [f"where {room:x} {screen:x} {x:x} {y:x} {'fall' if kind is None else f'{kind:x}'}", *([f"fill {FILLER:x}"] if full else []), "treasure"]
    return subprocess.run([sim, rom], input="\n".join(script) + "\n", capture_output=True, text=True).stdout.splitlines()[-1]


def main():
    exe, sim, rom = (os.path.abspath(a) for a in sys.argv[1:4])
    run = Original(exe, rom, safe=False).run
    failed = total = 0
    into = ways(sim, rom)
    for room in [*range(0x17, 0x25), 0x39]:
        if room not in into:
            print(f"FAIL room {room:02X}: no way leads there")
            failed += 1
            continue
        for full in (False, True):
            result = original(run, into[room], full)
            if not result:
                print(f"FAIL room {room:02X}: never got there")
                failed += 1
                break
            at, lies, hands, taken = result
            if not lies["item"]:
                got = new(sim, rom, into[room], full)
                failed += "item 00" not in got
                print(f"{'ok  ' if 'item 00' in got else 'FAIL'} room {at:02X}: nothing lies there")
                break
            want = f"room {at:02X} lies {lies['screen']} {lies['x']} {lies['above']} {lies['y']} item {lies['item']:02X} taken {int(taken)} hands {' '.join(f'{i:02X}' for i in hands)}".strip()
            got = new(sim, rom, into[room], full)
            total += 1
            failed += want != got
            print(f"{'ok  ' if want == got else 'FAIL'} {'full hands, ' if full else ''}original {want}" + ("" if want == got else f"; new {got}"), flush=True)
    print(f"{failed} problems in {total} runs")
    return failed > 0


if __name__ == "__main__":
    raise SystemExit(main())
