#!/bin/sh
# Runs on a Miyoo, started by the core in the background. Links the Miyoos directly, without a router.
#   wifi.sh host NAME     opens the Wi-Fi network NAME
#   wifi.sh scan          keeps /tmp/park/rooms up to date: "signal name" for every Christmas Park network nearby
#   wifi.sh join NAME     joins it
#   wifi.sh lan           makes sure this Miyoo is on its normal Wi-Fi, for home Wi-Fi and far away games
#   wifi.sh off           unlinks from the other Miyoos
#   wifi.sh restore       puts the normal Wi-Fi back the way Onion had it (off on gift cards). park.sh does this at the end
# /tmp/park/status gets "ok" or "fail". Onion's own hotspot files are never touched. Onion's main menu must be closed:
# it restarts the normal Wi-Fi by itself.
run=/tmp/park; sys=/mnt/SDCARD/.tmp_update; app=/mnt/SDCARD/miyoo/app
export LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$sys/lib:$sys/lib/parasyte
unset LD_PRELOAD # it would upset the Wi-Fi programs
iw=$sys/bin/iw; key=christmaspark # not a secret: it only keeps other devices from joining by accident
mkdir -p $run
echo "$(date +%T) $*"

# A new command replaces the one that is still busy.
mine() { [ "$(cat $run/wifi.pid 2>/dev/null)" = $$ ]; } # still the newest command: only it may write what the screens show
old=$(cat $run/wifi.pid 2>/dev/null)
echo $$ > $run/wifi.pid
if [ -n "$old" ] && [ "$old" != $$ ] && grep -q wifi.sh /proc/$old/cmdline 2>/dev/null; then kill "$old"; sleep 1; fi
killall iw 2>/dev/null # a scan the old command left running would block the next one ("scan deny")
rm -f $run/status
say() { echo "$(date +%T) $1 $2"; mine && echo "$1" > $run/status; }

quiet() { # stop everything that uses the Wi-Fi. Never kill -9 hostapd: the next start would fail
    killall udhcpc wpa_supplicant hostapd 2>/dev/null
    i=0; while [ $i -lt 5 ] && { pgrep hostapd || pgrep wpa_supplicant; } >/dev/null; do sleep 1; i=$((i + 1)); done
    pgrep wpa_supplicant >/dev/null && killall -9 wpa_supplicant
    pgrep hostapd >/dev/null || rm -rf /var/run/hostapd/wlan1
    ifconfig wlan1 0.0.0.0 down 2>/dev/null
}
power() { # the Wi-Fi chip is off on gift cards
    ifconfig wlan0 >/dev/null 2>&1 && return 0
    grep -q 8188fu /proc/modules || insmod /mnt/SDCARD/8188fu.ko
    /customer/app/axp_test wifion
    i=0; while [ $i -lt 10 ]; do ifconfig wlan0 >/dev/null 2>&1 && { sleep 1; return 0; }; sleep 1; i=$((i + 1)); done
    return 1
}
awake() { for d in wlan0 wlan1; do $iw dev $d set power_save off 2>/dev/null; done; } # with power saving the link froze 10-15 times a minute

linked() { pgrep hostapd >/dev/null || ifconfig wlan0 2>/dev/null | grep -q 'inet addr:10\.77\.'; } # to other Miyoos
online() { ifconfig wlan0 2>/dev/null | grep 'inet addr:' | grep -qv 'addr:10\.77\.' && $iw dev wlan0 link 2>/dev/null | grep -q Connected && { ! pgrep wpa_supplicant >/dev/null || [ "$(state)" = COMPLETED ]; }; } # on the normal Wi-Fi (the address stays while it's only disconnected)
cli="$app/wpa_cli -i wlan0" # talks to the normal Wi-Fi's wpa_supplicant
state() { $cli status 2>/dev/null | sed -n 's/^wpa_state=//p'; } # the normal Wi-Fi's wpa_supplicant: COMPLETED, DISCONNECTED, SCANNING, ASSOCIATING...
wanted() { [ "$(/customer/app/jsonval wifi 2>/dev/null)" = 1 ] && grep -q 'ssid=' /appconfigs/wpa_supplicant.conf; } # Wi-Fi is on in Onion and set up
home() { # connects to the normal Wi-Fi, if one is set up
    grep -q 'ssid=' /appconfigs/wpa_supplicant.conf || return 1
    ifconfig wlan0 up
    pgrep wpa_supplicant >/dev/null || $app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf
    pgrep udhcpc >/dev/null || udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 </dev/null &
}

