# 0089: Three save files, and a top 5 for every score

Date: 2026-12-06 · Status: proposed (Adam asked for both) · Replaces the SRAM map in [0007](0007-dev-sram-area.md) · Changes [0064](0064-settings-credits-save-reset-story.md)

**Files.** There are three, each with its own story, high scores, hats, last character and music setting. A save from v0.6.1 or older simply is File 1: it stays where it was and needs no conversion. All getters and setters in `sb_save.h` and `sb_progress` work on the file being played (`save_file()`).

**The screen** (`save_file_scene()` in `scenes.cpp`) comes after the title and before character select. Each card shows the last character played, ornaments hung (of 21, with a star once the ending has been seen) and presents found, or "New game". A plays, B goes back to the title, L erases a file after asking twice. (Select is the music switch everywhere, so it can't erase.) The cursor starts on the file played last.

**Settings > Save & exit** writes the save and goes straight to this screen, which then says "Saved! You can switch off now." Title screen and Reset story go to the title first. Switching files makes the map forget what it remembers (`forget_map_state()`).

**Top 5.** Every mode with a score keeps its five best runs (`score_board`); one person can be in it more than once, and an equal score goes below the one that was there first. `submit_score()` and `submit_extra()` keep it, so a game submits each run once. A record from before the top 5 gets its place when the file loads. Wins (Ping Pong, Battle Royale) are ranked from the win tallies. The High Scores screen is in 0090.

**SRAM (32 KB):**

| Bytes | Used by | What |
|---|---|---|
| 0 - 2047 | `sb_save.cpp` | File 1: two copies of `save_data`, 1024 bytes each |
| 2048 - 4095 | free | |
| 4096 - 6143, 6144 - 8191 | `sb_save.cpp` | Files 2 and 3, the same way |
| 8192 - 11263 | `sb_save.cpp` | The top 5 of each file: two copies of 512 bytes per file (tag `SBTOP501`) |
| 11264 - 11519 | `sb_save.cpp` | Which file was played last (tag `SBFILE01`) |
| 11520 - 18687 | free | The rest of the old Sled Dash ghost area |
| 18688 - 18943 | dev ROM only | Dev settings |
| 18944 - 19199 | dev ROM only | Prototype variants |
| 19200 - 27647 | dev ROM only | 4 snapshots of the played file's `save_data` (not its top 5) |
| 27648 - 32767 | free | |

0007's rules still hold: a new user takes a free range in a new decision file, every block has a tag and a check, and the gift ROM never touches the dev ranges.
