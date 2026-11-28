# schgen: how the rev 1 schematic was generated

**Kept for reference. Don't re-run `build.py` or `mkpcb.py` once the schematic or board has been edited in KiCad: they overwrite the `.kicad_sch` files and `h7b0-board.kicad_pcb` without merging.** KiCad is now the source of truth.

On 2026-11-27 these scripts drew the first version of the main-board schematic from [`../BOM_DRAFT.md`](../BOM_DRAFT.md) and [`../PIN_PLAN.md`](../PIN_PLAN.md), and checked it. Every part is placed from a KiCad library. Every pin is joined by a short wire to a label, a power symbol or a no-connect flag. The scripts stop with an error on any pin that isn't assigned.

| File | What it does |
|---|---|
| `build.py` | Writes the root sheet and the 10 sub-sheets: the parts, their nets and the notes on each sheet. This is the readable record of the design intent |
| `parts.py` | LCSC → MPN, manufacturer and datasheet URL. Passive MPNs come from the CDFER JLCPCB KiCad library v2025.07.18 (`_reference/kicad-libs/third-party/`) |
| `schlib.py` | A small writer for the KiCad 10 schematic format (sheets, parts, labels, PWR_FLAGs, text) |
| `mklib.py` | Writes `../../libs/Neo81.kicad_sym` (RT8059GJ5, RT4812GJ8F, AW9364DNR, drawn from the datasheet pin tables; the RT4812 is no longer used) |
| `check.py` | Exports KiCad's netlist and compares every pin with the net `build.py` intended. On 2026-11-27: 470 pins, 0 mismatches; after the BQ25895 change, 474 pins, 0 mismatches; after the ON → QON diode (rev 1 freeze), 476 pins, 0 mismatches. **mkpcb.py now unplaces the keypad pads and drops the outline**: after any re-run, re-copy them from neo81-v1 (positions by reference, Edge.Cuts shapes) |
| `mkpcb.py` | Creates `h7b0-board.kicad_pcb` with KiCad's Python: loads the footprints, assigns the nets, links each footprint to its symbol, and parks them unplaced. DRC parity: 0 |
| `carrier_j2.json` | The display carrier's J2 pin → net map, taken from its netlist. J4 is wired mirrored from it (open decision 4) |
| `sexp.py` | A minimal reader and writer for s-expressions |

Run, from `hardware/h7b0-board/` (macOS, KiCad 10):

```sh
python3 -I schgen/mklib.py ../libs/Neo81.kicad_sym
python3 -I schgen/build.py && python3 -I schgen/check.py
/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3 schgen/mkpcb.py
```

Outputs (`intended.json`, `net.net`) go to `build/`, which is gitignored. UUIDs are derived deterministically, so a re-run gives byte-identical files. The one ERC exclusion (VCAP pins 48/73, in `../h7b0-board.kicad_pro`) depends on that.
