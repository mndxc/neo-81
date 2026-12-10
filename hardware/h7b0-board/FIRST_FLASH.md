# First flash: programming a new main board over USB-C

How to get the first firmware onto a freshly assembled main board, and what to do when it doesn't work. From the USB/DFU review of 2026-12-01: every net checked in the board file, J2 checked against the HRO drawing, DRC 0/0/0, a D+/D− signal model and a plug-in timeline. Reasons and sources are in [`IC_GUIDE.md`](IC_GUIDE.md) §1 "USB DFU" and §10.

**The primary path is the STM32's built-in ROM bootloader (USB DFU).** It needs no crystal, no firmware and no extra parts: only BOOT0 high at power-on (JP1). SWD on J6 is the fallback.

## What you need

- A USB-C cable **that carries data** (not charge-only), straight into a Mac port: no hub or dock for the first try.
- `dfu-util` (Homebrew or apt). That is all this guide needs: the split H743VG image goes on as two `dfu-util` commands, one per bank (below), and the bring-up firmware's `info` prints the bootloader version. **STM32CubeProgrammer** (st.com, needs an ST account) is optional: it shows the version on connect and flashes an ELF/HEX in one go.
- Tweezers or a short wire. A multimeter. Optional: an inline USB-C current meter.

## Before the first plug-in (board out of the case)

1. **Look at J2 under magnification**: no bridge between the VBUS and GND pads (only 0.20 mm apart), shell tabs soldered.
2. **Resistance checks, unpowered:** VBUS (C18) → GND and +3V3 (TP5) → GND should not read near 0 Ω (they climb as the caps charge). A dead short means don't plug in.
3. **Leave out** the cell, the display FFC, the Pi, and anything on J6. Without a cell, plugging USB in *is* the power-on, which is what BOOT0 needs.
4. **Bridge JP1** (BOOT0 → +3V3; pads at (152.0, 57.0), back side, inside the FFC corridor). Hold tweezers across it while plugging in, or put a solder blob on it for the whole bring-up.

## Plug in and look for the bootloader

5. Plug in. **Wait about 1.5 s**: the charger holds everything off for ≈ 0.9 s (220 ms REGN delay + a 500 ms D+/D− timeout) before +3V3 comes up. Expected: device listed **1.0–1.4 s** after plug-in.
6. Run `dfu-util -l`. Expect a DFU device **0483:df11** with alt settings named "@Internal Flash …", "@Option Bytes …". macOS: System Information → USB also shows "DFU in FS Mode" (STMicroelectronics). No driver is needed.
7. Current, if you have a meter: tens of mA. **Over ~200 mA with no cell: unplug** and look for a short.
8. Measure: **TP5 (+3V3) 3.05–3.25 V** (3.15 V nominal; outside that range see IC_GUIDE §3), **TP31 (VCAP) ≈ 1.0 V** in the bootloader: the core starts at VOS3 after reset; it rises to ≈ 1.2 V only once a firmware selects VOS1 (measured 1.003 V on the first board, 2026-12-09).
9. **Note the bootloader version** once the bring-up firmware runs (step 11): its `info` prints the byte at **0x1FF1E7FE** (0x90, 0x91 or 0x92; STM32CubeProgrammer also shows it on connect, if you have it). It decides which traps below apply. The first board's was 0x92 (V9.2), so neither the V9.0 nor the V9.1 trap applied (IC_GUIDE §1 "Still to verify" 3).

## Flash a first test program

