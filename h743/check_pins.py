#!/usr/bin/env python3
"""Check an H743 .ioc's pin assignments against hardware/h7b0-board/PIN_PLAN.md.

    h743/check_pins.py [file.ioc]      (default: Neo81-H743.ioc at the repo root)

The expected table below is PIN_PLAN transcribed: when the pin plan changes,
change it here too. Every pin listed must carry exactly this signal, and the
.ioc must not use any other pin. Exit status 1 on any difference.
"""
import re
import sys
from pathlib import Path

EXPECTED = {}


def pins(names, signals):
    for pin, signal in zip(names.split(), signals, strict=True):
        EXPECTED[pin] = signal


# Display: FMC bank 1, 16-bit 8080, A16 = D/CX (PIN_PLAN "Display")
pins("PD14 PD15 PD0 PD1", [f"FMC_D{i}" for i in range(0, 4)])
pins("PE7 PE8 PE9 PE10 PE11 PE12 PE13 PE14 PE15", [f"FMC_D{i}" for i in range(4, 13)])
pins("PD8 PD9 PD10", [f"FMC_D{i}" for i in range(13, 16)])
pins("PD7 PD11 PD5 PD4", ["FMC_NE1", "FMC_A16", "FMC_NWE", "FMC_NOE"])
pins("PD13 PD6 PD12", ["GPIO_Output", "GPXTI6", "GPIO_Output"])  # RESX, TE, backlight
# External flash: QUADSPI bank 1
pins("PB2 PB6 PC9 PC10 PE2 PA1",
     ["QUADSPI_CLK", "QUADSPI_BK1_NCS", "QUADSPI_BK1_IO0",
      "QUADSPI_BK1_IO1", "QUADSPI_BK1_IO2", "QUADSPI_BK1_IO3"])
# Keypad: 10 rows driven, 5 columns sensed, ON on the wake-up pin
pins("PE0 PE1 PE3 PE4 PE5 PE6 PC1 PC6 PC7 PC8", ["GPIO_Output"] * 10)
pins("PB10 PB11 PB12 PB13 PB14", [f"GPXTI{i}" for i in range(10, 15)])
pins("PA0", ["GPXTI0"])
# USB, charger, Pi, sensing, debug, crystals
pins("PA11 PA12", ["USB_OTG_FS_DM", "USB_OTG_FS_DP"])
pins("PB8 PB9 PB5 PB7", ["I2C1_SCL", "I2C1_SDA", "GPXTI5", "GPIO_Output"])
pins("PB0", ["GPIO_Input"])  # PI_EN: an input until firmware drives it
pins("PC4 PC5 PC0", ["ADCx_INP4", "ADCx_INP8", "ADCx_INP10"])  # ADC1; CubeMX writes ADCx
pins("PA13 PA14 PB3", ["DEBUG_JTMS-SWDIO", "DEBUG_JTCK-SWCLK", "DEBUG_JTDO-SWO"])
pins("PA9 PA10", ["USART1_TX", "USART1_RX"])
pins("PH0 PH1", ["RCC_OSC_IN", "RCC_OSC_OUT"])
# Analog: the Pi UART until PI_EN, PC13 (ES0392 2.2.30), and the spares
pins("PA2 PA3 PA4 PA5 PA6 PA7 PA8 PA15 PB1 PB4 PB15 PC11 PC12 PC13 PD2 PD3",
     ["GPIO_Analog"] * 16)

# CubeMX names some signals by every function they share a pin with.
ALIASES = {**{f"FMC_D{i}_DA{i}": f"FMC_D{i}" for i in range(16)},
           "FMC_A16_CLE": "FMC_A16"}


def read_ioc(path):
    """Pin name -> signal. Pin keys look like 'PD14' or 'PA13\\ (JTMS/SWDIO)'."""
    found = {}
    for line in Path(path).read_text().splitlines():
        m = re.match(r"^(P[A-K]\d+)[^.=]*\.Signal=(.+)$", line)
        if m:
            found[m.group(1)] = ALIASES.get(m.group(2), m.group(2))
    return found


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parent.parent / "Neo81-H743.ioc"
    found = read_ioc(path)
    errors = [f"{pin}: expected {want}, found {found.get(pin, 'nothing')}"
              for pin, want in EXPECTED.items() if found.get(pin) != want]
    errors += [f"{pin}: {sig} is not in PIN_PLAN"
               for pin, sig in found.items() if pin not in EXPECTED]
    for e in errors:
        print(e)
    print(f"{len(EXPECTED)} pins checked, {len(errors)} differences")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
