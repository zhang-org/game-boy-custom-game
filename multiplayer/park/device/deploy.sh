#!/bin/sh
# Copies build/card/ChristmasPark to both Miyoos. It opens from the GBA game (Emu/GBA/launch.sh), like on a gift card.
# One Miyoo after the other, compressed, into a folder of its own first: only a complete copy replaces the old one
# (two at once over slow Wi-Fi ran out of time and could have left half a game on the card).
cd "$(dirname "$0")/../build/card" || exit 1
echo "built:   $(md5 -q ChristmasPark/park_libretro.so)"
for i in 1 2; do
    COPYFILE_DISABLE=1 tar cf - ChristmasPark | gzip -1 | T=500 ../../device/m $i 'rm -rf /mnt/SDCARD/.park_new && mkdir /mnt/SDCARD/.park_new &&
        gunzip | tar xf - -C /mnt/SDCARD/.park_new && cp -r /mnt/SDCARD/.park_new/ChristmasPark/. /mnt/SDCARD/ChristmasPark/ &&
        rm -rf /mnt/SDCARD/.park_new && sync && echo "Miyoo '$i': $(md5sum /mnt/SDCARD/ChristmasPark/park_libretro.so | cut -d" " -f1)"' || echo "Miyoo $i: copy FAILED"
done
