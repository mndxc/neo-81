# Power and display on the prototype

How the firmware drove the display and turned itself off on the **STM32F429I-DISC1 prototype**, and what changes on the custom STM32H743 board. The prototype is retired (2026-12-03): its code (`Power_EnterStop()`, `app_pllsai_init()` in `app_init.c`) is in the git history before the H743 port and stays here as the model for the board's low-power off. Today `Power_DisplayBlankAndMessage()` (`App/Src/app_init.c`) is still the stand-in, reached from the `TOKEN_ON` route in `App/Src/mode_dispatcher.c` (`route_token_on()`).

## In short

| | Prototype (today) | Custom board (after the port) |
|---|---|---|
| Display interface | RGB through the LTDC, framebuffer in SDRAM | 8080 parallel bus through the FMC; the panel keeps its own image |
| `2nd` + `ON` | Shows a black "Powered off" screen and waits for `ON` (a stand-in) | Real low-power off |
| Why | In RGB mode the panel fades to white once the pixel clock stops | The panel holds its image, so "off" looks off |
| Plain `ON` | Saves state; doesn't sleep | Same |

---

## Display clock

The LTDC pixel clock runs at **5.5 MHz (≈ 60 Hz refresh)**: PLLSAI N = 176, R = 4, DivR = /8 (`APP_PLLSAI_*` in `app_init.c`). This was settled on the prototype's wiring:

| Pixel clock | Result |
|---|---|
| 16.67 MHz (CubeMX default) | "Flowing" noise from interference on the hand-wired prototype |
| 4.0 MHz | Clean, but visible flicker |
| **5.5 MHz** | Clean and flicker-free |

The setting survives CubeMX regeneration because it is applied in App code: at the start of `App_DefaultTask_Run()` and again after waking from Stop. `MX_LTDC_Init()` leaves the LTDC disabled (in a `USER CODE` block), so the display stays dark until the app has set the clock.

---

## Power off: the stand-in (`Power_DisplayBlankAndMessage`)

`2nd` + `ON` saves state, then calls `Power_DisplayBlankAndMessage()`. It draws a full-screen black overlay with a dim "Powered off" label and blocks the calculator task until `ON` is pressed. Nothing actually powers down.

It exists because of the prototype's display interface. In RGB mode the ILI9341 has no frame memory: it shows only what the LTDC is clocking in, and when the clock stops the liquid crystal relaxes to white. A real Stop mode on this board ends in a bright white screen.

---

## Power off: the real Stop mode (`Power_EnterStop`)

Implemented and tested, but not called on the prototype. CPU, SRAM and peripheral registers are kept, the SDRAM refreshes itself, and the `ON` button (PE6, EXTI) wakes it. Nothing needs redrawing on wake.

**Going to sleep**

1. Set `g_sleeping`, so the `ON` interrupt that wakes the CPU isn't also queued as a key press.
2. Suspend the LVGL task (DefaultTask).
3. Fill the framebuffer with black and wait 20 ms (one frame), so the panel is already black when the clock stops.
4. Disable the LTDC, then send Display Off to the panel.
5. Put the SDRAM into self-refresh. **Only after the LTDC is off:** the LTDC reading SDRAM in self-refresh puts random pixels on the screen.
6. Suspend the HAL tick, enter Stop.

**Waking up** (the CPU restarts on the 16 MHz HSI)

1. `App_SystemClock_Reinit()` restores the main PLL; resume the HAL tick.
2. Restore PLLSAI (`app_pllsai_init()`): the system clock setup doesn't include it, and without it the display stays blank.
3. Take the SDRAM out of self-refresh **and** re-program its refresh rate (`HAL_SDRAM_ProgramRefreshRate`, 1273 counts at the 84 MHz SDRAM clock); the normal-mode command alone leaves refresh off.
4. Re-enable the LTDC, Display On, resume DefaultTask, clear `g_sleeping`.

**Why it's built this way**

| Choice | Reason |
|---|---|
| Stop, not Standby | RAM and state survive; wake is instant, no reboot |
| SDRAM self-refresh | The framebuffer and graph buffers survive, so nothing is redrawn |
| `g_sleeping` is `volatile` | Written by the task, read by the interrupt |
| `App_SystemClock_Reinit()` wrapper in `main.c` | `SystemClock_Config()` is `static`; the wrapper sits in a `USER CODE` block so CubeMX keeps it |
| Suspend DefaultTask | Stops the LVGL render loop so it can't hold the LVGL mutex across sleep |

**To test it** on the prototype, call `Power_EnterStop()` instead of the stand-in in `route_token_on()`. Expect a white screen while asleep (above). Then check: `ON` wakes it with variables, equations and mode intact; graphing still works (SDRAM survived); repeated sleep and wake doesn't hang; plain `ON` still only saves. The board must stay on USB: the Discovery has no battery.

---

## On the custom board

The STM32H743 board drives the panel over the 8080 bus. The panel keeps its own image, so there's no white fade, no LTDC and no SDRAM, and the Stop sequence above gets much shorter. What "off" should mean there (Stop at about 1.5 mA with instant wake, or Standby at about 0.2 mA with a short cold boot) is still to be measured on the bench. See the firmware port in [ROADMAP.md](../ROADMAP.md#2-firmware-port-to-the-stm32h743) and the board's [IC_GUIDE.md](../hardware/h7b0-board/IC_GUIDE.md) §8–§9.
