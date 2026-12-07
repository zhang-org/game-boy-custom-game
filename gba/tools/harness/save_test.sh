#!/usr/bin/env bash
# The save tests (decision 0113): old save states, damaged .sav files, no SRAM, through the headless harness.
#   tools/harness/save_test.sh <rom.gba> [harness]        (the gift ROM or the dev ROM; exit code 1 if a test fails)
set -u
ROM="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
H="${2:-$HOME/toolchains/bin/gbaharness}"
TOOL="$(cd "$(dirname "$0")" && pwd)/save_tool.py"
W="$(mktemp -d)"
trap 'rm -rf "$W"' EXIT
cp "$ROM" "$W/rom.gba"      # (the harness would pick up a .sav next to the ROM)
cd "$W" || exit 1
FAILED=0

run() { "$H" rom.gba "$1" . > log.txt 2>&1; }
check() { if eval "$2"; then echo "PASS $1"; else echo "FAIL $1"; FAILED=1; grep -v "^SHOT" log.txt | tail -8; fi; }
restarts() { grep -c "RESTARTED" log.txt; }
shows() { python3 "$TOOL" show "$1" | grep -q "$2"; }

# From the title to the park with the save's last file.
PARK="wait 120
tap START
wait 60
tap START
wait 60
tap A
wait 60
tap A
wait 100
tap A
wait 150"

python3 "$TOOL" make a.sav 1=20,1,50,2 2=8,1,30,1 last=1

# state_test NAME NEW.sav EXTRA: the park with a.sav, a save state, then NEW.sav in SRAM and the state again.
state_test() {
  printf 'sram load a.sav\npower\n%s\nsram save before.sav\nstate save s.state\nsram load %s\nstate load s.state\n%s\nwait 90\nshot end\nsram save after.sav\n' "$PARK" "$2" "$3" > t.txt
  run t.txt
  check "$1: starts again once" '[ "$(restarts)" = 1 ]'
  check "$1: SRAM untouched" "cmp -s $2 after.sav"
}

python3 "$TOOL" make newer.sav 1=26,1,70,4 2=8,1,30,1 last=1
state_test "old state, newer save" newer.sav ""
state_test "old state, newer save, a write on the first frame" newer.sav "hold SELECT 2"
python3 "$TOOL" make older.sav 1=12,1,20,0 2=8,1,30,1 last=1
state_test "old state, older save" older.sav "hold SELECT 2"
python3 "$TOOL" make erased.sav 1=2,0,0,0 2=8,1,30,1 last=1
state_test "state from before the file was erased" erased.sav "hold SELECT 2"
python3 "$TOOL" make none.sav 2=8,1,30,1 last=2
state_test "state of a file that's gone" none.sav "hold SELECT 2"
printf 'sram load a.sav\npower\n%s\nsram save same.sav\n' "$PARK" > t.txt; run t.txt
python3 - <<'P'
d = bytearray(open("same.sav", "rb").read())
d[11264 + 8:11264 + 16] = b"\x01\0\0\0\xfe\xff\xff\xff"
open("other.sav", "wb").write(d)
d = bytearray(open("same.sav", "rb").read())
d[8192 + 8] += 2
open("top.sav", "wb").write(d)
P
state_test "only the last file played differs" other.sav "hold SELECT 2"
state_test "only a top 5 differs" top.sav "hold SELECT 2"

printf 'sram load a.sav\npower\n%s\nstate save s.state\nwait 30\nstate load s.state\nwait 60\nhold SELECT 2\nwait 600\nsram save after.sav\n' "$PARK" > t.txt; run t.txt
check "a state with the same save: plays on" '[ "$(restarts)" = 0 ] && shows after.sav "flap 50 intro 1 presents 2"'

printf 'sram off\npower\nsram off\n%s\nhold SELECT 2\nwait 2000\nhold SELECT 2\nwait 2000\nshot nosram\n' "$PARK" > t.txt; run t.txt
check "no SRAM at all: plays on" '[ "$(restarts)" = 0 ]'
printf 'sram load a.sav\npower\n%s\nsram off\nwait 600\n%s\nhold SELECT 2\nwait 2000\n' "$PARK" "$PARK" > t.txt; run t.txt
check "SRAM stops working: plays on" '[ "$(restarts)" = 0 ]'
{ printf 'sram load a.sav\npower\nwait 120\n'; for i in 1 2 3 4 5 6; do printf 'sram load newer.sav\nwait 120\nsram load a.sav\nwait 120\n'; done; } > t.txt; run t.txt
check "SRAM that keeps changing: 3 restarts at most" '[ "$(restarts)" = 3 ]'

