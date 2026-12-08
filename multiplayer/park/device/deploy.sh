#!/bin/sh
# Copies build/card/ChristmasPark to both Miyoos. It opens from the GBA game (Emu/GBA/launch.sh), like on a gift card.
cd "$(dirname "$0")/../build/card" || exit 1
for i in 1 2; do (COPYFILE_DISABLE=1 tar cf - ChristmasPark | T=120 ../../device/m $i 'tar xf - -C /mnt/SDCARD && sync && md5sum /mnt/SDCARD/ChristmasPark/park_libretro.so') & done; wait; md5 -q ChristmasPark/park_libretro.so
