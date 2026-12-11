#!/bin/sh
# scenario.sh NAME SECONDS "KEYS FOR MIYOO 1" "KEYS FOR MIYOO 2": opens Christmas Park on both Miyoos with those key scripts (see drive.sh),
# waits, closes both (each closes itself after SECONDS, since a Nearby room takes it off the normal Wi-Fi), then measures how long each takes to be back on its normal Wi-Fi, and pulls the pictures and logs to
# build/drive/NAME-1 and NAME-2. A key script of "-" leaves that Miyoo alone. Needs MIYOO1 and MIYOO2.
d=$(cd "$(dirname "$0")" && pwd); name=$1; secs=$2; k1=$3; k2=$4
for i in 1 2; do eval "k=\$k$i"; [ "$k" = - ] || QUIT=$secs "$d/drive.sh" $i launch "$k" & done; wait
sleep "$secs"
for i in 1 2; do eval "k=\$k$i"; [ "$k" = - ] || T=10 "$d/drive.sh" $i quit >/dev/null 2>&1 & done; wait
start=$(date +%s)
for i in 1 2; do eval "k=\$k$i"; eval "ip=\$MIYOO$i"; [ "$k" = - ] && continue
    ( n=0; until ping -c1 -t1 "$ip" >/dev/null 2>&1 && T=8 "$d/m" $i 'pgrep MainUI >/dev/null' 2>/dev/null; do n=$((n + 1)); [ $n -gt 60 ] && { echo "Miyoo $i: NOT back after 60+ s"; exit; }; done
      echo "Miyoo $i: back on Wi-Fi and Onion's menu $(( $(date +%s) - start )) s after closing, $(T=8 "$d/m" $i 'echo wifi=$(/customer/app/jsonval wifi) $(/mnt/SDCARD/.tmp_update/bin/iw dev wlan0 link | grep SSID)')"
      "$d/drive.sh" $i pull "$name" >/dev/null ) &
done; wait
for i in 1 2; do f=$d/../build/drive/$name-$i; [ -f "$f/wifi.log" ] || continue
    echo "--- Miyoo $i wifi.log"; grep -v -E 'entropy|random:|RFKILL|interface state|AP-ENABLED|Successfully|rfkill' "$f/wifi.log" | tail -25
done
