#!/bin/sh
# check.sh NAME: tests games/NAME.c alone and puts pictures in build/NAME/*.png. check.sh net: tests the connection.
# check.sh lagtest: measures what people feel Far away when each Miyoo has its own connection, and with a server (decision 0147). Prints a table, about a minute.
# Needs the assets (make_assets.py). Fast: a few seconds.
cd "$(dirname "$0")" && rm -rf "build/$1" && mkdir -p build/$1
[ build/assets.o -nt assets/assets.c ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
g=$1; [ "$g" = net ] && g="clock pingpong hockey"; [ "$g" = lagtest ] && g="hockey volley pingpong"
mkdir -p build/$1/inc/games && for k in $g; do echo "DEF(game_$k)"; done > build/$1/inc/games/list.h && sed 's|"games/list.h"|LIST|' room.c > build/$1/room.c
clang -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra -Wno-missing-field-initializers -I. "-DLIST=\"build/$1/inc/games/list.h\"" \
    -o build/$1/test test.c build/$1/room.c gfx.c net.c $(printf 'games/%s.c ' $g) build/assets.o || exit 1
[ "$1" = net ] && { build/net/test net; exit; }
[ "$1" = lagtest ] && { build/lagtest/test lagtest; exit; }
build/$1/test 1 build/$1 || exit 1
cd build/$1 && for f in *.ppm; do ffmpeg -v error -y -i $f -vf scale=480:-1:flags=neighbor ${f%.ppm}.png; done
ffmpeg -v error -y -pattern_type glob -i '*p-[0-9]*.ppm' -vf "scale=480:-1:flags=neighbor,tile=3x4:padding=6" -frames:v 1 sheet.png
ffmpeg -v error -y -pattern_type glob -i '*p-[fhr]*.ppm' -vf "scale=480:-1:flags=neighbor,tile=3x2:padding=6" -frames:v 1 cards.png
rm -f *.ppm; ls sheet.png cards.png
