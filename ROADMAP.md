# Roadmap

What's open, and in what order. Only open work is listed: when an item is done it leaves this page, and a milestone gets a line in [docs/DEVLOG.md](docs/DEVLOG.md). How each part works is in its own doc.

## At a glance

| | Stage | Status |
|---|---|---|
| **Now** | [1. Bring-up on the rev 1 main board](#1-bring-up-on-the-rev-1-main-board) | Main board rev 1 received 2026-12-09. The calculator firmware runs on two boards, in the case: USB, the console, keypad, charger, flash, off and on. The display has run on the bench (2026-12-19). No cell yet |
| **Next** | [2. First light](#2-first-light-display-carrier-and-cell) | Partly done on carrier rev A, on the bench (2026-12-19). The rest of the display checks can run there now; the closed case waits for rev B (ordered 2026-12-21), the battery checks for a cell |
| **Then** | [3. Features on the board](#3-features-on-the-board) | A dozen features pass the host tests and the simulator but haven't been tried on the board |
| **Ongoing** | [5. Code health](#5-code-health) | Two items open |
| **Ongoing** | [6. Releases](#6-releases) | Firmware joins with the next release; `v1.0.0` closes the 1.0 list below |
| **After 1.0** | [4. Before the Pi goes in](#4-before-the-pi-goes-in) | The driver exists; nothing around it is ready. No Pi work before `v1.0.0` |
| **After 1.0** | [7. Rev 2](#7-rev-2) | Ideas and fixes wait in parking lots; nothing designed |

The calculator covers about 95% of the TI-81 Guidebook. What it does differently on purpose is in [docs/DEVIATIONS.md](docs/DEVIATIONS.md).

## Version 1.0: a calculator to carry

**1.0 is the calculator alone, on the rev 1 main board and display carrier rev B, closed in the TI-81 case and running from its own battery.** It is done when all of these are true:

- [ ] **Display:** colours, mirroring and all ten brightness levels are right, with no tearing (§2).
- [ ] **Case:** it closes with carrier rev B and the cell inside, nothing presses on the display's tail, and the whole picture shows (§2, [rev B tests](hardware/display-carrier-rev-b/README.md#tests-when-the-boards-arrive)).
- [ ] **Battery:** it runs from the cell and charges over USB-C, one full discharge has been measured, and a low battery shows on screen (§1).
- [ ] **Off and on:** ON wakes it every time, with the panel fitted (§1, §2).
- [ ] **Heat:** the closed case has been measured while charging (§1).
- [ ] **Features:** everything in §3 has passed on the board.
- [ ] **Release:** the firmware images are in the release, tagged `v1.0.0` (§6).

**Not in 1.0:** the Raspberry Pi (§4), rev 2 boards (§7), and new calculator features. A new idea goes to a parking lot (§7), however small. Only something that stops an item above from being true can join the list. The rest of §1, §5 and §6 is worth doing but doesn't hold 1.0 up.

---

## 1. Bring-up on the rev 1 main board

Both rev 1 boards are frozen: anything found goes into the board's parking lot (§7), not into the design files. The board checks and their results are logged in [docs/hardware_checklist.md](docs/hardware_checklist.md) "Main Board"; how to bring up a new board is [FIRST_FLASH.md](hardware/h7b0-board/FIRST_FLASH.md), then [bringup/README.md](bringup/README.md).

- **Check the cells when they arrive** (due January 5–10, 2027; return by January 31). Two Liter energy 605060 cells were ordered 2026-12-25 instead of Adafruit #328, for the shipping cost: 2500 mAh, listed as 60 × 50 × 6 mm with a protection board and a PH 2.0 mm plug. No reviews, so check both, with a multimeter (or the scope: tip on red, clip on black, cell connected to nothing else):
  1. **Look and measure:** flat, no dents or solvent smell, protection board under the tape at the wire end. Up to 7.7 mm thick fits.
  2. **Voltage:** about 3.7–3.9 V is typical. Return it if it's below 3.0 V or drops noticeably overnight, unplugged.
  3. **Polarity, before plugging in:** red reads positive and lands on J3 pin 1, black on pin 2 (ground). To confirm the pins, power the board over USB with no cell: pin 2 reads 0 V to board ground. A reversed plug can be re-pinned ([BOM_DRAFT.md](hardware/h7b0-board/BOM_DRAFT.md)).
  4. **First charge outside the case,** on something that won't burn, staying nearby, with the calculator firmware (about 0.5 A; the charger's own default is 2 A). There is no battery temperature sensor: feel it by hand, and unplug USB if it gets hot or swells.
  5. **Capacity:** run it down to the low-battery warning, then `scripts/charge_log.py --cell 2500` on the Home screen, 5–6 hours. About 2000 mAh or more is good (it reads to 10–15 % and stops a little short of full).
  6. **Afterwards:** put the measured size in the case model (`CELL` in `ti81_case.scad`) and the real cell in the docs that still name #328. Store the spare at about 3.8 V with its plug covered.
- **Before the cell goes in the case:** make sure no screw or pin sticks out of the board hole at main (141.5, 87.25), which lies over the cell. Wires towards the keypad end, where J3 is.
- **Bench supply on J3** before the cell, if wanted: 3.6–4.2 V, about 0.5 A limit, polarity checked twice, `bq chg off` first, never during a DFU flash.
- **Off didn't come back with ON on board 1** (2026-12-09): it dropped off USB after APD and once didn't wake; a replug did. Board 2 wakes every time, so board 1's miss was likely OpenOCD attached (DBG_STOP keeps clocks running in Stop) or a missed press. Repeat on board 1 with OpenOCD detached, and again with the panel fitted.
- **USB on a computer port** (needs a cell): the 500 mA step after configuration (a port with the default advertisement: a USB-A-to-C cable or a hub) and suspend → HIZ on a sleeping computer ([TECHNICAL "USB"](docs/TECHNICAL.md#usb-otg_fs-ic_guide-10)).
- **Temperature.** Compare `info`'s temperature with the room right after power-on (it also settles TS_CAL2's 110 vs 130 °C), then measure the closed case ([THERMAL.md "Measuring it on the real board"](hardware/THERMAL.md#measuring-it-on-the-real-board) steps 1–2) and set `THERMAL_DIE_OFFSET_C10`.
- **Battery life.** Replace the estimates with measurements ([IC_GUIDE "Checking it on the real board"](hardware/h7b0-board/IC_GUIDE.md#checking-it-on-the-real-board)): current per state with the idle WFI (J6 unplugged, power-cycled), both off currents and the Standby floating-pin current (IC_GUIDE §9 "Still to verify" 3) before trusting the 4-hour drop to Standby, series resistance, one real discharge and the charge put back (`scripts/charge_log.py` adds up the mAh while it charges; written 2026-12-25; reads the board, not yet run with a cell).
- **Low battery on screen.** The warning is written (2026-12-25: a small amber battery below 3.6 V, `ui_battery.c`) but hasn't been seen on a real cell: check that it comes on and goes, and that it reads well on the panel. **To decide:** saving stops at the same 3.6 V, so by the time it shows, work can no longer be saved without USB; warning earlier (say 3.7 V) would leave time. Ship mode (IC_GUIDE §9 rule 4) has no place on the TI-81's keys and isn't offered.
- **Checks only the real boards can answer** ([ROUTING_PLAN.md](hardware/h7b0-board/ROUTING_PLAN.md) log): flat-cable continuity through the real carrier, R28/R29 clear of the carrier, and the carrier on its posts with the depth behind the display connector. (The solder on the J5/J8/J2 legs doesn't lift the keypad mat: board 2 passed all 50 keys in the case.)
- **If others build the board:** ask pid.codes for a USB PID of our own (the device uses their shared test ID 1209:0001).

## 2. First light: display carrier and cell

Steps 1–3 can run now on carrier rev A, on the bench. Repeat them briefly on rev B, after its [fit tests](hardware/display-carrier-rev-b/README.md#tests-when-the-boards-arrive). In this order:

1. **Colours and mirroring:** rotation is set (`LCD_ROT_CW`, first light 2026-12-19, MB08). Still to check: BGR, INVON and column mirroring, from `lcd pattern`'s corners. The pattern now stays up until `lcd redraw` (fixed 2026-12-25; host-tested, not yet seen on the panel).
2. **The calculator's display path:** `info` should say `TE seen, MDMA`; scope TE at ≈ 70 Hz. `lcd pattern`, with and without `lcd cpu`, checks rotation, chunks, MDMA and cache together ([hardware_checklist](docs/hardware_checklist.md) MB08). Scroll a long history and switch screens, looking for a diagonal tear (the full framebuffer should prevent one).
3. **Brightness:** `[2nd][UP]`/`[2nd][DOWN]`, held too, through all ten levels.
4. **Off and on with the panel fitted** (the §1 item), and the keypad seen on screen. Then decide about `keys watch` (§5).
5. **With a cell:** [hardware_checklist](docs/hardware_checklist.md) MB09, then the USB and battery items in §1.

## 3. Features on the board

These pass the host tests and the simulator, but haven't run on real hardware. The Discovery is retired as a test platform (2026-12-03), so each is checked on the rev 1 board once the display works. Quickest way: `scripts/bench_features.py --sim build-sim/neo81-sim` presses the keys for each on the board, opens what the simulator draws for the same keys, and asks whether the panel matches (it RESETs the calculator's memory). Full test steps: [docs/hardware_checklist.md](docs/hardware_checklist.md).

| ID | Feature |
|---|---|
| P10 | PRGM execution |
| P28 | Cursor rendering |
| P29h | DRAW menu, plus interactive cursor-pick |
| P30h | STAT |
| P31h, P32h | VARS and Y-VARS menus |
| P33h | Connected / Dot mode |
| P35h | Parametric graphing |
| P38h | Sequential / Simultaneous |
| P40h | Polar coordinate display |
| — | Free cursor + TRACE toggle; `Input` with no argument (graph exploration) |

## 4. Before the Pi goes in

**After 1.0.** The Pi's parts stay on the rev 1 board, unused: nothing asks for its power, and no Pi is fitted to J5. The driver is written (`App/HW/Power/pi.c` over `pi_logic.c`, IC_GUIDE §4 rules 1–4 and 7, host-tested), but nothing around it is ready. When 1.0 is out, in order:

1. **A way to turn it on.** Nothing calls `Pi_Request(true)`: add a calculator menu entry (or a console `pi on` / `pi off` first, for the bench). Settle first: `charger_pi_power_ok()` refuses with USB in below 1.5 A even with a good cell, which IC_GUIDE §4 rule 2 allows (found 2026-12-13).
2. **Off shuts the Pi down** (decided 2026-12-13). Today APD and `[2nd][OFF]` put the MCU in Stop while the Pi holds its own power (IC_GUIDE §4 rule 6), and nothing checks the battery in Stop, so rule 7 (Pi off at 3.6 V) can't fire and a flat cell cuts the Pi without a clean shutdown. Fix: before Stop, `Pi_Request(false)` and wait until `Pi_IsOn()` is false (the same pattern as `restart_to_dfu_step()` in `power.c`; `pi_logic.c` forces PB0 low after 30 s if the Pi hangs), then the usual off sequence. Show something on screen while waiting, since a Pi shutdown takes seconds. ON doesn't bring the Pi back; it is turned on again from its menu entry (item 1). Test: a `neo81_ui_test` or host test that Off with the Pi on asks it off and reaches Stop only once it is off. Afterwards update IC_GUIDE §4 rule 6 and the "Battery life" Off row.
3. **Hung-Pi heartbeat** (rule 5): not written. Needs a heartbeat line from the Pi and a timeout in `pi_logic.c` that forces PB0 low.
4. **The Pi's side**, a small service on the Pi: one line on the UART once booted (the handshake `pi.c` waits for), shut down on `shutdown\n`, the heartbeat. `config.txt`: `dtoverlay=gpio-poweroff,gpiopin=4,active_low=1`, HDMI and the ACT LED off. Read-only root filesystem. No serial console or login on the UART (it can capture the ROM bootloader in DFU, IC_GUIDE §1). Nothing ever on the Pi's USB port (IC_GUIDE §4 design rule).
5. **Hardware first** ([IC_GUIDE §4 "Still to verify" 1–3](hardware/h7b0-board/IC_GUIDE.md#still-to-verify--3)): +5V at TP16 with no Pi (a jumper from J8 to TP5 turns the boost on), then a bare Pi without its SD card, then with it. No cell needed on a USB-C charger (C-to-C cable) that advertises ≥ 1.5 A, with the calculator firmware; the cell is needed for the plug/unplug check and the turn-on check on a low cell. The 1–1.5 A load-resistor checks were dropped (2026-12-13; reasons there). Read the charger's VBUS_STAT after plug-in to confirm the input limit.
6. **Heat:** charge at ≤ 500 mA while the Pi is on, and halt the Pi above ≈ 55 °C ([THERMAL.md](hardware/THERMAL.md)).

## 5. Code health

Complexity is paid down as fast as it's added ([CONTRIBUTING.md](CONTRIBUTING.md#complexity)). Open items:

- **`bringup/` is a second firmware next to the calculator** (2026-12-02, ≈ 3 k lines plus vendored CMSIS). Its pure files already live in `App/HW/<area>/` with their tests in `App/Tests/`, so each hardware rule has one copy; its register-level drivers stay its own. Fix: once programs 3 and 4 have run (§2), retire `bringup/`, with its CI job.
- **`keys watch` adds bench-only state to the keypad task** (2026-12-09): `note()` / `Keypad_Watch()` / `Keypad_NextWatched()` in `App/HW/Keypad/keypad_scan.c`, a flag and a 32-deep queue read by `console_board.c`, only for checking keys without a display. Fix: once the keys have been seen on screen (§2), keep it only if it earns its place; otherwise remove it with its `console.c` part (`Console_KeyEvent`, the `watch` hook) and `kp_watch_t`.

## 6. Releases

- **Firmware in the releases:** `release.yml` now builds the Release firmware and attaches `.elf` and the two per-bank `.bin` files (2026-12-25). The workflow itself hasn't run: the next `v*` tag is its first.
- **`v1.0.0`:** tag it when every item under [Version 1.0](#version-10-a-calculator-to-carry) is ticked.
- **Hardware CI** (KiBot): ERC, DRC, gerbers, BOM and renders on every push to `hardware/`. Rev 1 is frozen, so this starts with rev 2 (run it once on rev 1, read-only, for a baseline).

## 7. Rev 2

After 1.0, except the display carrier's rev B, which is part of 1.0 and already ordered (below). Other ideas and fixes wait in parking lots:

- Feature ideas: [hardware/REV1_SCOPE.md](hardware/REV1_SCOPE.md#rev-2-parking-lot)
- Main board fixes found at bring-up: [main board README](hardware/h7b0-board/README.md#rev-2-parking-lot)
- Display carrier fixes: [carrier README](hardware/display-carrier/README.md#rev-b-parking-lot)
- **Display carrier rev B** ordered 2026-12-21, frozen ([hardware/display-carrier-rev-b/](hardware/display-carrier-rev-b/README.md)): on arrival, the fit and first-light steps in its README
