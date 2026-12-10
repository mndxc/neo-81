# Contributing to Neo-81

Thanks for your interest. Bug reports, features, tests and documentation fixes are all welcome. By taking part you agree to the [Code of Conduct](CODE_OF_CONDUCT.md).

## Quick start

1. **No hardware needed to start.** Build and run the host tests on any machine: [docs/TESTING.md](docs/TESTING.md).
2. **Building for the board:** [docs/GETTING_STARTED.md](docs/GETTING_STARTED.md).
3. **Find something to do:** [ROADMAP.md](ROADMAP.md), or the open issues.
4. **Open a pull request** from a branch off `main`, using the PR template. CI builds the firmware with `-Werror` and runs the host tests.

**Reporting a bug:** use the Bug Report template, with the hardware (e.g. main board rev 1, or the simulator), the keys pressed, and what you expected against what happened. **Suggesting a feature:** use the Feature Request template.

---

## The rules that matter most

**1. The TI-81 Guidebook is the spec.** Anything the user can see must behave like the original calculator, as its guidebook describes. Read the guidebook's chapter before changing a feature and cite the page in the commit or PR. A deliberate difference is fine, but only once it's recorded in [docs/DEVIATIONS.md](docs/DEVIATIONS.md); an unrecorded one is a bug. (The guidebook is TI's copyright, so it isn't in the repo; any TI-81 guidebook scan works.)

**2. Tests pass and the build stays warning-free.** `ctest --test-dir build-tests` passes, and the firmware builds with `-Werror`. New logic in the math engine, persistence or program executor gets a host test. **A change to what the calculator does (a fix, a new behaviour, a guidebook correction) comes with a test that fails without it**: for anything on screen, a `neo81_ui_test` suite that presses the keys and checks the result or the pixels ([docs/TESTING.md](docs/TESTING.md#the-whole-calculator-on-the-host)). Run it once against the old code and see it fail. A commit that changes several behaviours tests each one.

**3. Don't break saved data** (see [Breaking changes](#breaking-changes)).

**4. Complexity is paid down as fast as it is added** (see [Complexity](#complexity)).

---

## Code conventions

| Thing | Convention |
|---|---|
| Public functions | `Prefix_FunctionName`, prefix by module (`Calc_`, `Graph_`, `Persist_`, `Keypad_`…) |
| Static functions, variables | `snake_case` |
| Constants and macros | `SCREAMING_SNAKE_CASE` |
| Types | `PascalCase_t`, e.g. `CalcResult_t` |
| Formatting | `.clang-format` (4 spaces, function braces on their own line). `scripts/check_format.sh --fix` applies it; CI fails on any difference |
| Checks before committing | `git config core.hooksPath scripts/git-hooks` once per clone: each commit then runs the formatting check and `scripts/check_sync.sh` (docs against code), as CI does |
| Public headers | Doxygen comments; no implementation details |

<details>
<summary><b>Embedded and RTOS rules</b> (each one prevents a real failure)</summary>

- **LVGL only under the mutex.** Every LVGL call sits between `Platform_LvglLock()` and `Platform_LvglUnlock()`. Two tasks draw: without the lock the display corrupts.
- **ISRs use the ISR APIs**, e.g. `xQueueSendFromISR`.
- **Flash erase code runs from RAM** (`.RamFunc`): the CPU can't fetch from flash while erasing it.
- **Every persist block has a magic number, version and checksum**, with a `_Static_assert` on `PersistBlock_t`'s size and alignment.
- **Persist data lives in its own sector, never in the firmware's.** Erasing a firmware sector bricks the board until it's re-flashed.
- **Errors are values.** Evaluation returns `CalcResult_t` with a `CalcError_t`; new error paths return a `CalcError_t`, never crash. Bounds are checked on token count, stack depth and matrix size.
- **No module reaches into another's state.** Shared state sits behind accessor functions. Don't add new `extern` globals or circular includes.
- **A seam needs two adapters.** A callback interface counts as a seam only when the firmware and the host tests both go through it, with no `#ifdef` shortcut around it.

Traps that have bitten this project before: [docs/GOTCHAS.md](docs/GOTCHAS.md).

</details>

---

## Breaking changes

A breaking change is one that could make **saved state or stored programs** misbehave after a firmware update, with no visible error.

| You change | You also |
|---|---|
| `PersistBlock_t` layout | Bump `PERSIST_VERSION` in `persist.h`; add a migration case in `Persist_Load()`; update the size assertion in `test_persist_roundtrip.c`; add a row to the persist versions table in [docs/TECHNICAL.md](docs/TECHNICAL.md) |
| A `CalcMode_t` value | Don't remove a value that can be stored in `PersistBlock_t`; first add a migration in `Persist_Load()` that remaps it |
| A PRGM command or token | Keep handling the old token for at least one version (show `Disp "REMOVED"` or do nothing, never crash); mark it "Removed in vN" in [docs/PRGM_COMMANDS.md](docs/PRGM_COMMANDS.md) instead of deleting the row |
| A public function | Update its tests in `App/Tests/` in the same commit; check every call site in `App/Src/`, `App/Tests/`, `sim/` and `Core/` |

---

## Complexity

The codebase must not grow more complex faster than it is simplified. Every commit rates its effect in a footer:

```
feat: add LinReg to STAT CALC menu

Complexity: increase
```

- `decrease`: logic removed, a file split by responsibility, dead code deleted.
- `neutral`: no net change (a pure refactor, a test, a config change).
- `increase`: new state, a new abstraction, or a file took on a second job.

An `increase` comes with a follow-up in [ROADMAP.md](ROADMAP.md) "Code health" that names the file, the function and the fix. Aim to keep no more than **three** such items open; past that, consider paying one down before new feature work.

**Counts as an increase:** a file gaining a second, unrelated responsibility; a dependency that points the wrong way between layers, or a circular include; new shared mutable state; nesting deeper than three levels where a dispatch table would do; a special case instead of a fix to the underlying model. Line count is a signal, not the measure: a flat 1500-line dispatch table can be fine, a 300-line function with deep nesting and shared state is not.

---

## Commits

[Conventional Commits](https://www.conventionalcommits.org/): `feat:`, `fix:`, `refactor:`, `test:`, `docs:`, `chore:`, `perf:`, and `hardware:` for board work. Always add the `Complexity:` footer. Commit when something works end to end; don't commit code that doesn't build.

---

## Local-only files

Datasheets, the TI-81 Guidebook, teardown photos and downloaded KiCad libraries are never committed. Keep them in the single git-ignored folder `_reference/` (see [What's not in this repo](README.md#whats-not-in-this-repo)).

## Hardware

The rev 1 boards are frozen (the design files match the boards as built): a change to them is a rev 2 suggestion, so open an issue rather than a PR against the design files. See [hardware/README.md](hardware/README.md).

## Questions

Open an issue.
