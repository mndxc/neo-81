# place: how the main board's parts were placed

**Rev 1 is frozen: don't re-run these against `h7b0-board.kicad_pcb`.** They are the record of where every part went and why, and the starting point for rev 2. Reasons are in [`../ROUTING_PLAN.md`](../ROUTING_PLAN.md) (stage 0) and in each script's docstring.

| Script | What it does |
|---|---|
| `place_main.py` | **The placement.** Every part's position and angle on the back, with a comment on why it's there: logic in the top band, power at the bottom by USB-C. Also draws the planning zones (carrier overlap, cable corridor, battery recess) on Dwgs.User |
| `place_stage8.py` | Part moves made while routing stages 6–8, so they stay reproducible |
| `place_wrx.py` | One-off (2026-11-29): placed R28 and JP2, the display write-strobe damping option |
| `place_csx.py` | One-off (2026-11-30): placed R29, the display chip-select pull-up |
| `silk.py` | Stage 9 silkscreen tidy; `silk.json` holds the label positions it settled on, so a re-run gives the same result |

`place_main.py` works in the coordinate frame of the first keypad board (neo81-v1, from which the keypad pad positions were copied) and shifts everything by `OX, OY` so the board sits centred on the A4 sheet. neo81-v1 itself is no longer in the tree; it's in git tag `archive/pre-cleanup`.

Run with KiCad 10's bundled Python from `hardware/h7b0-board/`, the board closed in KiCad, e.g. `$KPY place/silk.py`.