touch /tmp/dont_restart_wifi # Onion's network check leaves the Wi-Fi alone
case $1 in
host)
    power || { say fail "no Wi-Fi chip"; exit 1; }
    quiet
    ifconfig wlan0 0.0.0.0 up
    # the emptiest of the three channels that don't overlap
    # (at most 8 seconds: the chip can hang in a scan, and the room would never open)
    $iw dev wlan0 scan > $run/scan.out 2>/dev/null & s=$!
    i=0; while kill -0 $s 2>/dev/null && [ $i -lt 8 ]; do sleep 1; i=$((i + 1)); done
    kill $s 2>/dev/null
    channel=$(awk '/freq:/ { f = int($2) } /signal:/ { c = (f - 2407) / 5; w = $2 > -60 ? 4 : $2 > -75 ? 2 : 1
        n[c < 4 ? 1 : c < 9 ? 6 : 11] += w } END { b = 1; if (n[6] + 0 < n[b] + 0) b = 6; if (n[11] + 0 < n[b] + 0) b = 11; print b }' $run/scan.out)
    ifconfig wlan1 up; ifconfig wlan0 down
    ifconfig wlan1 10.76.0.1 netmask 255.254.0.0
    cat > $run/hostapd.conf <<C
ctrl_interface=/var/run/hostapd
interface=wlan1
driver=nl80211
ssid=$2
channel=${channel:-6}
hw_mode=g
ieee80211n=1
wmm_enabled=1
auth_algs=1
wpa=2
wpa_key_mgmt=WPA-PSK
rsn_pairwise=CCMP
wpa_passphrase=$key
wpa_group_rekey=0
C
    for try in 1 2 3; do
        $sys/bin/hostapd -B -i wlan1 $run/hostapd.conf && sleep 1 && pgrep hostapd >/dev/null && break
        rm -rf /var/run/hostapd/wlan1; sleep 1
    done
    pgrep hostapd >/dev/null || { say fail "hostapd"; exit 1; }
    ifconfig wlan1 10.76.0.1 netmask 255.254.0.0
    awake
    say ok "channel $channel"
    # The core keeps $run/room up to date: "people max game playing", as 4 hex bytes without spaces. It goes into the network's
    # beacon, so others see it in their room list before they join.
    told=; ctl="$sys/bin/hostapd_cli -p /var/run/hostapd -i wlan1"
    while [ "$(cat $run/wifi.pid)" = $$ ] && pgrep retroarch >/dev/null; do
        now=$(cat $run/room 2>/dev/null)
        [ ${#now} = 8 ] && [ "$now" != "$told" ] && $ctl set vendor_elements dd0758504b$now >/dev/null && $ctl update_beacon >/dev/null && told=$now
        sleep 1
    done ;;
scan) # scan near: Nearby rooms only, off the normal Wi-Fi: the chip (8188fu) refuses to scan while it is busy on a Wi-Fi ("scan abort!!
    # BusyTraffic") or while wpa_supplicant looks for a network that isn't there ("scan deny"), so a Miyoo with saved Wi-Fi found no rooms (0136).
    # scan (home Wi-Fi): also gets on the normal Wi-Fi, to find rooms there
    power || { say fail "no Wi-Fi chip"; exit 1; }
    # Nearby: the normal Wi-Fi only disconnects (wpa_cli), so the chip is free to scan and Home Wi-Fi or Far away is back in a second,
    # not 6-9 seconds after a restart (0138). Linked to other Miyoos: all off
    if linked; then quiet; elif [ "$2" = near ] && pgrep wpa_supplicant >/dev/null; then $cli disconnect >/dev/null; fi
    ifconfig wlan0 up
    [ "$2" = near ] || online || home
    while [ "$(cat $run/wifi.pid)" = $$ ] && pgrep retroarch >/dev/null; do
        # one scan at most 8 seconds: a stuck one is stopped and the next one tries again
        $iw dev wlan0 scan -u > $run/scan.out 2>/dev/null & s=$!
        i=0; while kill -0 $s 2>/dev/null && [ $i -lt 8 ]; do sleep 1; i=$((i + 1)); done
        kill $s 2>/dev/null
        # the room's own 4 bytes (see host) become "people max game playing" behind the name
        awk 'function hex(t) { return (index("0123456789abcdef", substr(t, 1, 1)) - 1) * 16 + index("0123456789abcdef", substr(t, 2, 1)) - 1 }
            function out() { if (name != "") print s, name more; name = more = "" }
            /^BSS/ { out(); age = 0 } /signal:/ { s = int($2) } /last seen:/ { age = $3 } /SSID: XPark-/ { if (age < 8000) name = $2 }
            /OUI 58:50:4b, data:/ { more = " " hex($6) " " hex($7) " " hex($8) " " hex($9) } END { out() }' $run/scan.out | sort -rn > $run/rooms.new
        [ "$(cat $run/wifi.pid)" = $$ ] && mv $run/rooms.new $run/rooms
        sleep 1
    done ;;
join)
    quiet
    ifconfig wlan0 0.0.0.0 up
    printf 'ctrl_interface=/var/run/wpa_supplicant\nnetwork={\n\tssid="%s"\n\tpsk="%s"\n\tkey_mgmt=WPA-PSK\n}\n' "$2" $key > $run/wpa.conf
    set -- $(sed 's/:/ /g' /sys/class/net/wlan0/address) # everyone has their own address, made from the chip's number
    me=10.77.$(printf %d 0x$5).$(printf %d 0x$6)
    $app/wpa_supplicant -B -D nl80211 -iwlan0 -c $run/wpa.conf
    ifconfig wlan0 $me netmask 255.254.0.0
    awake
    # the room's network: a closed room can still be in the list for a while (the chip keeps old scan results), so give up after 12 s
    i=0; until $iw dev wlan0 link 2>/dev/null | grep -q Connected; do i=$((i + 1)); [ $i -gt 12 ] && { say fail "room gone"; exit 1; }; sleep 1; done
    start=$(date +%s)
    until ping -c 1 -W 1 10.76.0.1 >/dev/null 2>&1; do
        [ $(($(date +%s) - start)) -gt 30 ] && { say fail "no answer from the host"; exit 1; }
    done
    awake
    say ok $me ;;
