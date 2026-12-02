"""Convert ASCII STL files to binary STL in place. Binary files are left alone."""
import struct
import sys

import numpy as np


def convert(path):
    with open(path, "rb") as f:
        head = f.read(5)
    if head != b"solid":
        return
    verts = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if line.startswith("vertex"):
                verts.append(line.split()[1:4])
    v = np.asarray(verts, dtype=np.float32).reshape(-1, 3, 3)
    n = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])
    ln = np.linalg.norm(n, axis=1, keepdims=True)
    n = np.divide(n, ln, out=np.zeros_like(n), where=ln > 0)
    rec = np.zeros(len(v), dtype=[("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")])
    rec["n"] = n
    rec["v"] = v
    with open(path, "wb") as f:
        f.write(b"binary STL from stl_to_binary.py".ljust(80, b" "))
        f.write(struct.pack("<I", len(v)))
        f.write(rec.tobytes())
    print(f"{path}: {len(v)} triangles")


for p in sys.argv[1:]:
    convert(p)
