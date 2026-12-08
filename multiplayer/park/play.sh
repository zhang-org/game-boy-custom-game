#!/bin/sh
# play.sh [WINDOWS]: plays on the Mac (brew install sdl2). Host in one window, join in the others. Click a window to control it.
cd "$(dirname "$0")" && mkdir -p build && { [ -f assets/sounds.S ] || python3 make_assets.py; } || exit 1
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
clang -std=gnu11 -O2 -Wno-deprecated-declarations $(sdl2-config --cflags) -o build/play play.c core.c net.c room.c gfx.c games/*.c build/assets.o assets/sounds.c assets/sounds.S $(sdl2-config --libs) || exit 1
i=0; while [ $i -lt ${1:-2} ]; do PARK_WHO=$i PARK_SAVE=/tmp/park-who-$i build/play $i & i=$((i + 1)); done; wait
