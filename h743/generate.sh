#!/usr/bin/env bash
# Build the H743 CubeMX project from h743/neo81-h743.cubemx, headless.
#
#   h743/generate.sh <out-dir>          write <out-dir>/Neo81-H743/Neo81-H743.ioc
#   h743/generate.sh <out-dir> --code   ... and generate the HAL project there
#
# Fails if any CubeMX command answers KO. Output never goes into the repo:
# copy the .ioc over h743/Neo81-H743.ioc yourself, then redo the GUI step
# (h743/README.md), because the script cannot set FreeRTOS or MPU region 1.
# CUBEMX overrides the CubeMX binary.
set -euo pipefail

out=${1:?usage: h743/generate.sh <out-dir> [--code]}
code=${2:-}
here=$(cd "$(dirname "$0")" && pwd)
cubemx=${CUBEMX:-/Applications/STMicroelectronics/STM32CubeMX.app/Contents/MacOs/STM32CubeMX}
name=Neo81-H743

mkdir -p "$out"
out=$(cd "$out" && pwd)
script="$out/$name.cubemx.txt"
log="$out/$name.cubemx.log"

{
    echo "popupwrapper set"
    grep -v -e '^#' -e '^[[:space:]]*$' "$here/neo81-h743.cubemx"
    echo "project name $name"
    echo "project toolchain CMake"
    echo "project path $out"
    echo "config saveas $out/$name/$name.ioc"
    [ "$code" = "--code" ] && echo "project generate"
    echo "exit"
} > "$script"

# CubeMX can hang on a hidden dialog: give up after 7 minutes.
perl -e 'alarm 420; exec @ARGV' "$cubemx" -q "$script" > "$log" 2>&1 || {
    echo "CubeMX failed or timed out; log: $log" >&2
    exit 1
}

# The log echoes each command, then OK or KO.
if grep -v '^[[:space:]]*20[0-9][0-9]-' "$log" | grep -B1 '^KO' >&2; then
    echo "CubeMX rejected the commands above; log: $log" >&2
    exit 1
fi
echo "wrote $out/$name/$name.ioc"
