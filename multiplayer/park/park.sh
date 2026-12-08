#!/bin/sh
# Opens Christmas Park's title screen (Single player / Multiplayer) on a Miyoo.
#   park.sh              from Onion's Apps menu. Single player then opens the GBA game the way Onion would.
#   park.sh GAME_PATH    from Emu/GBA/launch.sh, when a GBA game is opened. Answers 0: go on and open the GBA game, 1: don't.
#                        Other games, and coming back from the GameSwitcher, go straight on. So does any trouble here.
dir=/mnt/SDCARD/ChristmasPark; sys=/mnt/SDCARD/.tmp_update; rom=/mnt/SDCARD/Emu/GBA/../../Roms/GBA/christmas_park.gba
if [ -n "$1" ]; then
    case "$1" in */christmas_park.gba) ;; *) exit 0 ;; esac
    # coming back from the GameSwitcher: only if MENU was pressed on our own screen
    [ "$(cat /tmp/prev_state 2>/dev/null)" = mainui ] || [ "$(cat /tmp/park/next 2>/dev/null)" = menu ] || exit 0
    [ -f $dir/park_libretro.so ] || exit 0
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
PARK_WIFI=$dir/wifi.sh PARK_SAVE=$dir/who.txt HOME=/mnt/SDCARD/RetroArch LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so \
    ./retroarch -v --appendconfig=/tmp/park/ra.cfg -L $dir/park_libretro.so $PARK_ARGS >/tmp/park/ra.out 2>&1
done_
next=$(cat /tmp/park/next 2>/dev/null) # "menu" once our title screen has opened, "single" when that was chosen
if [ -n "$1" ]; then [ "$next" != menu ]; exit; fi
if [ "$next" = single ] && [ -f $rom ]; then
    sh $sys/startup/christmas_park_title.sh # starts at the GBA game's title screen (decision 0117); never touches the save
    echo "LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"$rom\"" > $sys/cmd_to_run.sh
    touch /tmp/quick_switch # Onion runs cmd_to_run.sh next instead of its menu
fi
exit 0
