# Firmware documentation

Start at the top; each step goes one level deeper. Hardware (the custom boards) is documented separately in [hardware/](../hardware/README.md).

## Use it

| Doc | What's in it |
|---|---|
| [GETTING_STARTED.md](GETTING_STARTED.md) | Build the firmware, flash the main board over USB, run the tests and the simulator, troubleshoot |
| [TESTING.md](TESTING.md) | The host test suites (no board needed), and how to add one |

## Understand it

| Doc | What's in it |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | The five-minute tour: tasks, module layers, how an expression gets evaluated, how to add a function or a menu |
| [TECHNICAL.md](TECHNICAL.md) | The full reference: every module, input modes, math engine, graphing, memory and flash layout, build configuration |
| [GOTCHAS.md](GOTCHAS.md) | Numbered traps that have bitten this project, cited from the code |
| [POWER_AND_DISPLAY.md](POWER_AND_DISPLAY.md) | The display clock, power-off, and Stop mode on the prototype, and what changes on the custom board |
| [adr/](adr/README.md) | Decision records: why numbers are `double`, why the engine keeps no state, why tests run the real UI… one short page each |

## Calculator behaviour

| Doc | What's in it |
|---|---|
| [DEVIATIONS.md](DEVIATIONS.md) | Where Neo-81 deliberately differs from the original TI-81, and why |
| [MENU_SPECS.md](MENU_SPECS.md) | Every menu: tabs, items, and what each does |
| [PRGM_COMMANDS.md](PRGM_COMMANDS.md) | The programming language, command by command |
| [hardware_checklist.md](hardware_checklist.md) | Step-by-step checks for trying each feature on the device |

## History

| Doc | What's in it |
|---|---|
| [DEVLOG.md](DEVLOG.md) | How the project got here, in milestones. What's next: [ROADMAP.md](../ROADMAP.md) |
