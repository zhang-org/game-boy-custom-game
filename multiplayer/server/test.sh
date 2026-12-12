#!/bin/sh
# Tests the Park server, its part of the room code service and the on/off button, all on this computer: nothing online,
# never the real keys, never Fly.io or Cloudflare. Needs node, python3 and a C compiler (Mac: Xcode's).
#   ./test.sh          the service (node), its tickets checked by the server's C code, the server with a pretend Miyoo,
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
    docker logs park-server-test 2>&1 | tail -5
    docker stop -t 5 park-server-test >/dev/null
    [ $r = 0 ] || fail "the server in Docker"
fi
echo "== all good"
