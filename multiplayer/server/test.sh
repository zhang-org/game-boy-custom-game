#!/bin/sh
# Tests the Park server, its part of the room code service and the on/off button, all on this computer: nothing online,
# never the real keys, never Fly.io or Cloudflare. Needs node, python3 and a C compiler (Mac: Xcode's).
#   ./test.sh          the service (node), its tickets checked by the server's C code, the server with a pretend Miyoo,
#                      three whole Miyoos without a screen (the core) opening, joining and playing a room on it (end to end, about 40 s),
#                      the button with a pretend flyctl (it must never print the address)
#   ./test.sh docker   also builds the real Linux server (the Dockerfile Fly.io uses) and tests it in Docker
# Windows: test.ps1 does the Docker part.
cd "$(dirname "$0")" || exit 1
KEY=test-family-key-0123456789 # only for tests
PORT=55990
fail() { echo "FAILED: $1"; exit 1; }

echo "== the room code service (../relay/test.mjs)"
node ../relay/test.mjs || fail "the service"

echo "== the server, built here"
make -s all || fail "build"
ticket=$(node ../relay/test.mjs --print-ticket $KEY) || fail "a ticket from the service"
build/ticket-check $KEY "$ticket" >/dev/null || fail "the server doesn't accept the service's ticket"
build/ticket-check other-key-0123456789 "$ticket" >/dev/null && fail "a ticket with another key was accepted"
echo "ok   the server accepts the service's tickets, and only with the right key"

FAMILY_KEY=$KEY PARK_SERVER_PORT=$PORT build/park-server > build/server.log 2>&1 & pid=$!
sleep 0.5
python3 test_client.py 127.0.0.1 $PORT $KEY "$ticket"; r=$?
kill $pid; wait $pid 2>/dev/null
[ $r = 0 ] || { cat build/server.log; fail "the pretend Miyoo"; }
grep -q "arrivals, [0-9]* copies of the whole game sent, games that differed: 0" build/server.log || { cat build/server.log; fail "the log says how a room went when it closes"; }
grep -qE '127\.0\.0\.1|0\.0\.0\.0' build/server.log && { cat build/server.log; fail "an address in the log"; }
echo "ok   the log: how each room went when it closes (copies of the whole game, games that differed), never an address"

