#!/usr/bin/env bash
# Regenerate the README screenshots (docs/images/sim-*.png) from the simulator.
#   sim/screenshots.sh [path/to/neo81-sim]      (macOS: uses sips for PNG)
set -euo pipefail
cd "$(dirname "$0")/.."
SIM=$(cd "$(dirname "${1:-build-sim/neo81-sim}")" && pwd)/$(basename "${1:-build-sim/neo81-sim}")
OUT=docs/images
TMP=$(mktemp -d)
shot() {   # name, keys
    (cd "$TMP" && "$SIM" --headless --keys "$2" --shot "$TMP/$1.bmp" >/dev/null)
    sips -s format png "$TMP/$1.bmp" --out "$OUT/sim-$1.png" >/dev/null
    echo "$OUT/sim-$1.png"
}
# Guidebook p. 1-2: the first worked example
shot home  "3 . 7 6 / ( (-) 7 . 9 + 2nd x^2 5 ) + 2 LOG 4 5 ENTER"
shot graph "Y= SIN X|T ENTER X|T x^2 / 4 (-) 2 GRAPH"
shot math  "MATH"
rm -rf "$TMP"
