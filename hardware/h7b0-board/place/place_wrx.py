"""Place R28 (33R) and JP2 (bridged solder jumper) for the WRX damping option, next to U1 pin 86.

2026-11-29 (IC_GUIDE sec. 8, REV1_SCOPE "Changes after the freeze"). Both on B.Cu like every assembled
part, horizontal, pad 1 (FMC_NWE, the MCU side) on the left, between the board's top edge (y 47.75) and
C3/R8 (y 55.65), right of the top-left screw hole (127.5, 52.1; r 1.125, head clearance r 2.4 as the
carrier's notch): about 8 mm of track from U1 pin 86 (125.5, 57.5), electrically nothing at a 4 ns
edge. They sit on B.Cu inside SW12's via keep-out (vias only), leaving the via gap x 124.6-130.5
free for the FMC fan-out.
JP2 is copper only: its link is cut with a knife from the back to put R28 in circuit.
Only touches R28 and JP2, so it is safe to re-run. Routing is left to stage 5.

Run from hardware/h7b0-board/ with KiCad's bundled Python:
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 place/place_wrx.py
"""
import pcbnew

PCB = 'h7b0-board.kicad_pcb'
SPOTS = {'R28': (133.5, 52.6), 'JP2': (133.5, 50.6)}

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
