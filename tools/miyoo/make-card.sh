#!/bin/bash
# Makes a ready-to-gift Christmas Park SD card from an Onion setup folder.
#
# Usage: tools/miyoo/make-card.sh <Onion setup folder> <SD card or empty folder> --rom <christmas_park.gba> [--keep-gbc] [--multiplayer <folder>] [--check]
#   --keep-gbc  also copy Roms/GBC/pingpong.gbc (the old Ping Pong)
#   --multiplayer  the folder multiplayer/park/build/card/ChristmasPark: opening the game then first
#               shows Single-player / Multi-player (decision 0119). Give it with --check too.
#   --check     copy nothing: compare a card made before with the folder. Use it
#               after taking the card out and in again, before its first start.
#
# The card must be empty and FAT32. This never formats or deletes anything on it
# and never changes the setup folder. What isn't copied: card-leave-out.txt.
# What is added (favourite, Recents, menu options): the folder card-files.
# See docs/miyoo-setup.md. Change make-card.ps1 (Windows) together with this.

HERE="$(cd "$(dirname "$0")" && pwd)"
say()  { printf '%s\n' "$*"; }
die()  { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
export LC_ALL=C COPYFILE_DISABLE=1      # (no ._ files)

SRC=""; DST=""; ROM=""; KEEPGBC=0; CHECK=0; MULTI=""
while [ $# -gt 0 ]; do
  case "$1" in
    --rom)      [ $# -ge 2 ] || die "--rom needs a file name"; ROM="$2"; shift 2 ;;
    --keep-gbc) KEEPGBC=1; shift ;;
    --check)    CHECK=1; shift ;;
    --multiplayer) [ $# -ge 2 ] || die "--multiplayer needs a folder"; MULTI="$2"; shift 2
                [ -f "$MULTI/park_libretro.so" ] && [ -f "$MULTI/park.sh" ] || die "'$MULTI' is not the multiplayer build (multiplayer/park/build.sh makes it)." ;;
    -h|--help)  sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    -*)         die "unknown option: $1 (try --help)" ;;
    *)          if [ -z "$SRC" ]; then SRC="$1"; elif [ -z "$DST" ]; then DST="$1"; else die "too many names: '$1' (put names with spaces in quotes)"; fi; shift ;;
  esac
done
[ -n "$SRC" ] && [ -n "$DST" ] && [ -n "$ROM" ] || die "give the setup folder, the card and --rom <christmas_park.gba> (try --help)"

# --- the three names --------------------------------------------------------
[ -d "$SRC" ] || die "'$SRC' is not a folder."
[ -d "$DST" ] || die "'$DST' is not a folder. Is the SD card in?"
SRC="$(cd "$SRC" && pwd -P)" && DST="$(cd "$DST" && pwd -P)" || die "can't open the folders."
for F in .tmp_update/runtime.sh .tmp_update/config RetroArch/.retroarch/retroarch.cfg Emu/GBA/launch.sh miyoo/app; do
  [ -e "$SRC/$F" ] || die "'$SRC' is not an installed Onion setup: $F is missing."
done
[ ! -e "$SRC/miyoo/app/.tmp_update/install.sh" ] || die "Onion's installer hasn't run in '$SRC' yet. Use a folder copied from a card that has been started once."
[ -f "$ROM" ] || die "ROM file '$ROM' not found."
case "$(basename "$ROM")" in *dev*) die "'$ROM' looks like the dev ROM. Use christmas_park.gba." ;; esac
[ "$(dd if="$ROM" bs=1 skip=178 count=1 2>/dev/null | od -An -tx1 | tr -d ' \n')" = 96 ] || die "'$ROM' is not a GBA ROM."

