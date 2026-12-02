# KiCad conventions for this project

These came out of the 2026-11-27 review of `neo81-v1`, the first keypad board (now in git tag `archive/pre-cleanup`). Each rule names the problem it fixes in that board. Follow them for `h7b0-board` from day one.

## Schematic

1. **The hierarchy holds only what's on this board.** Drafts and ideas go in `unused-sheets/` or their own project.
   *neo81-v1:* a half-finished STM32 sheet was in the hierarchy. It wasn't on the PCB, so it caused 174 ERC errors that buried the real ones.
2. **Annotate everything.** No `J?` or `U?`. Run *Tools → Annotate* before every PCB update.
3. **Prefer KiCad's built-in symbols.** Use `Device:R`, `Device:C`, `Device:L`, `Device:LED`, `Device:Q_PMOS` and the standard footprints (`Resistor_SMD:R_0603_1608Metric`, …), and put the part number in fields. Import EasyEDA/LCSC symbols only for ICs and connectors KiCad doesn't have.
4. **After importing a symbol, fix its pin electrical types:**
   - connectors, passives and transistors: **Passive**;
   - real supply pins: Power input or Power output;
   - stacked duplicate pins (several VOUT, LX or GND): one keeps its type and the rest are **Passive**.
   *neo81-v1:* the imported symbols caused 32 ERC conflicts, from resistor pins typed "Input" and all-"Unspecified" USB-C pins.
5. **Put a `PWR_FLAG` on every supply net** that only a connector or passive part drives (GND, VBUS from a connector, battery).
6. **Use the same fields on every part:** `Reference`, `Value`, `Footprint`, `Datasheet`, `LCSC`, `MPN`, `Manufacturer`. Leave out stock, price and category; they go stale. *neo81-v1:* it mixed `LCSC Part` and `LCSC`, and its LEDs carried 17 scraped JLCPCB fields.
7. **Set the BOM flags correctly.** Copper-only features (touch-key pads, logos, test pads, mounting holes) get *Exclude from BOM* and *Exclude from position files*. Fitted-later or optional parts get **DNP**.
   *neo81-v1:* all 50 touch keys went to JLCPCB as BOM lines with no part number.

## Board

8. **Set the fab limits before routing** (*Board Setup → Constraints*), and **don't switch checks off to silence them.** Fix the problem, or exclude that one violation with a comment. *neo81-v1:* every minimum was 0 and the solder-mask bridge check was off, which hid 110 findings.
9. **Use net classes for power.** The `Power` class here is 0.5 mm track, 0.8/0.4 via, and covers GND, 5VOUT, 3V3OUT, V_BUS and battery nets. *neo81-v1* has 0.2 mm segments on 5VOUT (15) and V_BUS (4); widen them on the next spin.
10. **Mark footprints that bridge on purpose** (touch keys, interleaved pads) with *Allow soldermask bridges* instead of turning the check off.
11. **Keep the schematic and board in sync:** *Update PCB from Schematic* (F8), then DRC with **Test for parity** ticked. Parity errors must be 0 before ordering.
12. **Put a board name, revision and date on the silkscreen**, using the `${REVISION}` and `${ISSUE_DATE}` text variables. *neo81-v1* has none.
13. **Exposed pads need full thermal connections** on every plane. *neo81-v1:* the IP5310's center-pad vias have only 1 spoke on In2.Cu.
14. **Centre the board on the page sheet.** A script that draws or places a board works from one origin offset (`OX, OY`) and sets it so the board sits near the middle of the sheet (A4 landscape: about 148.5, 105). *Current boards:* the main board was moved to the middle of the A4 sheet on 2026-11-28 (x 112.4–184.9, y 47.7–162.8; offset (+62.5, −65.0) from the neo81-v1 coordinates, which `place/place_main.py` still uses through `OX, OY`). The carrier still sits at the top left; it stays there until someone decides to move it, because moving it changes every absolute coordinate in its scripts and docs.
15. **JLCPCB rules for slots and cutouts (checked 2026-11-28).** From JLCPCB's [PCB capabilities page](https://jlcpcb.com/capabilities/pcb-capabilities): non-plated slots at least **1.0 mm** wide, drawn on Edge.Cuts, CNC-routed, tolerance **±0.2 mm**; "rectangular holes and slots without rounded corners are not supported"; copper at least **0.2 mm** from routed edges and slots (our boards use 0.5 mm). The page gives **no inside-corner radius** and no minimum wall between cutouts. The radius comes from a JLCPCB support reply quoted on [TechOverflow](https://techoverflow.net/2023/04/12/jlcpcb-which-milling-tool-radius-is-used-for-internal-cutouts) (2023): normally a **0.5 mm tool radius** (1 mm bit). So draw inside corners at **r ≥ 0.5 mm**; anything tighter comes out at 0.5 anyway. Allow for the ±0.2 mm when anything has to pass through a slot. *Display carrier:* the tail slot uses r 0.5 corners, and its ≈ 1.3 mm a side clearance still leaves ≈ 1.1 mm at the worst tolerance. If a slot ever needs sharper corners, ask JLCPCB support when ordering or add dog-bone reliefs.

