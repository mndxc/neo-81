"""Add R29, a 10k pull-up from the display's CSX to +3V3, to the EXISTING MCU sheet, in place.

Why (2026-11-30, REV1_SCOPE.md "Changes after the freeze"; IC_GUIDE sec. 8): the H7's GPIOs are in
analog mode (high-Z) from reset until the FMC driver runs, and nothing else holds the panel's control
lines (only RESX has a pull-up, carrier R1). With CSX floating, the panel can take random writes or,
with RDX also floating low, drive DB0-DB15. In ROM DFU the bootloader runs SPI4 as a slave on
PE11-PE14 (= DB8-DB11, AN2606 Table 145) and drives PE13 whenever PE11 reads low, so the two could
fight. CSX held high deselects the panel in every one of those states (reset, unprogrammed MCU, DFU,
Standby) and stops the floating bus drawing current in Standby. The carrier is frozen, so it goes here.

  mcu.kicad_sch - R29 10k (C25804, Basic: R1/R15's part) between +3V3 and the CSX global label;
                  the sheet note gains two lines.
Run once from hardware/h7b0-board/:  python3 -I schgen/csx_pullup.py   (refuses if R29 exists)
"""
import glob, os, re, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import schlib
from schlib import Sheet, GLOBALS, NS
from sexp import parse, dump, find, find1
from build import res

BOARD = schlib.HW + '/h7b0-board'
GLOBALS.update(['CSX'])


# The three helpers below are copied from wrx_damp.py (which runs its main() on import).
def max_ref(prefix):
    n = 0
    for f in glob.glob(BOARD + '/*.kicad_sch'):
        for m in re.finditer(r'\(reference "%s(\d+)"\)' % re.escape(prefix), open(f).read()):
            n = max(n, int(m.group(1)))
    return n


def splice(sh, tree):
    libs = find1(tree, 'lib_symbols')
    have = {s[1] for s in find(libs, 'symbol')}
    for k in sorted(sh.libs):
        if k not in have:
            libs.append(sh.libs[k])
    sh.junctions()
    i = next(i for i, e in enumerate(tree) if isinstance(e, list) and e and e[0] == 'embedded_fonts')
    tree[i:i] = sh.items


def replace_text(tree, old, new):
    for t in [e for e in tree if isinstance(e, list) and e and e[0] == 'text']:
        raw = t[1].replace('\n', '\\n')
        if old in raw:
            t[1] = raw.replace(old, new).replace('\\n', '\n')
            return
    raise SystemExit('text not found: ' + old[:50])

NOTE_OLD = '  As built = no resistor. Cut JP2 to damp WRX ringing (IC_GUIDE sec. 8).'
NOTE_NEW = (NOTE_OLD + '\\n- CSX (PD7, pin 88): R29 10k pull-up holds the panel deselected while the FMC pins are\\n'
            '  high-Z (reset, ROM DFU, Standby, unprogrammed MCU) (IC_GUIDE sec. 8).')


class AddSheet(Sheet):
    def uid(self):
        self.n += 1
        return str(uuid.uuid5(NS, f'{self.fname}/csxpullup2026-11-30/{self.n}'))


def main():
    if max_ref('R') >= 29:
        raise SystemExit('R29 already exists: the CSX pull-up was added already')
    schlib._pwr_counter[0] = max_ref('#PWR')
    path = f'{BOARD}/mcu.kicad_sch'
    tree = parse(open(path).read())
    sh = AddSheet('MCU', 'mcu.kicad_sch', '')
    res(sh, 'R29', '10k', 'C25804', 104, 90, '+3V3', 'CSX',
        desc='Display CSX pull-up: panel deselected while the FMC pins are high-Z (IC_GUIDE sec. 8)')
    splice(sh, tree)
    replace_text(tree, NOTE_OLD, NOTE_NEW)
    open(path, 'w').write(dump(tree) + '\n')
    print('mcu.kicad_sch: added R29 (+3V3 -> CSX); note updated')


main()
