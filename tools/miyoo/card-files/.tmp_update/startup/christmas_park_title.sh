#!/bin/sh
# Christmas Park always starts at its title screen (decision 0117), not where a
# save state left off. Only the automatic save state is set aside (as .old):
# progress is in the save file, which this never touches.
#   no argument:   at every boot (Onion runs every *.sh in this folder)
#   a game's path: from Emu/GBA/launch.sh, just before a GBA game opens. Coming
#                  back from the GameSwitcher (MENU in a game) keeps your place.
STATES="${TITLE_SD:-/mnt/SDCARD}/Saves/CurrentProfile/states"
PREV="${TITLE_TMP:-/tmp}/prev_state"

if [ -n "$1" ]; then
    case "$1" in */christmas_park.gba) ;; *) exit 0 ;; esac
    [ "$(cat "$PREV" 2> /dev/null)" = mainui ] || exit 0
fi

for core in mGBA gpSP; do
    for end in auto auto.png; do
        f="$STATES/$core/christmas_park.state.$end"
        [ ! -f "$f" ] || mv -f "$f" "$f.old"
    done
done
exit 0
