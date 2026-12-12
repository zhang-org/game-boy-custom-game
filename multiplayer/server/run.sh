#!/bin/sh
# Starts the Park server, and tells the room code service every minute that it's on (decision 0147), so the Miyoos'
# Park server tab knows. Needs FAMILY_KEY; PARK_URL (the service's address) for the minute messages. Both are Fly.io secrets.
export PARK_STATUS_FILE=/tmp/park-server.status
park-server & pid=$!
tell() { [ -z "$PARK_URL" ] || curl -s -f -m 4 -X POST -H "X-Park-Key: $FAMILY_KEY" --data "$2" "$PARK_URL/server/$1" >/dev/null || echo "couldn't reach the room code service ($1)"; }
trap 'tell off; kill $pid 2>/dev/null; wait $pid; exit 0' TERM INT
[ -n "$PARK_URL" ] || echo "PARK_URL isn't set: the Miyoos will think the server is off"
sleep 2
while kill -0 $pid 2>/dev/null; do
    tell alive "$(tr ' ' '&' < $PARK_STATUS_FILE 2>/dev/null)"
    sleep 60 & wait $!
done
tell off
wait $pid
