#!/bin/sh
# JLCPCB order files for the display carrier: gerbers + drill (zipped), BOM and CPL.
# Run from hardware/display-carrier-rev-b/:  sh route/make_fab.sh [out-dir]   (default fab-outputs/rev-B)
# Also runs route/verify_revb.py (the checks DRC cannot make) and stops if any fails.
# Checks ERC and DRC first and stops on any violation.
set -eu
K=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
OUT=${1:-fab-outputs/rev-B}
NAME=display-carrier-rev-b
PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
export KICAD_DOCUMENTS_HOME=${KICAD_DOCUMENTS_HOME:-$(mktemp -d)}   # kicad-cli hangs if macOS blocks ~/Documents
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

$K sch erc --severity-all -o "$TMP/erc.rpt" $NAME.kicad_sch | grep -q 'Found 0 violations' || { echo 'ERC not clean'; exit 1; }
$K pcb drc --severity-all --schematic-parity -o "$TMP/drc.rpt" $NAME.kicad_pcb > "$TMP/drc.out"
[ "$(grep -c 'Found 0 ' "$TMP/drc.out")" = 3 ] || { cat "$TMP/drc.out"; echo 'DRC not clean'; exit 1; }
$PY route/verify_revb.py 2>&1 | grep -E '^(ok|FAIL|      )' > "$TMP/verify.out" || true
grep -q FAIL "$TMP/verify.out" && { cat "$TMP/verify.out"; echo 'verify_revb.py failed'; exit 1; }
[ "$(grep -c '^ok' "$TMP/verify.out")" -ge 21 ] || { cat "$TMP/verify.out"; echo 'verify_revb.py did not run'; exit 1; }

rm -rf "$OUT"; mkdir -p "$OUT/gerber"
$K pcb export gerbers -o "$OUT/gerber/" --subtract-soldermask \
  -l F.Cu,B.Cu,F.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts $NAME.kicad_pcb > /dev/null
$K pcb export drill -o "$OUT/gerber/" --format excellon --excellon-units mm --excellon-separate-th \
  --generate-map --map-format pdf $NAME.kicad_pcb > /dev/null
rm -f "$OUT"/gerber/*.gbrjob
(cd "$OUT/gerber" && zip -q "../GERBER-$NAME.zip" ./*.g* ./*.drl)

# BOM (JLCPCB columns): parts marked "exclude from BOM" (jumpers, test pad, holes) drop out here
$K sch export bom -o "$TMP/bom.csv" --fields 'Value,Reference,Footprint,LCSC,${QUANTITY}' \
  --labels 'Comment,Designator,Footprint,LCSC Part #,Quantity' --group-by 'Value,Footprint,LCSC' \
  --ref-range-delimiter '' --exclude-dnp $NAME.kicad_sch > /dev/null
python3 -I - "$TMP/bom.csv" "$OUT/BOM-$NAME.csv" <<'EOF'
import csv, sys
rows = list(csv.DictReader(open(sys.argv[1])))
w = csv.writer(open(sys.argv[2], 'w', newline=''))
w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #', 'Quantity'])
for r in rows:
    fp = r['Footprint'].split(':')[-1]
    assert r['LCSC Part #'].startswith('C'), r        # every placed line needs an LCSC number
    w.writerow([r['Comment'], r['Designator'].replace(' ', ''), fp, r['LCSC Part #'], r['Quantity']])
EOF

# CPL (JLCPCB columns): footprints marked "exclude from position files" drop out here
$K pcb export pos -o "$TMP/pos.csv" --format csv --units mm --side front --exclude-dnp $NAME.kicad_pcb > /dev/null
python3 -I - "$TMP/pos.csv" "$OUT/CPL-$NAME.csv" "$OUT/BOM-$NAME.csv" <<'EOF'
import csv, sys
rows = list(csv.DictReader(open(sys.argv[1])))
w = csv.writer(open(sys.argv[2], 'w', newline=''))
w.writerow(['Designator', 'Mid X', 'Mid Y', 'Rotation', 'Layer'])
for r in rows:
    w.writerow([r['Ref'], r['PosX'] + 'mm', r['PosY'] + 'mm', '%g' % float(r['Rot']), 'Top'])
bom = {d for r in csv.DictReader(open(sys.argv[3])) for d in r['Designator'].split(',')}
cpl = {r['Ref'] for r in rows}
assert bom == cpl, ('BOM and CPL disagree', bom ^ cpl)
print('BOM/CPL parts:', ' '.join(sorted(cpl)))
EOF
ls "$OUT" "$OUT/gerber"
