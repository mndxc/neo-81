"""Bring the carrier PCB in step with add_cutlinks_sch.py (2026-11-29). Run once, after it.

Deletes the old probe pads TP1-TP22 and renames the GND pad TP23 -> TP1 (same symbol, so the link
is kept). Then run h7b0-board/schgen/addpcb.py on the carrier, which adds JP1-JP22 and moves J2's
pads onto the *_FFC nets, then route/route_carrier.py. From hardware/display-carrier/:
  PY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
  $PY route/add_cutlinks_pcb.py
  kicad-cli sch export netlist -o /tmp/carrier.net display-carrier.kicad_sch
  $PY ../h7b0-board/schgen/addpcb.py /tmp/carrier.net display-carrier.kicad_pcb
  $PY route/route_carrier.py
"""
import pcbnew

B = pcbnew.LoadBoard('display-carrier.kicad_pcb')
fps = {f.GetReference(): f for f in B.GetFootprints()}
if 'TP23' not in fps:
    raise SystemExit('already done')
for n in range(1, 23):
    B.Delete(fps['TP%d' % n])
fps['TP23'].SetReference('TP1')
B.Save('display-carrier.kicad_pcb')
print('deleted TP1-TP22, TP23 -> TP1')