# End to end (0147): three whole Miyoos without a screen (build/park-e2e: the real core.c, link.c, net.c, room.c and far.sh, with core.c's test bot)
# and the room code service (../relay/test.mjs --serve, the real worker.js). One opens a Park server room (far.sh server-host, its ticket, the WELCOME),
# two join it with the code (server-join), the first one in turns to the game cabinet, fills the room with CPUs and starts Ice Hockey; everyone plays.
# All three must see the same game, frame by frame. $1 the server's port, $2 what
d=$PWD/build/e2e
miyoo() { PARK_RUN=$d/$1 PARK_SAVE=$d/$1/who.txt PARK_WHO=$1 PARK_FAR=$d/far.sh PARK_MODE=s PARK_BOT=1 PARK_CPUS=1 PARK_AUTO=$2 E2E_CODE=$3 build/park-e2e $4 $d/seat$1.txt "Ice Hockey" > $d/seat$1.out; }
service() { # $1 the Park server's address, or "" for off
    mkdir -p $d/1 $d/2 $d/3; rm -f $d/code $d/seat*.txt $d/seat*.out $d/*/code $d/*/far* $d/*/who.txt*
    cp ../park/far.sh $d/far.sh; printf 'PARK_URL=http://127.0.0.1:%s\nFAMILY_KEY=%s\n' $((PORT + 5)) $KEY > $d/far.cfg
    node ../relay/test.mjs --serve $KEY $((PORT + 5)) "$1" & svc=$!
    sleep 0.5
}
e2e() {
    service 127.0.0.1:$1
    miyoo 1 host $d/code 36 & e1=$!
    miyoo 2 join "" 34 & e2=$!
    miyoo 3 join "" 33 & e3=$!
    for i in 1 2 3 4 5 6 7 8 9 10; do [ -s $d/code ] && break; sleep 0.5; done
    [ -s $d/code ] && cp $d/code $d/2/code && cp $d/code $d/3/code
    wait $e1 $e2 $e3; kill $svc; wait $svc 2>/dev/null
    for k in 1 2 3; do
        tail -1 $d/seat$k.out | awk '$1 == "seat" && $4 == 2 && $8 >= 600 && $10 > 0 && $12 == 0 && $20 == 1 { ok = 1 } END { exit !ok }' || { cat $d/seat*.out; fail "$2: Miyoo $k didn't play a game with CPUs in a Park server room, or its game differed (status 2: in the room)"; }
    done
    [ "$(cat $d/seat*.out | awk '$1 == "seat" { print $2 }' | sort | tr -d '\n')" = 012 ] || { cat $d/seat*.out; fail "$2: the three didn't get seats 0, 1 and 2"; }
    same=$(awk 'FNR == 1 { f++ } { h[f, $1] = $2; n[$1]++ } END { s = d = 0; for (k in n) if (n[k] == f) { ok = 1; for (i = 2; i <= f; i++) ok = ok && h[i, k] == h[1, k]; if (ok) s++; else d++ } print d ? -d : s }' $d/seat1.txt $d/seat2.txt $d/seat3.txt)
    [ "$same" -ge 600 ] || fail "$2: the three Miyoos' games differ, or too few frames to compare ($same)"
    echo "ok   $2: three Miyoos (the whole core, far.sh, the service) open and join a Park server room by code, CPUs fill it, Ice Hockey: $same frames the same on all three"
}
FAMILY_KEY=$KEY PARK_SERVER_PORT=$((PORT + 4)) build/park-server > build/e2e-server.log 2>&1 & pid=$!
sleep 0.5
e2e $((PORT + 4)) "end to end"
kill $pid; wait $pid 2>/dev/null
grep -q "3 arrivals, 3 copies of the whole game sent, games that differed: 0" build/e2e-server.log || { cat build/e2e-server.log; fail "end to end: the server's log (3 people, one copy each, nothing differed)"; }
grep -qE '127\.0\.0\.1|0\.0\.0\.0' build/e2e-server.log && { cat build/e2e-server.log; fail "end to end: an address in the log"; }
echo "ok   end to end: the server's log says 3 arrivals, 3 copies of the whole game, nothing differed, no address"
service ""
miyoo 1 host "" 6; grep -q "^message: The server is off" $d/seat1.out || { kill $svc; cat $d/seat1.out; fail "the server is off: opening a room doesn't say so"; }
kill $svc; wait $svc 2>/dev/null
echo "ok   the server is off: opening a Park server room says \"The server is off. It runs over the holidays. Try Direct.\""
service 127.0.0.1:$((PORT + 4))
echo 0000 > $d/2/code; miyoo 2 join "" 6; grep -q "^message: No room has that code" $d/seat2.out || { kill $svc; cat $d/seat2.out; fail "a code without a room: joining doesn't say so"; }
kill $svc; wait $svc 2>/dev/null
echo "ok   a code without a Park server room: \"No room has that code\""

echo "== the button, with a pretend flyctl"
fake=$(mktemp -d)
cat > "$fake/flyctl" <<'EOF'
#!/bin/sh
# a pretend flyctl: remembers the app, the address and how many machines run, in its own folder
d=$(dirname "$0"); echo "$*" >> "$d/calls"
case "$1 $2" in
"apps list") [ -f "$d/app" ] && echo "[{\"Name\":\"$FLY_APP\"}]" || echo "[]" ;;
"apps create") touch "$d/app" ;;
"ips list") [ -f "$d/v4" ] && echo '[{"Address":"127.0.0.1","Type":"v4"},{"Address":"203.0.113.8","Type":"shared_v4"},{"Address":"2001:db8::1","Type":"v6"}]' || echo '[{"Address":"2001:db8::1","Type":"v6"}]' ;;
"ips allocate-v4") touch "$d/v4"; echo "VERSION IP 203.0.113.7" ;;
"ips release") rm -f "$d/v4"; echo "Released 203.0.113.7" ;;
"secrets import") sed 's/=.*//' | tr '\n' ' ' > "$d/secrets" ;;
"deploy .") echo "Visit your app at https://$FLY_APP.fly.dev/"; echo "203.0.113.7 deployed"; echo "Machine started" ;;
"scale count") echo "$3" > "$d/count" # a machine is the real server, built here, on this computer
    if [ "$3" = 1 ]; then [ -f "$d/pid" ] || { PARK_SERVER_PORT=$PARK_PORT "$PARK_TEST_SERVER" >/dev/null 2>&1 & echo $! > "$d/pid"; sleep 0.3; }
    elif [ -f "$d/pid" ]; then kill "$(cat "$d/pid")"; rm -f "$d/pid"; fi ;;
