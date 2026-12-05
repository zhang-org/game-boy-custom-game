# 0013: Win tallies, "the person with the most wins" records

Date: 2026-12-04 · Status: accepted

Adds to [0009](0009-record-slots.md) (record slots). Everything in 0009 still holds, except what slots 15-17 store (below). The cartridge memory map ([0007](0007-dev-sram-area.md)) doesn't change.

## Why
Adam decided on 2026-12-04 (after his second Snowball Fight playtest) that a Battle Royale record should be **the person with the most wins on each level**, e.g. "Hard: Bo 7 wins", not the best placing. He wants Ping Pong's records to work the same way later. That needs a win count for every person on every level: 10 people x 3 levels per game, which doesn't fit in record slots.

## The save
- `save_data` gets `wins[2][3][10]`: one byte per game (tally), level and person. The save is now 724 bytes, still under the 1024 a copy may use.
- The save version goes from `SNOWBRY5` to **`SNOWBRY6`**. As in 0009, an older save isn't converted: it starts fresh (Adam's rule, nobody has the gift yet).
- Tallies (`sb::win_tally` in `gba/include/sb_save.h`):

| Tally | Game | Shown in |
|---|---|---|
| 0 `SNOWBALL_ROYALE` | Snowball Fight, Battle Royale | slots 15-17 (`SNOWBALL_FIRST` + level) |
| 1 `PINGPONG` | Ping Pong Pals (free for its change to "most wins") | slots 0-2 (`PINGPONG_FIRST` + level), once Ping Pong uses it |

- Counts stop at 255.

## How a game uses it
1. When the player wins a level: `int wins = sb::add_win(tally, level, sb::player_character());` (saved).
2. Then `sb::submit_extra(slot for that level, wins, sb::player_character())`. The slot now holds the most wins anyone has on that level and who has them, so the map, the High scores screen and the ornament card show it with no new code. It returns true when the player took the lead or added to it ("NEW RECORD!").
3. On a tie, whoever got there first keeps the slot. Someone takes it over only by winning more.
4. `sb::win_count(tally, level, character)` reads one person's count (the result box shows yours).

## Slots 15-17 now
`SNOWBALL_FIRST` + level holds the **most Battle Royale wins** one person has on that level (it was 9 - best place). Snowball Fight shows it as "Hard 7 wins by Bo". Team 3v3 (slot 26, a win counter) and Endless (slot 25, best hits) don't change.

## Changing it
Add a new decision file. Another game that wants a tally takes the next index and grows `win_tally_count`, with a save version bump.
