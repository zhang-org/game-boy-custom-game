#!/bin/sh
# Builds the core for the original Miyoo Mini Plus: build/card/ChristmasPark and build/card/App go on the SD card. Needs Docker.
cd "$(dirname "$0")" && mkdir -p build/arm && { { [ -f assets/sounds.S ] && [ assets/assets.c -nt make_assets.py ] && [ assets/assets.c -nt make_audio.py ]; } || python3 make_assets.py; } &&
docker run --rm --platform linux/arm/v7 -v "$PWD/..":/w -w /w/park gcc:10-bullseye sh -c '
  F="-std=gnu11 -O2 -Wall -Wextra -fvisibility=hidden -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -fPIC"
  [ build/arm/assets.o -nt assets/assets.c ] || gcc $F -c assets/assets.c -o build/arm/assets.o
  gcc $F -O3 -DRETRO_API="__attribute__((visibility(\"default\")))" -shared -s -o build/arm/park_libretro.so core.c link.c net.c room.c gfx.c games/*.c build/arm/assets.o assets/sounds.c assets/sounds.S &&
  readelf -V build/arm/park_libretro.so | grep -o "GLIBC_[0-9.]*" | sort -u | tr "\n" " "; nm -D build/arm/park_libretro.so | grep -c " T retro_"' &&
rm -rf build/card && mkdir -p build/card/ChristmasPark && cp build/arm/park_libretro.so park_libretro.info park.sh wifi.sh far.sh build/card/ChristmasPark/ && cp -R app build/card/App &&
{ [ ! -f ../relay/family.secret ] || { cp ../relay/family.secret build/card/ChristmasPark/far.cfg && cp /etc/ssl/cert.pem build/card/ChristmasPark/ca.pem; }; } && # far away games; never publish far.cfg
ls -l build/card/ChristmasPark
