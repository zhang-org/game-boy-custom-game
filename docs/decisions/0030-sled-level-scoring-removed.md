# 0030: Sled Dash: no score in the levels, Endless keeps the only record, obstacle looks, the WIPED OUT wipeout

Date: 2026-12-05 · Status: accepted (Adam, stage 4 plan, section 7) · Replaces the "Scoring (levels and Endless)" and "Records" parts of [0023](0023-sled-hearts-levels.md) and what [0017](0017-record-slots.md) says slots 3-5 hold; the rest of 0023 (hearts, levels, the random hill, tricks, no brake, no ghost) still applies

## Why
Adam, after playing Preview 3: in Easy, Medium and Hard (Downhill) "the points don't make any sense". A level is just: reach the finish with your hearts. Only Endless is about a high score. He also found the hill "mostly trees", and wanted the last crash to feel like a big moment.

## Levels: no points, no score
- **HUD:** hearts (top right) and "<n> m to go" (top left, where the score was). No score.
- **Gates** still stand on the safe line and still chime when you ride through. The **golden gate** (every 10th) still sparkles and plays its sound. A miss is silent. No "+20" / "+100" pop-ups.
- **Jumps:** the rider still does a trick and its name still pops up ("Flip!"). No "+50".
- **Results box:** "Finish!" with "Easy: made it, @@ left" (hearts left), or "Wipeout!" with "Easy: 320 of 480 m"; then "12 gates  2 tricks"; then each level's ornament ("Easy: Bronze", "Medium: reach the finish", "Hard: locked"). No score line, no "NEW RECORD!". A wipeout adds "Reach the finish to clear it!".
- **Ornaments** are unchanged: Bronze = reach the finish on Easy, Silver = Medium, Gold = Hard (`GOALS` in `sb_progress.cpp`: `AT_LEAST { 1, 1, 1 }`, "Reach the finish on Medium" and so on).
- Inside the game, a level still counts its metres (how far you got). `score()` of a level is just those metres; it is only logged in the dev ROM.

## Endless: unchanged scoring
A point per metre, +20 a gate, +100 a golden gate, +50 a jump, the HUD score, the pop-ups, "Faster!", the results box with "Score", "480 m  12 gates  2 tricks" and the best. Quitting from the pause menu still keeps the score.

## Records
| Slot (`sb::record_slot`) | Holds |
|---|---|
| 3-5 `SLED_FIRST` + level | **unused.** Nothing reads or writes them. Saves from Preview 3 may still hold a level's best score (or, from before stage 3, a time) there. There's no conversion and no save version bump. A future user must clear all three first (`set_extra_score(slot, 0)`) and claim them in a new decision file. |
| 24 `SLED_ENDLESS` | Endless best score: **Sled Dash's only record** |

- `sled_best_text()` (the doormat box, the High scores first page, "How am I doing?", the ornament card) gives the Endless best: "Endless 1234 by Adam" ("Endless 1234  Adam" compact). It goes through `level_record_text()` as a single level named "Endless", so the details page shows one "Endless" row.
- `sled_mode_record()` still returns the Endless record under the name "Endless", for the Endless ornament card ("Best: 1234  Adam").
- **High scores screen** (`show_high_scores()` in `world_map.cpp`): a mode line named the same as one of the game's level rows is not listed again. So Sled Dash has no row under "Other modes", and its details page shows "Endless" once. Other games are unaffected: their mode names ("Endless", "Team 3v3", "Biggest") never match their level names.
- `sled_forget_old_times()` is gone (it cleaned slots 3-5 for the stage 3 meaning). `SB_TEST_LONG_RECORDS` no longer writes slots 3-5.

## Obstacles: more looks, same hitboxes
Every obstacle is still a pine, snowy pine, rock, two rocks or snowman for the game: its type picks the hitbox (`obstacle_boxes`), and the layout code is unchanged. Each one now also has a **look** (`sled_obstacles` frame, stored in the item's `variant` bits 1-4):

| Hitbox | Looks |
|---|---|
| tree (14 px wide at the foot) | pine, snowy pine, **bush** (holly with berries), **snowy shrub** (twigs out of a drift), **stump** (sawn off, snow on the cut) |
| rock (18 px) | rock, **round boulder**, **flat rock**, **snowy rock** |
| two rocks, snowman | as before |

- `look_for()` picks a look from a hash of where the obstacle is and the run's seed. It doesn't use the hill's random numbers, so the sections, places and hitboxes come out exactly as before for the same seed. Out on the open hill about two trees in three become a bush, stump or shrub and about seven rocks in ten a boulder, flat or snowy rock. Forest rows and chute walls stay about two thirds trees. The banks at the edges (out of reach) are mostly trees, with the odd bush or stump.
- The new art is drawn on the old footprints (`make_sled.py`), with the trees' and rocks' 15 colours, so there's no new palette.
- Bot check: the same seeds give the same runs, crash for crash, before and after (see the PR).

## The wipeout scene (the last heart, levels and Endless)
1. **Slow motion:** the hill drifts to a stop and the snow falls at a third of its speed. The music stops.
2. **Black and white:** over half a second the hill, the obstacles, the gates, the sled, the tracks and the puffs fade to grey (per-palette grayscale). The rider keeps its colours, so it stays easy to see.
3. **The tumble:** the rider is thrown off down the hill and to the side, turning one and a quarter times in a slow arc with its shadow on the snow, lands with a puff of snow and a little bounce, and lies sprawled (arms and legs out).
4. **The stamp:** "WIPED OUT" in big red pixel letters (our own 5x7-grid lettering, drawn in `make_sled.py`, its own palette so it stays red) slams down from twice the size, squashes and shudders, with a new sting (`sfx_wipeout`, from `tools/music/sfx_sled.py`: a thud, then a falling minor arpeggio).
5. Then the normal results box.

It takes about 3 s. From the first second on, **A** skips ahead: to the stamp, and once the stamp is down, to the results. The pause menu waits until the results. The bot loop (`SLED_BOT_LOOP`) skips the scene. `end_wipe()` puts the colours back before the next run and before the map.

## How to play
The pages no longer show points for the levels. Points are on their own page, **Endless**:
- **Steer:** `+  Steer / through gates`. Tip: "Every 10th gate is gold."
- **Jump:** `+  Ramp / jump the log`. Tip: "Every jump is a trick!"
- **Hearts:** `+  Dodge / Crash  lose a @`. Tip: "Reach the finish before your hearts run out!" (The demo now dodges a bush and hits a boulder.)
- **Endless:** `Gate  +20 / Gold gate  +100 / Jump  +50`. Tip: "No finish line: faster and faster!"
- **Pause:** `Start  Pause / How to play`. Tip: "Quit Endless and your score still counts."

## Changing it
Point values stay at the top of `sled.cpp` (`GATE_POINTS`...): change them together with the Endless page. The wipeout timings are `WIPE_*` at the top of `sled.cpp`. A new look needs a frame in `make_sled.py` (on the footprint of the hitbox it stands in for) and a line in `look_for()`. A new use for slots 3-5 needs a new decision file.
