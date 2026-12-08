#!/bin/sh
# Runs on a Miyoo from Onion's Apps menu: pingpong.sh host|join
# Links the two Miyoos directly, plays, and puts the normal Wi-Fi back.
role=$1; two=/mnt/SDCARD/TwoPlayer; sys=/mnt/SDCARD/.tmp_update; app=/mnt/SDCARD/miyoo/app
export LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$sys/lib:$sys/lib/parasyte
unset LD_PRELOAD # it would upset the Wi-Fi programs
wifi=$(/customer/app/jsonval wifi)

say() { rm -f /tmp/dismiss_info_panel; $sys/bin/infoPanel --title "Ping Pong" --message "$1" --persistent >/dev/null 2>&1 & }
hush() { touch /tmp/dismiss_info_panel; sleep 1; killall infoPanel 2>/dev/null; rm -f /tmp/dismiss_info_panel; }

power_save() { for d in wlan0 wlan1; do $sys/bin/iw dev $d set power_save $1 2>/dev/null; done; }

back() {
    trap '' INT TERM
    power_save on
    killall hostapd wpa_supplicant udhcpc 2>/dev/null; sleep 1
    ifconfig wlan1 0.0.0.0 down; ifconfig wlan0 0.0.0.0
    if [ "$wifi" = 1 ]; then
        ifconfig wlan0 up
        $app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf
        udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 &
    else
        /customer/app/axp_test wifioff
    fi
    exit 0
}
trap back INT TERM

say "Connecting the two Miyoos...\n \nStart Host on one and Join on the other."
ifconfig wlan0 >/dev/null 2>&1 || { /customer/app/axp_test wifion; sleep 3; }
killall udhcpc wpa_supplicant 2>/dev/null; sleep 1
if [ "$role" = host ]; then
    peer=192.168.100.150; net=-H; side=1
    ifconfig wlan1 up; ifconfig wlan0 down
    ifconfig wlan1 192.168.100.100 netmask 255.255.255.0
    pgrep hostapd >/dev/null || rm -f /var/run/hostapd/wlan1
    $sys/bin/hostapd -B -i wlan1 $sys/config/hostapd.conf
else
    peer=192.168.100.100; net="-C $peer"; side=2
    ifconfig wlan1 down; ifconfig wlan0 0.0.0.0 up
    $app/wpa_supplicant -B -D nl80211 -iwlan0 -c $sys/config/hotspot_wpa_supplicant.conf
    ifconfig wlan0 192.168.100.150 netmask 255.255.255.0
fi
start=$(date +%s)
until ping -c 1 -W 1 $peer >/dev/null 2>&1; do
    if [ $(($(date +%s) - start)) -gt 90 ]; then
        hush; say "The other Miyoo was not found.\n \nTry again."; sleep 4; hush; back
    fi
done
power_save off # it made the link freeze 10-15 times a minute
[ "$role" = join ] && sleep 8 # the host's game has to be open first

cat > /tmp/pingpong.cfg <<'C'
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
hush
cd /mnt/SDCARD/RetroArch
for try in 1 2 3; do
    HOME=/mnt/SDCARD/RetroArch PINGPONG_SIDE=$side LD_PRELOAD=/mnt/SDCARD/miyoo/lib/libpadsp.so \
        ./retroarch -v --appendconfig=/tmp/pingpong.cfg $net -L $two/pingpong_libretro.so >/tmp/pingpong-ra.out 2>&1 &
    ra=$!
    sleep 5
    grep -q 'Failed to connect to host' /tmp/pingpong-ra.out || break
    [ $try = 3 ] || { kill $ra; wait $ra; sleep 2; }
done
wait $ra
back
