#!/bin/zsh
# Export both rev 1 boards from KiCad as 3D meshes for ti81_case.scad.
# Read-only on the (frozen) board files: it only writes into ./boards/ (gitignored).
# Each board is split into two meshes, so OpenSCAD can colour them: the bare board and its parts.
set -e
HERE=${0:A:h}
HW=${HERE}/../..
KCLI=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
OUT=${HERE}/boards
mkdir -p "$OUT"
# kicad-cli hangs if macOS blocks ~/Documents; point it at an empty folder instead.
export KICAD_DOCUMENTS_HOME=$(mktemp -d)

for b in h7b0-board/h7b0-board display-carrier/display-carrier; do
  n=${b:t}
  "$KCLI" pcb export stl --force --subst-models --board-only \
      -o "$OUT/$n-pcb.stl" "$HW/$b.kicad_pcb" | grep -v '^$' || true
  "$KCLI" pcb export stl --force --subst-models --no-board-body \
      -o "$OUT/$n-parts.stl" "$HW/$b.kicad_pcb" | grep -v '^$' || true
done

# ASCII STL -> binary STL (about 4x smaller, and OpenSCAD loads it faster).
python3 -I "$HERE/stl_to_binary.py" "$OUT"/*.stl
ls -la "$OUT"
