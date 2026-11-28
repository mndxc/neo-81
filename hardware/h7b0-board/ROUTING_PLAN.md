# Main board routing plan

**Status: not started** (plan written 2026-11-28). Placement is first-pass only (`place/place_main.py`, 2026-11-28); nothing is routed.

This plan can be paused and resumed. Work goes stage by stage; each stage ends with a commit, a DRC run and a status line in the [Progress log](#progress-log). To resume: read this file, the last log entry, and the open items it names, then start the next unchecked stage.

## Board at the start

- 6 copper layers (F.Cu, In1–In4, B.Cu), ENIG, JLCPCB 6-layer rules.
- 137 footprints: 50 keypad pads on F.Cu, about 80 parts on the back (B.Cu); 513 pads, about 120 nets.
- For comparison, the display carrier (2 connectors, 4 passives, ~50 nets) was routed by one ~240-line script (`../display-carrier/route/route_carrier.py`). This board is roughly 5–10× that work.
- **Estimate: 3–6 working sessions**, with the user reviewing the critical stages (marked ★).

## Method

A hybrid:

1. **Hand-scripted** (Python + KiCad API, like `route_carrier.py`; scripts go in `route/`): planes, power stage, USB, crystals, the FMC bus order. Scripts must be re-runnable: each one deletes and re-creates only its own tracks/vias (tag them by net set), so a stage can be redone without touching the others.
2. **Freerouting** for the remaining general signals: export Specctra DSN from KiCad, run Freerouting, import the SES. Lock all hand-routed copper first, so Freerouting can't move it.
3. After each stage: `kicad-cli pcb drc` (all severities, schematic parity) and `kicad-cli pcb render` / SVG layer plots to check visually.

**Before any scripted edit:** make sure KiCad doesn't have the board open with unsaved changes (look for `_autosave-*` or lock files). Never re-run `schgen/mkpcb.py`: it would unplace the parts.

## Stages

| # | Stage | Difficulty | Notes |
|---|---|---|---|
| 0 | **Placement review** | Moderate | Check placement against routing needs, especially around the charger (U2 BQ25895, L1/L2, caps) and the MCU fan-out. Expect some rework of the first-pass placement. Update `place/place_main.py` rather than hand-moving, so it stays reproducible. |
| 1 | **Layer plan** | Easy | Set up the stackup (JLCPCB 6-layer impedance stackup), net classes (power widths, 90 Ω USB pair), and planes: solid GND on the inner layers, power pour(s) for +3V3 / SYS. Decide which inner layers carry signals. |
| 2 ★ | **Power stage**: U2 BQ25895 charger/boost + L1, battery JST, input/PMID/BTST/SYS caps; U3 3V3 buck + L2 | **Hardest** | Follow the datasheet layout guides (`IC_GUIDE.md`): tight input and boost capacitor loops, small switching nodes, thermal vias under U2's pad (they reach F.Cu in the keypad-pad gap x 103.95–110.18), wide BAT / SYS / VBUS / PMID / 5 V paths. Also U7 (AW9364 backlight driver) and the Pi 5 V switch (Q1). User review before moving on. |
| 3 ★ | **USB-C J2** | Moderate–hard | D+/D− as a 90 Ω differential pair with matched lengths, CC lines, ESD parts close to the connector. J2's position is still subject to the deferred case-opening check (CLAUDE.md); route so J2 could move back about 1 mm without a full re-route. |
| 4 | **MCU core**: decoupling, HSE/LSE crystals, SWD (Tag-Connect + header), reset, BOOT0, LED, test points | Moderate | Many small local hookups round the LQFP-100. Keep crystal loops short with a GND guard, and no signals under them. |
| 5 | **FMC 16-bit display bus + control lines to J4** | Moderate | About 22 signals from the MCU to the 50-pin FPC. Keep them in order, short and roughly matched. The FFC pin order (pins 12–17 reordered 2026-11-27) was chosen for a crossing-free route; J4 pin n = carrier pin 51 − n. |
| 6 | **QUADSPI to the W25Q128** | Moderate | Six short traces; keep CLK short. |
| 7 | **Keypad matrix** (10 rows × 5 columns on F.Cu, MCU on the back) | Easy–moderate | Regular and repetitive: script it. Traces between the pads under the rubber mat; keep the carbon-pill contact areas clear. |
| 8 | **Everything else** (I²C, charger INT, CC sense, PI_EN, USART2, OTG, etc.) | Moderate | Freerouting, with the hand-routed copper locked. |
| 9 | **Clean-up to DRC 0** | Moderate | DRC 0 at every severity, parity 0, then silkscreen tidy, board name/revision on silk, and JLCPCB DFM. Then the "What's left before ordering" list in `../REV1_SCOPE.md`. |

## Risks

- **Placement may need changes.** Routing often shows that the first-pass placement needs reworking.
- **No signal-integrity or thermal simulation.** Impedance and loop quality follow datasheet rules and JLCPCB's stackup calculator, not modelling.
- **Visual checks are indirect:** done through DRC output and rendered images, so the ★ stages need a human look in KiCad.

## Suggested first session

Stages 0–2: placement review, layer plan, and the power stage, then a user review before committing to the rest.

## Progress log

Add one line per session: date, stages done, DRC result, open questions, and where to pick up.

- 2026-11-28: plan written. Nothing routed. Next: stage 0.
