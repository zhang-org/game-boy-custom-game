# 0016: The mode picker is one list with a header per mode; how-to pages show the game at the top left

Date: 2026-12-04 · Status: accepted (Adam, stage 2 playtest notes) · Replaces the "Mode picker" bullet of [0008](0008-game-redesigns.md)

(Numbered 0016 to stay clear of the 0010-0015 files other open PRs may be adding.)

## Decision
- **Mode picker (`sb::mode_menu()`, `sb_ui.h`):** every playable option of a game is in ONE vertical list, grouped under a blue header per mode. No more `< Battle Royale >` row with Left/Right. For example:
  - Snowball Fight: **Battle Royale** Easy / Medium / Hard, **Team 3v3** Easy / Medium / Hard, **Endless** Play.
  - Sled Dash: **Time Trial** Easy / Medium / Hard, **Endless** Play.
  - Show Jumping: **Show jumping** Easy / Medium / Hard, **Cross-country** Play.
- **How it behaves:**
  - Up/Down move through the entries, skipping the headers, and wrap around. A starts, B goes back.
  - Locked levels (the `LOCKED` mode, the one with ornaments) are greyed out with "locked"; A on one explains what opens it.
  - The cursor starts on the game's remembered mode and level (the highest open one the first time and whenever a new one opens, as in `level_menu()`).
  - The goal box under the list follows the highlighted entry: the next ornament goal for the `LOCKED` mode, the mode's name and note for the others.
  - A list taller than the room above the goal box scrolls (red arrows at the right; 6 rows fit from tile row 3). Snowball Fight's 10 rows scroll; Sled Dash and Show Jumping (6 rows) don't.
- **Same API:** `mode_menu(game, modes, mode, level, tile_x, tile_y)` and `game_mode { name, levels, note }` are unchanged, so no game file changed. A `NONE` mode now shows "Play" (was "Start"). The box may grow up from `tile_y` to tile row 3 if the list needs it.
- **Single-mode games** keep `sb::level_menu()`, the plain Easy / Medium / Hard list.
- **How-to pages (`sb_controls.h`):** each page's topic is the header of the big panel on the right; the title bar's left shows the game's short name, the same on every page of the game and on the ornament card (`game_info::short_title` in `sb_games.cpp`: "Snowball", "Ping Pong"). Jingle Flap and Ping Pong get it without edits to their files.

## Why
Adam's checkpoint playtest (2026-12-04): the mode row hid the other modes' levels, so he wanted every option visible at once with headers; and the page topic at the top left was easy to miss because everything else is in the panel.
