#!/bin/sh
# Opens Christmas Park's title screen on a Miyoo (from Onion's Apps menu). Single player then opens the GBA game like Onion would.
dir=/mnt/SDCARD/ChristmasPark; sys=/mnt/SDCARD/.tmp_update; rom=/mnt/SDCARD/Emu/GBA/../../Roms/GBA/christmas_park.gba
mkdir -p /tmp/park; rm -f /tmp/park/next /tmp/park/wifi.pid /tmp/park/status /tmp/park/wifi.log
trap 'sh $dir/wifi.sh restore >>/tmp/park/wifi.log 2>&1; exit 0' INT TERM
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
C
cd /mnt/SDCARD/RetroArch
touch /tmp/stay_awake # Onion's 15 minute sleep would end a room; leaving the game resets this
export PARK_WIFI=$dir/wifi.sh PARK_SAVE=$dir/who.txt
HOME=/mnt/SDCARD/RetroArch LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so ./retroarch -v --appendconfig=/tmp/park/ra.cfg -L $dir/park_libretro.so $PARK_ARGS >/tmp/park/ra.out 2>&1
if [ -f /tmp/park/wifi.pid ]; then sh $dir/wifi.sh restore >>/tmp/park/wifi.log 2>&1; fi
if grep -qs single /tmp/park/next && [ -f $rom ]; then
    sh $sys/startup/christmas_park_title.sh # starts at the title screen (decision 0117); never touches the save
    echo "LD_PRELOAD=/mnt/SDCARD/miyoo/app/../lib/libpadsp.so \"/mnt/SDCARD/Emu/GBA/launch.sh\" \"$rom\"" > $sys/cmd_to_run.sh
    touch /tmp/quick_switch # Onion runs cmd_to_run.sh next instead of its menu
fi
exit 0
