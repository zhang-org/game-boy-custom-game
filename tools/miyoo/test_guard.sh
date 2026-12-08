#!/bin/sh
# Tests christmas_park_guard.sh on a made-up card, in a new temporary folder. Needs no Miyoo.
#   SH=dash dash tools/miyoo/test_guard.sh      or, in a busybox container:  sh tools/miyoo/test_guard.sh
# SH is the shell the guard runs with. CORE=gpSP tests that core (128 KB saves) instead of mGBA (32 KB). REAL_SAVE=file.sav also reads a real save.
HERE=$(cd "$(dirname "$0")" && pwd)
GUARD="${GUARD:-$HERE/christmas_park_guard.sh}"
SH="${SH:-sh}"
CORE="${CORE:-mGBA}"
if [ "$CORE" = mGBA ]; then SIZE=32768; OTHER=gpSP; else SIZE=131072; OTHER=mGBA; fi
W=$(mktemp -d) || exit 1
[ -d "$W" ] || exit 1
REALPATH="$PATH"
fails=0; count=0; loop_pid=""
trap 'stop_loop; rm -rf "${W:?}"' EXIT

ok() { count=$((count + 1)); if eval "$2"; then echo "ok    $1"; else fails=$((fails + 1)); echo "FAIL  $1   [$2]"; fi; }

# mk FILE SIZE "f1 f2 f3": a save; f = sequence number, - (0xFF), x (junk), 7:n a version 7 save, 9:n a version 9 one
mk() {
    echo "$2 $3" | LC_ALL=C awk '
        function add(v) { o[n++] = v; sum = sum * 33 + v; sum -= int(sum / 4294967296) * 4294967296 }
        function word(v,    i) { for (i = 0; i < 4; i++) { o[n++] = v % 256; v = int(v / 256) } }
        function copy(p, ver, seq, len,    i, s) {
            n = p; sum = 19088743
            split("83 78 79 87 66 82 89", t, " ")
            for (i = 1; i <= 7; i++) add(t[i] + 0)
            add(48 + ver); s = seq
            for (i = 0; i < 4; i++) { add(s % 256); s = int(s / 256) }
            for (i = 12; i < len - 4; i++) add((i * 7 + seq) % 251)
            word(sum)
        }
        function file(p, f,    i, ver, len) {
            if (f == "-") return
            if (f == "x") { for (i = 0; i < 2048; i++) o[p + i] = (i * 13 + 5) % 256; return }
            ver = 8; len = 1012
            if (f ~ /:/) { ver = substr(f, 1, 1); f = substr(f, 3); len = ver == 7 ? 852 : 1020 }
            copy(p + (f % 2) * 1024, ver, f, len)
            if (f > 1) copy(p + ((f - 1) % 2) * 1024, ver, f - 1, len)
        }
        {
            for (i = 0; i < 12288; i++) o[i] = 255
            file(0, $2); file(4096, $3); file(6144, $4)
            for (i = 0; i < 3; i++) for (j = 0; j < 1024; j++) if ($(2 + i) != "-") o[8192 + i * 1024 + j] = ($(2 + i) + j) % 200
            for (i = 0; i < 12288; i++) printf "\\%03o", o[i]
        }' > "$W/oct"
    printf "$(cat "$W/oct")" > "$1"
    dd if=/dev/zero bs=1024 count=$(($2 / 1024 - 12)) 2> /dev/null | LC_ALL=C tr '\0' '\377' >> "$1"
}

card() {            # a fresh made-up card
    stop_loop
    rm -rf "${W:?}/sd" "${W:?}/tmp" "${W:?}/bin" "${W:?}/axp" "${W:?}/gpio"
    mkdir -p "$W/sd/Saves/CurrentProfile/saves/$CORE" "$W/tmp" "$W/bin" "$W/axp" "$W/gpio/gpio48"
    printf '#!/bin/sh\n[ -f "%s/playing" ]\n' "$W/tmp" > "$W/bin/pgrep"
    printf '#!/bin/sh\necho "$1" >> "%s/udp"\n[ ! -f "%s/noudp" ]\n' "$W/tmp" "$W/tmp" > "$W/bin/sendUDP"
    printf '#!/bin/sh\necho "{\\"battery\\":9, \\"voltage\\":1, \\"charging\\":$(cat "%s/charge" 2>/dev/null || echo 0)}"\n' "$W/tmp" > "$W/axp/axp_test"
    chmod +x "$W/bin/"* "$W/axp/axp_test"
}
G="$W/sd/Saves/CurrentProfile/saves/$CORE/christmas_park.srm"
B="$W/sd/Saves/CurrentProfile/christmas_park_backup/$CORE"
run() { GUARD_SD="$W/sd" GUARD_TMP="$W/tmp" GUARD_AXP="$W/axp" GUARD_GPIO="$W/gpio" GUARD_TICK=0.1 PATH="$W/bin:$REALPATH" "$SH" "$@"; }
look() { run "$GUARD" look "$1"; }
# one function of the guard, without its last part (the part that runs)
call() { sed '/^\[ -d "\$SAVES" \]/,$d' "$GUARD" > "$W/lib"; echo "tools_ok; $1" >> "$W/lib"; run "$W/lib"; }
boot() { call 'for core in gpSP mGBA; do repair $core; done'; }
bk() { call "backup $CORE"; }
start_loop() { run "$GUARD" loop > "$W/tmp/out" 2>&1 & sleep 0.5; loop_pid=$(cat "$W/tmp/christmas_park_guard.lock/pid"); }
stop_loop() { if [ -n "$loop_pid" ]; then kill "$loop_pid" 2> /dev/null; sleep 0.3; fi; loop_pid=""; }
eq() { cmp -s "$1" "$2"; }

