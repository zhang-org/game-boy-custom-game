#!/bin/sh
# play.sh [WINDOWS]: plays on the Mac (brew install sdl2). Host in one window, join in the others. Click a window to control it.
cd "$(dirname "$0")" && mkdir -p build && { { [ -f assets/sounds.S ] && [ assets/assets.c -nt make_assets.py ] && [ assets/assets.c -nt make_audio.py ]; } || python3 make_assets.py; } || exit 1
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
clang -std=gnu11 -O2 -Wno-deprecated-declarations $(sdl2-config --cflags) -o build/play play.c core.c link.c net.c room.c gfx.c games/*.c build/assets.o assets/sounds.c assets/sounds.S $(sdl2-config --libs) || exit 1
cp far.sh build/far.sh; [ ! -f ../relay/family.secret ] || cp ../relay/family.secret build/far.cfg
[ -n "$BUILD_ONLY" ] && exit
i=0; while [ $i -lt ${1:-2} ]; do mkdir -p /tmp/park-$i; PARK_RUN=/tmp/park-$i PARK_FAR=$PWD/build/far.sh PARK_WHO=$i PARK_SAVE=/tmp/park-$i/who.txt build/play $i & i=$((i + 1)); done; wait
