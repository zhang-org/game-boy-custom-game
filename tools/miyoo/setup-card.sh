#!/bin/bash
# Prepares an Onion OS SD card for Christmas Park: turns on RetroArch's
# SRAM autosave (autosave_interval = "10") so a dead battery doesn't lose
# progress, installs the save guard (christmas_park_guard.sh) and sets Onion's
# low-battery options. See docs/miyoo-setup.md and docs/decisions/0113-*.md.
#
# Usage: tools/miyoo/setup-card.sh <card-folder> [--rom <christmas_park.gba>] [--clear-state] [--remove-guard]
#   <card-folder>  where the SD card is mounted, e.g. /Volumes/ONION
#   --rom FILE     also copy the ROM to Roms/GBA/christmas_park.gba
#   --clear-state  delete the game's automatic save state (use after a ROM update)
#   --remove-guard take the save guard off the card again (its backups stay)
#
# Safe to run twice. Never touches save files (.srm/.sav). Works with the
# Mac's bash 3.2 and BSD tools. Run it AFTER installing Onion and booting it
# once: a fresh install or Onion's "Reinstall" / "Reset RetroArch
# configuration" writes the stock retroarch.cfg (autosave_interval = "0").

KEY="autosave_interval"
WANT="10"
ROMNAME="christmas_park"
GUARDNAME="christmas_park_guard.sh"
GUARDSRC="$(dirname "$0")/$GUARDNAME"

say()  { printf '%s\n' "$*"; }
warn() { printf 'WARNING: %s\n' "$*"; }
die()  { printf 'ERROR: %s\n' "$*" >&2; exit 1; }

CARD=""; ROM=""; CLEAR=0; REMOVE=0
while [ $# -gt 0 ]; do
  case "$1" in
    --rom)         [ $# -ge 2 ] || die "--rom needs a file name"; ROM="$2"; shift 2 ;;
    --clear-state) CLEAR=1; shift ;;
    --remove-guard) REMOVE=1; shift ;;
    -h|--help)     sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*)            die "unknown option: $1 (try --help)" ;;
    *)             [ -z "$CARD" ] || die "only one card folder, please (got two: '$CARD' and '$1')"; CARD="$1"; shift ;;
  esac
done
[ -n "$CARD" ] || die "give the card's folder, e.g.  $0 /Volumes/ONION   (try --help)"
[ -d "$CARD" ] || die "'$CARD' is not a folder. Is the SD card plugged in and mounted?"
CARD="${CARD%/}"
[ -n "$CARD" ] || CARD="/"

# --- is it an Onion card, and has Onion been booted? -----------------------
[ -d "$CARD/.tmp_update" ] || die "'$CARD' has no .tmp_update folder, so it is not an Onion OS card (or you picked the wrong folder). Install Onion first: https://onionui.github.io/docs/installation/fresh"
if [ -f "$CARD/miyoo/app/.tmp_update/install.sh" ] && [ -f "$CARD/RetroArch/retroarch.pak" -o ! -f "$CARD/RetroArch/.retroarch/retroarch.cfg" ]; then
  die "Onion is copied to the card but its installer has not run yet. Put the card in the Miyoo, boot it, wait for the installer to finish and for the main menu to show, switch off, then run this again."
fi
CFGDIR="$CARD/RetroArch/.retroarch"
CFG="$CFGDIR/retroarch.cfg"
[ -d "$CFGDIR" ] || die "'$CARD/RetroArch/.retroarch' is missing. Boot the card in the Miyoo once so Onion finishes installing, then run this again."
[ -f "$CFG" ]    || die "'$CFG' is missing. Boot the card in the Miyoo once so Onion finishes installing, then run this again."
[ -w "$CFG" ]    || die "'$CFG' is not writable (is the card locked or read-only?)."

VERFILE="$CARD/.tmp_update/onionVersion/version.txt"
[ -f "$VERFILE" ] && say "Onion version: $(tr -d '\r' < "$VERFILE" | head -n 1)"
say "Card:  $CARD"
say "Config: $CFG"
say ""

# values of the key in a file (CR removed), one per line
vals() { tr -d '\r' < "$1" | sed -n 's/^[[:space:]]*'"$KEY"'[[:space:]]*=[[:space:]]*"\{0,1\}\([^"]*\)"\{0,1\}.*$/\1/p'; }
# the whole matching lines, CR removed
lines() { tr -d '\r' < "$1" | grep -E "^[[:space:]]*$KEY[[:space:]]*=" ; }

