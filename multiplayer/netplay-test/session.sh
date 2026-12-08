#!/bin/sh
# Runs on a Miyoo, started by Onion through start.sh: session.sh host|join FRAMES
# The main menu must be closed: it restarts the normal Wi-Fi by itself.
# Connects the two Miyoos directly, plays Two Dots over RetroArch netplay, runs wifitest
# with power saving off, and goes back to the normal Wi-Fi. Changes nothing on the card; a restart undoes it all.
sys=/mnt/SDCARD/.tmp_update; app=/mnt/SDCARD/miyoo/app
iw() { LD_LIBRARY_PATH=$sys/lib/parasyte:$sys/lib:/lib:/config/lib $sys/bin/iw "$@"; }
export LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$sys/lib:$sys/lib/parasyte

back() {
    iw dev $dev set power_save on
    killall hostapd wpa_supplicant 2>/dev/null; sleep 1
    ifconfig wlan1 0.0.0.0 down
    for try in 1 2 3 4 5 6 7 8 9 10; do
        killall udhcpc wpa_supplicant 2>/dev/null; sleep 1
        ifconfig wlan0 0.0.0.0 down; sleep 1; ifconfig wlan0 up
        $app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf >/dev/null 2>&1
        i=0; while [ $i -lt 25 ] && ! iw dev wlan0 link | grep -q Connected; do sleep 1; i=$((i + 1)); done
        [ $i -lt 25 ] || { echo "try $try: not joined"; continue; }
        udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 &
        i=0; while [ $i -lt 15 ] && ! ifconfig wlan0 | grep -q 'inet addr'; do sleep 1; i=$((i + 1)); done
        [ $i -lt 15 ] && { echo "back on try $try, $(date +%T)"; return; }
        echo "try $try: no address"
    done
}
trap 'back; exit' INT TERM

sleep 2
killall udhcpc wpa_supplicant 2>/dev/null; sleep 1
if [ "$1" = host ]; then
    dev=wlan1; peer=192.168.100.150
    ifconfig wlan1 up; ifconfig wlan0 down
    ifconfig wlan1 192.168.100.100 netmask 255.255.255.0
    pgrep hostapd >/dev/null || rm -f /var/run/hostapd/wlan1 # left behind if hostapd was killed
    $sys/bin/hostapd -B -i wlan1 $sys/config/hostapd.conf
else
    dev=wlan0; peer=192.168.100.100
    ifconfig wlan1 down; ifconfig wlan0 0.0.0.0 up
    $app/wpa_supplicant -B -D nl80211 -iwlan0 -c $sys/config/hotspot_wpa_supplicant.conf
    ifconfig wlan0 192.168.100.150 netmask 255.255.255.0
fi
i=0
while ! ping -c 1 -W 1 $peer >/dev/null 2>&1; do
    i=$((i + 1)); [ $i -gt 45 ] && { echo "no direct connection"; iw dev; back; exit 1; }
done
echo "connected after $i tries"
iw dev $dev get power_save
sh /tmp/play.sh $1 $2; sleep 3
iw dev $dev set power_save off; iw dev $dev get power_save
/mnt/SDCARD/TwoPlayer/wifitest 7000 $peer 7000 90 33 /tmp/direct-off.log
iw dev $dev station dump | grep -E 'signal|bitrate|retries|failed'
back
touch /tmp/session.done
exit 0