echo "--- reading a save"
card
mk "$W/a" $SIZE "900 - -";      ok "file 1, $SIZE bytes"          '[ "$(look $W/a)" = "900 - -" ]'
mk "$W/b" 32768 "900 7 31";      ok "three files"             '[ "$(look $W/b)" = "900 7 31" ]'
mk "$W/v7" 32768 "7:41 x x";     ok "v0.6.1 save with ghosts" '[ "$(look $W/v7)" = "41 ? ?" ]'
mk "$W/v9" 32768 "9:50 - -";     ok "a longer version 9"      '[ "$(look $W/v9)" = "50 - -" ]'
mk "$W/junk" 32768 "x x x";      ok "junk"                    '[ "$(look $W/junk)" = "? ? ?" ]'
head -c 20000 "$W/a" > "$W/short"; ok "short"                 '[ "$(look $W/short)" = bad ]'
: > "$W/empty";                  ok "empty"                   '[ "$(look $W/empty)" = bad ]'
{ head -c 1500 "$W/a"; printf X; tail -c +1502 "$W/a"; } > "$W/one"
ok "one copy spoiled: the other counts" 'case "$(look $W/one)" in "900 - -"|"899 - -") true ;; *) false ;; esac'
{ head -c 500 "$W/one"; printf X; tail -c +502 "$W/one"; } > "$W/two"
ok "both copies spoiled" '[ "$(look $W/two)" = "? - -" ]'
{ printf '#RZIPv'; tail -c +7 "$W/a"; } > "$W/rzip"; ok "compressed: hands off" '[ "$(look $W/rzip)" = "+ + +" ]'
{ head -c 7 "$W/two"; printf 9; tail -c +9 "$W/two"; } > "$W/new9"; ok "unknown newer version: hands off" '[ "$(look $W/new9)" = "+ - -" ]'
if [ -n "$REAL_SAVE" ]; then echo "real save: $(look "$REAL_SAVE")"; fi

echo "--- repair at boot"
for bad in empty short junk two missing ff; do
    card; mkdir -p "$B"; cp "$W/a" "$B/new.srm"
    case $bad in missing) : ;; ff) dd if=/dev/zero bs=1024 count=32 2> /dev/null | LC_ALL=C tr '\0' '\377' > "$G" ;; *) cp "$W/$bad" "$G" ;; esac
    boot; ok "$bad: backup put back" 'eq "$G" "$W/a"'
    ok "$bad: nothing left over" '[ ! -f "${G%srm}tmp" ]'
done
for good in b v7 v9 one rzip new9; do
    card; mkdir -p "$B"; mk "$B/new.srm" 32768 "5000 - -"; cp "$W/$good" "$G"
    boot; ok "$good: left alone" 'eq "$G" "$W/$good"'
