"""Compare KiCad's exported netlist with the intended pin->net map written by build.py."""
import json, os, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import parse, find, find1

from sexp import KICAD
K = KICAD + '/Contents/MacOS/kicad-cli'
HERE = os.path.dirname(os.path.abspath(__file__))
BOARD = os.path.dirname(HERE)
BUILD = os.path.join(HERE, 'build')
os.makedirs(BUILD, exist_ok=True)
out = os.path.join(BUILD, 'net.net')
subprocess.run([K, 'sch', 'export', 'netlist', '--format', 'kicadsexpr', '-o', out, BOARD + '/h7b0-board.kicad_sch'],
               check=True, capture_output=True)
nl = parse(open(out).read())
actual = {}
netpins = {}
for net in find(find1(nl, 'nets'), 'net'):
    name = find1(net, 'name')[1]
    nodes = [(find1(n, 'ref')[1], find1(n, 'pin')[1]) for n in find(net, 'node')]
    netpins[name] = nodes
    for rp in nodes:
        actual[rp] = name
intended = {tuple(k.split('|')): v for k, v in json.load(open(os.path.join(BUILD, 'intended.json'))).items()}
errors = 0
# 1. every intended pin is on the right net (NC pins must be alone)
for (ref, pin), want in sorted(intended.items()):
    got = actual.get((ref, pin))
    if got is None:
        print('MISSING from netlist', ref, pin); errors += 1; continue
    if want == 'NC':
        if len(netpins[got]) != 1:
            print('NC pin is connected', ref, pin, got, netpins[got]); errors += 1
        continue
    if got != want:
        print('WRONG NET', ref, pin, 'want', want, 'got', got); errors += 1
# 2. no netlist pin we didn't plan (except power/flag symbols, which are not in the netlist)
for rp, name in actual.items():
    if rp not in intended:
        print('UNPLANNED', rp, name); errors += 1
# 3. every planned net with >1 pin really joins them (implied by 1), and single-pin nets are flagged
for name, nodes in sorted(netpins.items()):
    if len(nodes) == 1 and intended.get(nodes[0]) != 'NC' and not name.startswith('unconnected'):
        print('single-pin net', name, nodes)
print('checked', len(intended), 'pins;', errors, 'errors')
sys.exit(1 if errors else 0)
