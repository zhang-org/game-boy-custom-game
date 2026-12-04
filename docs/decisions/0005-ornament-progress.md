# 0005: Ornament progress (claims record slots 21-22)

Date: 2026-12-03 · Status: accepted

Replaces the "21-22 free" row of [0004](0004-record-slots.md). The rest of 0004 still applies.

## Decision
- **One ornament per game, upgraded Bronze (1) → Silver (2) → Gold (3).** A tier never goes down.
- **Levels unlock in order inside a game:** Easy is always open, Medium needs Bronze, Hard needs Silver.
- **Goals:** a level game earns tier L+1 for a good enough result at level L (Easy = Bronze, Medium = Silver,
  Hard = Gold). Jingle Flap uses score thresholds 25 / 50 / 100 at any level, and one run can earn several
  tiers. All goals and their texts live in one table, `GOALS` in `gba/src/sb_progress.cpp`; games call
  `sb::progress::report_result(game, level, value)` from their results code.
- **Handover:** "earned" is what the player has achieved, "awarded" is what Adam and Charly have handed over
  on the map. Earned > awarded means a handover is pending. Awarded never goes above earned.

## Storage
Two extra records (`sb::extra_score` / `sb::set_extra_score`), used as bit fields in the score, like slot 23.
0 means nothing yet, so new and older saves need no conversion and the save version stays the same.

| Slot | Bits | What |
|---|---|---|
| 21 | 2g..2g+1 | earned tier of game g (0-13 for the 7 games) |
| 22 | 2g..2g+1 | awarded tier of game g (bits 0-13) |
| 22 | 14 | intro seen |
| 22 | 15 | ending seen |
| 22 | 16-20 | hidden golden present 0-4 found |
| 22 | 21+2i..22+2i | snowman i's outfit (4 snowmen, outfit 0-3) |

Bits 29-31 of slot 22 stay 0, so the number stays positive. Slots 21-22 are written with
`sb::set_extra_score()`, which saves any value, so slot 22 can go down (a snowman outfit cycling back to 0).
Never use `submit_extra` on these slots: it only saves a higher number. Tiers still never go down in play.

## Changing it
Add a new decision file. Moving these bits means converting old saves in `save_init()`.
