# route: how the main board was routed

The scripts that laid every track and via on the rev 1 board, in the order they ran. Each stage, with its reasons and DRC results, is written up in [`../ROUTING_PLAN.md`](../ROUTING_PLAN.md).

**Rev 1 is frozen: don't re-run any of these against `h7b0-board.kicad_pcb`.** They are the record of how the copper got there, and the starting point for rev 2.

## The pipeline, stage by stage

| Stage | Script | What it does |
|---|---|---|
| 1 | `layer_plan.py` | Plane zones, net classes and the via keep-outs over the keypad pads |
| 2 | `route_power.py` | Charger, 3.3 V buck and battery copper |
| 3 | `route_usb.py` | USB-C → ESD protection → MCU, as a differential pair (90 Ω ± 15 % is enough for full speed; checked with `usb_impedance.py`) |
| 4 | `route_mcu_core.py`, `route_crystals.py` | Decoupling, VDDA, VCAP, BOOT0 and debug round the MCU; both crystals |
| 5 | `route_fmc.py` | The display connector end of the FMC bus |
| 5 | `route_fmc_fr.py` | The MCU end of the FMC bus, routed by Freerouting (session `fmc_u1.ses`) |
| 6 | `route_qspi.py` | QUADSPI to the flash, with the grid router in `gridroute.py` |
| 7 | `route_keypad.py` | The 10 × 5 keypad matrix. Freerouting can't handle the custom key pads, so this uses `gridroute.py` too |
| 8 | `route_rest_fr.py` | Everything else, by Freerouting (sessions `rest_*.ses`); it also re-routed stage 5's MCU end |
| 8 | `route_rest_grid.py` | Finisher: routes whatever DRC still lists as unconnected |
| 9 | `route_stage9.py` | Copper clean-up: mounting-pad stubs, trims, narrowed sense feeds |
| — | `make_fab.sh` | Runs ERC and DRC, then writes the Gerbers, drill, BOM and CPL for JLCPCB (with the rotation offsets JLCPCB's part models need) into `../fab-outputs/rev-1/` |

Every routing script is **re-runnable**: it lists each track and via it draws in a matching `*.own.json` file, and a re-run deletes exactly that copper before drawing again. The `*.ses` files are the Freerouting results the stage 5 and 8 scripts import.

## One-off changes (already applied)

| Script | What it did |
|---|---|
| `pi_boost.py` | Replaced the Pi's PMID switch with the TPS61023 boost: placed and routed the new block (2026-11-28; schematic side in `../schgen/pi_boost.py`) |
| `pi_hold.py` | Placed and routed the Pi's power self-hold, R27 and pad J8 (2026-11-29; schematic side in `../schgen/pi_hold.py`) |

## Checks (read-only)

| Script | What it checks |
|---|---|
| `check_fanout.py` | Are there enough legal via sites round the MCU? Settled where the MCU went |
| `check_fanout_route.py` | Can every MCU pin actually reach its own via on the back layer? |
| `check_routed.py` | After a routing import: unconnected items per net, +3V3 islands, dangling vias, the write-strobe clearance, the flash clock length |
| `usb_impedance.py` | A 2D field solver for the USB pair's impedance on JLCPCB's 6-layer stackup (numpy only) |

## Running them

KiCad 10's bundled Python, from `hardware/h7b0-board/`, with the board closed in KiCad:

```sh
KPY=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
$KPY route/route_power.py
kicad-cli pcb drc --refill-zones --save-board --schematic-parity --severity-all h7b0-board.kicad_pcb
```

Each script's docstring gives its exact command line and options. Freerouting runs need the Freerouting CLI (not in the repo); its scratch files go to `route/fr/`, which git ignores.
