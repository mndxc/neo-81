#!/bin/zsh
# Export the main board (rev 1) and the display carrier (rev B) from KiCad as 3D meshes for ti81_case.scad.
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

# Only fitted parts get 3D models: anything excluded from the BOM (unfitted headers J5-J8 and
# other copper-only pads) is left out.
for b in h7b0-board/h7b0-board display-carrier-rev-b/display-carrier-rev-b; do
  n=${b:t}
  fitted=$(python3 -I "$HERE/fitted_refs.py" "$HW/$b.kicad_pcb")
  "$KCLI" pcb export stl --force --subst-models --board-only \
      -o "$OUT/$n-pcb.stl" "$HW/$b.kicad_pcb" | grep -v '^$' || true
  "$KCLI" pcb export stl --force --subst-models --no-board-body --component-filter "$fitted" \
      -o "$OUT/$n-parts.stl" "$HW/$b.kicad_pcb" | grep -v '^$' || true
  "$KCLI" pcb export step --force --subst-models --include-silkscreen --include-soldermask \
      --component-filter "$fitted" -o "$OUT/$n.step" "$HW/$b.kicad_pcb" | grep -v '^$' || true
done

# ASCII STL -> binary STL (about 4x smaller, and OpenSCAD loads it faster).
# Needs numpy: the system python3 may not have it, FreeCAD's Python does.
PY=python3; $PY -c 'import numpy' 2>/dev/null || PY=/Applications/FreeCAD.app/Contents/Resources/bin/python
$PY -I "$HERE/stl_to_binary.py" "$OUT"/*.stl
ls -la "$OUT"
