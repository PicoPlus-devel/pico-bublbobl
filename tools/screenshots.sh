#!/usr/bin/env bash
# Makes the screenshots of the README (docs/screenshots/*.png) from your own
# ROM sets with the host harness:
#
#   hosttest/build.sh
#   tools/screenshots.sh <romroot>      # the folder with BUBLBOBL and TOKIO
#
# For each game the title of the attract mode, then the game played with
# scripted input (a coin, start, then left and right, firing and jumping).
# The picture alone, doubled: Bubble Bobble's 256x224 raster, Tokio upright
# (224x256), as the board shows it with Tate off. The frames were chosen with
# bublbobl (Japan, Ver 0.1) and tokio (newer).
#
# From pico-robocop2's tools/screenshots.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
ROMROOT=${1:?usage: tools/screenshots.sh <romroot>}
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
mkdir -p docs/screenshots "$OUT/bb" "$OUT/tk"
# --view: 0 the raster as it is, 2 upright
./hosttest/bb_host "$ROMROOT" bublbobl 2221 60 "$OUT/bb" --view 0 --coin 1000 --start 1100 --play 1200 > /dev/null 2>&1
./hosttest/bb_host "$ROMROOT" tokio 3001 60 "$OUT/tk" --view 2 --coin 1000 --start 1100 --play 1200 > /dev/null 2>&1
shot() { # <dir> <frame> <name>
  local f
  f=$(printf '%s/%s/view_%05d' "$OUT" "$1" "$2")
  python3 hosttest/ppm2png.py --x2 "$f.ppm" > /dev/null
  mv "$f.png" "docs/screenshots/$3.png"
}
shot bb 120 bublbobl-title
shot bb 1260 bublbobl-story
shot bb 2220 bublbobl-round1
shot tk 60 tokio-title
shot tk 900 tokio-capitol
shot tk 3000 tokio-city
ls -l docs/screenshots
