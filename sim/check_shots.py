#!/usr/bin/env python3
"""Screenshot tests: press keys in the headless simulator and compare the
screen, pixel for pixel, with the reference image in sim/golden/.

    sim/check_shots.py path/to/neo81-sim            check (CI does this)
    sim/check_shots.py path/to/neo81-sim --update   rewrite the references

A failure writes the new screen and a diff (changed pixels in red) to
sim/shots-out/ and exits 1. Look at them: if the change is intended, run
with --update and commit the new references. Headless runs use a virtual
clock, so the cursor blink can't make a test flaky.

Standard library only (the PNG writer and reader handle just the 8-bit RGB
images this script makes).
"""
import os
import struct
import subprocess
import sys
import tempfile
import zlib

# name -> keys (key names as in App/HW/Keypad/key_names.h)
SHOTS = {
    # Guidebook p. 1-2: the first worked example
    "home":  "3 . 7 6 / ( (-) 7 . 9 + 2nd x^2 5 ) + 2 LOG 4 5 ENTER",
    "graph": "Y= SIN X|T ENTER X|T x^2 / 4 (-) 2 GRAPH",
    "trace": "Y= X|T x^2 TRACE RIGHT RIGHT RIGHT",
    "math":  "MATH",
    "range": "RANGE",
    "mode":  "MODE",
}

HERE = os.path.dirname(os.path.abspath(__file__))
GOLDEN = os.path.join(HERE, "golden")
OUT = os.path.join(HERE, "shots-out")


def read_bmp(path):
    """(width, height, rows of RGB bytes, top first) from a 24-bit BMP."""
    with open(path, "rb") as f:
        data = f.read()
    offset, = struct.unpack_from("<I", data, 10)
    w, h = struct.unpack_from("<ii", data, 18)
    stride = (w * 3 + 3) & ~3
    rows = []
    for y in range(abs(h)):
        src = y if h < 0 else abs(h) - 1 - y          # BMP rows run bottom-up
        row = data[offset + src * stride: offset + src * stride + w * 3]
        rows.append(bytes(b for i in range(0, len(row), 3) for b in row[i:i + 3][::-1]))  # BGR -> RGB
    return w, abs(h), rows


def write_png(path, w, h, rows):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    raw = b"".join(b"\0" + r for r in rows)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def read_png(path):
    """Rows of RGB bytes from a PNG this script wrote (filter 0 on every row)."""
    with open(path, "rb") as f:
        data = f.read()
    pos, idat, w, h = 8, b"", 0, 0
    while pos < len(data):
        n, = struct.unpack_from(">I", data, pos)
        kind, body = data[pos + 4:pos + 8], data[pos + 8:pos + 8 + n]
        if kind == b"IHDR":
            w, h = struct.unpack_from(">II", body)
        elif kind == b"IDAT":
            idat += body
        pos += 12 + n
    raw = zlib.decompress(idat)
    return w, h, [raw[y * (w * 3 + 1) + 1:(y + 1) * (w * 3 + 1)] for y in range(h)]


def shoot(sim, keys, tmp):
    bmp = os.path.join(tmp, "shot.bmp")
    for f in ("neo81-state.bin", "neo81-programs.bin"):   # start from a fresh calculator
        if os.path.exists(os.path.join(tmp, f)):
            os.remove(os.path.join(tmp, f))
    subprocess.run([sim, "--headless", "--keys", keys, "--shot", bmp], cwd=tmp, check=True,
                   stdout=subprocess.DEVNULL)
    return read_bmp(bmp)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sim, update = os.path.abspath(sys.argv[1]), "--update" in sys.argv[2:]
    os.makedirs(GOLDEN, exist_ok=True)
    failed = []
    with tempfile.TemporaryDirectory() as tmp:
        for name, keys in SHOTS.items():
            w, h, rows = shoot(sim, keys, tmp)
            ref = os.path.join(GOLDEN, name + ".png")
            if update:
                write_png(ref, w, h, rows)
                print(f"updated {name}")
                continue
            if not os.path.exists(ref):
                failed.append(f"{name}: no reference (run with --update)")
                continue
            rw, rh, ref_rows = read_png(ref)
            if (rw, rh) == (w, h) and ref_rows == rows:
                print(f"ok      {name}")
                continue
            os.makedirs(OUT, exist_ok=True)
            write_png(os.path.join(OUT, name + ".png"), w, h, rows)
            changed, diff = 0, []
            for a, b in zip(rows, ref_rows):
                out = bytearray()
                for x in range(0, len(a), 3):
                    same = a[x:x + 3] == b[x:x + 3]
                    changed += not same
                    out += bytes(c // 3 for c in a[x:x + 3]) if same else b"\xff\x00\x00"
                diff.append(bytes(out))
            write_png(os.path.join(OUT, name + "-diff.png"), w, h, diff)
            failed.append(f"{name}: {changed} pixels differ (sim/shots-out/{name}.png, {name}-diff.png)")
    for f in failed:
        print("FAIL    " + f)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
