# Main board rev 1: JLCPCB order

Generated 2026-12-01 by `route/make_fab.sh` (run from `hardware/h7b0-board/`). The script checks ERC (errors and warnings; the one reviewed exclusion, U1's VCAP pins, is explained in the schematic) and DRC (every severity, schematic parity, unconnected), and stops on any violation. It also stops if the front paste layer has anything on it, or if the BOM and the CPL name different parts. **Re-run it after any board change, and never edit these files by hand.**

| File | Upload to |
|---|---|
| `GERBER-h7b0-board.zip` | PCB order: "Add gerber file" (6 copper layers, masks, paste, silkscreen, outline, PTH/NPTH Excellon drill) |
| `BOM-h7b0-board.csv` | PCBA step: BOM (37 lines, 84 parts) |
| `CPL-h7b0-board.csv` | PCBA step: CPL (pick and place; 84 parts, all `Bottom`) |
| `gerber/` | The same files unzipped, plus drill maps (PDF), for looking at |

## Not yet: do these before uploading

1. **The user's look in KiCad** at the charger control lines (STAT, TS, REGN, CHG_OTG, I²C round U2), and at the Pi 5 V boost block if it hasn't had one (ROUTING_PLAN progress log, 2026-11-28 "Worth a look ★"). Any change: re-run `route/make_fab.sh`.
2. **USB-C J2 case-opening check** (BACKLOG "USB-C J2"). If J2 moves back, `route/route_usb.py` re-routes it; then re-run.
3. **JST pin 1 = cell +** against the cell you buy (PARTS_VERIFICATION).

## PCB options

| Option | Value |
|---|---|
| Base material | FR-4 |
| **Layers** | **6** |
| Dimensions | 72.3 × 115.05 mm (JLCPCB reads it from the outline) |
| Quantity | 5 |
| **Stackup** | **JLC06161H-3313** (choose it by name; ROUTING_PLAN "Stage 1"). 1.6 mm thick |
| Impedance control | Not needed: USB full speed tolerates 90 Ω ± 15 % and the pair is 91–94 Ω by the field solver (ROUTING_PLAN net classes). Pick the stackup anyway, so the layer order is the one routed |
| Colour | Green (cheapest, fastest) |
| **Surface finish** | **ENIG**. Required: the 50 keypad pads are bare contacts under the TI-81's carbon pills. Default thickness (1 µ") is fine; hard gold is only for sliding contacts. HASL isn't offered on 6 layers, and OSP would wear off the pads |
| Outer / inner copper | 1 oz / 0.5 oz (the stackup's own) |
| **Via covering** | **Tented or better, never untented.** Every via is a through via and reaches the keypad face; the vias near key openings rely on the mask over them (keypad via rule, ROUTING_PLAN 2026-11-28). If "Epoxy filled & capped" is offered at no extra cost on 6 layers, take it |
| Min via hole / track | 0.3 mm drill, 0.127 mm track: inside JLCPCB's standard 6-layer limits (local DFM check at stage 9) |
| Build time | 7–8 days was the quoted standard on 2026-11-28; the faster options cost a lot more on 6 layers |
| Coupon | **High-Layer PCB $30** (6+ layers): PRICING.md "Coupons" |
| Mark on PCB | Default or "Remove mark"; either. If JLCPCB places its mark, ask for the back: the front is keypad contacts |
| Everything else | Defaults. The edge notches and slots are on Edge.Cuts |

## PCBA options

| Option | Value |
|---|---|
| PCBA type | Economic, as priced in PRICING.md. If JLCPCB doesn't offer Economic on a 6-layer board, Standard (higher setup fee) |
| **Assembly side** | **Bottom.** Every assembled part is on KiCad's B.Cu (the side facing the cell and the back of the case). The front has nothing but keypad pads |
| PCBA quantity | **2** (PRICING.md). The other 3 bare boards are spares |
| Tooling holes | Added by JLCPCB. Check in the preview that none lands on a keypad pad or inside the outline's key area; ask for them on the rails if it does |
| Confirm parts placement | **Yes.** The last chance to catch a rotated IC or connector |

**Parts (84 per board):** 37 BOM lines, 11 of them Extended (U1, U2, U3, U6, U7, U8, J2, J3, J4, L1/L3, L2). Copper-only footprints are left out of the BOM and CPL on purpose: the 50 key pads, J5 and J8 (hand-wired Pi pads), J6 and J7 (unfitted header pads), JP1 and JP2 (solder jumpers; JP2 is copper-bridged), TP1–TP34 and the mounting holes. If the BOM step lists any of these, something went wrong.

## Check in JLCPCB's viewers

**Gerber viewer (PCB step):**
- **Front paste is empty** and all 100 keypad contact pads (50 keys × 2) show as **exposed gold**: mask open, no paste. The script checked the paste file; this is the check that JLCPCB read it the same way.
- No silkscreen on any key pad.

**Placement preview (PCBA step).** Back-side rotations are where KiCad and JLCPCB most often disagree, and these files have never been through JLCPCB's preview. Check every polarised part's pin 1 against KiCad's 3D view (View → Flip Board):
- U1 STM32 (LQFP-100), U2 BQ25895 (WQFN-24), U5 W25Q128 (SOIC-8), U6 TPD4E05 (USON-10), U7 AW9364 (DFN-8), U8 TPS61023 (SOT-563), U3 RT8059 (TSOT-23-5).
- D1 LED and D2 1N4148W: cathode side.
- J2 USB-C: mouth faces the bottom-edge tab. J3 JST: opening faces where the cell lead comes in. J4 FFC: lid and cable entry face the display carrier (top of the board).
- Passives, crystals and inductors are non-polarised: their rotation only needs to look sensible.

**Where each pin 1 should be** (from the board file, 2026-12-01). "Bottom view" means looking at the assembled side from below, with the USB-C tab at the bottom: the same view as `kicad-cli pcb render --side bottom` and KiCad's 3D viewer with the board flipped. U1 is then at the top right. If JLCPCB shows the board from the top, left and right swap, but the landmarks in the last column hold in either view.

| Part | Pin 1 / polarity in the bottom view | Landmark (works in either view) | If wrong |
|---|---|---|---|
| **U1** STM32, LQFP-100 | Top-left corner of the chip | The corner nearest the two crystals Y1/Y2 and R1 | Dead board: reject |
| **U2** BQ25895, WQFN-24 | Top-left corner | The corner facing C18 / C19 / C30 | No power from USB: reject |
| **U3** RT8059, TSOT-23-5 | Top of the 3-pin side | The 3-pin side faces L2; pin 1 is the end nearer R11 | No +3V3: reject |
| **U5** W25Q128, SOIC-8 | Top-left corner | The corner nearest R15 | No user storage |
| **U6** TPD4E05, USON-10 | Bottom-left corner | Pin 1 is on the row facing J2, at the R16 end | **180° off is harmless**: every pad pair is on the same net (flow-through), so each line still gets a clamp. 90° can't fit |
| **U7** AW9364, DFN-8 | Top-left corner | The corner nearest TP29 | No backlight |
| **U8** TPS61023, SOT-563 | Bottom-left corner | Toward the board's side edge, away from L3 | No Pi 5 V |
| **D1** red LED | Cathode on the right | Cathode toward the board's middle (R7), not the edge | LED stays dark; nothing else |
| **D2** 1N4148W | Cathode (band) on the right | Band toward the nearer side edge (TP3 side) | ON key won't wake the MCU |
| **J2** USB-C | Mouth over the bottom-edge tab, shell legs in the 4 slots | Body centred between R16 and R17 | Reject |
| **J3** JST PH | Opening faces up, toward the cell area; the two big tabs are at the top, the two signal pads at the bottom | Pin 1 (VBAT, cell +) is the signal pad nearer J2. Check it against the cell's lead before plugging in | Reversed cell: check the lead, not the board |
| **J4** FFC (50-pin) | Flip-lock bar at the top (toward U5 / U1); contact row at the bottom; pin 1 at the right end | Cable enters from the top, toward the display carrier | Display wiring mirrored |

Also check:
- **Body over its pads.** Connector centroids are the usual JLCPCB offset problem: J2's shell, J3's tabs and J4's contact row must sit on their pads, not shifted by a millimetre or two. On U1, the leads should overlap the pads evenly on all four sides.
- **Part count:** 84 placed parts, all on the bottom. J6, J7, JP1/JP2, the test points and the keypad pads are copper only and should not appear.
- **Nothing on the front:** the keypad side stays bare.

If the whole board is mirrored or every part is a fixed angle off, that's a coordinate convention, not 84 errors: tell Claude, and fix it in the script, not by hand. If one part is off, rotate it in the preview, and tell Claude so the footprint or the CPL can be fixed and the files regenerated.

## Buy separately

The FFC cable and the LiPo cell aren't assembled parts: PRICING.md "Main board" (cable: LCSC, combined with the JLCPCB order).
