"""Makes src/game/samples.c: the bass notes and drums of the new music, as the NES's sample channel
wants them. They are sums of sines and noise worked out here; nothing is taken from any game.

usage: python tools/sound/samples.py (needs numpy)"""
import os

import numpy as np

CLOCK = 1789773
SPEED = CLOCK / 54  # the fastest of the channel's sixteen
CENTER = 56  # SCORE_LEVEL in src/game/arrange.h
NAMES = "C Db D Eb E F Gb G Ab A Bb B".split()
NOTES = ["Eb", "Db", "F", "E", "D", "G", "Gb"]  # song_bass in src/game/arrange.c knows this order
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../src/game/samples.c")
random = np.random.default_rng(5)


def encode(wave):
    """One bit a sample: the level goes up or down by two."""
    size = int(np.ceil(len(wave) / 128)) * 128 + 8  # the channel plays 16 n + 1 bytes
    wave = np.concatenate([wave, np.zeros(size - len(wave))])
    level, bits = CENTER, []
    for v in wave:
        up = CENTER + v > level
        if up and level <= 125:
            level += 2
        elif not up and level >= 2:
            level -= 2
        bits.append(up)
    return np.packbits(np.array(bits, dtype=np.uint8), bitorder="little").tobytes()


def time(length):
    return np.arange(int(length * SPEED)) / SPEED


def bass(name, length=0.40):
    pitch = 440 * 2 ** ((36 + NAMES.index(name) - 69) / 12)
    t = time(length)
    x = 0 * t
    for k in range(1, 15):  # a picked string: its upper partials die sooner
        x += np.sin(2 * np.pi * k * pitch * t + k * 0.4) * abs(np.sin(np.pi * k * 0.21)) / k**0.35 * np.exp(-t * (1.2 + k * 0.9))
    x /= np.abs(x).max()
    return x * 54 * np.minimum(1, (length - t) / 0.05)


def snare(length=0.17):
    t = time(length)
    noise = np.convolve(random.standard_normal(len(t)), np.ones(3) / 3, "same")
    x = 0.9 * np.sin(2 * np.pi * (185 * t + 14 * (1 - np.exp(-t * 45)) / 45 * 10)) * np.exp(-t * 24) + 0.8 * noise * np.exp(-t * 20)
    return x / np.abs(x).max() * 54 * np.minimum(1, (length - t) / 0.02)


def tom(pitch=120, length=0.2):
    t = time(length)
    x = np.sin(2 * np.pi * (pitch * t + pitch * 0.8 * (1 - np.exp(-t * 25)) / 25)) * np.exp(-t * 11)
    x += 0.15 * random.standard_normal(len(t)) * np.exp(-t * 90)
    return x / np.abs(x).max() * 52 * np.minimum(1, (length - t) / 0.03)


def main():
    data, places = b"", []
    snare(), tom()  # the second take of the noise is the one that was picked
    for wave in [bass(n) for n in NOTES] + [snare(), tom()]:
        data += bytes(-len(data) % 64)  # where the channel can start
        places.append((len(data), len(encode(wave))))
        data += encode(wave)
    assert len(data) <= 0x4000
    with open(OUT, "w", newline="\n") as f:
        f.write("/* Made by tools/sound/samples.py; change that instead. */\n#include \"arrange.h\"\n\n")
        f.write("const SamplePlace sample_place[SAMPLES] = {\n    " + " ".join("{ %d, %d }," % p for p in places) + "\n};\n\n")
        f.write("const uint8_t sample_data[] = {\n")
        for i in range(0, len(data), 24):
            f.write("    " + " ".join("0x%02X," % b for b in data[i:i + 24]) + "\n")
        f.write("};\n")
    return data


if __name__ == "__main__":
    main()
