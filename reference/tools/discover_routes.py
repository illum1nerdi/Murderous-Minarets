"""Write varied, repeatable input schedules used to find code the recompiler missed.

usage: discover_routes.py OUTPUT_DIR [COUNT] [FRAMES]
"""
import pathlib
import random
import sys

out = pathlib.Path(sys.argv[1])
count = int(sys.argv[2]) if len(sys.argv) > 2 else 12
frames = int(sys.argv[3]) if len(sys.argv) > 3 else 12000
out.mkdir(parents=True, exist_ok=True)
MOVES = ["UP", "DOWN", "LEFT", "RIGHT", "UP+RIGHT", "UP+LEFT", "DOWN+RIGHT", "DOWN+LEFT"]

for n in range(count):
    rng = random.Random(n)
    # Title -> password screen -> game.
    lines = ["300 START", "310 -", "500 START", "510 -"]
    # Each route leans toward one direction so that they spread over the map.
    weights = [6 if i == n % len(MOVES) else 2 for i in range(len(MOVES))]
    frame = 700
    while frame < frames - 200:
        move = rng.choices(MOVES, weights)[0]
        end = frame + rng.randint(20, 150)
        while frame < end:
            lines += [f"{frame} {move}+{rng.choice('AAAB')}", f"{frame + 6} {move}"]
            frame += rng.randint(12, 24)
        if rng.random() < 0.04:
            button = rng.choice(["SELECT", "START"])
            for _ in range(2):
                lines += [f"{frame} {button}", f"{frame + 6} -"]
                frame += 60
    (out / f"route{n:02}.txt").write_text("\n".join(lines) + "\n")