# The card's save was lost (empty, or the new save a start without one makes), then an old state: the state's progress
# is written back.
printf 'sram load ff.sav\npower\nwait 60\nsram save new.sav\n' > t.txt
python3 -c 'open("ff.sav","wb").write(b"\xff"*32768); open("zero.sav","wb").write(bytes(32768))'
run t.txt
for lost in ff zero new; do for first in "wait 2" "hold SELECT 2"; do
  printf 'sram load a.sav\npower\n%s\nstate save s.state\nsram load %s.sav\nstate load s.state\n%s\nwait 90\nsram save after.sav\npower\n%s\nsram save later.sav\n' "$PARK" "$lost" "$first" "$PARK" > t.txt; run t.txt
  check "save lost ($lost, $first), old state: progress written back" 'shows after.sav "file 1: flap 50 intro 1 presents 2" && shows later.sav "file 1: flap 50 intro 1 presents 2 top 50" && [ "$(restarts)" = 0 ]'
done; done

# Power cut: what reached the card is all there is.
printf 'sram load a.sav\npower\n%s\nsram save card.sav\nsram load card.sav\npower\nwait 300\nsram save after.sav\n' "$PARK" > t.txt; run t.txt
check "power cut: the card's save loads" 'cmp -s card.sav after.sav'

# Damage. Files 2 and 3 must come through; the boot must reach the title and the save files' screen.
python3 "$TOOL" make all.sav 1=20,1,50,2 2=8,1,30,1 3=5,1,10,3 last=1
damage_test() {     # NAME FILE.sav EXPECTED...
  printf 'sram load %s\npower\n%s\nwait 60\nhold SELECT 2\nwait 30\nshot end\nsram save after.sav\n' "$2" "$PARK" > t.txt; run t.txt
  check "$1: boots" '[ "$(restarts)" = 0 ] && grep -q "^DONE" log.txt && ! grep -q ERROR log.txt && shows after.sav "file 1: flap"'
  for e in "${@:3}"; do check "$1: $e" "shows after.sav '$e'"; done
}
python3 - <<'P'
import random
d = open("all.sav", "rb").read()
def out(name, *spoil):
    b = bytearray(d)
    for at, n in spoil:
        for i in range(at, at + n):
            b[i] ^= 0x5A
    open(name, "wb").write(b)
out("one.sav", (300, 1))
out("one2.sav", (1024 + 900, 60))
out("both.sav", (300, 1), (1024 + 300, 1))
out("note.sav", (11264, 16))
out("tops.sav", (8192, 3072))
for n in (0, 512, 1500, 5000, 8192, 8700):
    open(f"cut{n}.sav", "wb").write(d[:n])
open("zero.sav", "wb").write(bytes(32768))
open("ff.sav", "wb").write(b"\xff" * 32768)
random.seed(1)
open("garbage.sav", "wb").write(bytes(random.randrange(256) for _ in range(32768)))
P
F2="file 2: flap 30 intro 1 presents 1"; F3="file 3: flap 10 intro 1 presents 3"
damage_test "one copy bad (the newer)" one.sav "file 1: flap 50 intro 1 presents 2" "$F2" "$F3"
damage_test "one copy bad (the older)" one2.sav "file 1: flap 50 intro 1 presents 2" "$F2" "$F3"
damage_test "both copies of file 1 bad" both.sav "$F2" "$F3"
damage_test "last file note bad" note.sav "file 1: flap 50 intro 1 presents 2" "$F2" "$F3"
damage_test "top 5s bad" tops.sav "file 1: flap 50 intro 1 presents 2 top 50" "$F2" "$F3"
damage_test "cut at 8700 bytes" cut8700.sav "file 1: flap 50 intro 1 presents 2 top 50" "$F2" "$F3"
damage_test "cut at 8192 bytes" cut8192.sav "file 1: flap 50 intro 1 presents 2 top 50" "$F2" "$F3"
damage_test "cut at 5000 bytes" cut5000.sav "file 1: flap 50 intro 1 presents 2 top 50"
damage_test "cut at 1500 bytes" cut1500.sav "file 1: flap 50 intro 1 presents 2 top 50"
damage_test "cut at 512 bytes" cut512.sav
damage_test "an empty file" cut0.sav
damage_test "all 0x00" zero.sav
damage_test "all 0xFF" ff.sav
damage_test "garbage" garbage.sav
[ "$FAILED" = 0 ] && echo "ALL PASS" || echo "FAILURES"
exit "$FAILED"
