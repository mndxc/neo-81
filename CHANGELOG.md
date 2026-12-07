# Changelog

What changed in each release, newest first. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and versions follow [Semantic Versioning](https://semver.org/) (still 0.x: anything may change).
How the project got here in milestones: [docs/DEVLOG.md](docs/DEVLOG.md). Board releases (`main-board-rev-1`, `display-carrier-rev-A`) carry their own fabrication files and aren't listed here.

To release: move the Unreleased notes under a new version heading, commit, then tag `vX.Y.Z` and push the tag. Use full URLs for links in a version's notes: they also become the release page, where relative links break. `.github/workflows/release.yml` builds the simulator and publishes the release with that version's notes.

## [Unreleased]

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