lan)
    power || { say fail "no Wi-Fi chip"; exit 1; }
    linked && quiet
    # after a Nearby search it is only disconnected: reconnect. Never while it is still connecting: that starts it over (0138)
    online || { pgrep wpa_supplicant >/dev/null && [ "$(state)" = DISCONNECTED ] && $cli reconnect >/dev/null; home; } || { say fail "no Wi-Fi set up"; exit 1; }
    # connected but no address yet: udhcpc may be waiting ~20 s before it asks again, so ask now (every 3 s)
    i=0; until online; do i=$((i + 1)); [ $i -gt 45 ] && { say fail "not connected"; exit 1; }
        [ $((i % 3)) = 1 ] && $iw dev wlan0 link 2>/dev/null | grep -q Connected && killall -USR1 udhcpc 2>/dev/null; sleep 1; done
    awake
    # the Wi-Fi's name, for the screens (0138). iw writes other bytes as \xNN: the core turns them into letters
    i=0; until [ -s $run/ssid.new ] || [ $i -gt 5 ]; do $iw dev wlan0 link 2>/dev/null | sed -n 's/^[[:space:]]*SSID: //p' > $run/ssid.new; i=$((i + 1)); [ -s $run/ssid.new ] || sleep 1; done
    mine && mv $run/ssid.new $run/ssid
    say ok ;;
off) # the core says this after every Nearby game, try or search: the normal Wi-Fi starts coming back at once, not only when it's needed
    linked && quiet
    wanted && { home; [ "$(state)" = DISCONNECTED ] && $cli reconnect >/dev/null && sleep 2 && killall -USR1 udhcpc 2>/dev/null; } ;;
restore)
    quiet
    rm -f /tmp/dont_restart_wifi
    if [ "$(/customer/app/jsonval wifi)" = 1 ]; then
        ifconfig wlan0 0.0.0.0 down; sleep 1; ifconfig wlan0 up
        $app/wpa_supplicant -B -D nl80211 -iwlan0 -c /appconfigs/wpa_supplicant.conf
        udhcpc -i wlan0 -s /etc/init.d/udhcpc.script >/dev/null 2>&1 </dev/null &
        $iw dev wlan0 set power_save on
    else
        /customer/app/axp_test wifioff
    fi
    echo "$(date +%T) restored" ;;
esac
exit 0
