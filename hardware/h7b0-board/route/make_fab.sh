#!/bin/sh
# JLCPCB order files for the main board: gerbers + drill (zipped), BOM and CPL.
# Run from hardware/h7b0-board/:  sh route/make_fab.sh [out-dir]   (default fab-outputs/rev-1)
# Modelled on display-carrier/route/make_fab.sh, with three differences:
#   - 6 copper layers (JLC06161H-3313 stackup, ROUTING_PLAN "Stage 1").
#   - every assembled part is on the BACK (B.Cu); the front carries the keypad pads only.
#   - the keypad pads must stay bare ENIG gold, so the front paste layer must be empty:
#     the script stops if F.Paste has a single flash or region in it.
# Checks ERC and DRC first and stops on any violation. Reads the board; never writes it.
# If kicad-cli hangs at 0 % CPU before doing anything (even `kicad-cli version`), it is blocked
# opening ~/Documents/KiCad (seen 2026-12-01: macOS wouldn't let anything list ~/Documents).
# Run with KICAD_DOCUMENTS_HOME set to any empty folder; this project's libraries are in ../libs.
set -eu
K=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
OUT=${1:-fab-outputs/rev-1}
NAME=h7b0-board
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# Errors and warnings, not exclusions: the one exclusion (U1's two VCAP pins, both typed Power
# output, joined on purpose per DS12110 Fig 15) carries its reason in the schematic.
$K sch erc --severity-error --severity-warning -o "$TMP/erc.rpt" $NAME.kicad_sch > "$TMP/erc.out"
grep -q 'Found 0 violations' "$TMP/erc.out" || { cat "$TMP/erc.out"; echo 'ERC not clean'; exit 1; }
# DRC runs on the zone fill STORED in the file, because that's what the gerbers plot (no
# --refill-zones): found 2026-12-01, two GND vias added after the last fill sat inside the In3 +3V3
# fill (a GND/+3V3 short in the plotted copper) while an in-memory refill reported DRC 0. If this
# fails with zone clearances, refill in KiCad (B) and save, then re-run.
# Errors and warnings, not exclusions: the one exclusion (U2 footprint differs from the
# library: thermal vias enlarged to 0.3 mm, 2026-12-01) carries its reason in the project file.
$K pcb drc --severity-error --severity-warning --schematic-parity -o "$TMP/drc.rpt" $NAME.kicad_pcb > "$TMP/drc.out"
[ "$(grep -c 'Found 0 ' "$TMP/drc.out")" = 3 ] || { cat "$TMP/drc.out"; echo 'DRC not clean (stale zone fill? press B in KiCad and save)'; exit 1; }