HOMEDIR="$(cd "$HOME" 2>/dev/null && pwd -P)"
case "$DST" in /|/Users|/Volumes|/home|/root|/System*|/Library*|/Applications*|"$HOMEDIR") die "'$DST' is not an SD card." ;; esac
case "$HOMEDIR/" in "$DST"/*) die "'$DST' is not an SD card." ;; esac
[ "$DST" -ef "$SRC" ] && die "the card and the setup folder are the same folder."
case "$DST/" in "$SRC"/*) die "the destination is inside the setup folder." ;; esac
case "$SRC/" in "$DST"/*) die "the setup folder is inside the destination." ;; esac

# An SD card (the top of a disk) must be FAT32: the Miyoo reads nothing else.
if [ "$(cd "$DST/.." && pwd -P)" = /Volumes ]; then
  FS="$(mount | awk -v d=" on $DST (" 'index($0, d) { s = substr($0, index($0, d) + length(d)); sub(/[,)].*/, "", s); print s }')"
  [ -n "$FS" ] || die "'$DST' is not a mounted disk. Is the SD card in?"
  [ "$FS" = msdos ] || die "this card is '$FS', not FAT32. Format it as FAT32 first (docs/miyoo-setup.md)."
  if command -v diskutil > /dev/null && ! diskutil info "$DST" | grep -q 'FAT32'; then die "this card is FAT, but not FAT32. Format it as FAT32 first (docs/miyoo-setup.md)."; fi
fi

THEME="3DS mini by MarsTaco"
WORK="$(mktemp -d)" && [ -d "$WORK" ] || die "no temporary folder."
trap 'rm -rf "${WORK:?}"' EXIT
list() { (cd "$1" && find . -mindepth 1 -type "$2") | sed 's|^\./||' | sort; }    # $2: f or d
computer_extras() { grep -Evi '(^|/)(\._[^/]*|\.DS_Store)$|^(\.Spotlight-V100|\.Trashes|\.fseventsd|\.TemporaryItems|\.DocumentRevisions-V100|\.apdisk|System Volume Information|\$RECYCLE\.BIN)(/|$)'; }
if [ "$CHECK" = 0 ] && [ -n "$(ls -A "$DST" | computer_extras)" ]; then
  say "On it now:"; ls -A "$DST" | computer_extras | head -n 10
  die "'$DST' is not empty. Nothing was changed. Use an empty card, or erase this one yourself first."
fi

# --- what to copy -----------------------------------------------------------
grep -Ev '^(#|[[:space:]]*$)' "$HERE/card-leave-out.txt" | tr -d '\r' > "$WORK/out" && [ -s "$WORK/out" ] || die "card-leave-out.txt is missing (it belongs next to this script)."
[ "$KEEPGBC" = 1 ] || echo '^Roms/GBC/(.*/)?pingpong[^/]*$' >> "$WORK/out"
[ -z "$(find "$SRC" -type l | head -n 1)" ] || die "the setup folder has symbolic links, which FAT32 can't hold."
list "$SRC" f | grep -Evi -f "$WORK/out" > "$WORK/files"
list "$SRC" d | grep -Evi -f "$WORK/out" > "$WORK/dirs"
[ "$(wc -l < "$WORK/files")" -gt 500 ] || die "the setup folder looks incomplete (under 500 files)."

BADNAME="$(cat "$WORK/files" "$WORK/dirs" | grep -E '[\\:*?"<>|]|[. ]$|[. ]/' | head -n 3)"
[ -z "$BADNAME" ] || die "FAT32 can't hold these names: $BADNAME"
TWICE="$(cat "$WORK/files" "$WORK/dirs" | tr 'A-Z' 'a-z' | sort | uniq -d | head -n 3)"
[ -z "$TWICE" ] || die "these names differ only in capitals, which FAT32 can't hold: $TWICE"
[ -z "$(find "$SRC" -type f -size +4194303k | head -n 1)" ] || die "a file in the setup folder is 4 GB or more: too big for FAT32."