done
card; cp "$W/junk" "$G"; boot; ok "no backup: damaged save left alone" 'eq "$G" "$W/junk"'
card; mkdir -p "$B"; cp "$W/junk" "$B/new.srm"; cp "$W/b" "$B/old.srm"; boot; ok "new.srm bad: old.srm used" 'eq "$G" "$W/b"'
card; mkdir -p "$B"; cp "$W/b" "$B/keep.srm"; boot; ok "only keep.srm left: used" 'eq "$G" "$W/b"'
card; mkdir -p "$B"; cp "$W/junk" "$B/new.srm"; cp "$W/empty" "$B/old.srm"; cp "$W/junk" "$G"; boot; ok "all backups bad: nothing" 'eq "$G" "$W/junk"'
card; mkdir -p "$B"; mk "$B/new.srm" 32768 "900 70 -"; mk "$G" 32768 "x 75 -"; boot
ok "only file 1 damaged: file 1 from backup, newer file 2 kept" '[ "$(look $G)" = "900 75 -" ]'
mk "$W/want" 32768 "900 75 -"; ok "... with the right top 5s" 'eq "$G" "$W/want"'
ok "... and the damaged one kept" '[ -f "$B/bad.srm" ]'
card; mkdir -p "$B"; mk "$B/new.srm" 32768 "900 70 -"; mk "$G" 32768 "- 75 -"; cp "$G" "$W/c"; boot; ok "file 1 erased in the game: respected" 'eq "$G" "$W/c"'
card; mkdir -p "${B%$CORE}$OTHER"; cp "$W/b" "${B%$CORE}$OTHER/new.srm"; cp "$W/a" "$G"; boot
ok "the other core's save repaired by itself" 'eq "$W/sd/Saves/CurrentProfile/saves/$OTHER/christmas_park.srm" "$W/b"'; ok "... this core's left alone" 'eq "$G" "$W/a"'
card; mkdir -p "$B"; cp "$W/a" "$B/new.srm"; cp "$W/empty" "$G"
( chmod a-w "$(dirname "$G")"; boot; chmod u+w "$(dirname "$G")" ) 2> /dev/null; ok "folder not writable: no crash" '[ -f "$G" ]'

echo "--- backups"
card; cp "$W/a" "$G"; bk; ok "first backup" 'eq "$B/new.srm" "$W/a"'
mk "$G" $SIZE "901 - -"; bk; ok "second: the first is old.srm" 'eq "$B/old.srm" "$W/a" && [ "$(look $B/new.srm)" = "901 - -" ]'
for bad in empty short junk two; do cp "$W/$bad" "$G"; bk; ok "$bad: not backed up" '[ "$(look $B/new.srm)" = "901 - -" ] && eq "$B/old.srm" "$W/a"'; done
ok "nothing left over" '[ ! -f "$B/tmp.srm" ] && [ ! -f "$B/tmp2.srm" ]'
for s in 2 3 4 5 9; do mk "$G" $SIZE "$s - -"; bk; done
ok "fresh save after a wipe, 5 saves on: the real one is in keep.srm" '[ "$(look $B/keep.srm)" = "901 - -" ]'
mk "$G" $SIZE "2 - -"; bk; mk "$G" $SIZE "3 - -"; bk
ok "a second wipe: keep.srm stays, the small one in keep2.srm" '[ "$(look $B/keep.srm) $(look $B/keep2.srm)" = "901 - - 9 - -" ]'
card; mk "$G" 32768 "900 70 -"; bk; mk "$G" 32768 "901 x -"; bk; ok "a file got damaged: not backed up" '[ "$(look $B/new.srm)" = "900 70 -" ]'
mk "$G" 32768 "901 - -"; bk; ok "a file erased in the game: backed up, the old one kept" '[ "$(look $B/new.srm)|$(look $B/keep.srm)" = "901 - -|900 70 -" ]'
card; cp "$W/v7" "$G"; bk; ok "v0.6.1 save with ghosts: backed up" 'eq "$B/new.srm" "$W/v7"'

card; mk "$G" 131072 "900 - -"; bk; mk "$G" 32768 "900 - -"; bk; ok "128 KB, then 32 KB: backed up" 'eq "$B/new.srm" "$G" && [ ! -f "$B/keep.srm" ]'

echo "--- power cut at every command that writes"
# cp, mv, sync and mkdir stop the script at the n-th use; a cut cp leaves half a file.
cutter() {
    rm -f "$W/tmp/n"
    for t in cp mv sync mkdir; do
        cat > "$W/bin/$t" <<CUT
#!/bin/sh
PATH="$REALPATH"
n=\$(cat "$W/tmp/n" 2>/dev/null || echo 0); n=\$((n + 1)); echo \$n > "$W/tmp/n"
if [ \$n -ge $1 ]; then
    for last; do :; done
    [ $t = cp ] && [ \$n -eq $1 ] && head -c 20000 "\$1" > "\$last"
    kill -9 \$PPID; exit 1
fi
exec $t "\$@"
CUT
        chmod +x "$W/bin/$t"
    done
}
uncut() { cuts=$(cat "$W/tmp/n"); rm -f "$W/bin/cp" "$W/bin/mv" "$W/bin/sync" "$W/bin/mkdir"; }
i=1
while [ $i -le 10 ]; do
    card; mk "$G" 32768 "900 - -"; bk; mk "$G" 32768 "901 - -"; bk; mk "$G" 32768 "902 - -"
    cutter $i; bk 2> /dev/null; uncut; : > "$G"; boot
    ok "cut $i of $cuts during a backup, save lost too: 901 or 902 comes back" 'case "$(look $G)" in "901 - -"|"902 - -") true ;; *) false ;; esac'
    card; mk "$G" 32768 "900 - -"; bk; mk "$G" 32768 "2 - -"
    cutter $i; bk 2> /dev/null; uncut; bk; mk "$G" 32768 "3 - -"; bk; mk "$G" 32768 "4 - -"; bk
    ok "cut $i of $cuts during the backup of a fresh save: 900 still there" '[ "$(look $B/keep.srm)" = "900 - -" ]'
    card; mkdir -p "$B"; mk "$B/new.srm" 32768 "900 70 -"; cp "$W/junk" "$G"
    cutter $i; boot 2> /dev/null; uncut; boot; ok "cut $i of $cuts during a repair, then boot: repaired" '[ "$(look $G)" = "900 70 -" ]'
    card; mkdir -p "$B"; mk "$B/new.srm" 32768 "900 70 -"; mk "$G" 32768 "x 75 -"
    cutter $i; boot 2> /dev/null; uncut; boot; ok "cut $i of $cuts during a one-file repair, then boot: repaired" '[ "$(look $G)" = "900 75 -" ]'
    i=$((i + 1))
