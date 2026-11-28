"""Add display-bus test pads TP1-TP23 to the carrier schematic (added 2026-11-28).

The main board has no display-bus test pads; they live here, on the carrier's component side,
which faces the back of the calculator (README "Test pads"). One pad per 8080 signal (DB0-DB15,
CSX, DCX, WRX, RDX, TE, RESX) plus a GND pad. Copper only: excluded from BOM and position files.

The new symbols are inserted as text, so the rest of the KiCad-saved file stays byte for byte.
Run once from hardware/display-carrier/:  python3 -I route/add_testpoints_sch.py
"""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'h7b0-board', 'schgen'))
import schlib
from schlib import Sheet, NS
from sexp import dump
import uuid

SCH = os.path.join(HERE, '..', 'display-carrier.kicad_sch')
ROOT = '36d1850c-82db-4915-97b8-1e4dbe00b5c9'
schlib.PROJECT = 'display-carrier'

NETS = ['TE', 'CSX', 'DCX', 'WRX', 'RDX', 'RESX'] + ['DB%d' % i for i in range(16)] + ['GND']


class CarrierSheet(Sheet):
    def uid(self):
        self.n += 1
        return str(uuid.uuid5(NS, f'display-carrier/tp2026-11-28/{self.n}'))

    def path(self):
        return '/' + ROOT


text = open(SCH).read()
if '(reference "TP1")' in text:
    raise SystemExit('TP1 already exists: test pads were added already')
schlib._pwr_counter[0] = max(int(n) for n in re.findall(r'\(reference "#PWR(\d+)"\)', text))

sh = CarrierSheet('', 'display-carrier.kicad_sch', '')
for i, net in enumerate(NETS):
    fp = 'TestPoint:TestPoint_Pad_D1.5mm' if net == 'GND' else 'TestPoint:TestPoint_Pad_D1.0mm'
    sh.part('Connector:TestPoint', f'TP{i + 1}', net, 10 + 2.5 * i, 8, nets={'1': net}, fp=fp, bom=False,
            pos=False, desc='test pad (copper only)')
sh.text('Test pads TP1-TP23 (copper only, 2026-11-28): every 8080 bus\n'
        'line + RESX, on the component side (faces the back of the\n'
        'calculator). The main board has no display-bus test pads.', 44, 58)
sh.junctions()

# lib symbol: add Connector:TestPoint if this schematic doesn't have it yet
lib_txt = ''
if '(symbol "Connector:TestPoint"' not in text:
    lib_txt = '\t\t' + dump(sh.libs['Connector:TestPoint'], 2) + '\n'
items_txt = ''.join('\t' + dump(it, 1) + '\n' for it in sh.items)

ls = text.index('\t(lib_symbols')
ls_end = text.index('\n\t)\n', ls) + 1          # start of the "\t)" closing lib_symbols
text = text[:ls_end] + lib_txt + text[ls_end:]
ef = text.rindex('\n\t(sheet_instances') + 1
text = text[:ef] + items_txt + text[ef:]
open(SCH, 'w').write(text)
print('added', len(NETS), 'test pads')
