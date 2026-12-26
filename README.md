# Neo-81

**A TI-81 graphing calculator rebuilt from the inside:** a new colour display and a modern microcontroller, in the original case, under the original keypad.

[![Build](https://github.com/mndxc/neo-81/actions/workflows/build.yml/badge.svg)](https://github.com/mndxc/neo-81/actions)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PRs Welcome](https://img.shields.io/badge/PRs-welcome-brightgreen.svg)](CONTRIBUTING.md)

**[Try it in your browser](https://mndxc.github.io/neo-81/sim/)** · [Documentation](https://mndxc.github.io/neo-81/) · [Download the simulator](https://github.com/mndxc/neo-81/releases/latest) · [Changelog](CHANGELOG.md)

![The working prototype: a TI-81 keypad wired to an STM32F429 Discovery board, graphing two functions](docs/images/prototype.jpg)

*The working prototype: a TI-81's own keypad, wired to a development board that runs the Neo-81 firmware.*

## Why

The TI-81 was the first graphing calculator that was genuinely accessible for learning: affordable, approachable, and in the hands of a generation of students. It also has a look that hasn't aged: boxy, purposeful, built to last.

The originals are now over 30 years old and their displays are failing. Rather than let them become landfill, Neo-81 replaces the insides and keeps everything that made the hardware iconic: a fresh screen, a modern processor, and the same keypad you already know. The goal is a calculator you actually use, not a shelf piece: same form, same feel, a working display, and no artificial limits.

## Where it stands

| | |
|---|---|
| **Firmware** | About 95% of the TI-81 Guidebook works: the calculator, graphing, matrices, statistics and programs. Every feature is checked against the original manual; the few deliberate differences are [listed](docs/DEVIATIONS.md) |
| **Hardware** | Two custom boards that fit inside the original case. The main board (rev 1) arrived in December 2026 and runs the calculator firmware, in the case, with its keypad, USB and charger working. The display runs on the bench with the first display carrier; a second revision that fits the case is ordered |
| **Next** | [Version 1.0](ROADMAP.md#version-10-a-calculator-to-carry): the calculator alone, closed in its case and running from its battery. The optional Raspberry Pi comes after that |

## What it does

- **Calculator:** the TI-81's full expression syntax, including implied multiplication, trig and hyperbolic functions, `NDeriv(`, `Ans` and entry recall
- **Graphing:** function, parametric and polar readout; TRACE, a free cursor, ZOOM (box, in/out, square, standard, trig, integer), DRAW and `Shade(`
- **Matrices** up to 6 × 6: determinant, inverse, transpose, row operations
- **Statistics:** one- and two-variable, four regressions, list editing
- **Programs:** the TI-81 language with its editor (`If`, `Goto`/`Lbl`, `Disp`, `Input`, subroutines)
- **Memory:** settings, matrices, equations and programs survive power-off

## The hardware

![Main board rev 1 rendered in KiCad: the keypad side (left) and the parts side (right)](docs/images/main-board-rev1.jpg)

*Main board rev 1. Left: the front, where the original rubber keypad presses on 50 gold contacts. Right: the back, with every part.*

| Board | What it is |
|---|---|
| [**Main board**](hardware/h7b0-board/README.md) | Cut to the TI-81's own outline. STM32H743 (Cortex-M7, 400 MHz), USB-C charging for a LiPo cell, 16 MB flash for user data, power for an optional Raspberry Pi Zero 2 W. 6 layers, 84 parts, all assembled by JLCPCB |
| [**Display carrier**](hardware/display-carrier/README.md) | Holds a 2.8" 240 × 320 panel on the case's original screen posts and links it to the main board by a flat cable |

The firmware was developed on an **STM32F429I-DISC1** development board with a TI-81 keypad wired to it, as in the photo above. That prototype is retired: the firmware now runs on the main board's STM32H743, and on any computer in the host tests and the desktop simulator. Everything about the hardware: [hardware/](hardware/README.md).

## How the firmware is built

C on FreeRTOS, with LVGL for the display and CMake with GCC for the build. About 27,000 lines of application code in `App/`.

- **Three tasks:** one scans the keypad, one runs the calculator, one draws the screen. Key presses reach the calculator as tokens over a queue, and every drawing call goes through one lock.
- **One file per board.** Everything board- or OS-specific (storage, the key queue, the drawing lock, delays, graph memory) sits behind `platform.h`: one implementation for the board, one for the tests and one for the [desktop simulator](sim/README.md).
- **A math engine with no hardware in it.** Expressions are tokenised, converted to postfix and evaluated. Errors come back as values, never crashes.
- **Tested on a PC.** Host test suites (Unity) cover the math engine, persistence, the program executor and the menus, and replay the TI-81 Guidebook's worked examples key by key. CI runs them under GCC, Clang and ASan/UBSan, measures coverage, runs cppcheck, compares simulator screenshots pixel for pixel and builds both firmware images with `-Werror`, on every push.

The five-minute tour is [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Try it without hardware

The quickest way: **[the simulator in your browser](https://mndxc.github.io/neo-81/sim/)**. It's the firmware's own calculator code compiled to WebAssembly, with a clickable keypad; your memory is kept in the browser. Desktop builds for Linux and macOS are on the [releases page](https://github.com/mndxc/neo-81/releases/latest).

To build it yourself, any computer with CMake and a C compiler can build and run the tests:

```bash
git clone https://github.com/mndxc/neo-81.git
cd neo-81
cmake -S App/Tests -B build-tests && cmake --build build-tests
ctest --test-dir build-tests
```

Or run the calculator itself in a window: the firmware's UI and engine, built for the desktop with SDL2 ([sim/](sim/README.md)):

```bash
cmake -S sim -B build-sim && cmake --build build-sim && ./build-sim/neo81-sim
```

![The simulator: the guidebook's first example, two functions graphed and traced, the MATH menu](docs/images/sim-demo.gif)

*The simulator running the firmware's own code: the guidebook's first worked example, Y=sin X and Y=X²/4−2 graphed and traced, then the MATH menu. Every frame is the real screen after a scripted key sequence ([sim/demo_gif.py](sim/demo_gif.py)).*

To build the firmware and run it on a development board: [docs/GETTING_STARTED.md](docs/GETTING_STARTED.md).

## Documentation

| I want to… | Start here |
|---|---|
| Read the docs as a website, with search | [mndxc.github.io/neo-81](https://mndxc.github.io/neo-81/) |
| Build it and run it on a board | [docs/GETTING_STARTED.md](docs/GETTING_STARTED.md) |
| Understand how the firmware works | [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), then [all firmware docs](docs/README.md) |
| Understand the boards | [hardware/README.md](hardware/README.md) |
| See what's next | [ROADMAP.md](ROADMAP.md) |
| See how it got here | [docs/DEVLOG.md](docs/DEVLOG.md) |
| Contribute | [CONTRIBUTING.md](CONTRIBUTING.md) |

Each page starts simple and links down to the detail.

## FAQ

**Why not just buy a newer TI?** A newer calculator does more for less effort, and that isn't the point. Neo-81 keeps a well-made machine in use instead of in a drawer or a landfill: the same case and keys, with working insides. It's a restoration, not a replacement.

**Can I build one?** Yes. Everything is open source under the MIT license: the firmware, the board designs, and the fabrication files attached to each board's [release](https://github.com/mndxc/neo-81/releases). One caution for now: rev 1 is still being brought up (the display has only run on the bench, it hasn't run from a battery yet, and the case needs trimming inside), so waiting for bring-up to finish ([ROADMAP.md](ROADMAP.md)) is the safer choice.

**Will there be kits?** There are no plans for kits. If you'd be interested in one, [open an issue](https://github.com/mndxc/neo-81/issues/new/choose) and say so: enough interest could change that.

**Is this an emulator?** No. Nothing from TI's calculator runs on it: the calculator is new code that does what the TI-81 Guidebook says the TI-81 does, checked against the guidebook's own examples. Where it differs on purpose is listed in [DEVIATIONS.md](docs/DEVIATIONS.md).

**What do I need from an original TI-81?** The case and the rubber keypad. The two boards replace everything inside, including the display.

**How complete is it?** About 95% of the guidebook works in the simulator and the host tests. On the main board, the keypad, USB, charger and flash work and the display has run on the bench; some display checks, a dozen features and everything on battery are still to be checked there ([ROADMAP.md](ROADMAP.md)).

## Related projects

Other people have put new insides into old calculators, or built open graphing calculators from scratch. If you like Neo-81, these are worth a look:

| Project | What it is |
|---|---|
| [TI83x](https://github.com/pjschinske/TI83x) | A new board for a TI-83 Plus case: ESP32-S3, a 2.8" colour touchscreen and USB-C charging (hardware only) |
| [Pi84](https://www.cemetech.net/forum/viewtopic.php?t=14513) | A Raspberry Pi and a custom main board inside a TI-84+ case |
| [TI-92 swap-in board](https://hackaday.io/project/175448-reviving-the-ti-92-calculator-into-a-rpi-pc) | A replacement board that turns a TI-92 into a Raspberry Pi computer with a colour screen |
| [EPGC10](https://github.com/ramez-hammad/EPGC10) | An ESP32 graphing calculator with its own expression interpreter, an LVGL interface and a simulator in the browser |
| [Graphite](https://github.com/moodoki/graphite_picocalc_gc) | Firmware modelled on the TI-83/84 for the ClockworkPi PicoCalc: graphing, statistics, matrices |
| [NumWorks Epsilon](https://github.com/numworks/epsilon) | The operating system of the NumWorks graphing calculator (STM32); [Upsilon](https://github.com/UpsilonNumworks/Upsilon) is a community fork |
| [NeoCalculator](https://github.com/El-EnderJ/NeoCalculator) | An ESP32-S3 graphing calculator with a colour screen and its own board |
| [OpenRPNCalc](https://github.com/apoluekt/OpenRPNCalc) | An open-hardware scientific RPN calculator on an STM32 |
| [TCalc](https://github.com/tylertian123/TCalc) | An STM32 graphing calculator with its own hardware |
| [PX41C](https://www.tindie.com/products/hobbystone/px41c-an-hp41c-hardware-emulator/) | A kit that replaces the insides of an HP-41C |

## What's not in this repo

Some reference material can't be published (TI's or the part vendors' copyright) or is too big to be useful in git. It all lives in one local folder, `_reference/`, which `.gitignore` excludes as a whole.

| `_reference/…` | What it holds | Where to get it |
|---|---|---|
| `guidebook/` | The TI-81 Guidebook, the behavioural spec for every calculator feature | Free from Texas Instruments: the TI-81 entry on its [guidebooks for discontinued products](https://education.ti.com/en/product-resources/guidebooks/discontinued-products) page (or the printed booklet) |
| `datasheets/` | Datasheets for the parts in `hardware/` | Each manufacturer's product page (part numbers are in the docs) |
| `kicad-libs/` | Downloaded KiCad libraries, e.g. the CDFER JLCPCB library | KiCad's Plugin and Content Manager |
| `TI-81 Stuff/` | Teardown photos and measurements of original TI-81s | Your own calculator |

You don't need any of it to build the firmware or run the tests. The boards' fabrication files (Gerbers, BOM, placement) are attached to the GitHub releases.

## Contributing

Bug reports, features, tests and documentation fixes are all welcome: see [CONTRIBUTING.md](CONTRIBUTING.md) and the [Code of Conduct](CODE_OF_CONDUCT.md).

## License

[MIT](LICENSE). The TI-81 name refers to Texas Instruments' original calculator; this project isn't affiliated with or endorsed by TI.