# --- 1. retroarch.cfg ------------------------------------------------------
BEFORE="$(lines "$CFG")"
say "Before: ${BEFORE:-(no $KEY line in the file)}"
CUR="$(vals "$CFG")"
if [ -n "$CUR" ] && [ "$(printf '%s\n' "$CUR" | sort -u)" = "$WANT" ]; then
  say "After:  $BEFORE   (already set, nothing to change)"
else
  BAK="$CFG.bak-before-christmas-park"
  if [ -e "$BAK" ]; then
    say "Backup already exists, keeping the first one: $BAK"
  else
    cp -p "$CFG" "$BAK" || die "could not make the backup $BAK; nothing was changed."
    say "Backup made: $BAK"
  fi
  TMP="$CFG.tmp-christmas-park"
  # Rewrite only the key's line(s); every other byte stays (CRLF files keep CRLF).
  if [ -n "$BEFORE" ]; then
    awk -v key="$KEY" -v want="$WANT" '
      $0 ~ "^[ \t]*" key "[ \t]*=" { cr = ($0 ~ /\r$/) ? "\r" : ""; print key " = \"" want "\"" cr; next }
      { print }' "$CFG" > "$TMP" || { rm -f "$TMP"; die "could not write the new config; nothing was changed."; }
  else
    # not there at all: append, using the file's own line ending
    if head -n 1 "$CFG" | grep -q "$(printf '\r')"; then EOL="$(printf '\r')"; else EOL=""; fi
    { cat "$CFG"; [ -z "$(tail -c 1 "$CFG")" ] || printf '\n'; printf '%s = "%s"%s\n' "$KEY" "$WANT" "$EOL"; } > "$TMP" \
      || { rm -f "$TMP"; die "could not write the new config; nothing was changed."; }
  fi
  mv -f "$TMP" "$CFG" || { rm -f "$TMP"; die "could not replace the config file."; }
  AFTER="$(lines "$CFG")"
  say "After:  $AFTER"
  [ "$(vals "$CFG" | sort -u)" = "$WANT" ] || die "the file does not say $KEY = \"$WANT\" after writing. Restore the backup and tell Adam."
fi

