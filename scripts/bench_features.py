#!/usr/bin/env python3
"""Walk through ROADMAP section 3 on the real board, with the display connected.

    scripts/bench_features.py --sim build-sim/neo81-sim            all features
    scripts/bench_features.py --sim build-sim/neo81-sim P30h P35h  only these
    scripts/bench_features.py --sim build-sim/neo81-sim --sheet out/

For each step it presses the keys on the board (the USB console's keys
command), opens what the simulator draws for the same keys, says what to look
for, and asks: does the panel match? The answers are printed at the end as
lines for docs/hardware_checklist.md. --sheet needs no board: it only writes
the simulator's pictures into a folder. Without --sim there are no pictures.

It RESETs the calculator's memory before each step, programs included, so
every step starts from the same place; it asks first. Standard library only.
"""
import argparse
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import console  # noqa: E402  (scripts/console.py)

RESET = "2nd CLEAR 2nd + 2 CLEAR"  # QUIT, RESET -> 2:Reset, CLEAR
KEYS_PER_LINE = 20                 # well inside the console's 160 characters


def mode(row, option):
    """Keys that choose MODE's 1-based row and option, then QUIT."""
    return " ".join(["MODE"] + ["DOWN"] * (row - 1) + ["RIGHT"] * (option - 1) + ["ENTER", "2nd", "CLEAR"])


BLINK = "CLEAR " * 5  # moves the simulator's picture to when the cursor is lit
STAT_DATA = "2nd MATRX LEFT 1 1 ENTER 2 ENTER 2 ENTER 4 ENTER 3 ENTER 6 ENTER 4 ENTER 9 ENTER 2nd CLEAR"
TWO_CURVES = "Y= X|T x^2 - 5 ENTER X|T"

# (feature ID, short name, keys after RESET, what to look for)
STEPS = [
    ("P10", "program-input", "PRGM RIGHT 1 ENTER PRGM RIGHT 2 ALPHA MATH ENTER PRGM RIGHT 1 ALPHA MATH x^2 ENTER "
     "2nd CLEAR PRGM 1 ENTER 1 2 ENTER", "Prgm1 (Input A, Disp A²) asked with ?, and shows 144"),
    ("P28", "cursor-insert", "CLEAR " * 8 + "1 2 3 4 LEFT LEFT INS", "the blinking insert cursor on the 3"),
    ("P28", "cursor-2nd", BLINK + "1 2 3 2nd", "the amber 2nd cursor after 123"),
    ("P28", "cursor-alpha", BLINK + "1 2 3 ALPHA", "the green ALPHA cursor after 123"),
    ("P29h", "draw-menu", "2nd PRGM", "the DRAW menu, 7 items"),
    ("P29h", "draw-line", "2nd PRGM 2 (-) 5 ALPHA . (-) 5 ALPHA . 5 ALPHA . 5 ) ENTER",
     "a diagonal line from (-5,-5) to (5,5)"),
    ("P29h", "draw-pick", "GRAPH 2nd PRGM 2 " + "LEFT " * 20 + "ENTER " + "UP " * 15 + "RIGHT " * 30 + "ENTER",
     "a line drawn between two points picked with the cursor"),
    ("P30h", "stat-linreg", STAT_DATA + " 2nd MATRX 2 ENTER", "LinReg's a, b and r"),
    ("P30h", "stat-scatter", STAT_DATA + " 2nd MATRX RIGHT 2 ENTER", "four points rising to the right"),
    ("P31h", "vars-rng", "VARS LEFT 1 ENTER", "Xmin on the line, -10 as the result"),
    ("P32h", "yvars", "Y= X|T + 1 2nd CLEAR 3 STO X|T ENTER 2nd VARS 1 ENTER", "Y₁ on the line, 4 as the result"),
    ("P33h", "connected", "Y= X|T x^2 - 5 GRAPH", "a parabola as an unbroken line"),
    ("P33h", "dot", mode(5, 2) + " Y= X|T x^2 - 5 GRAPH", "the same parabola as separate dots"),
    ("P35h", "parametric", mode(4, 2) + " Y= 5 COS X|T ENTER 5 SIN X|T GRAPH TRACE RIGHT RIGHT RIGHT",
     "an ellipse (a circle stretched sideways), the TRACE cursor on it, T with X and Y below"),
    ("P38h", "sequential", TWO_CURVES + " GRAPH", "WATCH IT DRAW: all of the parabola first, then the line"),
    ("P38h", "simultaneous", mode(6, 2) + " " + TWO_CURVES + " GRAPH",
     "WATCH IT DRAW: the parabola and the line together, left to right"),
    ("P40h", "polar-readout", mode(8, 2) + " Y= X|T GRAPH TRACE RIGHT RIGHT RIGHT RIGHT",
     "the TRACE readout as R and θ, not X and Y"),
    ("cursor", "free-cursor", "Y= X|T x^2 GRAPH RIGHT RIGHT RIGHT RIGHT UP UP UP UP",
     "the free cursor off the curve, X and Y below"),
    ("cursor", "trace", "Y= X|T x^2 GRAPH RIGHT UP TRACE RIGHT RIGHT RIGHT RIGHT",
     "the cursor now on the curve, X and Y below"),
    ("cursor", "input-graph", "PRGM RIGHT 1 ENTER PRGM RIGHT 2 ENTER 2nd CLEAR PRGM 1 ENTER RIGHT RIGHT RIGHT UP UP",
     "a bare Input: the graph with the free cursor, waiting (ENTER goes on)"),
]


