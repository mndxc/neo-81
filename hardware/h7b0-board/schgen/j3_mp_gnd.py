"""Tie J3's mounting pads (battery JST, pin MP) to GND, in the EXISTING battery sheet, in place.

Why (2026-12-01, routing stage 9): the two MP pads shared the net
unconnected-(J3-MountPin-PadMP), which DRC reports as an unconnected pair; on GND they are
anchored and nothing floats. Replaces the no-connect flag on the MP pin end with a GND power
symbol (a copy of the sheet's #PWR075, new UUIDs, #PWR128). Run once from hardware/h7b0-board/:
  python3 -I schgen/j3_mp_gnd.py
then sync the board (schgen/addpcb.py) and check ERC/parity. Refuses to run twice.
"""
import re
import uuid

P = 'battery.kicad_sch'
NC = '\t(no_connect\n\t\t(at 101.6 83.82)\n\t\t(uuid "6accdd36-249c-5f1b-948b-a1446a04c378")\n\t)\n'
s = open(P).read()
if s.count(NC) != 1:
    raise SystemExit('J3 MP no-connect not found (already done?)')
i = s.index('\t(symbol\n\t\t(lib_id "power:GND")\n\t\t(at 93.98 78.74 270)')
j = s.index('\n\t)\n', s.index('(instances', i)) + 4
g = s[i:j]
g = (g.replace('(at 93.98 78.74 270)', '(at 101.6 83.82 0)')
      .replace('(at 93.98 78.74 0)', '(at 101.6 83.82 0)')
      .replace('(at 90.78 78.74 0)', '(at 101.6 87.63 0)')
      .replace('#PWR075', '#PWR128'))
path = re.search(r'\(path "([^"]+)"', g).group(1)
for u in set(re.findall(r'\(uuid "([0-9a-f-]+)"\)', g)):
    g = g.replace(u, str(uuid.uuid4()))
s = s.replace(NC, g, 1)
open(P, 'w').write(s)
print('J3 MP -> GND (#PWR128), sheet path', path)
