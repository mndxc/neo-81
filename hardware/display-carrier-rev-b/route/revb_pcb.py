"""Bring the rev B board in step with route/revb_sch.py (2026-12-20). Run once, after it.

* Deletes the cut links JP1-JP22 and moves J2's pads from the X_FFC nets back to X.
* Swaps J1's footprint for EasyEDA:FPC-SMD_50P-P0.50_FPC-05FB-50PH20 (C2856838), keeping the
  symbol link and each pad's net by pad number (the pin-to-net map is unchanged, README).
Positions are left to route/outline_carrier.py and route/route_carrier.py.

From hardware/display-carrier-rev-b/:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 route/revb_pcb.py
"""
import os
import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
PCB = os.path.join(HERE, '..', 'display-carrier-rev-b.kicad_pcb')
LIB = os.path.join(HERE, '..', '..', 'libs', 'EasyEDA.pretty')
NEW_FP = 'FPC-SMD_50P-P0.50_FPC-05FB-50PH20'

B = pcbnew.LoadBoard(PCB)
fps = {f.GetReference(): f for f in B.GetFootprints()}
if 'JP1' not in fps:
    raise SystemExit('already applied')

# ---- cut links ---------------------------------------------------------------------------------
for n in range(1, 23):
    B.Delete(fps['JP%d' % n])
nets = B.GetNetsByName()
moved = 0
for p in fps['J2'].Pads():
    name = p.GetNetname()
    if name.endswith('_FFC'):
        p.SetNet(nets[name[:-4]])
        moved += 1
assert moved == 22, moved
for f in B.GetFootprints():
    for p in f.Pads():
        assert not p.GetNetname().endswith('_FFC'), (f.GetReference(), p.GetNumber())

# ---- J1 -------------------------------------------------------------------------------------------
old = fps['J1']
new = pcbnew.FootprintLoad(LIB, NEW_FP)
assert new is not None
new.SetFPID(pcbnew.LIB_ID('EasyEDA', NEW_FP))
new.SetReference('J1')
new.SetValue('FPC-05FB-50PH20')
new.SetPath(old.GetPath())
new.SetSheetname(old.GetSheetname())
new.SetSheetfile(old.GetSheetfile())
for k, v in old.GetFieldsText().items():
    if k not in ('Reference', 'Value', 'Footprint'):
        new.SetField(k, v)
for k in ('LCSC', 'LCSC Part'):
    new.SetField(k, 'C2856838')
new.SetField('MPN', 'FPC-05FB-50PH20')
new.SetField('Datasheet', 'https://www.lcsc.com/datasheet/C2856838.pdf')
old_fields = {f.GetName(): f for f in old.GetFields()}
for f in new.GetFields():                    # same layer and visibility as on the old J1
    if f.GetName() in ('Reference', 'Value'):
        continue
    o = old_fields.get(f.GetName())
    f.SetLayer(o.GetLayer() if o else pcbnew.F_Fab)
    f.SetVisible(o.IsVisible() if o else False)
new.SetPosition(old.GetPosition())
new.SetOrientationDegrees(old.GetOrientationDegrees())
new.Reference().SetLayer(old.Reference().GetLayer())
new.Value().SetLayer(pcbnew.F_Fab)
pad_net = {}
for p in old.Pads():
    pad_net.setdefault(p.GetNumber(), set()).add(p.GetNetname())
for p in new.Pads():
    names = pad_net[p.GetNumber()]
    assert len(names) == 1, (p.GetNumber(), names)
    nm = names.pop()
    if nm:
        p.SetNet(nets[nm])
    pad_net[p.GetNumber()] = {nm}
assert sorted(p.GetNumber() for p in new.Pads()) == sorted(p.GetNumber() for p in old.Pads())
B.Delete(old)
B.Add(new)

B.Save(PCB)
print('deleted JP1-JP22; %d J2 pads back on plain nets; J1 -> %s' % (moved, NEW_FP))
