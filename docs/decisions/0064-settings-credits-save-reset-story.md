# 0064: Settings menu: Credits, Title screen, Save & exit, Reset story

Date: 2026-12-06 · Status: accepted (Adam's v0.6.1 playtest) · **Replaces:** the Settings part of [0008](0008-game-redesigns.md) ("for now only Reset progress ... erases everything"), and the Reset progress behaviour described in [0009](0009-record-slots.md), [0017](0017-record-slots.md), [0018](0018-howto-wording-king-bait-stand-ins.md), [0040](0040-ping-pong-ma-long.md) and [0048](0048-living-town-2.md) (those slots are now cleared by Reset story, see below). Builds on PR #129 (High scores opens after the map closes).

Adam: "Reset progress should be changed to reset story, so this should not affect high scores at all ... In the settings, above the Reset story, the first things should be Credits ... Title screen should be under the settings too. There should also be a Save & exit."

## The menus
- **Start menu:** Ornaments, High scores, Change character, Settings, (Dev in the dev ROM), Close. "Title screen" moved into Settings.
- **Start > Settings:** **Credits**, **Title screen**, **Save & exit**, **Reset story**, Back (`settings_menu()` in `world_map.cpp`, items `settings_item`). Each one closes the map first and runs in `run_exit_action()`, like Ornaments and High scores.

## Credits
- Plays only the last part of the ending: everyone walking along the snow while the credits roll (`sb::play_credits()` in `sb_ending.cpp`, the same `credits_roll()` the ending uses). Holding A speeds it up, as in the ending; **B or START leaves early** (only here: the real ending still plays to the end).
- Always available, from the first day (it's the first item). It reads and writes no progress: the ending isn't marked seen, nothing is saved.
- Afterwards the map comes back with the player on the same cell, facing the same way.

## Title screen
- Unchanged behaviour, just moved: the title, character select, then the map.

## Save & exit
- Every change is already written to SRAM the moment it happens: `save_write()` copies straight into cartridge SRAM with `bn::sram` (nothing is buffered or deferred in the ROM). Save & exit calls `save_write()` once more anyway, then shows a screen: **"Saved! Your progress is safe. You can switch off now, or press MENU to go back to the Miyoo."** A or B goes on to the title screen (then character select and the map).
- A GBA game **can't close the emulator**. On the Miyoo Mini Plus (Onion OS, gpSP or mGBA under RetroArch) the emulator copies the game's SRAM into the save file (`Saves/CurrentProfile/saves/<core>/<rom name>.srm`) **when the game is closed**, and sometimes every few seconds if RetroArch's "SRAM autosave interval" is on. So, to be sure the file is written:
  - press **MENU** (Onion's GameSwitcher closes the game and saves), then switch off or pick another game; or
  - **hold POWER** in the game (Onion saves and shuts down); or
  - from RetroArch's menu, close content / quit.
  - Don't pull the battery or force a reboot right after playing without one of these: the last SRAM writes may not reach the file.
- Optional on the Miyoo: in RetroArch, Settings > Saving > **SRAM Autosave Interval** (e.g. 10 s) also writes the file while playing.

## Reset story (was Reset progress)
- Asked twice, "No" first both times: **"Reset story? Play the story again? Your high scores stay."** (No, keep it / Yes, play again), then **"Are you really sure? Ornaments, presents and the whole story start over."** (No! / Yes, start over).
- `sb::save_reset_story()` (`sb_save.cpp`) clears these extra record slots in one save write (written twice so both copies agree):

| Slot | What resets |
|---|---|
| 21 `PROGRESS_EARNED` | every ornament tier earned (so Medium and Hard lock again) |
| 22 `PROGRESS_STATE` | every ornament handed over (the tree is bare again), intro seen, ending seen (no star), presents 1-5, the 4 snowman outfits |
| 23 `HOWTO_FLAGS` | each game's first-time controls pages show again |
| 33 `FISHING_KING` | King of the Pond: bait, times caught, the trophy over the igloo |
| 34 `PRESENTS_MORE` | presents 6-10 |
| 35 `PINGPONG_MALONG` | Ma Long: announced, beaten (the golden paddle), his win count |
| 36 `AIDEN_SNOWMAN` | Aiden's snowman's hat, scarf and nose |
| 37 (`SANTA_HAT`, decision 0058) | the Santa hat from Cherry: the whole slot, whatever its bits mean (`sb::story_extra_slot`) |

- The map also forgets what it remembers in RAM (`forget_map_state()`: hint rotation, outfits told, Cheng's jog, the cats ...). Then the title, character select, and the map plays the intro as on a new cartridge.
- **Kept:** every best score (`best[]`), every record slot (Ping Pong, Snowball, Show Jumping per level, Ice Fishing best, every Endless best, Team 3v3 wins), the win tallies, the play counters ("most played"), music on/off, the last character, and the old Sled Dash ghost area.
- Ma Long's win count and the King's catch count reset even though they're counts: they drive story moments (the trophy walk-up, the paddle scene) and aren't shown on the High scores screen. The dev progress check also requires "beaten" and "wins > 0" to agree.
- **Ornaments must be won again.** Earned tiers are only ever set by `progress::report_result()` after a finished round; nothing works them out from the kept records, so a kept 99999 doesn't give Gold back. (The self-test checks this.)
- Story slots claimed later must be added to `save_reset_story()`'s list.
- `save_reset_all()` (erase everything) is gone; the dev ROM's Presets > New save (`dev_new_save()`) still makes a blank save.

## Tests
- `SB_PROGRESS_SELFTEST`: the "reset:" checks now set records, a win tally, play counters, a how-to flag, slot 37 and a fake ghost byte, reset the story, and check that the story is gone, the records/tallies/counters/ghost area are kept (also after a reload), and that an ornament is only earned again by a new result.
- Dev tour: 17 steps (new `credits` and `save_exit` steps; `title` goes through Settings; `settings` opens Reset story and answers No). Clean result: `17/17 steps ok, 0 stuck`.