# --- what to add ------------------------------------------------------------
# All of it is put together in $WORK/add first, laid out like the card.
ADD="$WORK/add"; mkdir "$ADD"
[ -f "$HERE/card-files/Roms/favourite.json" ] || die "the folder card-files is missing (it belongs next to this script)."
cp -R "$HERE/card-files/." "$ADD/" || die "could not read card-files."
# The consoles in the Games menu. One the setup doesn't have comes from its Package Manager, copied like that does it.
for E in FC SFC GB GBC GBA ATARI PSX; do
  if [ ! -f "$SRC/Emu/$E/config.json" ]; then
    P=""; for X in "$SRC"/App/PackageManager/data/Emu/*/Emu/"$E"/config.json; do [ -f "$X" ] && P="${X%/Emu/*}" && break; done
    [ -n "$P" ] || die "the console $E is neither in the setup's Emu folder nor in its Package Manager."
    cp -R "$P/." "$ADD/" || die "could not read '$P'."
  fi
  R="$E"; [ "$E" != PSX ] || R=PS
  mkdir -p "$ADD/Roms/$R/Imgs"
done
# The theme, unpacked as Onion's ThemeSwitcher does it
ZIP="$SRC/Themes/$THEME.zip"
if [ -f "$ZIP" ]; then
  mkdir -p "$ADD/Themes"; unzip -q "$ZIP" "$THEME/*" -d "$ADD/Themes" || die "could not unpack '$ZIP'."
  { md5 -q "$ZIP" 2>/dev/null || md5sum < "$ZIP" | cut -d' ' -f1; } > "$ADD/Themes/$THEME/md5hash"
  # the scroll bar under the main menu's icons (decision 0126)
  if command -v ffmpeg > /dev/null && command -v ffprobe > /dev/null; then sh "$HERE/scroll-icons.sh" "$ADD/Themes/$THEME/skin" > /dev/null || die "could not add the scroll bar to the theme."
  else say "Note: no ffmpeg on this computer, so the main menu gets no scroll bar (decision 0126)."; fi
fi
[ -f "$ADD/Themes/$THEME/config.json" ] || [ -f "$SRC/Themes/$THEME/config.json" ] || die "the theme '$THEME' is not in the setup folder."
[ ! -f "$HERE/christmas_park.png" ] || cp "$HERE/christmas_park.png" "$ADD/Roms/GBA/Imgs/christmas_park.png" || die "could not read christmas_park.png."
# Christmas Park always starts at its title screen: one more line in Onion's launch script for GBA games
mkdir -p "$ADD/Emu/GBA"
awk '{ print } NR == 1 { print "sh /mnt/SDCARD/.tmp_update/startup/christmas_park_title.sh \"$1\"" }' "$SRC/Emu/GBA/launch.sh" > "$ADD/Emu/GBA/launch.sh" || die "could not read Emu/GBA/launch.sh."
if [ -n "$MULTI" ]; then # the Single-player / Multi-player screen comes first; it answers whether to go on with the GBA game. The last line: Settings > Multi-player in the GBA game (0125)
  mkdir -p "$ADD/ChristmasPark"; cp "$MULTI"/* "$ADD/ChristmasPark/" || die "could not read '$MULTI'."
  awk '{ print } NR == 2 { print "sh /mnt/SDCARD/ChristmasPark/park.sh \"$1\" || exit 0" } END { print "\n[ ! -f /tmp/park/multi ] || exec sh \"$0\" \"$1\"" }' "$ADD/Emu/GBA/launch.sh" > "$WORK/launch" && mv "$WORK/launch" "$ADD/Emu/GBA/launch.sh" || die "could not change launch.sh."
fi
chmod 755 "$ADD/Emu/GBA/launch.sh"
find "$ADD" \( -name '._*' -o -name .DS_Store \) -type f -exec rm -f {} +
list "$ADD" f > "$WORK/addfiles"; list "$ADD" d > "$WORK/adddirs"

# Files this script or setup-card.sh writes itself, so they differ from the setup folder.
cat > "$WORK/ours" <<'LIST'
.tmp_update/config/battery/exitAt
.tmp_update/config/battery/warnAt
.tmp_update/startup/christmas_park_guard.sh
RetroArch/.retroarch/retroarch.cfg
Roms/GBA/GBA_cache6.db
Roms/GBA/christmas_park.gba
Saves/CurrentProfile/saves/currentTime.txt
cachefile
system.json
LIST
CFG=RetroArch/.retroarch/retroarch.cfg
HOTKEYS="input_load_state_btn input_save_state_btn input_toggle_fast_forward_btn"
ONLYGAME=1; grep -Ei '^Roms/GBA/[^/]*\.(gba|zip|7z|bin)$' "$WORK/files" > /dev/null && ONLYGAME=0

# retroarch.cfg as it must be on the card
want_cfg() {
  awk -v keys="$HOTKEYS" '
    BEGIN { n = split(keys, k, " ") }
    { cr = ($0 ~ /\r$/) ? "\r" : ""
      if ($0 ~ /^[ \t]*autosave_interval[ \t]*=/) { print "autosave_interval = \"5\"" cr; next }
      for (i = 1; i <= n; i++) if ($0 ~ "^[ \t]*" k[i] "[ \t]*=") { print k[i] " = \"nul\"" cr; next }
      print }' "$SRC/$CFG"
}
# The setup's own volume, brightness and language, with our theme, sound on and Wi-Fi off. Without this file a new
# Miyoo starts with its factory settings. (Onion keeps these per device, in config/system.) active_theme is left
# out on purpose: at the first start Onion sees the difference and applies the theme itself (labels, icons).
want_system() {
  S="$SRC/system.json"
  [ -f "$S" ] || S="$(ls -t "$SRC"/.tmp_update/config/system/*.json 2>/dev/null | head -n 1)"
  [ -f "$S" ] && sed -e 's/\("wifi":[[:space:]]*\)[0-9][0-9]*/\10/' -e 's/\("mute":[[:space:]]*\)[0-9][0-9]*/\10/' \
    -e "s|\(\"theme\":[[:space:]]*\"\)[^\"]*\"|\1/mnt/SDCARD/Themes/$THEME/\"|" "$S"
}
want_system | grep -qF "\"/mnt/SDCARD/Themes/$THEME/\"" || die "the setup folder has no Miyoo settings with a theme (system.json, or a file in .tmp_update/config/system)."
# The gift's Miyoo settings once more, for startup/christmas_park_settings.sh: Onion's own settings per Miyoo (config/system)
# would otherwise beat system.json on a Miyoo that used this card before (decision 0131). "card" changes with every card version.
mkdir -p "$ADD/.tmp_update/config/christmas_park"
want_system > "$ADD/.tmp_update/config/christmas_park/system.json" || die "could not write the gift's settings."
hash() { md5 -q "$1" 2>/dev/null || md5sum < "$1" | cut -d' ' -f1; }
{ hash "$ROM"; [ -z "$MULTI" ] || hash "$MULTI/park_libretro.so"; hash "$ADD/.tmp_update/config/christmas_park/system.json"; } | tr -d '\n' > "$ADD/.tmp_update/config/christmas_park/card"
list "$ADD" f > "$WORK/addfiles"; list "$ADD" d > "$WORK/adddirs"
# Onion's swap file without what was in the memory of the Miyoo the folder came from
want_swap() {
  SIZE="$(wc -c < "$SRC/cachefile" | tr -d ' ')"
  dd if="$SRC/cachefile" bs=4096 count=1 2>/dev/null; dd if=/dev/zero bs=4096 count=$((SIZE / 4096 - 1)) 2>/dev/null
}

