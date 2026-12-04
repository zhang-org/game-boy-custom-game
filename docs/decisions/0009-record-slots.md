# 0009: Record slots for the big run (replaces 0004)

Date: 2026-12-04 · Status: accepted

Replaces [0004](0004-record-slots.md) (and so [0002](0002-record-slots.md)). The ornament bits in slots 21-22 stay exactly as [0005](0005-ornament-progress.md) describes them. The cartridge memory map ([0007](0007-dev-sram-area.md)) doesn't change.

## Why
Five games are being redesigned at once ([0008](0008-game-redesigns.md)), and some of them gain modes with their own high scores (Endless, Team). Every team needs its slots before it starts, so the slots are fixed here, once, and no two teams ever pick the same one.

## The save
- `sb::extra_record_count` grows from 24 to **32**. `save_data` is now 664 bytes; a `static_assert` keeps it under 1024 (two copies live at SRAM 0 and 1024).
- The save version goes from `SNOWBRY4` to **`SNOWBRY5`**.
- **Older saves are not converted.** An older version just starts fresh, and its Sled Dash ghosts are erased with it (so a ghost never outlives its best time). Nobody has the gift yet; Adam decided this on 2026-12-04. The conversion code for versions 1-3 is gone too. The dev log shows `EV reset older_save` when it happens.
- Use the names in `sb::record_slot` (`gba/include/sb_save.h`), never bare numbers.

## Slots

| Slot | Name in `sb::record_slot` | Game | What's stored |
|---|---|---|---|
| 0-2 | `PINGPONG_FIRST` + level | Ping Pong Pals | best match result per level (unchanged) |
| 3-5 | `SLED_FIRST` + course | Sled Dash | main mode: best time per course, `1000000 - hundredths` (unchanged) |
| 6-8 | | (retired) | Pony Gallop: never reuse |
| 9 | `FISHING_BEST` | Ice Fishing | best score (one record: the new game has no levels) |
| 10-11 | | (retired) | the old Ice Fishing's Medium and Hard records: never reuse. The old game keeps writing 9-11 until its rewrite lands. |
| 12-14 | `CATCH_FIRST` + level | Gift Tower | best score per level |
| 15-17 | `SNOWBALL_FIRST` + level | Snowball Fight | Battle Royale: best result per level |
| 18-20 | `HORSE_FIRST` + level | Show Jumping | main mode: best round per level |
| 21 | `PROGRESS_EARNED` | (internal) | ornament tiers earned (bit field, decision 0005) |
| 22 | `PROGRESS_STATE` | (internal) | ornament tiers handed over and story flags (bit field, decision 0005) |
| 23 | `HOWTO_FLAGS` | (internal) | instructions-read flags, one bit per game. It no longer means "the last slot". |
| 24 | `SLED_ENDLESS` | Sled Dash | Endless: best score (distance + gate bonus) |
| 25 | `SNOWBALL_ENDLESS` | Snowball Fight | Endless: best score (hits) |
| 26 | `SNOWBALL_TEAM_WINS` | Snowball Fight | Team 3v3: number of wins. A counter, so it's written with `set_extra_score()`, not `submit_extra()`. |
| 27 | `HORSE_ENDLESS` | Show Jumping | Endless: best score |
| 28 | `PLAY_COUNTS` | (internal) | play counters for "most played", packed (below) |
| 29-31 | `FIRST_FREE` | free | claim one in a new decision file |

The rules from 0002 still apply: a higher number is better, 0 means no record yet, and a change to the save layout bumps the save version.

## Play counters (slot 28)
- Game `g`'s counter is in bits `4g..4g+3`: 7 games use bits 0-27, so the number stays positive.
- The map counts one play each time a game is started through its door (`count_play()` in `run_exit_action()`, `world_map.cpp`). Games don't count themselves.
- When a counter would go past 15, every counter is halved, rounded up (so a game that was played never drops back to 0), and counting goes on. The counters are relative: good enough for "your most played game", not for exact totals.
- API (`sb_save.h`): `sb::count_play(game)`, `sb::play_count(game)`, `sb::most_played_game()` (the highest counter, the lowest game id on a tie, or -1 if nothing has been played).

## Reset
`sb::save_reset_all()` erases the main save area (SRAM 0-2047) and the Sled Dash ghosts (4096-18687), then starts a new save as on a fresh cartridge. The dev ROM's own areas (dev settings, variants, snapshots) are left alone. It's for Settings > Reset progress (team P); the caller then goes back to the intro.

## Changing it
Add a new decision file. A team that needs another slot takes one of 29-31 in a new file. Never reuse a retired slot.
