# 0116: MENU on Onion's screens opens the options, not the game

Date: 2026-12-07 · Status: accepted (Adam, for v0.8.1) · Adds to [0115](0115-boot-to-main-menu.md).

Adam: MENU on the Onion screen opened the game's overlay (the GameSwitcher) instead of the options with "Refresh roms". People who add their own games need those. In a game, MENU is good as it is: it gets you out.

- **On Onion's screens, MENU opens the options**, with "Refresh roms" in a game list. A double press no longer resumes the last game.
- **In a game nothing changes:** MENU opens the GameSwitcher, holding it goes back to the menu.
- It's `keymap.json` in `tools/miyoo/card-files/.tmp_update/config/`. On the Miyoo: Apps, Tweaks, Button shortcuts, "MainUI: Menu button...".
