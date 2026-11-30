"""Remove J1 (Tag-Connect TC2030-NL, copper only) from the EXISTING MCU sheet, in place.

Why (2026-11-30, user decision; ROUTING_PLAN "U1 fan-out check"): J1's courtyard sits in the left
edge strip beside U1 pins 54-62, the one corner where the B.Cu fan-out ran out of room (89/90 pins
escaped with J1, 90/90 without). J6 (unfitted debug header pads) already carries SWDIO, SWCLK, SWO,
NRST and USART1, so no signal is lost; only the solder-free Tag-Connect cable option goes.

  mcu.kicad_sch - J1, its four label stubs (SWDIO, SWCLK, NRST, SWO), its +3V3/GND power symbols
                  and their stub wires; the lib symbol if nothing else uses it; the sheet note line.
Run once from hardware/h7b0-board/:  python3 -I schgen/drop_j1.py   (refuses if J1 is gone)
Then remove the footprint from the board (KiCad Python, see ROUTING_PLAN Progress log 2026-11-30).
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import parse, dump, find, find1

PATH = os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/mcu.kicad_sch'
LIB = 'Connector:Conn_ARM_SWD_TagConnect_TC2030-NL'
# J1's symbol at (284.48, 218.44): pin stubs and what sits on their far ends (read 2026-11-30).
WIRES = {((281.94, 208.28), (281.94, 205.74)), ((292.1, 220.98), (294.64, 220.98)),
         ((292.1, 213.36), (294.64, 213.36)), ((292.1, 218.44), (294.64, 218.44)),
         ((281.94, 228.6), (281.94, 231.14)), ((292.1, 223.52), (294.64, 223.52))}
LABELS = {('SWDIO', (294.64, 220.98)), ('NRST', (294.64, 213.36)),
          ('SWCLK', (294.64, 218.44)), ('SWO', (294.64, 223.52))}
POWER = {('power:+3V3', (281.94, 205.74)), ('power:GND', (281.94, 231.14))}
NOTE = '\n\nJ1 Tag-Connect TC2030-NL: copper only (excluded from BOM and position files).'


def at(n):
    a = find1(n, 'at')
    return (float(a[1]), float(a[2]))


def ref(n):
    return next(p[2] for p in find(n, 'property') if p[1] == 'Reference')


def main():
    tree = parse(open(PATH).read())
    keep, gone = [], []
    for n in tree:
        k = n[0] if isinstance(n, list) and n else None
        drop = False
        if k == 'symbol' and find1(n, 'lib_id'):
            lib = find1(n, 'lib_id')[1]
            drop = (lib == LIB and ref(n) == 'J1') or (lib, at(n)) in POWER
        elif k == 'wire':
            pts = tuple((float(p[1]), float(p[2])) for p in find(find1(n, 'pts'), 'xy'))
            drop = pts in WIRES
        elif k == 'label':
            drop = (n[1], at(n)) in LABELS
        (gone if drop else keep).append(n)
    want = 1 + len(WIRES) + len(LABELS) + len(POWER)
    if len(gone) != want:
        raise SystemExit(f'expected {want} items, found {len(gone)}: J1 already removed or the sheet changed')
    tree[:] = keep
    if not any(isinstance(n, list) and n[0] == 'symbol' and find1(n, 'lib_id') and find1(n, 'lib_id')[1] == LIB
               for n in tree):
        libs = find1(tree, 'lib_symbols')
        libs[:] = [s for s in libs if not (isinstance(s, list) and s[0] == 'symbol' and s[1] == LIB)]
    for t in [e for e in tree if isinstance(e, list) and e and e[0] == 'text']:
        if NOTE in t[1]:
            t[1] = t[1].replace(NOTE, '')
            break
    else:
        raise SystemExit('sheet note line not found')
    open(PATH, 'w').write(dump(tree) + '\n')
    print(f'mcu.kicad_sch: removed J1 and {len(gone) - 1} stub items; note updated')


main()