done

echo "--- the loop"
card; cp "$W/a" "$G"; start_loop; sleep 0.5; ok "no game running: does nothing" '[ ! -d "$B" ]'
run "$GUARD" loop > /dev/null 2>&1; ok "a second one stops at once" 'kill -0 "$loop_pid" && [ "$(cat $W/tmp/christmas_park_guard.lock/pid)" = "$loop_pid" ]'
: > "$W/tmp/playing"; sleep 1; ok "playing: backed up" 'eq "$B/new.srm" "$W/a"'
for p in "" 500 1735289191 abc 0 21; do printf '%s' "$p" > "$W/tmp/percBat"; sleep 1.2; ok "battery \"$p\": quiet" '[ ! -f "$W/tmp/udp" ]'; done
echo 3 > "$W/tmp/charge"; printf 14 > "$W/tmp/percBat"; sleep 1.5; ok "14% while charging: quiet" '[ ! -f "$W/tmp/udp" ]'
printf 20 > "$W/tmp/percBat"; sleep 1.2; rm "$W/tmp/charge"
for p in 20 18 15 14 10 6; do printf $p > "$W/tmp/percBat"; sleep 2.5; done
ok "a warning at 20, 15 and 10, each shown 3 times, none at 18, 14, 6" '[ "$(sort "$W/tmp/udp" | uniq -c | tr -s " \n" " ")" = " 3 SHOW_MSG Battery low: 10%. Please charge me! 3 SHOW_MSG Battery low: 15%. Please charge me! 3 SHOW_MSG Battery low: 20%. Please charge me! " ]'
printf 60 > "$W/tmp/percBat"; sleep 1.5; printf 19 > "$W/tmp/percBat"; sleep 2.5; ok "charged and low again: warns again" 'grep -q 19% "$W/tmp/udp"'
cp "$W/empty" "$G"; sleep 0.5; ok "save empty while playing: not touched" '[ ! -s "$G" ]'
rm "$W/tmp/playing"; sleep 1.5; ok "RetroArch gone (crash): repaired" 'eq "$G" "$W/a"'
card; cp "$W/a" "$G"; : > "$W/tmp/noudp"; printf 9 > "$W/tmp/percBat"; : > "$W/tmp/playing"; start_loop; sleep 4.5
ok "no message possible: buzzed, motor off again" '[ "$(cat $W/gpio/gpio48/value)" = 1 ]'
card; cp "$W/a" "$G"; s=$(date +%s); run "$GUARD"; e=$(date +%s); sleep 0.7; loop_pid=$(cat "$W/tmp/christmas_park_guard.lock/pid")
ok "started as Onion does: returns at once, loop runs" '[ $((e - s)) -le 1 ] && kill -0 "$loop_pid"'
card; rm -rf "${W:?}/sd"; run "$GUARD"; ok "no card: quiet exit" '[ $? = 0 ] && [ ! -d "$W/tmp/christmas_park_guard.lock" ]'
card; printf '#!/bin/sh\nexit 127\n' > "$W/bin/od"; chmod +x "$W/bin/od"; run "$GUARD"; ok "a tool missing: quiet exit" '[ $? = 0 ] && [ ! -d "$W/tmp/christmas_park_guard.lock" ]'
card; printf '#!/bin/sh\nexit 127\n' > "$W/bin/cmp"; chmod +x "$W/bin/cmp"; cp "$W/a" "$G"
printf '#!/bin/sh\nPATH="%s"; command -v md5sum > /dev/null && exec md5sum; exec md5\n' "$REALPATH" > "$W/bin/md5sum"; chmod +x "$W/bin/md5sum"
bk; bk; ok "no cmp on the device: md5sum used" 'eq "$B/new.srm" "$W/a" && [ ! -f "$B/old.srm" ]'

echo; echo "$count checks, $fails failed"
[ "$fails" = 0 ]
