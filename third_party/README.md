# Third-party sources (vendored, trimmed)

Code the project builds but didn't write. Each folder keeps its own licence file. LVGL and ST's HAL/FreeRTOS are elsewhere (`Middlewares/`, `Drivers/`: CubeMX's layout).

| Folder | Source | Commit | Licence | Used by | Files kept |
|---|---|---|---|---|---|
| `unity/` | github.com/ThrowTheSwitch/Unity | v2.6.1 | MIT (`LICENSE.txt`) | host tests (`App/Tests`) | `unity.c`, `unity.h`, `unity_internals.h` |
| `tinyusb/` | github.com/hathach/tinyusb | `9adcc93` (2026-12-01) | MIT (`LICENSE`) | calculator firmware (`App/HW/Usb`), bring-up (`bringup/`) | `src/` core, `device/`, `common/`, `osal/osal.h` + `osal_none.h` (bring-up) + `osal_freertos.h` (calculator), `class/cdc/` and `class/dfu/` (runtime only) device side, `portable/synopsys/dwc2/` (device) |

TinyUSB was picked over ST's USB device middleware because it needs no HAL (bring-up is register-level) and is the simpler of the two; one copy serves both firmwares. `osal_freertos.h` and `class/dfu/` were added 2026-12-04 from the same commit.

To update: re-clone, copy the same files, rebuild both firmwares, and update this table.
