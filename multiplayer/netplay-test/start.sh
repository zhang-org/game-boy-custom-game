#!/bin/sh
# Runs on a Miyoo: start.sh host|join FRAMES. Leaves the current Onion screen and lets Onion run session.sh.
rm -f /tmp/session.done /tmp/session.out /tmp/play.log /tmp/direct-off.log
if pgrep -f 'bin/retroarch|/retroarch ' >/dev/null; then echo "a game is running, not starting"; exit 1; fi
killall tweaks 2>/dev/null
i=0; while ! pgrep MainUI >/dev/null; do sleep 1; i=$((i + 1)); [ $i -gt 15 ] && { echo "no main menu"; exit 1; }; done
sleep 3
printf '#!/bin/sh\nsh /tmp/session.sh %s %s >/tmp/session.out 2>&1\n' "$1" "$2" > /tmp/cmd_to_run.sh; chmod +x /tmp/cmd_to_run.sh
killall MainUI
