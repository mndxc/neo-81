"""Create h7b0-board.kicad_pcb from the schematic netlist (KiCad's Python: footprints loaded, nets
assigned, linked to their symbols). No placement: footprints are parked in one grid block per sheet,
off any board outline. Run with KiCad's bundled python3."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pcbnew
from sexp import parse, find, find1

HW = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
BOARD = HW + '/h7b0-board'
NET = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build', 'net.net')
GLOBAL_FP = os.environ.get('KICAD_APP', '/Applications/KiCad/KiCad.app') + '/Contents/SharedSupport/footprints'
PROJ_FP = {'EasyEDA': HW + '/libs/EasyEDA.pretty', 'softKey': HW + '/libs/softKey.pretty'}

nl = parse(open(NET).read())
board = pcbnew.BOARD()
board.SetCopperLayerCount(6)   # BOM_DRAFT / PRICING: 6-layer main board

nets = {}
pinnet = {}
for net in find(find1(nl, 'nets'), 'net'):
    name = find1(net, 'name')[1]
    for n in find(net, 'node'):
        pinnet[(find1(n, 'ref')[1], find1(n, 'pin')[1])] = name
    if name not in nets:
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        nets[name] = ni

MM = pcbnew.FromMM
cursor = {}
order = []
count = 0
for comp in find(find1(nl, 'components'), 'comp'):
    ref = find1(comp, 'ref')[1]
    fpid = find1(comp, 'footprint')[1]
    lib, name = fpid.split(':', 1)
    path = PROJ_FP.get(lib) or '%s/%s.pretty' % (GLOBAL_FP, lib)
    fp = pcbnew.FootprintLoad(path, name)
    if fp is None:
        raise SystemExit('cannot load footprint %s for %s' % (fpid, ref))
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    fp.SetReference(ref)
    fp.SetValue(find1(comp, 'value')[1])
    sp = find1(comp, 'sheetpath')
    sheetname = find1(sp, 'names')[1]
    tst = find1(sp, 'tstamps')[1]
    sym = find1(comp, 'tstamps')[1]
    fp.SetPath(pcbnew.KIID_PATH(tst + sym))
    fp.SetSheetname(sheetname.strip('/'))
    props = {find1(p, 'name')[1]: (find1(p, 'value') or [0, ''])[1] for p in find(comp, 'property')}
    for f in ('LCSC', 'MPN', 'Manufacturer'):
        fp.SetField(f, props.get(f, ''))
    ds = find1(comp, 'datasheet')
    if ds and ds[1] not in ('', '~'):
        fp.SetField('Datasheet', ds[1])
    desc = find1(comp, 'description')
    if desc and desc[1]:
        fp.SetField('Description', desc[1])
    if 'dnp' in props:
        fp.SetDNP(True)
    if 'exclude_from_bom' in props:
        fp.SetExcludedFromBOM(True)
    for f in fp.GetFields():
        if f.GetName() not in ('Reference', 'Value'):
            f.SetVisible(False)
    for pad in fp.Pads():
        n = pinnet.get((ref, pad.GetNumber()))
        if n:
            pad.SetNet(nets[n])
    # park: one block per sheet, rows of 10
    sheet = sheetname
    if sheet not in cursor:
        cursor[sheet] = [len(cursor), 0]
        order.append(sheet)
    blk, i = cursor[sheet]
    cursor[sheet][1] += 1
    bx, by = (blk % 4) * 200, (blk // 4) * 200
    fp.SetPosition(pcbnew.VECTOR2I(MM(bx + (i % 10) * 18), MM(by + (i // 10) * 18)))
    board.Add(fp)
    count += 1

out = BOARD + '/h7b0-board.kicad_pcb'
board.Save(out)
print('footprints', count, 'nets', len(nets), 'sheets', order)
