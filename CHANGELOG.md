# Changelog

What changed in each release, newest first. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow [Semantic Versioning](https://semver.org/) (still 0.x: anything may change).
How the project got here in milestones: [docs/DEVLOG.md](docs/DEVLOG.md). Board releases (`main-board-rev-1`, `display-carrier-rev-A`, `display-carrier-rev-B`) carry their own fabrication files and aren't listed here.

To release: move the Unreleased notes under a new version heading, commit, then tag `vX.Y.Z` and push the tag. Use full URLs for links in a version's notes: they also become the release page, where relative links break. `.github/workflows/release.yml` builds the simulator and publishes the release with that version's notes.

## [Unreleased]

### Added

- **[(-)] types its own negation sign**, raised and shorter than the minus of [-], so `9*-7` typed with [-] is ERROR 06 as on the TI-81, and [(-)] gives -63 (p. 1-9).
- **The busy indicator** in the upper right while the calculator works (p. 1-6).
- **The firmware runs on the main board** (rev 1; its display has run on the bench so far): USB serial console (`info`, `bq`, keys by name, `keys watch`), `dfu-util -e` to update without the boot jumper, a full framebuffer so the display can't tear, sleep between key presses, and charging stopped when the board is too hot or cold. Each release now carries the firmware: an `.elf` and one `.bin` per flash bank.
- **A low-battery warning:** a small battery in the upper right below 3.6 V ([DEVIATIONS.md](https://github.com/mndxc/neo-81/blob/main/docs/DEVIATIONS.md)).
- Each release carries a `SHA256SUMS` file and a signed build-provenance attestation, so a download can be checked against what this repository's release workflow built (`gh attestation verify <file> --repo mndxc/neo-81`).

### Fixed

Found by typing the guidebook's chapters 1, 4, 8 and 9 in key by key:

- `^` groups left to right: `2^3^2` is 64, not 512 (p. 1-8).
- The MODE screen uses the guidebook's words (p. 1-14).
- RESET's `1:No` returns to the screen it came from (p. 1-28; [DEVIATIONS.md](https://github.com/mndxc/neo-81/blob/main/docs/DEVIATIONS.md) for the rest).
- MATRX and STAT open their menus from the Y=, RANGE and ZOOM FACTORS screens (p. 1-25).
- A program's output follows line after line: `Prgm1` and each `Disp` message no longer leave a blank line (p. 8-12).
- A bare `Input` shows the graph with the free cursor instead of ERROR 06 (p. 8-13).
- Parametric Y= screen: the = signs now show which pairs are selected, and MATH, TEST, VARS and Y-VARS open from it (so `X₂t=Y₁t` can be typed, p. 9-10).
- Parametric TRACE: T has a line of its own above X and Y; it used to cover part of both (p. 4-5).
- MATRX pressed in the matrix edit screen shows the MATRX menu first, as the key always does, so MATRX, RIGHT and a number edit another matrix (p. 6-4, 9-2).
- `Input` stores to any variable, such as `Input Xmin`; it used to store to X (p. 8-13, 9-16).
- ENTER on a blank Home line runs a program again after it has shown messages (p. 9-13); after RESET there is no last entry to run.
- Goto Error puts the cursor on the operator that is missing an operand (`2+*X`), or at the end of a line that stops short, on the Home screen, in Y= and in programs; it used to go to the start of the line (p. 1-26).
- A key pressed while a graph drawn from the Home screen or a program is shown no longer types on a hidden Home line; see [DEVIATIONS.md](https://github.com/mndxc/neo-81/blob/main/docs/DEVIATIONS.md) for what each key does.

Found on the first board:

- MATH, TEST, PRGM, VARS and Y-VARS no longer freeze the calculator (a lock taken twice; the host tests now catch it).
- USB enumerates: the firmware is built with `-fno-strict-aliasing`, which TinyUSB needs, and the USB clock is trimmed against the right USB core.

## [0.2.0] - 2026-12-07

The first release with downloads: **the simulator only**. No firmware image is attached, because the custom board's firmware hasn't run on a board yet; firmware joins the releases after bring-up.

### Added

- **Simulator in the browser** at <https://mndxc.github.io/neo-81/sim/>: the calculator's own code compiled to WebAssembly, with a clickable keypad, the PC keyboard, and memory kept in the browser.
- **Desktop simulator downloads** for Linux (x86-64) and macOS (Apple silicon), plus the web build as a zip to host yourself.
- **Docs site** at <https://mndxc.github.io/neo-81/>, built from `docs/`.
- **Screenshot tests:** CI presses keys in the headless simulator and compares the screens with references in `sim/golden/`, pixel for pixel.
- The calculator, compared with 0.1.0 (the first light on a development board): about 95% of the TI-81 Guidebook, including graphing (function, parametric, polar readout, TRACE, ZOOM, DRAW), matrices, statistics and programs, each checked against the guidebook's examples key by key. Deliberate differences: [DEVIATIONS.md](https://github.com/mndxc/neo-81/blob/main/docs/DEVIATIONS.md).
- Firmware for the custom STM32H743 board (display, backlight, keypad, storage, charger, power-off, USB), built and host-tested but **not yet run on hardware**.

### Changed

- Numbers are `double` (10 digits shown, comparisons at 13); saved data is checked with CRC-32.
- The development board (STM32F429 Discovery) is retired as a firmware target.

[Unreleased]: https://github.com/mndxc/neo-81/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/mndxc/neo-81/compare/v0.1.0...v0.2.0