# --- check a finished card --------------------------------------------------
check_card() {
  say "Checking every file ..."
  BADS=0
  bad() { BADS=$((BADS + 1)); [ "$BADS" -gt 10 ] || say "  WRONG: $*"; }
  while IFS= read -r D; do [ -d "$DST/$D" ] || bad "folder $D is missing"; done < <(cat "$WORK/dirs" "$WORK/adddirs")
  cat "$WORK/ours" "$WORK/addfiles" > "$WORK/notsame"; grep -vxF -f "$WORK/notsame" "$WORK/files" > "$WORK/same"
  while IFS= read -r F; do cmp -s "$SRC/$F" "$DST/$F" || bad "$F"; done < "$WORK/same"
  while IFS= read -r F; do cmp -s "$ADD/$F" "$DST/$F" || bad "$F"; done < "$WORK/addfiles"
  want_cfg | cmp -s - "$DST/$CFG" || bad "$CFG"
  cmp -s "$ROM" "$DST/Roms/GBA/christmas_park.gba" || bad "Roms/GBA/christmas_park.gba"
  tr -d '\r' < "$HERE/christmas_park_guard.sh" | cmp -s - "$DST/.tmp_update/startup/christmas_park_guard.sh" || bad "the save guard"
  [ "$(cat "$DST/.tmp_update/config/battery/warnAt") $(cat "$DST/.tmp_update/config/battery/exitAt")" = "20 5" ] || bad "the battery options"
  [ ! -f "$SRC/cachefile" ] || want_swap | cmp -s - "$DST/cachefile" || bad "cachefile"
  want_system | cmp -s - "$DST/system.json" || bad "system.json"
  [ "$ONLYGAME" = 0 ] || cmp -s "$HERE/GBA_cache6.db" "$DST/Roms/GBA/GBA_cache6.db" || bad "the game list"
  # nothing else on it
  cat "$WORK/files" "$WORK/ours" "$WORK/dirs" "$WORK/addfiles" "$WORK/adddirs" | sort -u > "$WORK/all"
  { list "$DST" f; list "$DST" d; } 2>/dev/null | computer_extras | sort > "$WORK/there"
  while IFS= read -r F; do bad "$F shouldn't be there"; done < <(comm -13 "$WORK/all" "$WORK/there")
  # (Onion would show a game's ._ file as a game; only the top folder's are the Mac's own business)
  DOTS="$(find "$DST" -mindepth 2 -name '._*' -type f 2>/dev/null | grep -cv "^$DST/\.")"
  DOTS=$((DOTS + $(find "$DST/.tmp_update" -name '._*' -type f | wc -l)))
  [ "$DOTS" = 0 ] || bad "$DOTS hidden ._ files from the Mac"
  [ "$BADS" = 0 ] || die "$BADS things are wrong. Don't gift this card. Erase it and make it again (another card or reader, if it happens twice). (A card that has been started in a Miyoo always differs.)"
  say "All $(wc -l < "$WORK/same" | tr -d ' ') copied files are the same, and so is the rest."
}
if [ "$CHECK" = 1 ]; then check_card; exit 0; fi