"machines list") n=$(cat "$d/count" 2>/dev/null || echo 0); [ "$n" = 1 ] && echo '[{"state":"started"}]' || echo '[]' ;;
esac
EOF
chmod +x "$fake/flyctl"
cat > "$fake/service.py" <<'EOF'
import http.server, os, sys
d = sys.argv[1]
class H(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        if self.headers.get("X-Park-Key") != os.environ["FAMILY_KEY"]: self.send_response(403); self.end_headers(); return
        on = open(f"{d}/count").read().strip() == "1" if os.path.exists(f"{d}/count") else False
        if self.path == "/server/off": open(f"{d}/told_off", "w").close()
        body = (b"on\n0\n" if on else b"off\n") if self.path == "/server/status" else b"ok\n"
        self.send_response(200); self.end_headers(); self.wfile.write(body)
    def log_message(self, *a): pass
http.server.HTTPServer(("127.0.0.1", int(sys.argv[2])), H).serve_forever()
EOF
FAMILY_KEY=$KEY python3 "$fake/service.py" "$fake" $((PORT + 1)) & web=$!
sleep 0.5
button() { PATH="$fake:$PATH" PARK_PORT=$((PORT + 3)) PARK_TEST_SERVER=$PWD/build/park-server PARK_TEST_NAME_IP=${name_ip:-127.0.0.1} FLY_API_TOKEN=pretend FLY_APP=secret-app-name FAMILY_KEY=$KEY PARK_URL=http://127.0.0.1:$((PORT + 1)) ./button.sh "$1" > "$fake/out" 2>&1; }
stop_fakes() { kill $web; [ ! -f "$fake/pid" ] || kill "$(cat "$fake/pid")"; }
check() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; cat "$fake/out"; stop_fakes; exit 1; fi; }
leaks() { ! grep -qE '203\.0\.113\.[78]|2001:db8|secret-app-name|127\.0\.0\.1' "$fake/out"; }
button status; check "status before anything: no app, off" 'grep -q "no app yet" "$fake/out" && grep -q "see: OFF" "$fake/out" && leaks'
button on; check "on: makes the app, gets an IPv4, keys, deploys, starts one machine in ord" \
    'grep -q "^apps create secret-app-name" "$fake/calls" && [ -f "$fake/v4" ] && [ "$(cat "$fake/secrets")" = "FAMILY_KEY PARK_URL " ] && grep -q "^deploy . --config multiplayer/server/fly.toml" "$fake/calls" && grep -q "^scale count 1 --region ord" "$fake/calls" && grep -q "is ON" "$fake/out"'
check "on: never prints the address, the app's name or PARK_URL" leaks
check "on: the server really answers over UDP at its own IPv4, and the name points there" \
    'grep -q "answers there (UDP, the real test): yes" "$fake/out" && grep -q "points to that address: yes" "$fake/out" && ! grep -q "::warning::" "$fake/out"'
name_ip=203.0.113.8 button status; check "status: a name that points to the shared address is a no" 'grep -q "points to that address: no" "$fake/out" && leaks'
kill "$(cat "$fake/pid")"; sleep 0.2
button status; check "status: a machine that doesn't answer is a no" 'grep -q "answers there (UDP, the real test): no" "$fake/out"'
rm -f "$fake/pid"
button off; check "off: no machines, the service is told" '[ "$(cat "$fake/count")" = 0 ] && [ -f "$fake/told_off" ] && [ -f "$fake/v4" ] && grep -q "see: OFF" "$fake/out" && leaks'
button on; check "on again: no second app or address" '[ "$(grep -c "^apps create" "$fake/calls")" = 1 ] && [ "$(grep -c "^ips allocate-v4" "$fake/calls")" = 1 ] && leaks'
button off-for-the-year; check "off for the year: off, and the address given back" '[ ! -f "$fake/v4" ] && [ "$(cat "$fake/count")" = 0 ] && leaks'
button nonsense; check "a wrong word does nothing" '! grep -q "scale" "$fake/out"'
stop_fakes; wait $web 2>/dev/null; rm -rf "${fake:?}"

if [ "${1:-}" = docker ]; then
    echo "== the real Linux server, in Docker"
    (cd ../.. && docker build -q -f multiplayer/server/Dockerfile -t park-server-test .) >/dev/null || fail "docker build"
    docker run -d --rm --name park-server-test -p $((PORT + 2)):55446/udp -e FAMILY_KEY=$KEY park-server-test >/dev/null || fail "docker run"
    sleep 2
    python3 test_client.py 127.0.0.1 $((PORT + 2)) $KEY "$(node ../relay/test.mjs --print-ticket $KEY)"; r=$?
    [ $r = 0 ] && { (e2e $((PORT + 2)) "end to end with the Linux server (Miyoos built here: both must compute the same game)"); r=$?; }
    docker logs park-server-test 2>&1 | tail -5
    docker stop -t 5 park-server-test >/dev/null
    [ $r = 0 ] || fail "the server in Docker"
fi
echo "== all good"
