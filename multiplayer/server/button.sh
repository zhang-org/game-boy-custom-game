#!/bin/bash
# The Park server's on/off button (decision 0147). The GitHub button (.github/workflows/park-server.yml) runs it, so
# it works the same for Adam (Mac) and Charly (Windows). Run it yourself only if you have flyctl; from the top of the repo:
#   multiplayer/server/button.sh on|off|status|off-for-the-year
# Needs FLY_API_TOKEN, FLY_APP (the app's name), FAMILY_KEY and PARK_URL in the environment.
# The repo is public and so are the GitHub logs: never print the app's name, its IP address or PARK_URL.
set -u -o pipefail
cd "$(dirname "$0")/../.." || exit 1
action=${1:-status}
for name in FLY_API_TOKEN FLY_APP FAMILY_KEY PARK_URL; do
    [ -n "${!name:-}" ] || { echo "::error::$name is missing. See docs/park-server-setup.md."; exit 1; }
done
fly() { flyctl "$@" --app "$FLY_APP"; }
ask() { curl -s -m 10 -X POST -H "X-Park-Key: $FAMILY_KEY" "$PARK_URL/server/$1"; } # the room code service
app_there() { flyctl apps list --json 2>/dev/null | jq -e --arg a "$FLY_APP" 'any(.[]; (.Name // .name) == $a)' >/dev/null; }
ips() { fly ips list --json | jq -r ".[] | select($1) | (.Address // .address)"; }
hide() { [ -z "${GITHUB_ACTIONS:-}" ] || ips true | while read -r ip; do echo "::add-mask::$ip"; done; } # GitHub prints *** instead
v4s() { ips '(.Type // .type) == "v4"'; } # the app's own IPv4 address (not "shared_v4": UDP doesn't work on a shared one)
port=${PARK_PORT:-55446} # fly.toml's
# Does the server really answer over UDP at this address? It sends a ticket that can't be good: a working server answers
# WELCOME "bad ticket" (16 bytes) and touches no room. Nothing secret is sent. The only test of Fly.io's real UDP path.
answers() {
    python3 -I - "$1" "$port" <<'EOF'
import socket, struct, sys
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(1)
for _ in range(5):
    try:
        s.sendto(struct.pack("<IBBbBI80s", 0x54504358, 1, 0, 0, 0, 0, b"probe"), (sys.argv[1], int(sys.argv[2])))
        d = s.recv(64)
        if len(d) == 16 and d[:4] == b"XCPW": sys.exit(0)
    except OSError: pass
sys.exit(1)
EOF
}
# The IPv4 address that APP.fly.dev has in DNS: the room code service looks the same name up (PARK_SERVER) and trusts it
name_ip() {
    [ -z "${PARK_TEST_NAME_IP:-}" ] || { echo "$PARK_TEST_NAME_IP"; return; } # only test.sh, which never goes online
    python3 -I -c 'import socket, sys; print(socket.gethostbyname(sys.argv[1]))' "$FLY_APP.fly.dev" 2>/dev/null
}
name_ok() { local n; n=$(name_ip) && [ -n "$n" ] && v4s | grep -qxF "$n"; }
up() { local ip; for ip in $(v4s); do answers "$ip" && return 0; done; return 1; }
summary() { echo "$1"; [ -z "${GITHUB_STEP_SUMMARY:-}" ] || echo "- $1" >> "$GITHUB_STEP_SUMMARY"; }

status() {
    local machines="no app yet" v4=no said udp=- name=-
    if app_there; then
        machines=$(fly machines list --json | jq -r '[.[] | .state] | if length == 0 then "none" else group_by(.) | map("\(length) \(.[0])") | join(", ") end')
        if [ -n "$(v4s)" ]; then
            v4=yes; udp=no; name=no
            up && udp=yes
            name_ok && name=yes
        fi
    fi
    # shellcheck disable=SC2046 # two words: on/off and the rooms
    set -- $(ask status | tr '\n' ' ')
    case "${1:-}" in on) said="ON, rooms open: ${2:-0}" ;; off) said="OFF" ;; *) said="couldn't ask the room code service" ;; esac
    [ -z "${GITHUB_STEP_SUMMARY:-}" ] || echo "## Park server" >> "$GITHUB_STEP_SUMMARY"
    summary "Machines in Chicago: $machines"
    summary "Own IPv4 address (about \$2 a month): $v4"
    summary "The app's .fly.dev name points to that address: $name"
    summary "The server answers there (UDP, the real test): $udp"
    summary "What the Miyoos see: $said"
}

off() {
    if app_there; then fly scale count 0 --yes >/dev/null || { echo "::error::Fly.io didn't stop it. Try again, or see docs/park-server-setup.md."; return 1; }; fi
    ask off >/dev/null || echo "::warning::Couldn't tell the room code service; the tab says off within 3 minutes anyway"
    echo "The Park server is OFF. No machine runs."
}

on() {
    if ! app_there; then
        echo "Making the Fly.io app (first time only)"
        flyctl apps create "$FLY_APP" --org "${FLY_ORG:-personal}" >/dev/null || { echo "::error::Couldn't make the app. Is the name taken? Pick another FLY_APP_NAME."; return 1; }
    fi
    hide
    if [ -z "$(v4s)" ]; then
        echo "Getting a dedicated IPv4 address (UDP needs one; about \$2 a month)"
        fly ips allocate-v4 --yes >/dev/null || { echo "::error::Couldn't get an IPv4 address. Is a card added on Fly.io?"; return 1; }
        hide
    fi
    printf 'FAMILY_KEY=%s\nPARK_URL=%s\n' "$FAMILY_KEY" "$PARK_URL" | fly secrets import --stage >/dev/null || return 1
    echo "Building and starting the server in Chicago (a few minutes)"
    local log; log=$(mktemp)
    fly deploy . --config multiplayer/server/fly.toml --dockerfile multiplayer/server/Dockerfile \
        --local-only --ha=false --strategy immediate --wait-timeout 5m > "$log" 2>&1
    local ok=$?
    grep -viE 'https?://|hostname|[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+' "$log" | tail -40; rm -f "$log"
    [ $ok = 0 ] || { echo "::error::The deploy failed (see above)."; return 1; }
    fly scale count 1 --region ord --yes >/dev/null || return 1
    local t=0
    until up; do
        t=$((t + 1)); [ $t -lt 20 ] || { echo "::error::It started, but doesn't answer over UDP at its own IPv4 address. See docs/park-server-setup.md, 'If something goes wrong'."; return 1; }
        sleep 3
    done
    name_ok || echo "::warning::The app's .fly.dev name doesn't point to its own IPv4 address. Put the address itself in PARK_SERVER: docs/park-server-setup.md, step 6."
    for _ in $(seq 1 24); do
        if [ "$(ask status | head -1)" = on ]; then echo "The Park server is ON. The Miyoos' Park server tab works now."; return 0; fi
        sleep 5
    done
    echo "::error::It started, but didn't tell the room code service it's on. See docs/park-server-setup.md, 'If something goes wrong'."
    return 1
}

give_back() {
    off || return 1
    if app_there; then v4s | while read -r ip; do fly ips release "$ip" >/dev/null; done; fi
    echo "The address is given back: the Fly.io app costs nothing now. Next year, 'on' gets a new one by itself."
}

app_there && hide
case $action in
on) on; r=$? ;;
off) off; r=$? ;;
off-for-the-year) give_back; r=$? ;;
status) r=0 ;;
*) echo "on, off, status or off-for-the-year"; exit 2 ;;
esac
status
exit $r
