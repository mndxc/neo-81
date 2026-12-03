#!/usr/bin/env bash
# Drive STM32CubeMX 6.19 headless for the H743 project.
#
#   h743/generate.sh base <out-dir>   run neo81-h743.cubemx on a fresh device:
#                                     writes <out-dir>/Neo81-H743/Neo81-H743.ioc
#   h743/generate.sh rtos <file.ioc>  apply neo81-h743-rtos.cubemx to an .ioc
#                                     whose FreeRTOS is on, and save it in place
#   h743/generate.sh code <file.ioc> <out-dir>
#                                     copy the .ioc to <out-dir>/Neo81-H743/ and
#                                     generate the HAL project there
#
# Making h743/Neo81-H743.ioc from nothing: base, then turn FreeRTOS on in the
# GUI (README), then rtos. Fails if CubeMX answers KO to any command. Never
# generate code inside the repo. CUBEMX overrides the CubeMX binary.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
cubemx=${CUBEMX:-/Applications/STMicroelectronics/STM32CubeMX.app/Contents/MacOs/STM32CubeMX}
name=Neo81-H743
usage="usage: h743/generate.sh base <out-dir> | rtos <file.ioc> | code <file.ioc> <out-dir>"

# The commands of a .cubemx file, without comments and blank lines.
commands() { grep -v -e '^#' -e '^[[:space:]]*$' "$1"; }

# run <work-dir>: feed stdin to CubeMX, fail on a timeout or any KO.
run() {
    local script="$1/$name.cubemx.txt" log="$1/$name.cubemx.log"
    { echo "popupwrapper set"; cat; echo "exit"; } > "$script"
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
}

case "${1:-}" in
base)
    out=${2:?$usage}
    mkdir -p "$out" && out=$(cd "$out" && pwd)
    {
        commands "$here/neo81-h743.cubemx"
        echo "project name $name"
        echo "project toolchain CMake"
        echo "config saveas $out/$name/$name.ioc"
    } | run "$out"
    echo "wrote $out/$name/$name.ioc"
    ;;
rtos)
    ioc=${2:?$usage}
    ioc="$(cd "$(dirname "$ioc")" && pwd)/$(basename "$ioc")"
    grep -q '^VP_FREERTOS_VS_CMSIS_V2' "$ioc" || {
        echo "$ioc: FreeRTOS isn't on; turn it on in the GUI first (h743/README.md)" >&2
        exit 1
    }
    work=$(mktemp -d)
    { echo "config load $ioc"; commands "$here/neo81-h743-rtos.cubemx"; echo "config save"; } | run "$work"
    echo "updated $ioc"
    ;;
code)
    ioc=${2:?$usage}
    out=${3:?$usage}
    mkdir -p "$out/$name" && out=$(cd "$out" && pwd)
    cp "$ioc" "$out/$name/$name.ioc"
    { echo "config load $out/$name/$name.ioc"; echo "project generate"; } | run "$out"
    echo "generated $out/$name"
    ;;
*)
    echo "$usage" >&2
    exit 2
    ;;
esac
