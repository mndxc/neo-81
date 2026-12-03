#!/usr/bin/env bash
# cppcheck over the calculator firmware and the bring-up firmware.
# Fails on any finding. Suppress a false positive in place with
#   // cppcheck-suppress <id>
# and a comment saying why.
set -euo pipefail
cd "$(dirname "$0")/.."

CHECKS=(--enable=warning,portability,performance --std=c11 --inline-suppr
        --quiet --error-exitcode=1)

# The calculator's own code (cppcheck needs no LVGL or HAL headers).
cppcheck "${CHECKS[@]}" \
    -IApp/Inc -IApp/HW/Keypad -IApp/Tests \
    App/Src App/HW/Keypad/keypad_map.c

# The board drivers' pure logic (shared with the bring-up firmware).
cppcheck "${CHECKS[@]}" \
    -IApp/Inc -IApp/HW/Board -IApp/HW/Display -IApp/HW/Keypad -IApp/HW/Power -IApp/HW/Storage \
    App/HW/Board/rev_policy.c App/HW/Display/lcd_logic.c App/HW/Display/backlight_seq.c \
    App/HW/Keypad/keypad_logic.c App/HW/Storage/flash_store.c App/HW/Storage/qspi_logic.c \
    App/HW/Power/charger_logic.c App/HW/Power/bq25895_regs.c App/HW/Power/i2c_timing.c \
    App/HW/Power/pi_logic.c App/HW/Power/power_logic.c

cppcheck "${CHECKS[@]}" bringup/src

echo "cppcheck: no findings"
