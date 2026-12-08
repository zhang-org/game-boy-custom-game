#!/bin/sh
# Talks to the room code service (multiplayer/relay) for far away games. The core starts it in the background. Also works on a Mac.
#   far.sh host                      -> $run/far: code, secret, relay user name, relay password
#   far.sh open CODE SECRET RELAY    opens the room; then $run/who is kept up to date: the addresses of people who are joining
#   far.sh join CODE ADDRESS         -> $run/far: the host's relay address
# $run/farstatus gets "ok" or "fail". far.cfg has the service's address and the family key; it isn't in git.
run=${PARK_RUN:-/tmp/park}; dir=$(cd "$(dirname "$0")" && pwd); sys=/mnt/SDCARD/.tmp_update
unset LD_PRELOAD
. $dir/far.cfg || { echo fail > $run/farstatus; exit 1; }
if [ -d $sys ]; then
    export LD_LIBRARY_PATH=/lib:/config/lib:/mnt/SDCARD/miyoo/lib:$sys/lib:$sys/lib/parasyte
    curl="$sys/bin/curl --cacert $dir/ca.pem"
    # A Miyoo has no real clock, and with the wrong date it can't check the service's certificate: take the date from the internet
    now=$($curl -4 -sI -m 8 http://www.cloudflare.com/ | tr -d '\r' | awk '/^[Dd]ate:/ { m = (index("JanFebMarAprMayJunJulAugSepOctNovDec", $4) + 2) / 3; split($6, t, ":"); printf "%04d%02d%02d%s%s", $5, m, $3, t[1], t[2] }')
    [ ${#now} = 12 ] && [ "$(date -u +%Y%m%d)" != "${now%????}" ] && date -u -s "$now" >/dev/null
else curl=curl; fi
ask() { what=$1; shift; $curl -4 -s -f -m 12 -X POST -H "X-Park-Key: $FAMILY_KEY" "$@" "$PARK_URL/$what"; }
echo $$ > $run/far.pid
rm -f $run/farstatus $run/who
case $1 in
host) ask host > $run/far.new && mv $run/far.new $run/far && echo ok > $run/farstatus || echo fail > $run/farstatus ;;
join) ask join -d "code=$2&ip=$3" > $run/far.new && mv $run/far.new $run/far && echo ok > $run/farstatus || echo fail > $run/farstatus ;;
open)
    ask open -d "code=$2&secret=$3&relay=$4" >/dev/null && echo ok > $run/farstatus || { echo fail > $run/farstatus; exit 1; }
    while [ "$(cat $run/far.pid 2>/dev/null)" = $$ ] && kill -0 ${5:-$PPID} 2>/dev/null; do
        ask who -d "code=$2&secret=$3" > $run/who.new && mv $run/who.new $run/who
        sleep 3
    done ;;
esac
