# 0023: Sled Dash: 3-heart levels to a finish line, one score for every mode, no ghost

Date: 2026-12-05 · Status: accepted (Adam, stage 3 refining questions) · Changes what record slots 3-5 of [0017](0017-record-slots.md) hold and retires the Sled ghost range of [0007](0007-dev-sram-area.md); the rest of both still applies

## Why
Adam, 2026-12-05: keep Easy / Medium / Hard, but "they shouldn't be time-based at all": you have 3 hearts and you just have to make it to the bottom of the hill, and "we just like the idea of you hitting a finish". The ornaments go by level again. Endless stays for the high score, without the streak: gates give a standard amount, every 10th gate is special, jumps give more than gates and the character does a trick. This replaces the stage 2 Time Trial (fixed courses, best time, ghost; decision 0008's Sled section) and the x20 streak cap idea.

## The game
- **Modes** (`sb::mode_menu`, decision 0016): **Downhill** (Easy / Medium / Hard, with the ornament locks) and **Endless** ("High score only").
- **Hearts:** 3 in both modes. A crash (tree, rock, snowman, log) costs a heart and most of your speed (as before). The 3rd crash is a wipeout.
- **Levels:** a ride to a **finish line** at the bottom of the hill. Crossing it clears the level: the banner, "Finish!", the rider cheers, sparkles. **Bronze = clear Easy, Silver = clear Medium, Gold = clear Hard.** The game reports `1` to `award_ornament()` for a clear, so the goal row is `AT_LEAST { 1, 1, 1 }`, "Reach the finish on Easy / Medium / Hard". No timer.
- **Random every ride:** each run lays out a new hill from its own seed, from the level's row in `LEVELS` (`sled.cpp`): length, speed and difficulty tiers. The Endless section generator (stage 2) is shared: sections with a safe line, obstacles kept off it. A level's last 300-600 px is a run-in of wide gates and the finish banner at exactly the level's length.

| Level | Length | Top speed (px/frame) | Tiers |
|---|---|---|---|
| Easy | 480 m | 2.0 → 2.3 | 0 → 1 |
| Medium | 600 m | 2.5 → 3.1 | 2 → 4 |
| Hard | 720 m | 3.0 → 3.8 | 4 → 6 |
| Endless | no end | 2.1 → 4.0 (+0.15 every 150 m) | +1 every 240 m, up to 6 |

Higher tiers: narrower gates, less room beside the safe line, forests (tier 1+), chutes and double logs (tier 2+). Each level takes about 37 s.

- **No brake.** B does nothing. With hearts and no timer, holding a brake would make every level a slow, safe crawl.
- **Ramps** still throw you far enough to always clear the log.

## Scoring (levels and Endless)
No streak, no multiplier.

| What | Points | Why |
|---|---|---|
| Distance | 1 per metre (10 px) | about 12 a second at the start, 24 at Endless's top speed |
| Gate (between the poles) | 20 | about 20 m of riding; slalom gates are 25-30 m apart, so riding every gate roughly doubles what the distance gives |
| Golden gate (every 10th gate laid out) | 100 | five gates. A gold and white pole with a star pennant, a sparkle and its own sound. 1-2 per level |
| Jump (ramp) | 50 | two and a half gates. About one section in six is a jump: 1.5-2 per level against 14-24 gates, 4-7 per Endless run |

In the air the rider does a **trick**, picked at random (never the same twice in a row): **Spin** (a full turn), **Flip** (head over heels), **Barrel roll** (sideways roll), **No hands!** (stands up, arms in the air). They're poses of the sled and rider sprites through an affine matrix (`trick_pose()`), no new art.

## Bot numbers (the tuning)
`SLED_BOT_LOOP`, 30 runs per cell. The bots dodge what they see ahead and react late like people: weak 14 frames and 80 px of look-ahead, ignores gates; average 9 frames, 120 px; strong 5 frames, 160 px, chases every gate.

| Bot | Easy cleared | Medium cleared | Hard cleared | Endless median score (p75, best) |
|---|---|---|---|---|
| weak | 100 % | 53 % | 7 % | 1488 (1791, 2547) |
| average | 100 % | 100 % | 60 % | 2750 (3270, 5218) |
| strong | 100 % | 97 % | 83 % | 4091 (4605, 8918) |

Median score of a cleared run: Easy 744 / 799 / 949, Medium 879 / 1079 / 1179, Hard 1004 / 1234 / 1439 (weak / average / strong). Gates and jumps are 35 % (weak) to 50 % (strong) of a score.

## Records
| Slot (`sb::record_slot`) | Holds |
|---|---|
| 3-5 `SLED_FIRST` + level | **the best score of a run that reached the finish** (higher = better; wipeouts and quits don't count). Was `1000000 - best time in hundredths`. |
| 24 `SLED_ENDLESS` | Endless best score (unchanged; quitting from the pause menu still keeps the score) |

- Like Ping Pong's change in 0017, the slots keep their number and change meaning. There's no save version bump and no conversion. An old time value is always 900001 or more and would beat every new score, so `sled_forget_old_times()` sets such a slot to 0 when Sled Dash opens or its record text is read (`EV sled old best time cleared level <n>`).
- The High scores line reads "Hard 1234 by Adam".
- `SB_TEST_LONG_RECORDS` (in `world_map.cpp`) still writes an old-style time for slots 3-5. It should write a score (99999); until then Sled Dash clears it.

## The ghost is gone
The ghost code is removed from `sled.cpp`. The SRAM range **4096-18687** (0007's "Sled Dash ghosts") is no longer used by anything. `sb::save_reset_all()` and the older-save reset in `sb_save.cpp` still erase it (harmless, and it stays blank). A future user claims it in a new decision file that replaces 0007's table and can take the erase out.

## Changing it
Levels, speeds and point values live at the top of `sled.cpp` (`LEVELS`, `GATE_POINTS`...). The how-to pages say "+20", "+100", "+50" and "Every 10th gate": change them together. A new meaning for slots 3-5 needs a new decision file.