# Onion's low-battery save only runs when savestate_auto_save is on.
SAS="$(tr -d '\r' < "$CFG" | sed -n 's/^[[:space:]]*savestate_auto_save[[:space:]]*=[[:space:]]*"\{0,1\}\([^"]*\)"\{0,1\}.*$/\1/p' | tail -n 1)"
if [ "$SAS" != "true" ]; then
  warn "savestate_auto_save is \"$SAS\". Onion's 'save and exit on low battery' only works when it is \"true\"."
fi
say ""

# --- 2. overrides that could undo it ----------------------------------------
say "Looking for RetroArch overrides that set $KEY ..."
FOUND=0; BAD=0
for D in "$CARD/Saves/CurrentProfile/config" "$CARD/Saves/GuestProfile/config" "$CARD/Roms/GBA/.game_config" "$CARD/RetroArch/.retroarch/config" "$CARD/RetroArch/.retroarch/config/remaps"; do
  [ -d "$D" ] || continue
  while IFS= read -r F; do
    [ "$F" = "$CFG" ] && continue
    V="$(vals "$F" | tail -n 1)"
    [ -n "$V" ] || continue
    FOUND=1
    if [ "$V" = "$WANT" ]; then
      say "  ok   $F  ($KEY = \"$V\")"
    else
      BAD=1
      say "  DIFFERENT  $F  ($KEY = \"$V\")  <- this file wins over retroarch.cfg for that core or game"
    fi
  done <<LIST
$(find "$D" -type f -name '*.cfg' 2>/dev/null)
LIST
done
[ "$FOUND" = 0 ] && say "  none found (good: retroarch.cfg is the only place)."
if [ "$BAD" = 1 ]; then
  warn "The files marked DIFFERENT override the setting. They were NOT changed. Open each one and set $KEY = \"$WANT\" or delete that line (or reset the core overrides in Onion Tweaks), then run this again."
fi
say ""

# --- 3. the save guard, and Onion's low-battery options ----------------------
STARTUP="$CARD/.tmp_update/startup"
GUARD="$STARTUP/$GUARDNAME"
if [ "$REMOVE" = 1 ]; then
  rm -f "$GUARD" "$STARTUP/._$GUARDNAME" || die "could not delete $GUARD"
  say "Save guard: removed. Its backups stay in Saves/CurrentProfile/christmas_park_backup."
else
  [ -f "$GUARDSRC" ] || die "'$GUARDSRC' is missing (it belongs next to this script)."
  mkdir -p "$STARTUP" || die "could not create $STARTUP"
  # Always LF line ends: the Miyoo's shell can't read CRLF.
  tr -d '\r' < "$GUARDSRC" > "$GUARD.new" && mv -f "$GUARD.new" "$GUARD" || die "could not write $GUARD"
  rm -f "$STARTUP/._$GUARDNAME" "$STARTUP/._$GUARDNAME.new"   # (Mac extras: Onion would run every *.sh here)
  tr -d '\r' < "$GUARDSRC" | cmp -s - "$GUARD" || die "$GUARD was not written correctly. Run this again."
  say "Save guard: installed in $GUARD"
  grep -q 'sysdir/startup' "$CARD/.tmp_update/runtime.sh" 2>/dev/null || { BAD=1; warn "This Onion doesn't run startup scripts (it is older than 4.3.0), so the save guard will NOT work. Update Onion, then run this again."; }
  [ -f "$CARD/.tmp_update/bin/sendUDP" ] || warn "This Onion has no sendUDP (it is older than 4.3.1): low battery will buzz instead of showing a message."
fi
BATDIR="$CARD/.tmp_update/config/battery"
mkdir -p "$BATDIR" || die "could not create $BATDIR"
setbat() { # name, value, what it is
  OLD="$(cat "$BATDIR/$1" 2>/dev/null | tr -d '\r\n')"
  printf '%s' "$2" > "$BATDIR/$1" || die "could not write $BATDIR/$1"
  say "$3: ${OLD:-default} -> $2"
}
setbat warnAt 20 "Onion's red battery icon, below %"
setbat exitAt 5 "Onion's save and exit, at %"
[ -f "$CARD/.tmp_update/config/.noBatteryWarning" ] && warn "Onion's battery icon is switched off (.tmp_update/config/.noBatteryWarning). Delete that file to see it."
say ""

# --- 4. the ROM ------------------------------------------------------------
STATEDIR="$CARD/Saves/CurrentProfile/states"
statefiles() { for C in gpSP mGBA; do for E in state.auto state.auto.png; do [ -f "$STATEDIR/$C/$ROMNAME.$E" ] && printf '%s\n' "$STATEDIR/$C/$ROMNAME.$E"; done; done; }
ROMCHANGED=0
if [ -n "$ROM" ]; then
  [ -f "$ROM" ] || die "ROM file '$ROM' not found."
  case "$ROM" in *.gba) ;; *) warn "'$ROM' does not end in .gba; copying it anyway." ;; esac
  DEST="$CARD/Roms/GBA/$ROMNAME.gba"
  mkdir -p "$CARD/Roms/GBA" || die "could not create $CARD/Roms/GBA"
  if [ -f "$DEST" ] && cmp -s "$ROM" "$DEST"; then
    say "ROM: $DEST is already this exact ROM."
  else
    [ -f "$DEST" ] && ROMCHANGED=1
    cp "$ROM" "$DEST" || die "could not copy the ROM to $DEST"
    say "ROM: copied to $DEST  (same file name, so the existing save is kept)"
  fi
  say ""
fi
if [ "$CLEAR" = 1 ] || [ "$ROMCHANGED" = 1 ]; then
  SF="$(statefiles)"
  if [ -z "$SF" ]; then
    say "No automatic save state for $ROMNAME on the card (nothing to delete)."
  elif [ "$CLEAR" = 1 ]; then
    printf '%s\n' "$SF" | while IFS= read -r F; do rm -f "$F" && say "Deleted state: $F"; done
  else
    warn "The ROM was replaced. An automatic save state from the OLD ROM can crash the new one. Delete these (the save is NOT among them), or run again with --clear-state:"
    printf '%s\n' "$SF" | while IFS= read -r F; do say "  $F"; done
  fi
  OTHER="$(ls "$STATEDIR"/gpSP/$ROMNAME.state[0-9]* "$STATEDIR"/mGBA/$ROMNAME.state[0-9]* 2>/dev/null)"
  [ -n "$OTHER" ] && warn "There are also numbered states (made by hand in the RetroArch menu); the same warning applies to them:
$OTHER"
  say ""
fi

say "Done. Save files were not touched."
[ "$BAD" = 1 ] && exit 2
exit 0
