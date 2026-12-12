#!/bin/sh
# drive.sh N COMMAND ...: drives Christmas Park on Miyoo N (1 or 2) for on-device tests. MIYOO1 and MIYOO2 are their addresses (see m).
#   launch "KEYS"   opens Christmas Park's Multi-player menu from Onion's main menu with PARK_TEST on, the way the GBA game's
#                   Settings > Multi-player does (so Onion's MENU and GameSwitcher work as they do for a person), and gives it a key script: words pressed one
#                   after another, 12 frames apart (left right up down a b start l r x y select); w5 waits 5 seconds
#                   QUIT=SECONDS before it: the Miyoo closes it itself after that long, even when it is off the normal Wi-Fi
#                   (a Nearby room or game takes it off, so a quit sent from here can't reach it then)
#                   Like any game Onion opens, SSH stops while it runs (it comes back on Onion's menu): key scripts and QUIT
#                   are given before it opens for that reason. LAUNCH=app before it: opens it like an app instead (its title
#                   screen; SSH stays, so keys can be sent while it runs; but Onion's MENU does nothing in it)
#   keys "KEYS"     more keys, while it runs (only if SSH still answers)
#   state           where the menus and the Wi-Fi are now
#   quit            closes it (park.sh then puts the normal Wi-Fi back, like a person closing it)
#   pull NAME       copies its pictures (saved by itself on every screen change, key and 3 seconds), their log and wifi.log
#                   to build/drive/NAME-N/; a contact sheet is build/drive/NAME-N/sheet.png
# Never while someone is using the Miyoo.
d=$(cd "$(dirname "$0")" && pwd); n=$1; cmd=$2; shift 2
m() { T=${T:-30} "$d/m" "$n" "$@"; }
case $cmd in
launch)
    m "pgrep retroarch >/dev/null && { echo already running; exit 1; }; pgrep MainUI >/dev/null || { echo no MainUI; exit 1; }
       rm -rf /tmp/park/shots /tmp/park/shots.txt /tmp/park/press /tmp/park/state; mkdir -p /tmp/park/shots; echo '$*' > /tmp/park/press
       if [ '${LAUNCH:-}' = app ]; then printf 'PARK_TEST=1 sh /mnt/SDCARD/ChristmasPark/park.sh\n' > /tmp/cmd_to_run.sh; else
       mkdir -p /tmp/park; touch /tmp/park/multi
       printf 'PARK_TEST=1 LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"/mnt/SDCARD/Emu/GBA/../../Roms/GBA/christmas_park.gba\"\n' > /tmp/cmd_to_run.sh; fi; chmod +x /tmp/cmd_to_run.sh; killall MainUI
       [ -n '${QUIT:-}' ] && { nohup sh -c 'sleep ${QUIT:-0}; killall retroarch' >/dev/null 2>&1 </dev/null & }; echo launched $n" ;;
keys) m "echo '$*' > /tmp/park/press" ;;
state) m "cat /tmp/park/state; pgrep retroarch >/dev/null && echo running || echo closed" ;;
quit) m "killall retroarch 2>/dev/null; echo closed" ;;
pull)
    out=$d/../build/drive/$1-$n; rm -rf "$out"; mkdir -p "$out"
    T=300 m "cd /tmp/park && tar cf - shots shots.txt wifi.log 2>/dev/null | gzip -1" | tar xzf - -C "$out" || exit 1
    cd "$out" && for f in shots/*.ppm; do [ -f "$f" ] && ffmpeg -v error -y -i "$f" "${f%.ppm}.png" && rm "$f"; done
    ls shots/*.png >/dev/null 2>&1 && ffmpeg -v error -y -pattern_type glob -i 'shots/*.png' -vf "scale=240:-1,tile=6x8:padding=4" "sheet%d.png"
    echo "$out: $(ls shots | wc -l | tr -d ' ') pictures" ;;
*) echo "drive.sh N launch|keys|state|quit|pull"; exit 1 ;;
esac
