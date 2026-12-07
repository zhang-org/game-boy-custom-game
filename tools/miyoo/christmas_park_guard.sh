#!/bin/sh
# Christmas Park's save guard for a Miyoo with Onion OS (decision 0113).
# setup-card.sh / .ps1 put it in .tmp_update/startup/, where Onion runs every
# *.sh at boot, before a game can start. docs/miyoo-setup.md says what it does.
#   no argument: repair a damaged save (Onion waits for this), then start the loop
#   loop:        while a game runs: sync, back up the save, warn about the battery
# Plain busybox sh. Every failure must mean "do nothing". The variables with a
# default are there for tools/miyoo/test_guard.sh.

SD="${GUARD_SD:-/mnt/SDCARD}"
TMP="${GUARD_TMP:-/tmp}"
AXP="${GUARD_AXP:-/customer/app}"
GPIO="${GUARD_GPIO:-/sys/class/gpio}"
TICK="${GUARD_TICK:-3}"             # seconds; also how long RetroArch shows a message (180 frames)
GAME=christmas_park
SAVES="$SD/Saves/CurrentProfile/saves"
BACKUPS="$SD/Saves/CurrentProfile/christmas_park_backup"    # (moves along with Onion's Guest Mode)
LOG="$TMP/christmas_park_guard.log"
last_log=""
set -f      # (a "?" from look is never a file name pattern)

log() {
    [ "$1" = "$last_log" ] && return
    last_log="$1"
    echo "$(date '+%H:%M:%S') $1" >> "$LOG"
}

same() {
    if [ "$has_cmp" = 1 ]; then
        cmp -s "$1" "$2"
    else
        [ -f "$1" ] && [ -f "$2" ] && [ "$(md5sum < "$1")" = "$(md5sum < "$2")" ]
    fi
}

tools_ok() {
    has_cmp=0
    cmp -s "$0" "$0" 2> /dev/null && has_cmp=1
    [ "$(echo abc | od -An -vtx1 2> /dev/null | awk '{ print $1 $2 }' 2> /dev/null)" = 6162 ]
}

# What is in a save? Prints one word for each of the game's three save files:
#   a number  a valid copy (tag and checksum), and its sequence number
#   -         blank (all 0xFF: never used, or erased in the game)
#   +         a save this script doesn't know (a newer version, or compressed): hands off
#   ?         anything else
# or "bad" when the file is missing or short. Layout: gba/src/sb_save.cpp,
# decision 0089. The checksum is the word that equals the sum of all before it,
# so a version 9 with more fields still counts as valid.
look() {
    [ -f "$1" ] || { echo bad; return; }
    look_size=$(wc -c < "$1" 2> /dev/null)
    [ "${look_size:-0}" -ge 32768 ] 2> /dev/null || { echo bad; return; }
    dd if="$1" bs=1024 count=8 2> /dev/null | od -An -vtx1 | awk '
        function word(p) { return b[p] + b[p + 1] * 256 + b[p + 2] * 65536 + b[p + 3] * 16777216 }
        function copy(p,    i, sum) {
            for (i = 0; i < 7; i++) if (b[p + i] != tag[i]) return "?"
            sum = 19088743
            for (i = 0; i < 1024; i++) {
                if (i >= 64 && i % 4 == 0 && word(p + i) == sum) {
                    i = word(p + 8)
                    return i > 999999999 ? 999999999 : i
                }
                sum = sum * 33 + b[p + i]
                sum = sum - int(sum / 4294967296) * 4294967296
            }
            return b[p + 7] > 56 ? "+" : "?"
        }
        function file(p,    i, one, two) {
            one = copy(p); two = copy(p + 1024)
            if (one ~ /[0-9]/ && two ~ /[0-9]/) return one + 0 > two + 0 ? one : two
            if (one ~ /[0-9]/) return one
            if (two ~ /[0-9]/) return two
            if (one == "+" || two == "+") return "+"
            for (i = 0; i < 2048; i++) if (b[p + i] != 255) return "?"
            return "-"
        }
        BEGIN {
            for (i = 0; i < 256; i++) hex[sprintf("%02x", i)] = i
            split("83 78 79 87 66 82 89", t, " ")
            for (i = 0; i < 7; i++) tag[i] = t[i + 1] + 0
        }
        { for (i = 1; i <= NF; i++) b[n++] = hex[$i] }
        END {
            if (n != 8192) print "bad"
            else if (b[0] == 35 && b[1] == 82 && b[2] == 90 && b[3] == 73 && b[4] == 80) print "+ + +"
            else print file(0), file(4096), file(6144)
        }'
}

