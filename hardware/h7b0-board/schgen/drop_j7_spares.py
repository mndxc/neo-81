"""Leave J7-only spare GPIOs unconnected, in the EXISTING MCU sheet, in place (routing escalation 3).

Why (2026-12-01, ROUTING_PLAN "Stage 8"): U1's fan-out jams round its south and lower-left sides.
Each J7 spare is a separate U1 escape running to the header at the board's bottom-left through
the most crowded corner; the spares that the router can't fit are disconnected here rather than
giving up a real function. Escalation 3 of the stage 6/8 brief ("leave J7-only spare-GPIO pins
unconnected: edit the schematic in place, ERC 0, sync the board, parity 0").

Each spare net is drawn as two local labels, one on a short wire stub at U1's pin and one at J7's
pin. For every net named on the command line this removes both labels and both stubs and puts a
no-connect flag on each pin end. Run from hardware/h7b0-board/:
  python3 -I schgen/drop_j7_spares.py PA4 PA5 ...      (net names as on the sheet, without /MCU/)
then sync the board (KiCad Python: the U1/J7 pads of those nets go to no net) and check ERC/parity.
Refuses if a name isn't found exactly twice.
"""
import os
import sys
import uuid

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import parse, dump, find, find1, Sym  # noqa: E402

PATH = os.environ.get('SCH') or os.path.dirname(os.path.dirname(os.path.abspath(__file__))) + '/mcu.kicad_sch'
SPARES = {'PA4', 'PA5', 'PA6', 'PA7', 'PA8_MCO1', 'PA15', 'PB1', 'PB4', 'PB15',
          'PC2_C', 'PC3_C', 'PC11', 'PC12', 'PD2', 'PD3'}


def at(n):
    a = find1(n, 'at')
    return (round(float(a[1]), 3), round(float(a[2]), 3))


def main():
    names = sys.argv[1:]
    bad = [n for n in names if n not in SPARES]
    if bad or not names:
        raise SystemExit('not J7 spares: %s (allowed: %s)' % (bad, sorted(SPARES)))
    tree = parse(open(PATH).read())
    labels = {}
    for n in tree:
        if isinstance(n, list) and n and n[0] == 'label' and n[1] in names:
            labels.setdefault(n[1], []).append(n)
    for name in names:
        if len(labels.get(name, [])) != 2:
            raise SystemExit('%s: expected 2 labels, found %d (already dropped?)' % (name, len(labels.get(name, []))))
    gone, flags = [], []
    for name in names:
        for lab in labels[name]:
            p = at(lab)
            stubs = []
            for w in tree:
                if isinstance(w, list) and w and w[0] == 'wire':
                    pts = [(round(float(x[1]), 3), round(float(x[2]), 3)) for x in find(find1(w, 'pts'), 'xy')]
                    if p in pts:
                        stubs.append((w, pts))
            if len(stubs) != 1:
                raise SystemExit('%s at %s: expected one stub wire, found %d' % (name, p, len(stubs)))
            w, pts = stubs[0]
            pin_end = pts[1] if pts[0] == p else pts[0]
            gone += [lab, w]
            flags.append(pin_end)
    tree[:] = [n for n in tree if not any(n is g for g in gone)]
    i = max(k for k, n in enumerate(tree) if isinstance(n, list) and n and n[0] == 'no_connect')
    for x, y in flags:
        tree.insert(i + 1, [Sym('no_connect'), [Sym('at'), x, y], [Sym('uuid'), str(uuid.uuid4())]])
    open(PATH, 'w').write(dump(tree) + '\n')
    print('mcu.kicad_sch: dropped %s (%d labels, %d stubs, %d no-connect flags)' % (
        ' '.join(names), len(gone) // 2, len(gone) // 2, len(flags)))


main()
