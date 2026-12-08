#!/bin/sh
# Christmas Park gift cards: every start opens the main menu (decision 0115).
# config/.noAutoStart already stops Onion from opening the last game. But if the
# power goes while the GameSwitcher (MENU in a game) is open, Onion would open
# that again: its flag stays on the card. Does nothing with auto-resume on.
D=/mnt/SDCARD/.tmp_update
[ ! -f "$D/config/.noAutoStart" ] || rm -f "$D/.runGameSwitcher"