is_num() { case "$1" in '' | *[!0-9]*) return 1 ;; esac; }
has_save() { case "$1" in *+*) return 1 ;; *[0-9]*) return 0 ;; esac; return 1; }
total() {       # all sequence numbers together: how much was ever saved
    sum=0
    for w in $1; do is_num "$w" && sum=$((sum + w)); done
    echo "$sum"
}

# lost "what it was" "what it is": which of the files 1-3 were valid and are now damaged
lost() {
    set -- $1 $2
    [ $# -eq 6 ] || return
    is_num "$1" && [ "$4" = "?" ] && echo 1
    is_num "$2" && [ "$5" = "?" ] && echo 2
    is_num "$3" && [ "$6" = "?" ] && echo 3
}

# went_back "what it was" "what it is": some file is blank or has an older save (a new game, or a wipe)
went_back() {
    set -- $1 $2
    [ $# -eq 6 ] || return 1
    for pair in "$1 $4" "$2 $5" "$3 $6"; do
        was="${pair% *}"; is="${pair#* }"
        is_num "$was" || continue
        is_num "$is" || return 0
        [ "$is" -lt "$was" ] && return 0
    done
    return 1
}

# The backups of one emulator core:
#   new.srm, old.srm     the last two saves
#   keep.srm, keep2.srm  the save before one that went back, the one with the most in it first:
#                        so a fresh save, made by the game after a wipe, never pushes a real one out
#   bad.srm              the last damaged save that was replaced
# Always written as tmp.srm, synced, then renamed. No dates: the Miyoo's clock can't be trusted.
keep_it() {     # $1 the backup folder, $2 look of its new.srm
    for slot in keep keep2; do
        [ "$(total "$2")" -ge "$(total "$(look "$1/$slot.srm")")" ] || continue
        cp "$1/new.srm" "$1/tmp2.srm" && same "$1/new.srm" "$1/tmp2.srm" && sync &&
            mv -f "$1/tmp2.srm" "$1/$slot.srm" && log "kept the save from before a new game ($2)"
        return
    done
}

backup() {      # $1 core. Fails if there was something to back up and it didn't work.
    srm="$SAVES/$1/$GAME.srm"
    dir="$BACKUPS/$1"
    [ -s "$srm" ] || return 0
    same "$srm" "$dir/new.srm" && return 0
    mkdir -p "$dir" && cp "$srm" "$dir/tmp.srm" || { rm -f "$dir/tmp.srm"; return 1; }
    is_now=$(look "$dir/tmp.srm")
    before=$(look "$dir/new.srm")

    if ! has_save "$is_now" || [ -n "$(lost "$before" "$is_now")" ]; then
        log "$1: save not backed up ($is_now)"
        rm -f "$dir/tmp.srm"
        return 1
    fi

    # Still the same? Then RetroArch wasn't in the middle of writing it.
    same "$srm" "$dir/tmp.srm" || { rm -f "$dir/tmp.srm"; return 1; }
    sync

    if has_save "$before"; then
        went_back "$before" "$is_now" && keep_it "$dir" "$before"
        mv -f "$dir/new.srm" "$dir/old.srm" || return 1
    fi

    mv -f "$dir/tmp.srm" "$dir/new.srm" || return 1
    sync
    log "$1: backed up"
}

part() { dd if="$1" bs=1024 skip="$2" count="$3" 2> /dev/null; }

# Puts the newest good backup back if the save is missing, short or holds no valid save. If only some of its three
# files are damaged, only those come from the backup. A valid file is never replaced, whatever is in the backup.
repair() {      # $1 core
    srm="$SAVES/$1/$GAME.srm"
    dir="$BACKUPS/$1"
    [ -d "$dir" ] || return
    is_now=$(look "$srm")
    case "$is_now" in '' | *+*) return ;; *"?"* | bad | "- - -") ;; *) return ;; esac
    good=""

    for slot in new old keep keep2; do
        before=$(look "$dir/$slot.srm")
        has_save "$before" && { good="$dir/$slot.srm"; break; }
    done

    [ -n "$good" ] || return
    fixed="$SAVES/$1/$GAME.tmp"

    if has_save "$is_now"; then
        broken=$(lost "$before" "$is_now")
        [ -n "$broken" ] || return
        f1="$srm"; f2="$srm"; f3="$srm"
        for n in $broken; do eval "f$n=\$good"; done
        # each file's two copies, what's between, each file's top 5, the rest
        { part "$f1" 0 2; part "$srm" 2 2; part "$f2" 4 2; part "$f3" 6 2; part "$f1" 8 1; part "$f2" 9 1
            part "$f3" 10 1; dd if="$srm" bs=1024 skip=11 2> /dev/null; } > "$fixed"
        [ "$(wc -c < "$fixed")" -eq "$(wc -c < "$srm")" ] && [ -z "$(lost "$before" "$(look "$fixed")")" ]
    else
        mkdir -p "$SAVES/$1" && cp "$good" "$fixed" && same "$good" "$fixed"
    fi || { rm -f "$fixed"; log "$1: repair failed"; return; }

    sync
    [ -s "$srm" ] && cp "$srm" "$dir/bad.srm"
    mv -f "$fixed" "$srm"
    sync
    log "$1: save was damaged ($is_now), repaired from $slot.srm ($before)"
}

