#!/bin/sh
# Build rev B from rev A's frozen files (2026-12-20): copy, rename the project, apply the rev B
# schematic and board changes, draw the outline, place and route. Re-running rebuilds the same
# board from scratch, so edit the scripts (geometry.py first), not the KiCad files, until the
# design is frozen. Rev A (hardware/display-carrier/) is only read.
# Run from hardware/display-carrier-rev-b/:  sh route/build.sh
set -eu
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
A=../display-carrier/display-carrier
N=display-carrier-rev-b
DATE=2026-12-21   # order date: silkscreen ${ISSUE_DATE} and the title block
quiet() { grep -v -E 'Fontconfig|wxApp|swig/python' || true; }

cp $A.kicad_pro $N.kicad_pro
cp $A.kicad_sch $N.kicad_sch
cp $A.kicad_pcb $N.kicad_pcb
sed -i '' 's/(project "display-carrier"$/(project "display-carrier-rev-b"/' $N.kicad_sch
sed -i '' -e 's/"filename": "display-carrier.kicad_pro"/"filename": "display-carrier-rev-b.kicad_pro"/' \
  -e 's/"filename": "display-carrier.kicad_sch"/"filename": "display-carrier-rev-b.kicad_sch"/' \
  -e 's/"name": "display-carrier",/"name": "display-carrier-rev-b",/' \
  -e "s/\"ISSUE_DATE\": \"2026-11-27\"/\"ISSUE_DATE\": \"$DATE\"/" -e 's/"REVISION": "A"/"REVISION": "B"/' $N.kicad_pro
sed -i '' -e "s/(property \"ISSUE_DATE\" \"2026-11-27\")/(property \"ISSUE_DATE\" \"$DATE\")/" \
  -e 's/(property "REVISION" "A")/(property "REVISION" "B")/' -e "s/(date \"2026-11-29\")/(date \"$DATE\")/" \
  -e 's/^		(rev "1")$/		(rev "B")/' $N.kicad_pcb
grep -q "\"ISSUE_DATE\": \"$DATE\"" $N.kicad_pro && grep -q "(date \"$DATE\")" $N.kicad_pcb && grep -q '"REVISION": "B"' $N.kicad_pro && grep -q '(property "REVISION" "B")' $N.kicad_pcb

python3 -I route/revb_sch.py
$PY route/revb_pcb.py 2>&1 | quiet
$PY route/outline_carrier.py 2>&1 | quiet
$PY route/route_carrier.py 2>&1 | quiet
rm -f $N.kicad_prl
