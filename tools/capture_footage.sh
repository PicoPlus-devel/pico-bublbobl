#!/usr/bin/env bash
# Takes the pictures tools/mkartwork.py lays out from your own ROM sets (the
# sets are not part of this project, so neither are pictures of the games):
#
#   tools/capture_footage.sh <romroot> <outdir>
#
# <romroot> holds the folders BUBLBOBL and TOKIO as on the SD card. The host
# harness plays the attract mode, then each game with the input of
# tools/screenshots.sh; each picture is the game's picture alone, as PPM:
# Bubble Bobble's 256x224 raster, Tokio upright (224x256). The frames were
# chosen with bublbobl (Japan, Ver 0.1) and tokio (newer); another version
# may show something else at the same frame. To change a part of the
# artwork, copy another frame over its name.
#
# From pico-robocop2's tools/capture_footage.sh.
set -euo pipefail
cd "$(dirname "$0")/.."

[ $# -eq 2 ] || { sed -n 2,13p "$0"; exit 1; }
roms=$1
out=$2
mkdir -p "$out/bb" "$out/tk"

[ -x hosttest/bb_host ] || hosttest/build.sh
# --view: 0 the raster as it is, 2 upright
./hosttest/bb_host "$roms" bublbobl 3001 20 "$out/bb" --view 0 --coin 1000 --start 1100 --play 1200 > /dev/null 2>&1
./hosttest/bb_host "$roms" tokio 3001 20 "$out/tk" --view 2 --coin 1000 --start 1100 --play 1200 > /dev/null 2>&1

grab() { cp "$out/$1" "$out/$2.ppm"; echo "$1 -> $out/$2.ppm"; }
grab bb/view_00120.ppm title   # theme 0 badge: the Bubble Bobble logo
grab tk/view_00060.ppm tokio   # theme 0 badge: the Tokio logo, under it
grab bb/view_02220.ppm left    # theme 1: Bubble Bobble, round 1
grab tk/view_00900.ppm middle  # theme 1: Tokio, over the Capitol
grab bb/view_03000.ppm right   # theme 1: Bubble Bobble, round 1 later
