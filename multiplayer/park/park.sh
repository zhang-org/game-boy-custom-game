#!/bin/sh
# Opens Christmas Park's title screen (Single-player / Multi-player) on a Miyoo.
#   park.sh              from Onion's Apps menu. Single-player then opens the GBA game the way Onion would.
#   park.sh GAME_PATH    from Emu/GBA/launch.sh, when a GBA game is opened. Answers 0: go on and open the GBA game, 1: don't.
#                        Other games, and coming back from the GameSwitcher, go straight on. So does any trouble here.
dir=/mnt/SDCARD/ChristmasPark; sys=/mnt/SDCARD/.tmp_update; rom=/mnt/SDCARD/Emu/GBA/../../Roms/GBA/christmas_park.gba
# Settings > Multi-player in the GBA game (decision 0125): it writes a note in its save, which the emulator writes to the card within 5 seconds.
# Then the emulator is closed the way Onion does it, which saves everything, and launch.sh starts again and comes here. Only reads the save.
# The note is "SB" and 6 random letters, new for each request (decision 0133). Every note acted on goes into a list next to the save,
# and only a note never seen before opens Multi-player: an older save coming back (a save state) can't open it, and can't block it.
save=/mnt/SDCARD/Saves/CurrentProfile/saves/mGBA; seen=$save/christmas_park.notes
note() { dd if=$save/christmas_park.srm bs=8 skip=3456 count=1 2>/dev/null | tr -cd A-Z; }
watch() {
    trap '' HUP; before=$1; n=0
    until pgrep retroarch >/dev/null; do n=$((n + 1)); [ $n -lt 30 ] || return; sleep 1; done
    while pgrep retroarch >/dev/null; do
        now=$(note)
        case "$now" in "$before") ;; SB[A-Z][A-Z][A-Z][A-Z][A-Z][A-Z])
            if ! grep -qx "$now" "$seen" 2>/dev/null; then
                echo "$now" >>"$seen"; sync
                mkdir -p /tmp/park; touch /tmp/park/multi
                killall -CONT retroarch; killall -TERM retroarch; return
            fi ;;
        esac
        sleep 1
    done
}
single() { watch "$(note)" </dev/null >/dev/null 2>&1 & exit 0; } # go on and open the GBA game
start=
if [ -f /tmp/park/multi ]; then
    rm -f /tmp/park/multi; start=menu
    sh $sys/startup/christmas_park_title.sh # the save state of the "Saving..." screen must never come back
fi
if [ -n "$1" ]; then
    case "$1" in */christmas_park.gba) ;; *) exit 0 ;; esac
    # coming back from the GameSwitcher: only if MENU was pressed on our own screen
    [ -f $dir/park_libretro.so ] || exit 0
    [ -n "$start" ] || [ "$(cat /tmp/prev_state 2>/dev/null)" = mainui ] || [ "$(cat /tmp/park/next 2>/dev/null)" = menu ] || single
fi
done_() { # puts the Wi-Fi and the buttons back
    rm -f /tmp/disable_menu_button /tmp/stay_awake
    [ -f /tmp/park/wifi.pid ] && sh $dir/wifi.sh restore >>/tmp/park/wifi.log 2>&1
}
mkdir -p /tmp/park; rm -f /tmp/park/next /tmp/park/wifi.pid /tmp/park/status /tmp/park/wifi.log
trap 'done_; exit 1' INT TERM
cat > /tmp/park/ra.cfg <<C
config_save_on_exit = "false"
history_list_enable = "false"
savestate_auto_save = "false"
savestate_auto_load = "false"
libretro_directory = "$dir"
libretro_info_path = "$dir"
pause_nonactive = "false"
run_ahead_enabled = "false"
rewind_enable = "false"
load_dummy_on_core_shutdown = "false"
C
for key in enable_hotkey fps_toggle load_state menu_toggle rewind save_state state_slot_decrease state_slot_increase toggle_fast_forward toggle_fullscreen; do
    echo "input_${key}_btn = \"nul\"" # no RetroArch menu or fast forward in the middle of a game with others
done >> /tmp/park/ra.cfg
cd /mnt/SDCARD/RetroArch
PARK_START=$start PARK_WIFI=$dir/wifi.sh PARK_SAVE=$dir/who.txt HOME=/mnt/SDCARD/RetroArch LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so \
    ./retroarch -v --appendconfig=/tmp/park/ra.cfg -L $dir/park_libretro.so $PARK_ARGS >/tmp/park/ra.out 2>&1
done_
next=$(cat /tmp/park/next 2>/dev/null) # "menu" once our title screen has opened, "single" when that was chosen
if [ -n "$1" ]; then [ "$next" != menu ] || exit 1; single; fi
if [ "$next" = single ] && [ -f $rom ]; then
    sh $sys/startup/christmas_park_title.sh # starts at the GBA game's title screen (decision 0117); never touches the save
    echo "LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"$rom\"" > $sys/cmd_to_run.sh
    touch /tmp/quick_switch # Onion runs cmd_to_run.sh next instead of its menu
fi
exit 0
