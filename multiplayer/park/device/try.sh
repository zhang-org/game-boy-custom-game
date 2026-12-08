#!/bin/sh
# Runs on a Miyoo, started by session.sh: try.sh host|join SECONDS GAME EXTRA near|lan|far. Plays by itself, then goes back to the normal Wi-Fi.
export PARK_AUTO=$1 PARK_BOT=1 PARK_GAME=${3:-0} PARK_MODE=${5:-near} PARK_ARGS="--max-frames=$(($2 * 60))"
[ "$4" = cpu ] && { export PARK_CPUS=1; set -- "$1" "$2" "$3" 0 "$5"; } # the host fills the room with CPUs
case $3 in all*) g=${3#all}; export PARK_ALL=1 PARK_GAME=${g:-0} ;; esac # all: every game in turn, all12: from game 12 on
[ $1 = host ] && export PARK_WHO=2 || export PARK_WHO=7
(sleep $(($2 + 40)); killall retroarch) & guard=$!
rm -f /tmp/park/crowd.log /tmp/park/status /tmp/park/top.log
(sleep $(($2 - 20)); top -b -n 1 | head -12 > /tmp/park/top.log) &
[ $1 = join ] && [ "${4:-0}" != 0 ] && (until grep -qs ok /tmp/park/status; do sleep 1; done; sleep 3; /tmp/crowd 10.76.0.1 $4 $(($2 - 35)) > /tmp/park/crowd.log 2>&1) &
sh /mnt/SDCARD/ChristmasPark/park.sh
kill $guard
export LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:/mnt/SDCARD/.tmp_update/lib:/mnt/SDCARD/.tmp_update/lib/parasyte
unset LD_PRELOAD
touch /tmp/stay_awake
for n in 1 2 3 4 5 6; do
    i=0; while [ $i -lt 25 ]; do ifconfig wlan0 | grep -q 'inet addr:1[79]2' && break 2; sleep 1; i=$((i + 1)); done
    sh /mnt/SDCARD/ChristmasPark/wifi.sh restore
done >>/tmp/park/wifi.log 2>&1
touch /tmp/park/done