# Keep the hand-written ORDER.md; replace everything generated.
rm -rf "$OUT/gerber" "$OUT"/*.zip "$OUT"/*.csv; mkdir -p "$OUT/gerber"
$K pcb export gerbers -o "$OUT/gerber/" --subtract-soldermask \
  -l F.Cu,In1.Cu,In2.Cu,In3.Cu,In4.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts \
  $NAME.kicad_pcb > /dev/null
$K pcb export drill -o "$OUT/gerber/" --format excellon --excellon-units mm --excellon-separate-th \
  --generate-map --map-format pdf $NAME.kicad_pcb > /dev/null
rm -f "$OUT"/gerber/*.gbrjob

# Keypad pads: no paste on the front, ever (REV1_SCOPE "What's left before ordering" 5).
# A Gerber flash is a line ending in D03*; a region is G36*. Either one on F.Paste is a stop.
FP=$(ls "$OUT"/gerber/*F_Paste*)
if grep -q -E 'D03\*$|^G36\*' "$FP"; then echo "F.Paste is not empty: $FP"; exit 1; fi
echo 'F.Paste: empty (keypad pads stay bare gold)'

(cd "$OUT/gerber" && zip -q "../GERBER-$NAME.zip" ./*.g* ./*.drl)

# BOM (JLCPCB columns): parts marked "exclude from BOM" (keypad pads, test pads, header pads,
# jumpers, holes) drop out here
$K sch export bom -o "$TMP/bom.csv" --fields 'Value,Reference,Footprint,LCSC,${QUANTITY}' \
  --labels 'Comment,Designator,Footprint,LCSC Part #,Quantity' --group-by 'Value,Footprint,LCSC' \
  --ref-range-delimiter '' --exclude-dnp $NAME.kicad_sch > /dev/null
python3 -I - "$TMP/bom.csv" "$OUT/BOM-$NAME.csv" <<'EOF'
import csv, sys
rows = list(csv.DictReader(open(sys.argv[1])))
w = csv.writer(open(sys.argv[2], 'w', newline=''))
w.writerow(['Comment', 'Designator', 'Footprint', 'LCSC Part #', 'Quantity'])
n = 0
for r in rows:
    fp = r['Footprint'].split(':')[-1]
    assert r['LCSC Part #'].startswith('C'), r        # every placed line needs an LCSC number
    w.writerow([r['Comment'], r['Designator'].replace(' ', ''), fp, r['LCSC Part #'], r['Quantity']])
    n += int(r['Quantity'])
print('BOM: %d lines, %d parts' % (len(rows), n))
EOF

# CPL (JLCPCB columns). Every assembled part is on the back, so this exports the back side and
# refuses anything on the front. KiCad's back-side X is not negated (JLCPCB reads the board as
# seen from the top). Back-side rotations are KiCad's plus the per-part JLC_ROT offsets below:
# check them in JLCPCB's preview (ORDER.md).
$K pcb export pos -o "$TMP/pos.csv" --format csv --units mm --side both --exclude-dnp $NAME.kicad_pcb > /dev/null
python3 -I - "$TMP/pos.csv" "$OUT/CPL-$NAME.csv" "$OUT/BOM-$NAME.csv" <<'EOF'
import csv, sys
rows = list(csv.DictReader(open(sys.argv[1])))
front = [r['Ref'] for r in rows if r['Side'] != 'bottom']
assert not front, ('assembled parts on the front', front)
# JLCPCB's part models don't all share KiCad's zero orientation. These offsets were read from
# JLCPCB's placement preview on 2026-12-01 (pin-1 dot vs our silkscreen pin-1 mark), with the
# preview's sign: a positive angle turns a back-side part counter-clockwise as seen from the back
# (labels of Y2 at +90 and Y1/L3 at -90 showed it). U3, U6 (flow-through, either way works), J2
# and every 2-pin passive were already right. Re-check the preview after any part swap.
JLC_ROT = {'U1': 90, 'U5': 90, 'U7': 90,
           'U2': 180, 'U8': 180, 'D1': 180, 'D2': 180, 'J3': 180, 'J4': 180}
def rot(ref, a):
    a = (float(a) + JLC_ROT.get(ref, 0)) % 360
    return a - 360 if a > 180 else a
w = csv.writer(open(sys.argv[2], 'w', newline=''))
w.writerow(['Designator', 'Mid X', 'Mid Y', 'Rotation', 'Layer'])
for r in rows:
    w.writerow([r['Ref'], r['PosX'] + 'mm', r['PosY'] + 'mm', '%g' % rot(r['Ref'], r['Rot']), 'Bottom'])
assert set(JLC_ROT) <= {r['Ref'] for r in rows}, 'JLC_ROT names a part not in the CPL'
bom = {d for r in csv.DictReader(open(sys.argv[3])) for d in r['Designator'].split(',')}
cpl = {r['Ref'] for r in rows}
assert bom == cpl, ('BOM and CPL disagree', sorted(bom ^ cpl))
print('BOM/CPL: %d parts, all on the back' % len(cpl))
EOF
ls "$OUT" "$OUT/gerber"