## Libraries

16. Project libraries live in `hardware/libs/` and load through each board's `sym-lib-table` and `fp-lib-table` (`${KIPRJMOD}/../libs/...`). Never use absolute paths.
17. 3D models go next to their footprint library and are referenced through `${KIPRJMOD}/../libs/...`.

## Before ordering

- [ ] ERC: 0 errors, with every remaining warning understood
- [ ] DRC with parity: 0 errors, 0 parity issues
- [ ] BOM export has an LCSC/MPN on every line, and no copper-only items
- [ ] Regenerate gerbers, drill, BOM and CPL into `fab-outputs/<rev>/` (`route/make_fab.sh`); write `ORDER.md` there and attach the rest to the board's GitHub release
- [ ] Commit, and tag the commit with the board revision

## Checking from the command line

KiCad 10 is installed through Homebrew (`brew upgrade --cask kicad`). The CLI is at `/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli`.

```sh
K=/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli
cd hardware/h7b0-board
$K sch erc -o /tmp/erc.rpt h7b0-board.kicad_sch
$K pcb drc --schematic-parity -o /tmp/drc.rpt h7b0-board.kicad_pcb
$K sch export bom --fields 'Reference,Value,${QUANTITY},LCSC,MPN' --group-by 'Value,Footprint,LCSC' --exclude-dnp -o /tmp/bom.csv h7b0-board.kicad_sch
```

**Proving a cleanup didn't change copper:** export gerbers from the old commit (`git show <rev>:hardware/h7b0-board/h7b0-board.kicad_pcb`) and from the working copy using `$K pcb export gerbers --no-x2`. Then diff each layer, ignoring the `G04`/`%TF`/`%TA`/`%TD` header lines.

**ERC exclusions live in the `.kicad_pro`** (`erc.erc_exclusions`, as `[key, comment]` pairs), and kicad-cli applies them. The key has 8 fields: `type|x|y|mainUUID|auxUUID|sheetPath|mainPath|auxPath`. The positions are in schematic units (mm × 10000) and the paths are `/rootUUID/sheetUUID`. The easiest way to make one is to exclude the violation in the ERC dialog and save. Example: `h7b0-board` (VCAP pins).

**Custom `.kicad_dru` rules can't lower clearance below the net-class value**; tested on 10.0.0 and 10.0.8. Set clearance in the net class instead.

## Scripting with KiCad's Python (10.0.8)

Board scripts run with the bundled Python (`/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/3.9/bin/python3`). Found while writing `h7b0-board/route/layer_plan.py` (2026-11-28):

- **Don't fill zones from Python.** `pcbnew.ZONE_FILLER(B).Fill(...)` segfaults on that board (it worked on the smaller display carrier). Save the board, then fill with `kicad-cli pcb drc --refill-zones --save-board …`.
- **Don't pass a Python `SHAPE_POLY_SET` to `ZONE.SetOutline()`.** The zone takes ownership, Python frees the object as well, and `Save()` segfaults. Build the outline in place: `o = z.Outline(); o.NewOutline(); o.Append(x, y)`.
- **The board stackup isn't wrapped** (`GetStackupDescriptor()` returns an untyped object). Write the `(stackup …)` block into `(setup …)` as text after saving.
- Read anything you need from the board, such as `GetBoardEdgesBoundingBox()`, before deleting items. After `Remove()`/`Delete()` the wrappers can come back untyped.
