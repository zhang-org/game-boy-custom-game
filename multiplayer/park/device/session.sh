#!/bin/sh
# session.sh SECONDS GAME EXTRA near|lan|far: Miyoo 1 hosts game number GAME (0 is the first), Miyoo 2 joins, plus EXTRA simulated people on Miyoo 2, or "cpu": a room full of CPUs
# (needs build/crowd). Shows the logs. Don't start it while someone is using the Miyoos.
cd "$(dirname "$0")"
for i in 1 2; do ./m $i 'cat > /tmp/try.sh' < try.sh; done
case ${3:-0} in 0|cpu) ;; *) T=60 ./m 2 'cat > /tmp/crowd; chmod +x /tmp/crowd' < ../build/crowd ;; esac
go() { ./m $1 "rm -f /tmp/park/done /tmp/park/stats /tmp/park/far /tmp/park/code; pgrep MainUI >/dev/null || { echo no MainUI; exit 1; }; printf '#!/bin/sh\nsh /tmp/try.sh $2 $3 $4 $5 $6\n' > /tmp/cmd_to_run.sh; chmod +x /tmp/cmd_to_run.sh; killall MainUI; echo started $2"; }
go 1 host $1 ${2:-0} ${3:-0} ${4:-near}; go 2 join $1 ${2:-0} ${3:-0} ${4:-near}
if [ "$4" = far ]; then # hands the room's code to the joiner
    for n in 1 2 3 4 5 6 7 8 9 10 11 12; do sleep 2; c=$(./m 1 'head -1 /tmp/park/far' 2>/dev/null); [ ${#c} = 4 ] && break; done
    echo "code ${#c} letters"; ./m 2 "echo $c > /tmp/park/code"
fi
sleep $(($1 + 20))
for i in 1 2; do
    n=0; until T=10 ./m $i 'test -f /tmp/park/done' 2>/dev/null; do n=$((n + 1)); [ $n -gt 15 ] && break; sleep 4; done
    echo "=== Miyoo $i"; ./m $i "grep -E 'ok|fail|restored' /tmp/park/wifi.log; tail -${L:-8} /tmp/park/stats; grep -E 'CPU|retroarch|crowd' /tmp/park/top.log; cat /tmp/park/crowd.log 2>/dev/null; cat /tmp/percBat; echo %"
done
