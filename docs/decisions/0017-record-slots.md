# 0017: Record slots, second round (replaces 0009)

Date: 2026-12-04 · Status: accepted

Replaces [0009](0009-record-slots.md) (and so 0004 and 0002). It also replaces the win-tally design that Snowball Fight's branch (#65) wrote up as its own "0013-win-tallies" file, which never reached `main`: the tallies now live in record slots, packed, as described below. The ornament bits in slots 21-22 stay exactly as [0005](0005-ornament-progress.md) describes them. The cartridge memory map ([0007](0007-dev-sram-area.md)) doesn't change.

## Why
After preview 2, Adam decided on 2026-12-04 how four more records work:
- **Show Jumping:** the Accumulator format gets its own records, best points per level, separate from the Course (fewest faults, then time) and Endless.
- **Ice Fishing:** keep the best total score, and also save the **biggest single fish**.
- **Ping Pong:** each difficulty's record is **the person with the most total wins** on it ("Hard: Ella 12 wins"). This replaces the best-margin record.
- **Snowball Fight:** Battle Royale's record per level is **the person with the most wins** there, like Ping Pong. Team 3v3 keeps its win count; Endless keeps hits.

"The most wins" needs a win count for every person on every level: 10 people x 3 levels, for two games. Adam asked for these to be packed into a few record slots. Phase 0 left only 29-31 free, so the save grows again.

## The save
- `sb::extra_record_count` grows from 32 to **52**. `save_data` is now 984 bytes. A `static_assert` keeps it under 1024 (two copies live at SRAM 0 and 1024), so at most 2 more slots could ever be added without moving the copies.
- The save version goes from `SNOWBRY5` to **`SNOWBRY7`**. (`SNOWBRY6` was only ever in preview builds of #65, with a different layout.)
- **Older saves are not converted.** As in 0009, an older version starts fresh and its Sled Dash ghosts are erased with it. Nobody has the gift yet; Adam decided this on 2026-12-04. The dev log shows `EV reset older_save` when it happens.
- The save now lives in EWRAM (`BN_DATA_EWRAM_BSS`), and `save_init()` reads one copy at a time, so a bigger save doesn't take IWRAM or stack (DEVELOPMENT_NOTES section 10).
- Use the names in `sb::record_slot` (`gba/include/sb_save.h`), never bare numbers.

## Slots

| Slot | Name in `sb::record_slot` | Game | What's stored |
|---|---|---|---|
| 0-2 | `PINGPONG_FIRST` + level | Ping Pong Pals | the level's **win leader**: the most wins anyone has there, and who (see Win tallies). Until Ping Pong's change lands, the best match result. |
| 3-5 | `SLED_FIRST` + course | Sled Dash | main mode: best time per course, `1000000 - hundredths` (unchanged) |
| 6-8 | | (retired) | Pony Gallop: never reuse |
| 9 | `FISHING_BEST` | Ice Fishing | best score (unchanged) |
| 10-11 | | (retired) | the old Ice Fishing's Medium and Hard records: never reuse |
| 12-14 | `CATCH_FIRST` + level | Gift Tower | best score per level (unchanged) |
| 15-17 | `SNOWBALL_FIRST` + level | Snowball Fight | Battle Royale: the level's **win leader** (see Win tallies). Until Snowball Fight's change lands, the best place. |
| 18-20 | `HORSE_FIRST` + level | Show Jumping | the Course format: best round per level (unchanged) |
| 21 | `PROGRESS_EARNED` | (internal) | ornament tiers earned (bit field, decision 0005) |
| 22 | `PROGRESS_STATE` | (internal) | ornament tiers handed over and story flags (bit field, decision 0005) |
| 23 | `HOWTO_FLAGS` | (internal) | instructions-read flags, one bit per game |
| 24 | `SLED_ENDLESS` | Sled Dash | Endless: best score |
| 25 | `SNOWBALL_ENDLESS` | Snowball Fight | Endless: best score (hits) |
| 26 | `SNOWBALL_TEAM_WINS` | Snowball Fight | Team 3v3: number of wins. A counter, written with `set_extra_score()`. |
| 27 | `HORSE_ENDLESS` | Show Jumping | Endless: best score |
| 28 | `PLAY_COUNTS` | (internal) | play counters for "most played", packed (as in 0009) |
| 29-31 | `HORSE_ACCUM_FIRST` + level | Show Jumping | **new:** the Accumulator format: best points per level. The game encodes points and time in one number (higher = better) and turns it into text itself. |
| 32 | `FISHING_BIGGEST` | Ice Fishing | **new:** the biggest single fish anyone has landed, and who. The game encodes which fish in the number (higher = bigger) and turns it into text itself. |
| 33-40 | `SNOWBALL_WINS_FIRST` | Snowball Fight | **new:** win tally `SNOWBALL_ROYALE`: everyone's Battle Royale wins per level (packed, below) |
| 41-48 | `PINGPONG_WINS_FIRST` | Ping Pong Pals | **new:** win tally `PINGPONG`: everyone's wins per level (packed, below) |
| 49-51 | `FIRST_FREE` | free | claim one in a new decision file |

The rules from 0002 still apply: a higher number is better, 0 means no record yet, and a change to the save layout bumps the save version.

## Win tallies ("the person with the most wins")
- **Counts:** a tally has 8 slots. Person `c`'s count on level `l` is number `i = l * 10 + c` (0-29), in slot `first + i / 4`, bits `7 * (i % 4)` to `+6`. Bits 28-31 stay 0, so the number stays positive. A count stops at **127**.
- **Leader:** the game's level slot (`PINGPONG_FIRST` / `SNOWBALL_FIRST` + level) holds the most wins anyone has on that level, with that person's name, like any other record. So the map, the High scores screen (and its details page) and the ornament card show it through the game's `best_text` with no new code ("Hard 7 wins by Bo").
- **Ties:** whoever got there first keeps the lead. Someone takes it over only by winning more.
- A leader slot whose score isn't its holder's real count (written by an older build, or by `SB_TEST_LONG_RECORDS`) counts as no leader, and the next win replaces it.

| Tally (`sb::win_tally`) | Counts in | Leader in |
|---|---|---|
| 0 `SNOWBALL_ROYALE` | 33-40 | 15-17 |
| 1 `PINGPONG` | 41-48 | 0-2 |

### How a game uses it (`gba/include/sb_save.h`)
1. When the player wins a level: `bool record = sb::record_win(tally, level, sb::player_character());`. It adds the win, updates the leader and saves. It returns true when the player holds the record now (took the lead or added to it): show "NEW RECORD!".
2. `sb::win_leader(tally, level)` gives the leader (`character`, -1 if nobody, and `wins`); `sb::win_count(tally, level, character)` gives one person's count (for "Ella on Hard: 3 wins").
3. Never write the leader slot or the tally slots directly.

## Play counters, reset
Unchanged from 0009: slot 28's packing, `count_play()`, `play_count()`, `most_played_game()`, and `sb::save_reset_all()` (Settings > Reset progress).

## Changing it
Add a new decision file. A team that needs another slot takes one of 49-51 in a new file. Never reuse a retired slot. A third win tally would need 8 more slots, which no longer fit under 1024 bytes: pack it differently or move the save copies first.
