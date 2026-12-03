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
#   h743/generate.sh sync <scratch-dir>
#                                     regenerate the firmware's CubeMX code from
#                                     the root Neo81-H743.ioc: generate in the
#                                     scratch dir (with the repo's Core/ copied
#                                     in, so USER CODE blocks survive), then copy
#                                     back only the paths CubeMX owns (below)
#
# Making Neo81-H743.ioc from nothing: base, then turn FreeRTOS on in the
# GUI (README), then rtos. Fails if CubeMX answers KO to any command. CubeMX
# never writes inside the repo: sync copies its output back path by path.
# CUBEMX overrides the CubeMX binary.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
cubemx=${CUBEMX:-/Applications/STMicroelectronics/STM32CubeMX.app/Contents/MacOs/STM32CubeMX}
name=Neo81-H743
usage="usage: h743/generate.sh base <out-dir> | rtos <file.ioc> | code <file.ioc> <out-dir> | sync <scratch-dir>"

# What CubeMX owns in the repo; sync replaces exactly these. Everything else
# (App/, the root CMakeLists.txt, cmake/gcc-arm-none-eabi.cmake and the
# hand-written linker script) is ours: CubeMX writes its own copies of those
# only once and sync never copies them.
owned=(Core Drivers Middlewares/Third_Party/FreeRTOS cmake/stm32cubemx startup_stm32h743xx.s)

# The project settings the firmware layout needs: generated code in Core/,
# only the library files the project uses copied.
layout() {
    sed -i.bak -e 's#^ProjectManager.MainLocation=.*#ProjectManager.MainLocation=Core/Src#' \
               -e 's#^ProjectManager.LibraryCopy=.*#ProjectManager.LibraryCopy=1#' "$1"
    rm -f "$1.bak"
}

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
    layout "$out/$name/$name.ioc"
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
sync)
    out=${2:?$usage}
    mkdir -p "$out" && out=$(cd "$out" && pwd)
    case "$out/" in "$root"/*) echo "sync: the scratch dir must be outside the repo" >&2; exit 1 ;; esac
    rm -rf "${out:?}/$name" && mkdir -p "$out/$name"
    cp "$root/$name.ioc" "$out/$name/$name.ioc"
    [ -d "$root/Core" ] && cp -R "$root/Core" "$out/$name/Core"
    { echo "config load $out/$name/$name.ioc"; echo "project generate"; } | run "$out"
    for p in "${owned[@]}"; do
        [ -e "$out/$name/$p" ] || { echo "sync: CubeMX produced no $p" >&2; exit 1; }
    done
    for p in "${owned[@]}"; do
        rm -rf "${root:?}/$p"
        mkdir -p "$(dirname "$root/$p")"
        cp -R "$out/$name/$p" "$root/$p"
    done
    echo "synced ${owned[*]} from $out/$name"
    ;;
*)
    echo "$usage" >&2
    exit 2
    ;;
esac
