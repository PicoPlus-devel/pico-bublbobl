#!/usr/bin/env bash
# Build the host harnesses:
#   hosttest/bb_host    - the Bubble Bobble core (CPUs, sound, video, ROM loader)
#
# The core in bublbobl/ has no Pico dependencies; this compiles it for Linux
# with ASan. Drop -fsanitize=address (and use -O2) for timing measurements:
#   OPT="-O2" hosttest/build.sh
# With SDL2 installed (libsdl2-dev), bb_host also gets live mode (--live,
# hosttest/host_sdl.c): a window, sound and the keyboard.
set -euo pipefail
cd "$(dirname "$0")/.."

SDL=()
if pkg-config --exists sdl2 2>/dev/null; then
  SDL=(-DHOST_SDL=1 $(pkg-config --cflags sdl2))
  SDL_LIBS=$(pkg-config --libs sdl2)
  echo "SDL2 $(pkg-config --modversion sdl2) found: bb_host with live mode (--live)"
else
  SDL_LIBS=
  echo "SDL2 not found: bb_host without live mode (install libsdl2-dev for --live)"
fi

OPT=${OPT:--O1 -g -fsanitize=address -fno-omit-frame-pointer}
# emu8950 (the YM3526) in pico-robocop's form, as CMakeLists.txt builds it
EMU8950=(
  -DUSE_EMU8950_OPL=1 -DEMU8950_NO_RATECONV=1 -DEMU8950_NO_TLL=1 -DEMU8950_NO_WAVE_TABLE_MAP=1
  -DEMU8950_NO_FLOAT=1 -DEMU8950_NO_TIMER=1 -DEMU8950_NO_TEST_FLAG=1 -DEMU8950_SIMPLER_NOISE=1
  -DEMU8950_SHORT_NOISE_UPDATE_CHECK=1 -DEMU8950_LINEAR_SKIP=1 -DEMU8950_LINEAR_END_OF_NOTE_OPTIMIZATION=1
  -DEMU8950_NO_PERCUSSION_MODE=${EMU8950_NO_PERCUSSION_MODE:-1} -DEMU8950_LINEAR=1 -DEMU8950_SLOT_RENDER=1
  -fms-extensions
)
COMMON=(
  $OPT -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare
  -D_DEFAULT_SOURCE ${DEFS:-} "${EMU8950[@]}"
  -I bublbobl -I bublbobl/emu8950 -I third_party/miniz -I pico_shared
  -DMINIZ_NO_STDIO -DMINIZ_NO_TIME -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_DEFLATE_APIS
  -DMINIZ_NO_ZLIB_APIS -DMINIZ_NO_ZLIB_COMPATIBLE_NAMES
)
CFLAGS=("${COMMON[@]}" -std=c11)
CXXFLAGS=("${COMMON[@]}" -std=c++17)

C_SRC=(
  bublbobl/bb.c
  bublbobl/bb_sndcpu.c
  bublbobl/bb_tokio.c
  bublbobl/bb_sets.c
  bublbobl/bb_load.c
  bublbobl/bb_video.c
  bublbobl/bb_sound.c
  bublbobl/bb_input.c
  bublbobl/romload.c
  bublbobl/bb_flash.c
  pico_shared/flashstore_core.c
  bublbobl/cpu/z80.c
  bublbobl/cpu/m6805.c
  bublbobl/ym2203.c
  bublbobl/ym_ssg.c
  bublbobl/emu8950/emu8950.c
  third_party/miniz/miniz.c
)
CXX_SRC=(
  bublbobl/bb_mcu.cpp
  bublbobl/cpu/m6801.cpp
  bublbobl/emu8950/slot_render.cpp
)

mkdir -p hosttest/obj
OBJS=()
for f in "${C_SRC[@]}"; do
  o="hosttest/obj/$(basename "$f" .c).o"
  gcc "${CFLAGS[@]}" -c "$f" -o "$o"
  OBJS+=("$o")
done
for f in "${CXX_SRC[@]}"; do
  o="hosttest/obj/$(basename "$f" .cpp).o"
  g++ "${CXXFLAGS[@]}" -c "$f" -o "$o"
  OBJS+=("$o")
done
gcc "${CFLAGS[@]}" "${SDL[@]}" -c hosttest/bb_host.c -o hosttest/obj/bb_host.o
HOSTOBJ=(hosttest/obj/bb_host.o)
if [ ${#SDL[@]} -gt 0 ]; then
  gcc "${CFLAGS[@]}" "${SDL[@]}" -c hosttest/host_sdl.c -o hosttest/obj/host_sdl.o
  HOSTOBJ+=(hosttest/obj/host_sdl.o)
fi
g++ "${COMMON[@]}" "${HOSTOBJ[@]}" "${OBJS[@]}" $SDL_LIBS -lm -o hosttest/bb_host
echo "built hosttest/bb_host"
