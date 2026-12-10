# 0131: The gift's Miyoo settings win once per Miyoo and card version

Date: 2026-12-09 · Status: accepted (Adam)

## Problem
Charly put the v2.1.0 card zip on his card, and the theme didn't come with it. He had deleted the files on his card but not formatted it.

Onion keeps a settings file for each Miyoo in `.tmp_update/config/system/<id>.json` (the theme, volume, brightness, sleep timer, Wi-Fi and menu keys), and copies it over the card's `system.json` at every start. Windows doesn't show that folder, because Onion marks it hidden, so deleting the visible files left it behind. His Miyoo's old settings then beat the gift's.

The zip itself was right: a card made fresh with `make-card.sh` is identical to it.

## Decision
- `make-card.sh` and `make-card.ps1` also write the gift's settings (the same as `system.json`) to `.tmp_update/config/christmas_park/system.json`, plus a version stamp in `.tmp_update/config/christmas_park/card`. The stamp is the md5 of the ROM, of the multiplayer core and of those settings.
- `card-files/.tmp_update/startup/christmas_park_settings.sh` runs at every start, after Onion has loaded its per-Miyoo settings. The first time a card version starts on a Miyoo, it:
  - copies the gift's settings back,
  - removes that Miyoo's own start volume,
  - re-applies the theme's icons,
  - saves the settings as that Miyoo's own,
  - notes in `done-<id>` that it's done.
- Later changes made on that Miyoo stay until the next card version. That's the "once per Miyoo per version" Adam chose.
- Gift settings belong in `tools/miyoo/card-files/` or in make-card's `want_system`. A setting changed by hand on one Miyoo never reaches the zip.
- The READ ME for a card zip says to format the card (deleting the files isn't enough). The script handles it when someone doesn't.
- Card zips are made with `make-card.sh` into an empty folder and then zipped, instead of patching an older zip.
