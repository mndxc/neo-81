"""Bring h7b0-board.kicad_pcb in step with the schematic WITHOUT regenerating it (unlike mkpcb.py).

Adds footprints for references that are in the netlist but not on the board (linked to their
symbols, nets assigned, parked off the board for place/place_main.py), and moves existing pads onto
their netlist nets where they differ. It never deletes or moves anything already on the board.
Written 2026-11-28 for the bring-up test pads (schgen/add_testpoints.py).

Run from hardware/h7b0-board/ with KiCad's bundled Python:
  kicad-cli sch export netlist -o schgen/build/net.net h7b0-board.kicad_sch
  /Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 schgen/addpcb.py
For another board: addpcb.py <netlist> <board.kicad_pcb>
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pcbnew
from sexp import parse, find, find1

HW = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
NET = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'net.net')
PCB = sys.argv[2] if len(sys.argv) > 2 else HW + '/h7b0-board/h7b0-board.kicad_pcb'   # also used for the display carrier
GLOBAL_FP = os.environ.get('KICAD_APP', '/Applications/KiCad/KiCad.app') + '/Contents/SharedSupport/footprints'
PROJ_FP = {'EasyEDA': HW + '/libs/EasyEDA.pretty', 'softKey': HW + '/libs/softKey.pretty'}
MM = pcbnew.FromMM

nl = parse(open(NET).read())
board = pcbnew.LoadBoard(PCB)
pinnet = {}
for net in find(find1(nl, 'nets'), 'net'):
    name = find1(net, 'name')[1]
    for n in find(net, 'node'):
        pinnet[(find1(n, 'ref')[1], find1(n, 'pin')[1])] = name


def net(name):
    m = board.GetNetsByName()
    ni = m[name] if m.has_key(name) else None
    if ni is None:
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
    return ni


onboard = {f.GetReference(): f for f in board.GetFootprints()}
added, renet = [], []
for comp in find(find1(nl, 'components'), 'comp'):
    ref = find1(comp, 'ref')[1]
    if ref in onboard:
        continue
    fpid = find1(comp, 'footprint')[1]
    lib, name = fpid.split(':', 1)
    fp = pcbnew.FootprintLoad(PROJ_FP.get(lib) or '%s/%s.pretty' % (GLOBAL_FP, lib), name)
    if fp is None:
        raise SystemExit('cannot load footprint %s for %s' % (fpid, ref))
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    fp.SetReference(ref)
    fp.SetValue(find1(comp, 'value')[1])
    sp = find1(comp, 'sheetpath')
    fp.SetPath(pcbnew.KIID_PATH(find1(sp, 'tstamps')[1] + find1(comp, 'tstamps')[1]))
    fp.SetSheetname(find1(sp, 'names')[1].strip('/'))
    props = {find1(p, 'name')[1]: (find1(p, 'value') or [0, ''])[1] for p in find(comp, 'property')}
    for f in ('LCSC', 'MPN', 'Manufacturer'):
        fp.SetField(f, props.get(f, ''))
    ds = find1(comp, 'datasheet')
    if ds and ds[1] and ds[1] != '~':
        fp.SetField('Datasheet', ds[1])
    desc = find1(comp, 'description')
    if desc and desc[1]:
        fp.SetField('Description', desc[1])
    if 'exclude_from_bom' in props:
        fp.SetExcludedFromBOM(True)
    if 'exclude_from_pos_files' in props:
        fp.SetExcludedFromPosFiles(True)
    for f in fp.GetFields():
        if f.GetName() not in ('Reference', 'Value'):
            f.SetVisible(False)
    for pad in fp.Pads():
        n = pinnet.get((ref, pad.GetNumber()))
        if n:
            pad.SetNet(net(n))
    fp.SetPosition(pcbnew.VECTOR2I(MM(160 + (len(added) % 8) * 6), MM(120 + (len(added) // 8) * 6)))  # parked
    board.Add(fp)
    added.append(ref)

for f in board.GetFootprints():
    for pad in f.Pads():
        n = pinnet.get((f.GetReference(), pad.GetNumber()))
        if n and pad.GetNetname() != n:
            renet.append('%s.%s %s -> %s' % (f.GetReference(), pad.GetNumber(), pad.GetNetname(), n))
            pad.SetNet(net(n))

board.Save(PCB)
print('added', len(added), ' '.join(added))
print('re-netted', len(renet))
for r in renet:
    print('  ', r)
