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

Key names are the labels on the keys, as in `App/HW/Keypad/key_names.h`
(`ENTER CLEAR 2nd ALPHA x^2 x^-1 (-) Y= X|T`...), which the tests use too;
any single typeable character also works (`A` goes through ALPHA). `screenshots.sh` makes the images
above this way, and `demo_gif.py` (needs Pillow) the README's animated demo: one fresh run per frame,
each pressing a longer prefix of one key script.

## How it fits

| File | Job |
|---|---|
| `main.c` | Opens the window, runs `App_UiInit()`, then loops: queued keys → `Dispatch_Token()`, then `lv_timer_handler()` |
| `sim_keys.c` | PC keyboard → `Dispatch_HardwareKey()`, the same entry point the keypad scanner uses |
| `platform_sim.c` | `platform.h`: one thread, so the LVGL lock does nothing; a running program's `Platform_Delay(0)` keeps the window responsive so CLEAR can stop it |
| `lv_conf.h` | The device's LVGL config with the SDL driver on and a bigger heap |
