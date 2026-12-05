# 0036: "Change level" in the pause menu

Date: 2026-12-05 · Status: accepted (Adam, Preview 4 playtest notes)

(Numbered 0036 to stay clear of the 0031-0035 files other round 5 branches may be adding.)

## Decision
- **The pause menu (`sb::game_pause()`, `sb_ui.h`)** of a game with a level chooser reads:
  **Continue / Change level / How to play / Quit to map**. Games with no chooser keep
  **Continue / How to play / Quit to map**.
- **Which games:** the ones whose rounds start from `sb::mode_menu()` or `sb::level_menu()`: Sled Dash,
  Show Jumping (both the arena and Cross-country) and Snowball Fight. Ping Pong already had the same item in its own
  pause menu (`pingpong_pause()`), with the same name, in the same place. Jingle Flap, Star Climb and Ice Fishing have
  no chooser, so they don't show it.
- **Name: "Change level".** Adam asked for something better than "Game selection". "Change level" is short, says
  what happens in plain words, and is what Ping Pong already uses, so all four games read the same. The choosers of
  Sled, Show Jumping and Snowball also list modes (Endless, Cross-country, Team 3v3), but most of their entries are
  Easy / Medium / Hard, so "Change level" still reads right there; "Change mode" would read wrong for the levels,
  and "Level select" / "Choose mode" are longer without being clearer.
- **What it does:** it ends the round exactly like Quit to map (whatever Quit keeps, it keeps: Sled's and Snowball's
  Endless scores still count, an unfinished level or round awards nothing), then the game's chooser opens again
  with the cursor on the mode and level being played (the game's remembered choice). B in the chooser goes to the
  map, as it always did.
- **How it works:** `game_pause()` shows the item once this run of the game has started a round from
  `level_menu()` / `mode_menu()` (they set the flag when A starts a round). `game_intro()`, `game_intro_pages()` and
  `set_controls_pages({}, nullptr)` (a game starting or ending) clear it. Picking it makes `game_pause()` return true
  (leave the round) and `sb::change_level_chosen()` return true once. Each game with a chooser does its usual quit
  bookkeeping, then asks `change_level_chosen()` and goes back to its chooser loop instead of the map: a few lines in
  `horse.cpp`, `sled.cpp` and `snowball.cpp`.
- **How-to pages:** the Pause page of those three games lists it ("Start: Pause / Change level / How to play"),
  like Ping Pong's.

## Why
Adam's Preview 4 notes: switching difficulty meant quitting to the map and walking back in.
