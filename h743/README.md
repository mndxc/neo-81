# H743 CubeMX project

The CubeMX configuration for the main board's STM32H743VGTx: the start of the [firmware port](../ROADMAP.md#2-firmware-port-to-the-stm32h743). It sits here, beside the F429 project at the repo root, until the port moves the firmware over.

| File | What it is |
|---|---|
| `Neo81-H743.ioc` | The project file, and the source of truth: everything below, FreeRTOS included |
| `neo81-h743.cubemx` | The configuration as CubeMX commands, commented with the PIN_PLAN / IC_GUIDE source of each block |
| `neo81-h743-rtos.cubemx` | The FreeRTOS options, applied once FreeRTOS is on |
| `generate.sh` | Runs CubeMX 6.19 headless: `base`, `rtos` and `code` (below). Writes generated code outside the repo only |
| `check_pins.py` | Checks an `.ioc` against [PIN_PLAN.md](../hardware/h7b0-board/PIN_PLAN.md): every signal on its pin, no other pin used |

## What the configuration sets

- **Clocks** ([IC_GUIDE](../hardware/h7b0-board/IC_GUIDE.md) §1): 8 MHz HSE, PLL1 M 2 / N 200 / P 2 → 400 MHz core, HCLK 200 MHz, every APB 100 MHz, VOS1, LDO supply. PLL1Q 80 MHz for the FMC, HCLK3 / 4 = 50 MHz for QUADSPI, HSI48 for USB. The same plan as `bringup/src/clock.c`.
- **Display** (§8): FMC bank 1 as an 8080 bus, 16-bit, A16 = D/CX. Extended mode A: read 8 / 29 cycles, write 2 / 3. Bus pins at medium speed.
- **Flash** (§5): QUADSPI bank 1, prescaler 3 (50 MHz), 16 MB (FSIZE 23), CS high 5 cycles, pins at medium speed.
- **Keypad**: rows open-drain, released high; columns falling-edge EXTI with pull-up; ON (PA0) the same.
- **MPU** (§8 rule 3): region 1 maps the FMC bank (`0x60000000`, 1 MB) as shared Device memory, no execute. Without it the first display write faults: CubeMX's default region 0 marks `0x60000000`–`0xDFFFFFFF` no-access.
- **FreeRTOS**: CMSIS_V2 (the H7 package dropped the F429's CMSIS_V1), TIM6 as the HAL timebase, and the F429's options: 64 KB heap, stack-overflow check 2, idle and malloc-failed hooks, a 4096-word default task.
- **Power and I/O**: I²C1 100 kHz; charger INT falling edge, OTG low; PI_EN an input; USB device-only without VBUS sensing; USART1 115200 for the console; ADC1 on the CC and battery pins; SWD + SWO.
- **Analog**: PC13 (ES0392 2.2.30), the spare pins, and PA2/PA3: USART2 to the Pi stays off until the Pi is powered.

## Changing the configuration

Small changes: edit the `.ioc` in the CubeMX window (open it from here, **File → Save Project**, never *Generate Code*), then mirror the change in `neo81-h743.cubemx` so the script stays a full record.

To see the generated code, or build it:

```bash
h743/generate.sh code h743/Neo81-H743.ioc <scratch-dir>
python3 h743/check_pins.py
```

Rebuilding the `.ioc` from nothing:

1. `h743/generate.sh base <scratch-dir>`
2. Open the new `.ioc` in the CubeMX window, set **Middleware and Software Packs → FREERTOS → Interface: CMSIS_V2**, save. CubeMX 6.19's command line refuses every form of that setting; nothing else needs the GUI.
3. `h743/generate.sh rtos <scratch-dir>/Neo81-H743/Neo81-H743.ioc`, then copy it over `h743/Neo81-H743.ioc`.

The firmware's few CMSIS-RTOS v1 calls (`osThreadCreate`, `osMessageCreate` in `app_init.c`, `keypad.c`, `platform_f429.c`) change to their v2 forms at the port; its plain FreeRTOS calls work unchanged.

## Left to firmware on purpose

The REV_ID check and what depends on it (LSE drive level, CRS sync source), the LSE itself (a slow crystal must not block boot), FMCEN, the D-cache, the two-bank linker script (the generated one only uses bank 1), and USART2 (initialised only once PI_EN is high). See the ROADMAP's hardware rules for the port.
