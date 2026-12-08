#!/bin/sh
# Pictures of every menu: see screens.c. Uses the Mac build, no network.
cd "$(dirname "$0")" && rm -rf build/screens && mkdir -p build/screens && [ -f build/assets.o ] || exit 1
clang -std=gnu11 -O1 -w -I. -I../core -o build/screens/screens screens.c link.c net.c room.c gfx.c games/*.c build/assets.o assets/sounds.c assets/sounds.S || exit 1
cd build/screens && PARK_RUN=$PWD ./screens . && for f in *.ppm; do ffmpeg -v error -y -i $f ${f%.ppm}.png; done && ffmpeg -v error -y -pattern_type glob -i '*.ppm' -vf "scale=400:-1,tile=9x12:padding=6" -frames:v 1 sheet.png && rm -f *.ppm && ls "$PWD/sheet.png"
