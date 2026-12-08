#!/bin/sh
# Runs on a Miyoo: direct.sh host|join SECONDS
# Connects the two Miyoos directly, runs wifitest with power saving on and then off,
# and goes back to the normal Wi-Fi. Changes nothing on the card; a restart undoes it all.
sys=/mnt/SDCARD/.tmp_update; app=/mnt/SDCARD/miyoo/app
iw() { LD_LIBRARY_PATH=$sys/lib/parasyte:$sys/lib:/lib:/config/lib $sys/bin/iw "$@"; }
export LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$sys/lib:$sys/lib/parasyte

back() {
    killall hostapd 2>/dev/null; killall wpa_supplicant 2>/dev/null; sleep 1
    ifconfig wlan1 0.0.0.0 down; ifconfig wlan0 0.0.0.0 up
    $app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf
    sleep 4
    udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 &
    echo "back $(date +%T)"
}
trap 'back; exit' INT TERM

sleep 2
killall udhcpc wpa_supplicant 2>/dev/null; sleep 1
if [ "$1" = host ]; then
    dev=wlan1; peer=192.168.100.150
    ifconfig wlan1 up; ifconfig wlan0 down
    ifconfig wlan1 192.168.100.100 netmask 255.255.255.0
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
for ps in on off; do
    iw dev $dev set power_save $ps; iw dev $dev get power_save
    /mnt/SDCARD/TwoPlayer/wifitest 7000 $peer 7000 $2 $([ $ps = on ] && echo 21 || echo 22) /tmp/direct-$ps.log
    iw dev $dev link | grep -E 'signal|bitrate|freq'; iw dev $dev station dump | grep -E 'signal:|bitrate|retries|failed'
    sleep 2
done
iw dev $dev set power_save on
back