10. **Keep the first program small (< 512 KB, bank 1 only)** so neither the flash hole nor the V9.1 bug comes into play. Nothing on the board has an MCU-driven LED (D1 is the charger's), so the clearest first test is a program that **enumerates as its own USB device** (e.g. CDC serial). That proves the clock tree, PWR_CR3 USB33DEN and HSI48 + CRS in one go. With the display fitted, a second test is the backlight on PD12 (IC_GUIDE §6 pulse rules).
11. `dfu-util -a 0 -s 0x08000000:leave -D test.bin`. Takes seconds for a small image; the calculator's two banks take about a minute each (erase is 1.8–3.6 s per 128 KB sector).
12. **Un-bridge JP1** (release the tweezers, or wick the blob off), then unplug and replug: the program runs. `:leave` can start it without a replug, but only if its initial stack pointer is ≥ 16 bytes below RAM end (ROM bootloader jump issue).

The next step is the bring-up firmware: [bringup/README.md](../../bringup/README.md) starts here.

## When it doesn't work

| Symptom | Likely cause | What to do |
|---|---|---|
| Nothing at all, no current | Charge-only cable; or a short tripped the port | Another cable; re-do checks 1–2 |
| Current flows, no DFU device | **JP1 not bridged at power-on** (the H7 doesn't fall back to the bootloader on blank flash) | Bridge JP1, unplug, replug |
| Same, JP1 surely bridged | **Bootloader V9.0: needs one extra reset after every power-on** | With power still on, touch **J6 pin 4 (NRST) to J6 pin 8 (GND)** briefly; there's no reset button |
| Same, with a cell fitted | Plugging USB isn't a power-on with a cell in | Take the cell out, or pulse NRST as above |
| DFU device appears, then vanishes or the bootloader stops answering | Something talking on a UART the bootloader listens to (Pi on PA3, adapter on J6 PA10) | Disconnect them (IC_GUIDE §1 DFU traps) |
| Writes past 0x08080000 fail | **The VG's flash hole**: 0x08080000–0x080FFFFF doesn't exist | Split image: one `dfu-util` per bank (docs/GETTING_STARTED.md), or ELF/HEX over SWD or STM32CubeProgrammer; never one `.bin` |
| Hang after erasing 0x081xxxxx | **Bootloader V9.1 bank 2 erase bug** | Flash bank 2 as a separate step and wait ≥ 3.6 s per sector before writing; or use SWD |
| App flashed but `:leave` does nothing | Stack pointer at RAM end | Unplug/replug with JP1 open; set `_estack` ≥ 16 bytes lower |
| DFU never works | Assembly fault on U1/U6/J2, or a dead PHY | Check U1/U6 orientation; go to SWD |

## SWD fallback (J6)

**Decided 2026-12-01 (user): J6 stays unfitted on the rev 1 order; the user solders a header when it's needed.** Expect to need it for debugging the H743 port (SWD + the USART1 console), not for programming: USB DFU covers that. J6 is unfitted 1 × 8 2.54 mm SMD pads: 1 +3V3, 2 SWDIO, 3 SWCLK, 4 NRST, 5 SWO, 6 PA9 TX, 7 PA10 RX, 8 GND. Solder a header, or press a straight header onto the pads by hand for a one-off flash. The ST-LINK on the F429 Discovery can likely act as an external probe (remove its two ST-LINK/Discovery jumpers; check its user manual for its SWD header). OpenOCD (used on the first board, 2026-12-09, through the Discovery's ST-LINK with its CN4 jumpers off): `openocd -f interface/stlink.cfg -c "adapter speed 400" -c "set DUAL_BANK 1" -f target/stm32h7x.cfg -c "reset_config none" -c init`, then `-c "program fw.elf verify reset exit"`. `DUAL_BANK` makes OpenOCD know bank 2 (the calculator image needs it); `reset_config none` worked with the firmware running until the calculator's idle hook began to sleep (WFI, 2026-12-09): after a power-on, DBGMCU's DBG_SLEEPD1 is clear and a sleeping core doesn't answer SWD ("Cortex-M PARTNO 0x0"), so connect under reset (`reset_config srst_only srst_nogate connect_assert_srst`, NRST on J6 pin 4) is the way in; it also covers a firmware that stops SWD, and the calculator's Off (Stop). Once OpenOCD has set DBGMCU, `reset_config none` works again until the next power cycle. The `examine-end` read error at 0x5c001004 under reset is harmless. The Discovery's ST-LINK is HLA: no `transport select swd`. While a debugger is attached, a TinyUSB assert executes `bkpt` and halts the CPU; a USB replug clears it. The board is powered from USB (or the cell) during SWD; don't feed J6 pin 1 from the probe.

## The calculator firmware

The calculator's image spans both banks (≈ 326 KB in bank 1, LVGL's ≈ 273 KB in bank 2), so it goes on as two `dfu-util` commands, one per bank, or as ELF/HEX over SWD: [docs/GETTING_STARTED.md](../../docs/GETTING_STARTED.md#3-build-and-flash). Saved data lives on the W25Q128, so no internal sector is erased at run time. Once it runs, `dfu-util -e` (or the console's `dfu`) restarts it into the ROM bootloader, so JP1 is needed only when a firmware won't start. The 2 MB VIT6 would remove the flash hole with no board change, but was 0 in stock on 2026-12-01 (PIN_PLAN).
