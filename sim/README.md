# Desktop simulator

The calculator's own code (every file in `App/Src` except the two that touch
the board) running in a window on your computer. The screen is the same LVGL
UI the device draws; only `platform_sim.c` differs, saving to two files in the
working directory instead of FLASH.

![Home screen](../docs/images/sim-home.png) ![Graph](../docs/images/sim-graph.png) ![MATH menu](../docs/images/sim-math.png)

## Build and run

Needs CMake, a C compiler and SDL2 (`brew install sdl2`, or `apt install libsdl2-dev`).

```bash
cmake -S sim -B build-sim && cmake --build build-sim
./build-sim/neo81-sim            # --zoom 1-4 sets the window size (default 2)
```

## In the browser

The same code builds for the web with [Emscripten](https://emscripten.org/) and runs at **<https://mndxc.github.io/neo-81/sim/>**, published from `main` by [pages.yml](../.github/workflows/pages.yml). The page (`web/shell.html`) adds a clickable keypad laid out like the TI-81's; the PC keys below work too.

```bash
emcmake cmake -S sim -B build-web -DCMAKE_BUILD_TYPE=Release && cmake --build build-web
cd build-web && python3 -m http.server   # then open http://localhost:8000/neo81-sim.html
```

What differs from the desktop build is all in `web.c`, behind the four hooks in `web.h` (the desktop builds `web_none.c`, where they do nothing):

- **The main loop is unchanged.** Emscripten's ASYNCIFY turns each `SDL_Delay` into a return to the browser, and a running program's `Platform_Delay(0)` yields about 60 times a second, so a program that loops forever doesn't freeze the page and ON still breaks it.
- **Saved data** goes to `/save`, a folder kept in the browser's IndexedDB: `SimWeb_Start` loads it before the calculator starts, and `SimWeb_Saved` writes it back after each save.
- **The on-screen keypad** calls `Web_PressKey("ENTER")`, which only queues the name; the main loop and `Platform_Delay` press the queued keys (`SimWeb_PressQueued`).

## Keys

| PC key | TI-81 key |
|---|---|
| digits, `+ - * / ^ ( ) .` | the same keys |
| letters, space, `,` `"` `?` | ALPHA + that key |
| `~` | (−) |
| Return / Backspace / Insert / Esc | ENTER / DEL / INS / CLEAR |
| Tab / Alt | 2nd / ALPHA |
| arrows | arrows |
| F1–F5 | Y= RANGE ZOOM TRACE GRAPH |
| F6–F10 | MATH MATRX PRGM VARS MODE |
| F12 | ON (breaks a running program: ERROR 13) |
| Ctrl + s c t l n q i e x r m | SIN COS TAN LOG LN x² x⁻¹ EE X\|T STO (−) |

The start-up message in the terminal repeats this list.

## Scripted runs

`--keys` presses keys by name, then `--shot` saves the screen as a BMP and
exits. `--headless` does the same without a window (CI uses it):

```bash
./build-sim/neo81-sim --headless --keys "2nd x^2 2 ENTER" --shot root2.bmp
```

`--low-battery` shows the low-battery warning, which the simulator otherwise never has.

Key names are the labels on the keys, as in `App/HW/Keypad/key_names.h`
(`ENTER CLEAR 2nd ALPHA x^2 x^-1 (-) Y= X|T`...), which the tests use too;
any single typeable character also works (`A` goes through ALPHA). `screenshots.sh` makes the images
above this way, and `demo_gif.py` (needs Pillow) the README's animated demo: one fresh run per frame,
each pressing a longer prefix of one key script.

## Screenshot tests

`check_shots.py` presses a few key scripts headless and compares each screen with its reference in `golden/`, pixel for pixel; CI runs it on every push ([TESTING.md](../docs/TESTING.md#screenshot-tests-simcheck_shotspy)). Headless runs use a virtual clock, so the cursor blink is always in the same phase.

## How it fits

| File | Job |
|---|---|
| `main.c` | Opens the window, runs `App_UiInit()`, then loops: queued keys → `Dispatch_Token()`, then `lv_timer_handler()` |
| `sim_keys.c` | PC keyboard → `Dispatch_HardwareKey()`, the same entry point the keypad scanner uses |
| `platform_sim.c` | `platform.h`: one thread, so the LVGL lock does nothing; a running program's `Platform_Delay(0)` keeps the window responsive so CLEAR can stop it |
| `lv_conf.h` | The device's LVGL config with the SDL driver on and a bigger heap |
| `web.h`, `web.c`, `web_none.c` | The browser build's hooks: saved data in IndexedDB, the page's key queue, yielding while a program runs; nothing on the desktop |
| `web/shell.html` | The browser page: canvas, keypad, and the Emscripten loader |
| `check_shots.py`, `golden/` | Screenshot tests and their reference images |
