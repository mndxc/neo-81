"""Cut links on the carrier schematic (2026-11-29): one copper-bridged solder jumper per signal line.

Every 8080 line (TE, CSX, DCX, WRX, RDX, RESX, DB0-DB15) is split at a jumper JP1-JP22: pin 1 is
the panel side (net DB0 ...), pin 2 the FFC side (net DB0_FFC ...), which is what J2 now connects
to. As built the copper bridge joins them. If the main board's J4 order ever disagrees with J2,
cut the bridges and wire pad 1 of one line to pad 2 of another (README "Cut links"). The jumper
pads also replace the old probe pads TP1-TP22; the GND probe pad TP23 becomes TP1.

Text edit, like add_testpoints_sch.py, so the rest of the KiCad-saved file stays byte for byte.
Run once from hardware/display-carrier/:  python3 -I route/add_cutlinks_sch.py
"""
import os, re, sys, uuid
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'h7b0-board', 'schgen'))
import schlib
from schlib import Sheet, NS
from sexp import dump

SCH = os.path.join(HERE, '..', 'display-carrier.kicad_sch')
ROOT = '36d1850c-82db-4915-97b8-1e4dbe00b5c9'
schlib.PROJECT = 'display-carrier'
LINES = ['TE', 'CSX', 'DCX', 'WRX', 'RDX', 'RESX'] + ['DB%d' % i for i in range(16)]
J2_LABEL_X = '195.58'           # every J2 pin label sits at this x


class CarrierSheet(Sheet):
    def uid(self):
        self.n += 1
        return str(uuid.uuid5(NS, f'display-carrier/cutlinks2026-11-29/{self.n}'))

    def path(self):
        return '/' + ROOT


def top_blocks(text):
    """(start, end) of every depth-1 item in the file, end just past its ')' and newline."""
    out, depth, i, start, instr = [], 0, 0, None, False
    while i < len(text):
        c = text[i]
        if instr:
            if c == '\\':
                i += 1
            elif c == '"':
                instr = False
        elif c == '"':
            instr = True
        elif c == '(':
            depth += 1
            if depth == 2:
                start = text.rindex('\n', 0, i) + 1
        elif c == ')':
            if depth == 2:
                out.append((start, text.index('\n', i) + 1))
            depth -= 1
        i += 1
    return out


text = open(SCH).read()
if '"Jumper:SolderJumper_2_Bridged"' in text:
    raise SystemExit('cut links already added')

old_tp = {'TP%d' % n for n in range(1, 23)}
tp_x = {}                       # x of each old TP symbol (its wire and label share it)
for m in re.finditer(r'\(lib_id "Connector:TestPoint"\)\s*\(at ([\d.]+) 20\.32 0\)', text):
    ref = re.search(r'\(property "Reference" "([^"]+)"', text[m.end():m.end() + 3000]).group(1)
    if ref in old_tp:
        tp_x[ref] = m.group(1)
assert len(tp_x) == 22, tp_x
xs = set(tp_x.values())

drop = []
for s, e in top_blocks(text):
    b = text[s:e]
    if b.startswith('\t(symbol') and '(lib_id "Connector:TestPoint")' in b:
        ref = re.search(r'\(property "Reference" "([^"]+)"', b).group(1)
        if ref in old_tp:
            drop.append((s, e))
    elif b.startswith('\t(wire'):
        p = re.findall(r'\(xy ([\d.]+) ([\d.]+)\)', b)
        if len(p) == 2 and p[0][0] in xs and p[0] == (p[0][0], '20.32') and p[1] == (p[0][0], '22.86'):
            drop.append((s, e))
    elif b.startswith('\t(label'):
        m = re.match(r'\t\(label "([^"]+)"\s*\(at ([\d.]+) 22\.86 270\)', b)
        if m and m.group(1) in LINES and m.group(2) in xs:
            drop.append((s, e))
    elif b.startswith('\t(text') and 'Test pads TP1-TP23' in b:
        drop.append((s, e))
assert len(drop) == 22 * 3 + 1, len(drop)
for s, e in sorted(drop, reverse=True):
    text = text[:s] + text[e:]

# GND probe pad TP23 -> TP1
assert text.count('"TP23"') == 2
text = text.replace('"TP23"', '"TP1"')

# J2's labels -> the FFC-side nets
n = 0
for net in LINES:
    text, k = re.subn(r'\(label "%s"(\s*\(at %s )' % (net, J2_LABEL_X), r'(label "%s_FFC"\1' % net, text)
    assert k == 1, (net, k)
    n += k

schlib._pwr_counter[0] = max(int(v) for v in re.findall(r'\(reference "#PWR(\d+)"\)', text))
sh = CarrierSheet('', 'display-carrier.kicad_sch', '')
for i, net in enumerate(LINES):
    col, row = i % 11, i // 11
    sh.part('Jumper:SolderJumper_2_Bridged', 'JP%d' % (i + 1), net, 86 + 2.5 * col, 14 + 20 * row, rot_=90,
            nets={'1': net, '2': net + '_FFC'},
            fp='Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm', bom=False, pos=False,
            desc='Cut link: copper bridge from the panel side (pin 1) to the FFC side (pin 2). '
                 'Cut it to re-wire the line (README "Cut links"). Copper only')
sh.text('Cut links JP1-JP22 (2026-11-29): every 8080 line\n'
        'and RESX passes a copper-bridged solder jumper:\n'
        'pin 1 = panel side (net X), pin 2 = FFC side (X_FFC,\n'
        'on J2). If the main board\'s J4 order changes, cut\n'
        'the bridge and wire pad 1 to another line\'s pad 2.\n'
        'The pads are also the bus probe points.\n'
        'TP1 = GND probe pad.', 84, 43)
sh.junctions()

lib_txt = '\t\t' + dump(sh.libs['Jumper:SolderJumper_2_Bridged'], 2) + '\n'
items_txt = ''.join('\t' + dump(it, 1) + '\n' for it in sh.items)
ls = text.index('\t(lib_symbols')
ls_end = text.index('\n\t)\n', ls) + 1
text = text[:ls_end] + lib_txt + text[ls_end:]
ef = text.rindex('\n\t(sheet_instances') + 1
text = text[:ef] + items_txt + text[ef:]
open(SCH, 'w').write(text)
print('removed TP1-TP22; renamed %d J2 labels; added JP1-JP22' % n)
