#!/usr/bin/env python3
"""Make the README's animated demo (docs/images/sim-demo.gif) from the simulator.

    python3 sim/demo_gif.py [path/to/neo81-sim]      (needs Pillow)

The simulator has no clock to record from, so each frame is a fresh run that
presses a longer prefix of one key script (DEMO below) and saves the screen.
A step is (keys, how long its frame is shown in ms).
"""
import os
import subprocess
import sys
import tempfile

from PIL import Image

DEMO = [
    # Guidebook p. 1-2: the first worked example, typed and evaluated
    ("", 700),
    ("3 . 7 6 /", 350),
    ("( (-) 7 . 9 + 2nd x^2 5 )", 350),
    ("+ 2 LOG 4 5", 700),
    ("ENTER", 1800),
    # Two functions on the graph screen, then TRACE along the first
    ("Y=", 500),
    ("SIN X|T ENTER", 400),
    ("X|T x^2 / 4 (-) 2", 1000),
    ("GRAPH", 1500),
    ("TRACE", 600),
    ("RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT", 300),
    ("RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT", 300),
    ("RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT RIGHT", 300),
    ("DOWN", 1200),
    ("LEFT LEFT LEFT LEFT LEFT LEFT LEFT LEFT", 300),
    ("LEFT LEFT LEFT LEFT LEFT LEFT LEFT LEFT", 1500),
    # The MATH menu
    ("CLEAR MATH", 1200),
    ("RIGHT", 1000),
    ("RIGHT", 1000),
]
SCALE = 2


def frame(sim, keys):
    """The screen after pressing @keys from a fresh start."""
    with tempfile.TemporaryDirectory() as tmp:     # no saved state between frames
        shot = os.path.join(tmp, "f.bmp")
        subprocess.run([sim, "--headless", "--keys", keys, "--shot", shot],
                       cwd=tmp, check=True, stdout=subprocess.DEVNULL)
        img = Image.open(shot).convert("RGB")
        img.load()
    return img.resize((img.width * SCALE, img.height * SCALE), Image.NEAREST)


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    sim = os.path.abspath(sys.argv[1] if len(sys.argv) > 1
                          else os.path.join(root, "build-sim", "neo81-sim"))
    keys, frames, durations = [], [], []
    for step, ms in DEMO:
        keys += step.split()
        frames.append(frame(sim, " ".join(keys)))
        durations.append(ms)
    out = os.path.join(root, "docs", "images", "sim-demo.gif")
    frames[0].save(out, save_all=True, append_images=frames[1:],
                   duration=durations, loop=0, optimize=True)
    print(out, f"{os.path.getsize(out) // 1024} KB")


if __name__ == "__main__":
    main()