def render(sim, keys, png):
    """What the simulator draws for these keys, twice the size."""
    with tempfile.TemporaryDirectory() as tmp:  # its saved state stays here
        bmp = os.path.join(tmp, "shot.bmp")
        r = subprocess.run([os.path.abspath(sim), "--headless", "--keys", keys, "--shot", bmp], cwd=tmp,
                           capture_output=True, text=True)
        if r.returncode != 0 or "unknown key" in r.stderr:
            sys.exit(f"the simulator failed on: {keys}\n{r.stderr}")
        subprocess.run(["sips", "-s", "format", "png", "-Z", "640", bmp, "--out", png], check=True,
                       stdout=subprocess.DEVNULL)


def command(fd, line):
    """One console command; waits for its prompt. Returns the reply."""
    os.write(fd, (line + "\r").encode())
    reply = console.read_until(fd, "\r\n> ", 60.0)
    if reply is None:
        sys.exit(f"no answer to: {line}\n(is the board on, and no other program on its port?)")
    return reply


def press(fd, keys):
    names = keys.split()
    for i in range(0, len(names), KEYS_PER_LINE):
        reply = command(fd, "keys " + " ".join(names[i:i + KEYS_PER_LINE]))
        if "nothing pressed" in reply:
            sys.exit(reply)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sim", help="the desktop simulator, for the pictures")
    ap.add_argument("--sheet", metavar="DIR", help="only write the pictures; no board")
    ap.add_argument("--port", help="the board's serial port, if there are several")
    ap.add_argument("ids", nargs="*", help="feature IDs (default: all)")
    a = ap.parse_args()

    unknown = set(a.ids) - {s[0] for s in STEPS}
    if unknown:
        sys.exit(f"no feature {', '.join(sorted(unknown))}: {' '.join(dict.fromkeys(s[0] for s in STEPS))}")
    steps = [s for s in STEPS if not a.ids or s[0] in a.ids]
    if a.sheet:
        if not a.sim:
            sys.exit("--sheet needs --sim")
        os.makedirs(a.sheet, exist_ok=True)
        for fid, name, keys, _ in steps:
            render(a.sim, keys, os.path.join(a.sheet, f"{fid}-{name}.png"))
        print(f"{len(steps)} pictures in {a.sheet}")
        return

    fd = console.open_port(a.port or console.find_port())
    console.relay(fd, 1.0)
    if "panel answering" not in command(fd, "lcd"):
        sys.exit("\nthe panel isn't answering: seat the flat cable, then replug USB")
    if input("\nThis erases the calculator's memory, programs included. Go on? [y/N] ").strip().lower() != "y":
        return
    results = []
    with tempfile.TemporaryDirectory() as tmp:
        for n, (fid, name, keys, look) in enumerate(steps, 1):
            press(fd, RESET)
            if a.sim:
                png = os.path.join(tmp, f"{fid}-{name}.png")
                render(a.sim, keys, png)
                subprocess.run(["open", png], check=False)
            print(f"\n[{n}/{len(steps)}] {fid} {name}: {look}")
            if "WATCH" in look:
                input("Press Return when you are watching the panel. ")
            press(fd, keys)
            answer = input("Does the panel match? [y / n / q, or a note] ").strip()
            if answer == "q":
                break
            results.append((fid, name, {"y": "PASS", "": "PASS", "n": "FAIL"}.get(answer, "NOTE: " + answer)))
        press(fd, RESET)
    print("\nFor docs/hardware_checklist.md:")
    for fid, name, result in results:
        print(f"- {fid} {name}: {result}")


if __name__ == "__main__":
    main()
