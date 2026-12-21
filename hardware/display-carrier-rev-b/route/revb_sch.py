"""Rev B schematic changes (2026-12-20), applied once to the copy of the rev A schematic.

1. Drop the cut links JP1-JP22 (README "Rev B parking lot", 2026-12-19): delete the 22 jumpers,
   their 44 wires and 44 labels and the cut-link note, which rev A's add_cutlinks_sch.py appended
   just before (sheet_instances); delete the jumper's lib symbol; put J2's labels back on the
   plain nets (TE_FFC -> TE ...).
2. J1 becomes the dual-contact back-flip XUNPU FPC-05FB-50PH20 (C2856838), so the tail goes in
   without a U-turn. The pin-to-net map does not change: the part sits turned round (mouth toward
   the panel edge) and its pads are numbered the other way, so pad n still meets panel pin 51 - n
   (README "How the panel tail reaches J1").
3. J2 becomes the same FPC-05FB (2026-12-20: one Extended feeder for the carrier). Each signal
   keeps its contact position, which is the main board's J4 contract; since the FB counts its pads
   the other way, J2 pad n takes rev A pad 51 - n's net (labels and power symbols mirrored).

Text edit, like rev A's scripts, so the rest of the KiCad-saved file stays byte for byte.
Run once from hardware/display-carrier-rev-b/:  python3 -I route/revb_sch.py
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
SCH = os.path.join(HERE, '..', 'display-carrier-rev-b.kicad_sch')
LINES = ['TE', 'CSX', 'DCX', 'WRX', 'RDX', 'RESX'] + ['DB%d' % i for i in range(16)]
J2_LABEL_X = '195.58'


def blocks(text, depth_want):
    """(start, end) of every item at depth_want (1 = top level), from its line start to past ')\\n'."""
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
            if depth == depth_want + 1:
                start = text.rindex('\n', 0, i) + 1
        elif c == ')':
            if depth == depth_want + 1:
                out.append((start, text.index('\n', i) + 1))
            depth -= 1
        i += 1
    return out


text = open(SCH).read()
if 'SolderJumper_2_Bridged' not in text:
    raise SystemExit('already applied')

# ---- 1. cut links ----------------------------------------------------------------------------
top = blocks(text, 1)
first_jp = text.index('(lib_id "Jumper:SolderJumper_2_Bridged")')
# the appended run starts with the first jumper's two wires and two labels, just before it
jp_idx = [k for k, (s, e) in enumerate(top) if s <= first_jp < e][0]
run_start = jp_idx - 4
run_end = [k for k, (s, e) in enumerate(top) if text[s:e].startswith('\t(sheet_instances')][0]
run = [text[s:e] for s, e in top[run_start:run_end]]
kinds = [r.split(None, 1)[0].strip('\t(') for r in run]
assert (kinds.count('wire'), kinds.count('label'), kinds.count('symbol'), kinds.count('text')) == (44, 44, 22, 1), kinds
assert all('SolderJumper' in r for r in run if r.startswith('\t(symbol'))
assert 'Cut links JP1-JP22' in run[-1]
for r in run:
    if r.startswith('\t(label'):
        assert re.match(r'\t\(label "(%s)(_FFC)?"' % '|'.join(LINES), r), r[:40]
text = text[:top[run_start][0]] + text[top[run_end][0]:]

ls = [(s, e) for s, e in blocks(text, 2) if text[s:e].startswith('\t\t(symbol "Jumper:SolderJumper_2_Bridged"')]
assert len(ls) == 1
text = text[:ls[0][0]] + text[ls[0][1]:]

n = 0
for net in LINES:
    text, k = re.subn(r'\(label "%s_FFC"(\s*\(at %s )' % (net, J2_LABEL_X), r'(label "%s"\1' % net, text)
    assert k == 1, (net, k)
    n += k
assert '_FFC' not in text

# ---- 2. J1 -------------------------------------------------------------------------------------
sym = [(s, e) for s, e in blocks(text, 1)
       if text[s:e].startswith('\t(symbol') and '(property "Reference" "J1"' in text[s:e]]
assert len(sym) == 1
s, e = sym[0]
b = text[s:e]
for old, new in (('"FPC-05F-50PH20"', '"FPC-05FB-50PH20"'),
                 ('"EasyEDA:FPC-SMD_50P-P0.50_FPC-05F-50PH20"', '"EasyEDA:FPC-SMD_50P-P0.50_FPC-05FB-50PH20"'),
                 ('C2856813', 'C2856838')):
    assert old in b, old
    b = b.replace(old, new)
text = text[:s] + b + text[e:]

# ---- 3. J2 -------------------------------------------------------------------------------------
# Same part as J1 (one Extended feeder). Its pads count the other way from the FPC-05F, so FB pad n
# sits where FPC-05F pad 51 - n sat and must carry that net: every label and power symbol on J2's
# pin stubs (x 195.58, pin 1 at y 54.61 ... pin 50 at 179.07) moves to the mirrored pin row. The
# 50 wire stubs are identical, so they stay.
sym = [(s, e) for s, e in blocks(text, 1)
       if text[s:e].startswith('\t(symbol') and '(property "Reference" "J2"' in text[s:e]]
assert len(sym) == 1
s, e = sym[0]
b = text[s:e]
for old, new in (('"FPC-05F-50PH20"', '"FPC-05FB-50PH20"'),
                 ('"EasyEDA:FPC-SMD_50P-P0.50_FPC-05F-50PH20"', '"EasyEDA:FPC-SMD_50P-P0.50_FPC-05FB-50PH20"'),
                 ('C2856813', 'C2856838')):
    assert old in b, old
    b = b.replace(old, new)
text = text[:s] + b + text[e:]

PIN1_Y, PIN50_Y = 54.61, 179.07
moved = []
out, pos = [], 0
for s, e in blocks(text, 1):
    blk = text[s:e]
    m = re.match(r'\t\((label "[^"]*"|symbol)\s', blk)
    at = re.search(r'\(at ([\d.]+) ([\d.]+)', blk)
    if not m or not at or at.group(1) != '195.58' or not PIN1_Y - 0.01 < float(at.group(2)) < PIN50_Y + 0.01:
        continue
    if m.group(1) == 'symbol':
        assert re.search(r'\(lib_id "power:(GND|\+3V3)"\)', blk), blk[:80]
    y0 = float(at.group(2))
    d = round(PIN1_Y + PIN50_Y - 2 * y0, 2)
    blk = re.sub(r'\(at ([\d.]+) ([\d.]+)',
                 lambda q: '(at %s %s' % (q.group(1), ('%.2f' % (float(q.group(2)) + d)).rstrip('0').rstrip('.')), blk)
    moved.append(round(PIN1_Y + PIN50_Y - y0, 2))
    out.append(text[pos:s] + blk)
    pos = e
text = ''.join(out) + text[pos:]
rows = sorted(moved)
assert len(rows) == 50 and len(set(rows)) == 50, (len(rows), len(set(rows)))   # one object per pin
assert abs(rows[0] - PIN1_Y) < 0.01 and abs(rows[-1] - PIN50_Y) < 0.01

old_note = ('J1 pad n = panel FPC pin 51-n: the ZIF mouth is opposite its pads, '
            'so the tail meets pad 50 first (labels show panel pin).')
new_note = ('J1 pad n = panel FPC pin 51-n (rev B: dual-contact FPC-05FB, mouth toward the panel edge; '
            'its pads count the other way, so the map is unchanged). Labels show panel pin.\\n'
            'J2 is the same FPC-05FB (rev B): pad n = rev A J2 pad 51-n, the same contact position, '
            'so main board J4 pin n = J2 pad n.')
assert text.count(old_note) == 1
text = text.replace(old_note, new_note)

open(SCH, 'w').write(text)
print('removed 22 cut links (%d items) and the jumper lib symbol; %d J2 labels back on plain nets; '
      'J1 and J2 -> FPC-05FB-50PH20, J2 pins mirrored (%d objects)' % (run_end - run_start, n, len(moved)))
