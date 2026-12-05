# 0021: Star Climb, the Toy Workshop's endless jumper (replaces Gift Tower)

Date: 2026-12-05 · Status: accepted (Adam's stage 3 plan) · Replaces Gift Tower's part of [0008](0008-game-redesigns.md); retires record slots 12-14 of [0017](0017-record-slots.md)

## Decision
Game slot 3 (`sb::GAME_CLIMB`, the Toy Workshop on the map) is now **Star Climb**, our own Christmas endless vertical platform-jumper. Gift Tower is gone (code, art and its `gift_sleigh` variant). The genre and the bounce-and-wrap mechanic are borrowed; every sprite, enemy, level piece and sound is our own (`tools/art/make_climb.py`).

- **Name:** "Star Climb" (title and short title), at the "Toy Workshop" (the place name is unchanged). `GAME_CATCH` stays as an alias of `GAME_CLIMB` until `sb_progress.cpp`'s self-test moves over.
- **Play:** your character bounces by themselves. Left/Right steers (quick to start, quicker to turn round, eases off when you let go), and the playfield wraps: off one side, back on the other. A throws a snowball straight up. Fall off the bottom of the screen: the climb is over.
- **Screen:** the playfield is the middle 144 px (x -72..71). Side panels: left "Height" and "Next" (the next ornament and the height that earns it), right "Best" (height and name) and a gold star.
- **Platforms:** toy shelves (snowy once you're outside), toy trains and flying sleds that slide side to side, gingerbread that breaks under you (no bounce), cloud puffs (one bounce), jack-in-the-box springs (about a screen high) and now and then a reindeer that tows you up for 2 s (about 84 m, safe from toys).
- **Toys:** wind-up soldiers (march on a shelf), snow imps (hover, swaying) and grumpy snow clouds (drift across; 2 snowballs). Touching one from the side or below knocks you sideways, away from it: 14 frames without steering or landing, then 1.5 s of blinking safety. Landing on top stomps it and bounces you higher. A snowball knocks out a soldier or an imp.
- **Scenery by height:** the workshop (0 m), the rooftops (120 m), the clouds (350 m), the stars (700 m). The backdrop fades from one to the next with a yellow notice ("Rooftops!").

## Always reachable, harder with height
- Every bounce lifts the feet about **68 px** (`JUMP_HEIGHT`, all three feels).
- The level is built as a **chain** of platforms that stay: shelves and movers. Each one is at most **54 px** (`MAX_GAP`) above the one before, so there's always a platform within reach with room to spare. The dev ROM checks every gap (`CHECK FAIL climb gap ...`).
- Gingerbread, cloud puffs and the spare shelves are extras between them, never part of the chain. A puff is gone once used: if it were a link, missing the next platform would drop you below a gap you can't jump. The bots found exactly that soft lock.
- **Nothing solid you can't see:** a platform is gone once its surface is below the bottom of the screen. A soldier goes with his shelf. Falling back from a missed jump, the platform you came from is still on screen (at most 72 px below the middle).
- After a big gap (over 40 px) the next chain platform is at most 72 px round the wrap from the last one (44 px at the biggest gap), so there's time to steer there. With the wrap, nothing is ever more than 72 px away.
- With height `m` in metres:
  - Gaps go from 16-28 px (0 m) to 36-54 px (650 m on).
  - Moving platforms from 40 m (10%, up to 35%), faster with height (0.5 to 1.4 px/frame).
  - Cloud puffs (extras) from 120 m (15% of gaps, up to 30%).
  - Gingerbread decoys from 60 m (15%, up to 40% of gaps).
  - Spare shelves fade out by 450 m.
  - Toys from 100 m (5% of chain steps, up to 22%, never closer than 4 steps apart): soldiers from 100 m, imps from 180 m, clouds from 350 m.
  - Springs on 6-8% of plain shelves.
  - A reindeer at most every 250 m, from 120 m.

## Ornaments and records
- **Ornaments by height at any time**, like Jingle Flap's score: `report_result(GAME_CLIMB, 0, metres)`, so one climb can earn several tiers. The game asks `tier_for_result()` as you climb and pops up "BRONZE!" when you pass a goal. It's saved when the climb ends (or you quit).
- **Proposed goals** (`GOALS` in `sb_progress.cpp`, set by the integrator): `goal_kind::SCORE`, **150 / 400 / 750**, "Reach 150 m" / "Reach 400 m" / "Reach 750 m". These are just past the rooftops, in the clouds and among the stars.
- The bots' share of climbs that reach each goal (`CLIMB_AUTOPILOT`, 300 000 frames each, 182 / 90 / 63 climbs):

| Bot | Median | 150 m | 400 m | 750 m |
|---|---|---|---|---|
| 1 weak | 188 m | 65% | 12% | 2% |
| 2 average | 455 m | 81% | 55% | 21% |
| 3 strong | 517 m | 88% | 63% | 38% |
- **The record is the best height in metres**, kept in the game's own best score (`sb::submit_score(GAME_CLIMB, metres, character)`, `best_score(GAME_CLIMB)`). `climb_best_text()` shows it as "523 m by Adam" (compact: "523 m  Adam") on the map, the High scores screen and the ornament card. No new slot: Gift Tower never wrote that one.
- **Record slots 12-14** (`record_slot::CATCH_FIRST`, Gift Tower's best score per level) are **retired: never reuse them**. Old values there are ignored. The save version stays `SNOWBRY7`, and older saves need nothing.

## How to play (decision 0018 wording)
| Page | Labels | Tip |
|---|---|---|
| Bounce | `+  Move` / `edges wrap round` | You bounce by yourself. Don't fall! |
| Throw | `A  Snowball` / `straight up` | Hit toys, or land on top of them! |
| Platforms | `Box  big jump` / `Cookie  breaks` / `Cloud  once only` | A reindeer gives you a free ride up! |
| Pause | `Start  Pause` / `How to play` | The higher you climb, the harder it gets. |

Then the shared ornament card.

## Testing
- Prototype variant `climb_feel` (dev ROM Variants page): A Normal, B Snappy (heavier, quicker), C Floaty. All three bounce the same height, so the level is the same.
- `-DSB_TEST_GAME=3` boots straight into it. `-DCLIMB_TEST_START=<metres>` starts that high. In the dev ROM, R during a climb calls a reindeer.
- `-DCLIMB_AUTOPILOT=1|2|3` is a weak / average / strong bot. It plays climb after climb and logs `climb: run N end height H frames F toys T hits K`.
- Dev log: `EV climb zone|ornament|reindeer|knocked|fell ...`, and `EV climb fell_detail ...` (the gap above the last bounce). Shots: `climb_ready`, `climb_spring`, `climb_stomp`, `climb_knocked`, `climb_reindeer`, `climb_zone`, `climb_results`.

## Changing it
Add a new decision file. The level's promise (chain gap at most `MAX_GAP`, below `JUMP_HEIGHT`) must hold for any change to the feel or the generator.
