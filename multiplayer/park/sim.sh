#!/bin/sh
# sim.sh NAME BOT_FILE play PEOPLE GAMES, or film PEOPLE TICK GAP SEAT: see sim.c
cd "$(dirname "$0")"; n=$1; b=$2; shift 2
d=$(dirname "$b"); mkdir -p "$d/sim/games" && echo "DEF(game_$n)" > "$d/sim/games/list.h" && sed 's|"games/list.h"|LIST|' room.c > "$d/sim/room.c"
[ -f build/assets.o ] || clang -O1 -c assets/assets.c -o build/assets.o || exit 1
clang -std=gnu11 -O2 -w -I. "-DLIST=\"$d/sim/games/list.h\"" -o "$d/sim/sim" "$b" "$d/sim/room.c" gfx.c build/assets.o || exit 1
OUT=$d "$d/sim/sim" "$@" || exit 1
[ "$1" = film ] && ffmpeg -v error -y -i "$d/film-%02d.ppm" -vf "scale=360:-1:flags=neighbor,tile=4x3:padding=4" -frames:v 1 "$d/film.png" && rm -f "$d"/film-*.ppm && echo "$d/film.png"
