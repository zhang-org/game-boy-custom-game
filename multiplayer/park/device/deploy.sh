#!/bin/sh
# Copies build/card to both Miyoos.
cd "$(dirname "$0")/../build/card" || exit 1
for i in 1 2; do (COPYFILE_DISABLE=1 tar cf - ChristmasPark App | T=120 ../../device/m $i 'tar xf - -C /mnt/SDCARD && sync && md5sum /mnt/SDCARD/ChristmasPark/park_libretro.so') & done; wait; md5 -q ChristmasPark/park_libretro.so
