"""Add the WRX damping option (R28 33R + JP2 bridged solder jumper) to the EXISTING MCU sheet, in place.

Why (2026-11-29, REV1_SCOPE.md "Changes after the freeze"; IC_GUIDE sec. 8): WRX (FMC_NWE, PD5) is the
display's write strobe and runs ~230 mm (main board + 50 mm FFC + carrier). A double edge from ringing
writes an extra pixel and shifts the image. The board is JLCPCB-assembled, so a damping resistor can't
be added later. R28 (33R) sits in series next to U1 pin 86 and JP2, a solder jumper bridged in copper,
shorts it: as built WRX is a plain track (full data-hold margin). If the scope shows ringing, cut JP2's
link with a knife to put the 33R in circuit; a solder blob across JP2 undoes it.

  mcu.kicad_sch - U1 pin 86's global label WRX becomes the local label FMC_NWE; R28 and JP2 join
                  FMC_NWE to WRX in parallel; the sheet note gains two lines.
Run once from hardware/h7b0-board/:  python3 -I schgen/wrx_damp.py   (refuses if R28 or JP2 exists)
"""
import glob, os, re, sys, uuid
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import schlib
from schlib import Sheet, GLOBALS, NS, S
from sexp import parse, dump, find, find1
from build import res

BOARD = schlib.HW + '/h7b0-board'
GLOBALS.update(['WRX'])

NOTE_OLD = '  solder jumper to +3V3 for ROM DFU.'
NOTE_NEW = (NOTE_OLD + '\\n- WRX (PD5, pin 86): R28 33R in series, shorted by JP2 (copper-bridged solder jumper).\\n'
            '  As built = no resistor. Cut JP2 to damp WRX ringing (IC_GUIDE sec. 8).')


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


def relabel_pin86(tree):
    """U1 pin 86's global label WRX (at 177.8, 167.64) -> local label FMC_NWE, same place."""
    hits = [i for i, e in enumerate(tree) if isinstance(e, list) and e and e[0] == 'global_label'
            and e[1] == 'WRX']
    if len(hits) != 1:
        raise SystemExit(f'expected one WRX global label on the MCU sheet, found {len(hits)}')
    g = tree[hits[0]]
    at, eff_, uid = find1(g, 'at'), find1(g, 'effects'), find1(g, 'uuid')
    if [float(at[1]), float(at[2])] != [177.8, 167.64]:
        raise SystemExit('WRX label is not where pin 86 was: check by hand')
    tree[hits[0]] = [S('label'), 'FMC_NWE', at, [S('fields_autoplaced'), S('yes')], eff_, uid]


class AddSheet(Sheet):
    def uid(self):
        self.n += 1
        return str(uuid.uuid5(NS, f'{self.fname}/wrxdamp2026-11-29/{self.n}'))


def main():
    if max_ref('R') >= 28 or max_ref('JP') >= 2:
        raise SystemExit('R28 or JP2 already exists: the WRX damping was added already')
    schlib._pwr_counter[0] = max_ref('#PWR')
    path = f'{BOARD}/mcu.kicad_sch'
    tree = parse(open(path).read())
    relabel_pin86(tree)
    sh = AddSheet('MCU', 'mcu.kicad_sch', '')
    res(sh, 'R28', '33R', 'C23140', 104, 73, 'FMC_NWE', 'WRX', orient='h',
        desc='WRX series damping, in circuit only when JP2 is cut (IC_GUIDE sec. 8)')
    sh.part('Jumper:SolderJumper_2_Bridged', 'JP2', 'WRX damp (cut)', 104, 78, 0,
            nets={'1': 'FMC_NWE', '2': 'WRX'}, bom=False, pos=False,
            fp='Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm', ds='~',
            fieldpos=((103, 76.6), (99.5, 79.6), 'left'),
            desc='Copper-bridged: shorts R28. Cut the link to put R28 in series with WRX (copper only)')
    splice(sh, tree)
    replace_text(tree, NOTE_OLD, NOTE_NEW)
    open(path, 'w').write(dump(tree) + '\n')
    print('mcu.kicad_sch: WRX at pin 86 -> FMC_NWE; added R28, JP2; note updated')


main()
