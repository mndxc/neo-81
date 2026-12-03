#!/usr/bin/env bash
# cppcheck over the calculator firmware and the bring-up firmware.
# Fails on any finding. Suppress a false positive in place with
#   // cppcheck-suppress <id>
# and a comment saying why.
set -euo pipefail
cd "$(dirname "$0")/.."

CHECKS=(--enable=warning,portability,performance --std=c11 --inline-suppr
        --quiet --error-exitcode=1)

# The calculator's own code, in its host configuration (the LVGL / HAL
# headers are not needed there).
cppcheck "${CHECKS[@]}" -DHOST_TEST=1 \
    -IApp/Inc -IApp/HW/Keypad -IApp/Tests \
    App/Src App/HW/Keypad/keypad_map.c

cppcheck "${CHECKS[@]}" bringup/src

echo "cppcheck: no findings"