charging() {    # (the same question Onion's batmon asks)
    case "$(cd "$AXP" 2> /dev/null && ./axp_test 2> /dev/null)" in *'"charging":3'* | *'"charging": 3'*) return 0 ;; esac
    return 1
}

buzz() {        # (the same as Onion's rumble())
    echo 48 > "$GPIO/export"
    echo out > "$GPIO/gpio48/direction"
    for i in 1 2 3; do
        echo 0 > "$GPIO/gpio48/value"; sleep 0.2
        echo 1 > "$GPIO/gpio48/value"; sleep 0.2
    done
} 2> /dev/null

# Once each at 20, 15 and 10 percent, and again after the battery has been charged.
battery() {
    percent=""
    read -r percent < "$TMP/percBat"    # (no line end in it, so read "fails")
    is_num "$percent" && [ "${#percent}" -le 3 ] && [ "$percent" -ge 1 ] && [ "$percent" -le 100 ] || return
    [ "$percent" -ge $((warned + 3)) ] && warned=100
    step=100
    for s in 20 15 10; do [ "$percent" -le "$s" ] && step="$s"; done
    [ "$step" -lt "$warned" ] || return
    charging && return
    warned="$step"
    shows=3
    tries=6
    log "battery $percent%"
} 2> /dev/null

show_warning() {
    [ "$shows" -gt 0 ] || return
    tries=$((tries - 1))

    if sendUDP "SHOW_MSG Battery low: $percent%. Please charge me!" > /dev/null 2>&1; then
        shows=$((shows - 1))
    elif [ "$tries" -le 0 ]; then
        log "no message possible, buzzed"
        shows=0
        buzz
    fi
}

loop() {
    cd /

    # One instance only.
    if ! mkdir "$TMP/christmas_park_guard.lock" 2> /dev/null; then
        read -r other < "$TMP/christmas_park_guard.lock/pid"
        is_num "$other" && kill -0 "$other" && exit 0
    fi 2> /dev/null

    echo $$ > "$TMP/christmas_park_guard.lock/pid"
    log "running"
    playing=0; ticks=0; failed=0; warned=100; shows=0; tries=0; bad_naps=0

    while :; do
        if pgrep retroarch > /dev/null 2>&1; then
            playing=1
            ticks=$((ticks + 1))
            sync

            # (a backup that keeps failing is only tried once a minute)
            if [ "$failed" -lt 5 ] || [ $((ticks % 20)) -eq 0 ]; then
                backup gpSP && backup mGBA && failed=0 || failed=$((failed + 1))
            fi

            [ $((ticks % 5)) -eq 3 ] && battery
            show_warning
        elif [ "$playing" = 1 ]; then
            # The game was closed, or RetroArch crashed.
            playing=0; ticks=0; failed=0; shows=0
            sync
            for core in gpSP mGBA; do backup "$core"; repair "$core"; done
        fi

        if sleep "$TICK"; then
            bad_naps=0
        else
            # Onion kills everything's children now and then. No sleep at all: stop, don't spin.
            bad_naps=$((bad_naps + 1))
            [ "$bad_naps" -lt 50 ] || exit 0
        fi
    done
}

[ -d "$SAVES" ] || [ -d "$BACKUPS" ] || exit 0
tools_ok || { log "a tool is missing, not running"; exit 0; }

case "$1" in
    loop) loop ;;
    look) look "$2" ;;                  # for the test
    *)
        for core in gpSP mGBA; do repair "$core"; done > /dev/null 2>&1
        # From /tmp, so nothing on the card stays open.
        if cp "$0" "$TMP/christmas_park_guard" 2> /dev/null; then
            gently=""
            nice -n 10 true 2> /dev/null && gently="nice -n 10"     # (the game goes first)
            $gently sh "$TMP/christmas_park_guard" loop < /dev/null > /dev/null 2>&1 &
        fi
        ;;
esac
exit 0
