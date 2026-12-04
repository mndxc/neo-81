# Third-party sources (vendored, trimmed)

Copied on 2026-12-02 from the official public GitHub repositories, so the
bring-up build needs no network and no ST account. Only the files the build
uses were kept. Each keeps its own licence file.

| Folder | Source | Commit | Licence | Files kept |
|---|---|---|---|---|
| `cmsis_core/` | github.com/STMicroelectronics/cmsis-core | `1f0cb46` (2026-12-01) | Apache-2.0 (`LICENSE.md`) | `CMSIS/Core/Include`: `core_cm7.h`, `cmsis_compiler.h`, `cmsis_gcc.h`, `cmsis_version.h`, `m-profile/` |
| `cmsis_device_h7/` | github.com/STMicroelectronics/cmsis-device-h7 | `693f8f0` (2026-11-27) | Apache-2.0 (`LICENSE.md`) | `Include/stm32h7xx.h`, `stm32h743xx.h`, `system_stm32h7xx.h`; `Source/Templates/gcc/startup_stm32h743xx.s` |

**Not used:** `STMicroelectronics/stm32h7xx-hal-driver` (`23147a4`) was
downloaded too but isn't needed: every peripheral here is set up by register
writes against the CMSIS device header, so each value sits next to its
IC_GUIDE citation. TinyUSB was picked over ST's USB device middleware because
it needs only CMSIS (no HAL) and is the simpler of the two.

TinyUSB moved to the repository's own [`third_party/tinyusb`](../../third_party/README.md)
(2026-12-04): the calculator firmware uses it too, and bring-up builds it from there.

To update: re-clone, copy the same files, rebuild, and update this table.
