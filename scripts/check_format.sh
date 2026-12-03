#!/usr/bin/env bash
# Checks that our own C sources match .clang-format.
#   scripts/check_format.sh          list files that differ (exit 1 if any)
#   scripts/check_format.sh --fix    reformat them in place
# Covers App/ and sim/; the LVGL config headers (lv_conf.h, kept close to
# LVGL's template) and CubeMX, driver and third-party code are left alone.
set -euo pipefail
cd "$(dirname "$0")/.."

CF=${CLANG_FORMAT:-clang-format}
command -v "$CF" >/dev/null || { echo "check_format: $CF not found" >&2; exit 2; }

files=()
while IFS= read -r f; do files+=("$f"); done \
    < <(git ls-files 'App/*.c' 'App/*.h' 'sim/*.c' 'sim/*.h' | grep -v '/lv_conf\.h$')

if [[ "${1:-}" == "--fix" ]]; then
    "$CF" -i "${files[@]}"
    exit 0
fi

bad=0
for f in "${files[@]}"; do
    if ! "$CF" "$f" | cmp -s "$f" -; then
        echo "needs formatting: $f"
        bad=1
    fi
done
[[ $bad == 0 ]] && echo "check_format: ${#files[@]} files OK"
exit $bad
