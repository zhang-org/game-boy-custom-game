#!/bin/sh
# Christmas Park gift cards: the gift's Miyoo settings (theme, sound, sleep...; Wi-Fi stays as the Miyoo had it) win once per Miyoo and card version (decision 0131).
# Why: Onion keeps a settings file per Miyoo in config/system/<id>.json and copies it over system.json at every start
# (runtime.sh load_settings), before this script runs. A Miyoo that ever ran Onion from this card (also a card whose files
# were deleted but not formatted: Onion's folders are hidden) would keep its old theme. So the first time this card
# version starts on a Miyoo, we put the gift's settings back, apply the theme's icons and save them as that Miyoo's own.
# Later changes made on that Miyoo stay, until a new card version (another "card" stamp from make-card).
D=/mnt/SDCARD/.tmp_update
C=$D/config/christmas_park
[ -f "$C/system.json" ] && [ -f "$C/card" ] || exit 0
ID="$("$D/bin/read_uuid" 2> /dev/null)"
[ -n "$ID" ] || exit 0
[ "$(cat "$C/done-$ID" 2> /dev/null)" != "$(cat "$C/card")" ] || exit 0
# Wi-Fi stays as this Miyoo had it (Adam, 2026-12-10): loading a new version must never cut it off the hotspot. Saved networks
# (/appconfigs/wpa_supplicant.conf) and SSH (.tmp_update/config/.sshState) are never touched here.
W="$(grep -o '"wifi":[[:space:]]*[0-9]*' /mnt/SDCARD/system.json 2> /dev/null | grep -o '[0-9]*$')"
cp -f "$C/system.json" /mnt/SDCARD/system.json || exit 0
[ -z "$W" ] || sed -i 's/\("wifi":[[:space:]]*\)[0-9]*/\1'"$W"'/' /mnt/SDCARD/system.json
mkdir -p "$D/config/system" && cp -f /mnt/SDCARD/system.json "$D/config/system/$ID.json"
rm -f "$D/config/.defaultVolume-$ID"                       # its own start volume would beat the gift's
[ ! -x "$D/bin/themeSwitcher" ] || "$D/bin/themeSwitcher" --reapply_icons > /dev/null 2>&1
cp -f "$C/card" "$C/done-$ID"
sync
