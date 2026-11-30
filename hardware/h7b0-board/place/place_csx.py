"""Place R29 (10k CSX pull-up to +3V3) next to R28/JP2, above U1's FMC pins.

2026-11-30 (IC_GUIDE sec. 8, REV1_SCOPE "Changes after the freeze"). B.Cu like every assembled part,
horizontal, pad 1 (+3V3) on the left, directly above R8's +3V3 pad (136.07, 56.4): a 3.8 mm B.Cu stub
joins them in stage 5. Pad 2 (CSX) faces the board's right; it is a stub on the CSX net (U1 pin 88 at
(126.5, 58.33) -> J4 39), so where the run picks it up doesn't matter electrically. Right of R28
(courtyards ~0.5 mm apart), clear of the top-left screw (127.5, 52.1; head clearance r 2.4).
Only touches R29, so it is safe to re-run. Routing is left to stage 5.

Run from hardware/h7b0-board/ with KiCad's bundled Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 place/place_csx.py
"""
import pcbnew

PCB = 'h7b0-board.kicad_pcb'
SPOTS = {'R29': (137.0, 52.6)}

b = pcbnew.LoadBoard(PCB)
for ref, (x, y) in SPOTS.items():
    fp = b.FindFootprintByReference(ref)
    if fp.GetLayer() != pcbnew.B_Cu:
        fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
    fp.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(x), pcbnew.FromMM(y)))
    for ang in (0, 180):
        fp.SetOrientationDegrees(ang)
        p1 = [p for p in fp.Pads() if p.GetNumber() == '1'][0]
        if pcbnew.ToMM(p1.GetPosition().x) < x:
            break
    fp.Reference().SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(x + 3.0), pcbnew.FromMM(y)))
    for p in fp.Pads():
        print(ref, p.GetNumber(), p.GetNetname(), round(pcbnew.ToMM(p.GetPosition().x), 3),
              round(pcbnew.ToMM(p.GetPosition().y), 3), fp.GetLayerName(), fp.GetOrientationDegrees())
b.Save(PCB)
