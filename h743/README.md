# H743 CubeMX project

The CubeMX configuration for the main board's STM32H743VGTx: the start of the [firmware port](../ROADMAP.md#2-firmware-port-to-the-stm32h743). It sits here, beside the F429 project at the repo root, until the port moves the firmware over.

| File | What it is |
|---|---|
| `neo81-h743.cubemx` | The configuration as CubeMX commands, commented with the PIN_PLAN / IC_GUIDE source of each block |
| `generate.sh` | Runs CubeMX 6.19 headless on it: `h743/generate.sh <out-dir> [--code]`. Writes outside the repo only |
| `Neo81-H743.ioc` | The project file: the script's output plus the GUI step below |
| `check_pins.py` | Checks an `.ioc` against [PIN_PLAN.md](../hardware/h7b0-board/PIN_PLAN.md): every signal on its pin, no other pin used |

## What the configuration sets

- **Clocks** ([IC_GUIDE](../hardware/h7b0-board/IC_GUIDE.md) §1): 8 MHz HSE, PLL1 M 2 / N 200 / P 2 → 400 MHz core, HCLK 200 MHz, every APB 100 MHz, VOS1, LDO supply. PLL1Q 80 MHz for the FMC, HCLK3 / 4 = 50 MHz for QUADSPI, HSI48 for USB. The same plan as `bringup/src/clock.c`.
- **Display** (§8): FMC bank 1 as an 8080 bus, 16-bit, A16 = D/CX. Extended mode A: read 8 / 29 cycles, write 2 / 3. Bus pins at medium speed.
- **Flash** (§5): QUADSPI bank 1, prescaler 3 (50 MHz), 16 MB (FSIZE 23), CS high 5 cycles, pins at medium speed.
- **Keypad**: rows open-drain, released high; columns falling-edge EXTI with pull-up; ON (PA0) the same.
- **Power and I/O**: I²C1 100 kHz; charger INT falling edge, OTG low; PI_EN an input; USB device-only without VBUS sensing; USART1 115200 for the console; ADC1 on the CC and battery pins; SWD + SWO; TIM6 as the HAL timebase.
- **Analog**: PC13 (ES0392 2.2.30), the spare pins, and PA2/PA3: USART2 to the Pi stays off until the Pi is powered.

## The GUI step

CubeMX 6.19's command line can't make two settings: it refuses every form of the FreeRTOS command, and it saves MPU region 1 in the `.ioc` but leaves it out of the generated code. So after `generate.sh`, open the `.ioc` in the CubeMX window and set these two:

1. **Middleware and Software Packs → FREERTOS**: Interface **CMSIS_V2**. The H7 package (FreeRTOS 10.6.2) no longer offers CMSIS_V1, which the F429 used; the firmware's few CMSIS calls (`osThreadCreate`, `osMessageCreate`, `osDelay` in `app_init.c`, `keypad.c`, `platform_f429.c`) change at the port, and its plain FreeRTOS calls work unchanged.
2. **System Core → CORTEX_M7 → Cortex Memory Protection Unit Region 1 Settings**: Enabled, base `0x60000000`, size 1 MB, sub-region disable `0x0`, TEX level 0, all access permitted, instruction access disabled, shareable, not cacheable, bufferable. That's the FMC bank as Device memory (§8 rule 3). It matters: the default region 0 marks `0x60000000`–`0xDFFFFFFF` no-access, so without region 1 the first display write faults.

Then **File → Save Project**. Don't press *Generate Code* from here: it would write the HAL project into this folder.

## Left to firmware on purpose

The REV_ID check and what depends on it (LSE drive level, CRS sync source), the LSE itself (a slow crystal must not block boot), FMCEN, the D-cache, the two-bank linker script (the generated one only uses bank 1), and USART2 (initialised only once PI_EN is high). See the ROADMAP's hardware rules for the port.
