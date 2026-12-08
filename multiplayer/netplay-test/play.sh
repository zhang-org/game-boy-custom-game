#!/bin/sh
# Runs on a Miyoo, called by session.sh: play.sh host|join|solo FRAMES
two=/mnt/SDCARD/TwoPlayer
cat > /tmp/np.cfg <<'C'
config_save_on_exit = "false"
history_list_enable = "false"
savestate_auto_save = "false"
savestate_auto_load = "false"
libretro_directory = "/mnt/SDCARD/TwoPlayer"
libretro_info_path = "/mnt/SDCARD/TwoPlayer"
netplay_public_announce = "false"
netplay_nat_traversal = "false"
netplay_use_mitm_server = "false"
netplay_input_latency_frames_min = "0"
netplay_input_latency_frames_range = "0"
C
case $1 in host) net=-H;; join) net="-C 192.168.100.100"; sleep 8;; *) net=;; esac
cd /mnt/SDCARD/RetroArch
HOME=/mnt/SDCARD/RetroArch TWODOTS_LOG=/tmp/play.log TWODOTS_FRAMES=$2 LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so \
    ./retroarch -v --appendconfig=/tmp/np.cfg $net -L $two/twodots_libretro.so >/tmp/ra.out 2>&1 &
ra=$!
sleep 4
/tmp/autopress $ra &
( sleep $(($2 / 60 + 60)); kill $ra 2>/dev/null ) & guard=$!
wait $ra; echo "retroarch ended: $?" >>/tmp/ra.out
kill $guard 2>/dev/null
exit 0