# --- room -------------------------------------------------------------------
NEED="$(cd "$SRC" && tr '\n' '\0' < "$WORK/files" | xargs -0 stat -f %z 2>/dev/null | awk '{ n += int(($1 + 32767) / 32768) * 32 } END { print n + 0 }')"
[ "$NEED" -gt 0 ] || NEED="$(cd "$SRC" && tr '\n' '\0' < "$WORK/files" | xargs -0 stat -c %s | awk '{ n += int(($1 + 32767) / 32768) * 32 } END { print n + 0 }')"
NEED=$((NEED + $(wc -l < "$WORK/dirs") * 32 + 100000))
FREE="$(df -Pk "$DST" | awk 'NR == 2 { print $4 }')"
[ "$FREE" -ge "$NEED" ] || die "not enough room: $((NEED / 1024)) MB needed, $((FREE / 1024)) MB free. Nothing was changed."

# --- copy -------------------------------------------------------------------
say "From: $SRC"
say "To:   $DST"
say "Copying $(wc -l < "$WORK/files" | tr -d ' ') files, about $((NEED / 1024)) MB. A card takes a few minutes ..."
while IFS= read -r D; do mkdir -p "$DST/$D" || die "could not make the folder $D"; done < "$WORK/dirs"
set -o pipefail
grep -vxF cachefile "$WORK/files" | sed 's|^|./|' | (cd "$SRC" && tar -cf - -n -T -) | (cd "$DST" && tar -xmf -) || die "copying failed. Erase the card yourself and try again."
if [ -f "$SRC/cachefile" ]; then want_swap > "$DST/cachefile" || die "could not write cachefile"; fi
(cd "$ADD" && tar -cf - .) | (cd "$DST" && tar -xmf -) || die "could not write the added files."
want_system > "$DST/system.json" || die "could not write system.json"
date +%s > "$DST/Saves/CurrentProfile/saves/currentTime.txt"        # (the Miyoo has no clock of its own)
if [ "$ONLYGAME" = 1 ]; then cat "$HERE/GBA_cache6.db" > "$DST/Roms/GBA/GBA_cache6.db" || die "could not write the game list"; fi
want_cfg > "$DST/$CFG" || die "could not write $CFG"
say ""
/bin/bash "$HERE/setup-card.sh" "$DST" --rom "$ROM" > "$WORK/setup" || { cat "$WORK/setup"; die "setup-card.sh failed."; }
# On FAT32 macOS still adds a ._ file to each file it writes. The card was empty, so all of them are ours.
find "$DST" -mindepth 1 -name '._*' -type f -exec rm -f {} + 2>/dev/null
sync
check_card
say ""
say "Left out: old games, saves, lists and logs."
say "Menu: every start opens the main menu, never a game; MENU there opens the options (Refresh roms); Christmas Park starts at its title screen; Christmas Park is the only favourite; Recents tab on; theme $THEME; battery percentage on; menu music off. Consoles: $(ls "$DST/Emu" | tr '\n' ' ')"
say "Changed: RetroArch autosave every 5 s; MENU+L2, MENU+R2 (load, save state) and MENU+R (fast forward) off; Wi-Fi off on a new Miyoo (a Miyoo that had it on keeps it, decision 0135); battery icon below 20%, save and exit at 5%; save guard installed."
say "Done. Eject the card, put it back in and run the same command with --check at the end. Then it's ready."
