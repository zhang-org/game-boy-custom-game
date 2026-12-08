#!/bin/sh
# Tests the game on the Mac, then builds it for the original Miyoo Mini Plus. The art comes from make_assets.py.
cd "$(dirname "$0")" && mkdir -p build &&
{ [ -f assets/sounds.s ] || python3 make_assets.py; } &&
clang -O1 -fsanitize=address,undefined -Wall -Wextra -DNO_SOUND -o build/test test.c game.c assets/assets.c assets/sounds.c && build/test &&
docker run --rm --platform linux/arm/v7 -v "$PWD/..":/w -w /w/pingpong gcc:10-bullseye sh -c '
  gcc -O3 -Wall -Wextra -fvisibility=hidden -DRETRO_API="__attribute__((visibility(\"default\")))" -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -shared -fPIC -s \
    -o build/pingpong_libretro.so core.c game.c assets/assets.c assets/sounds.c assets/sounds.s &&
  readelf -V build/pingpong_libretro.so | grep -o "GLIBC_[0-9.]*" | sort -u; nm -D build/pingpong_libretro.so | grep -c " T retro_"; ls -l build'
