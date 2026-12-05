# 0027: Star Climb camera and feel: zoomed out, gentler bounce, no toys or snowballs

Date: 2026-12-05 · Status: accepted (Adam's stage 4 plan, from the Preview 3 playtest) · Replaces the "Play", "Toys", "Always reachable" numbers and "How to play" parts of [0021](0021-star-climb.md). The rest of 0021 (name, zones, ornaments by height, the record, retired slots 12-14) still holds.

## Why
Adam: you couldn't see far enough above you, the bounce was a bit fast, and the enemies and snowball throwing were "a little too much" because you couldn't see them coming.

## Decision
- **Zoomed out to about 3/4.** The character sprite is scaled to 0.75 (`ZOOM`, the affine matrix it already had for squash and spin). Platforms are 24 px wide (were 30; `PLATFORM_HALF` 12), the jack-in-the-box is smaller (lid 9 px above the shelf, where the art draws it), the reindeer and the workshop floor stay as they were. The playfield is still the middle 144 px.
- **Metres follow the zoom:** 2 m every 15 px (7.5 px a metre, was 10). A bounce is about 7 m, as before, so a height in metres means about the same climb and the goals still fit.
- **Lower on the screen:** while you rise, the camera keeps your feet 24 px below the middle (was 4). You see about two bounces above you (was about 1.2). The platform you bounced from still stays on screen after a miss (at most 24 + 52 = 76 px below the middle; a `static_assert` guards it).
- **Gentler bounce, same reach.** Every feel still lifts the feet the same height (`JUMP_HEIGHT` 52 px, about 50 px frame by frame):

| Feel (`climb_feel`) | Gravity | Bounce | Spring | Up and down | Was |
|---|---|---|---|---|---|
| A Normal | 0.124 | 3.59 | 5.79 | 0.97 s | 0.83 s |
| B Snappy | 0.16 | 4.08 | 6.57 | 0.85 s | 0.73 s |
| C Floaty | 0.0955 | 3.15 | 5.08 | 1.1 s | 0.95 s |

  Steering is scaled with the zoom (about 0.85x: Normal top speed 2.1 px/frame, was 2.5), so it feels the same against the smaller world. The reindeer still tows you about 84 m (5.25 px/frame for 2 s). A spring is about 18 m.
- **No toys and no snowball.** Soldiers, imps, grumpy clouds, stomping, knock-downs, the blinking safe time and the snowball are gone, with their art (`climb_soldier`, `climb_imp`, `climb_cloud`, `climb_snowball`, `climb_marks`). **The controls are just Left/Right.** A only starts the climb from "Get ready" (Left or Right do too); in the climb it does nothing.
- **Landing reach:** the feet land within 6 px either side of their middle (`FOOT_HALF`), about the scaled body's edge, so a near-touch of a platform's end counts.
- Scoring, the scenery, springs, the reindeer, ornaments and the record are unchanged.

## Always reachable, harder with height (replaces 0021's numbers)
- The chain promise is the same: shelves and movers that stay, each at most `MAX_GAP` = **40 px** above the one before (`JUMP_HEIGHT` - 12; the dev ROM still checks every gap). Gingerbread, cloud puffs and spare shelves are never part of it.
- A chain shelf with a jack-in-the-box is at most `SPRING_MAX_GAP` = **35 px** above the one before, so its lid (9 px higher) is at most 44 px up, about 8 px under the top of a bounce (a `static_assert` keeps it within `JUMP_HEIGHT` - 8). Below the lid's top the box doesn't stop you, so the shelf beside it is always landable too.
- At the start, the shelves under "Get ready! / Press A" keep to the sides, so no shelf runs through the words.
- After a gap over 30 px the next chain platform is at most 72 px round the wrap from the last one, 44 px at the biggest gap. From 300 m that allowance widens by 1 px every 10 m, until from 580 m it can be anywhere (a full-speed steer covers about 80 px before the feet drop to the next surface at the biggest gap).
- With height `m` in metres, the toys' job is now done by the platforms:
  - Gaps: 12-21 px at 0 m, 28-40 px from 400 m (were 16-28 to 36-54 px by 650 m, before the zoom).
  - Moving trains and sleds: from 40 m, 10% of chain steps up to 55% (from 625 m), 0.5 to 1.7 px/frame (1.7 from 840 m). Any gap can now be a mover.
  - Gingerbread between chain platforms: from 80 m, 15% up to 45% (from 440 m).
  - Cloud puffs between: from 120 m, 15% up to 30%.
  - Spare shelves (the safety net): 60% below 100 m, gone by 460 m.
  - New: a **gingerbread twin** level with the next chain platform, somewhere else, from 250 m (10%, up to 30% from 650 m): look before you land.
  - Springs on 6-8% of plain shelves and a reindeer at most every 250 m from 120 m, as before.

## Bot heights (for the goals)
`CLIMB_AUTOPILOT` 1 / 2 / 3 (weak / average / strong; aim and reaction kept in screen pixels and frames, so the smaller platforms count against them as they would against a person). Before: Preview 3 (`main` at 3d441b2, 300 000 frames). After: this decision, 2 x 1 200 000 frames each (two start timings). The bot aims for a jack-in-the-box's lid when it can reach it and for the shelf under it otherwise; an earlier version only tried the lid, got stuck bouncing in place under a high one and dropped those climbs from its numbers. Every after run's climbs now add up to its whole length (the longest climb is about 11 000 frames). The bots see every platform, so they don't gain from the bigger view; people will.

| Bot | | Climbs | Median | 120 m | 150 m | 400 m | 750 m | 900 m |
|---|---|---|---|---|---|---|---|---|
| 1 weak | before | 193 | 174 m | 69% | 60% | 13% | 1% | 0% |
| | after | 1332 | 141 m | 56% | 48% | 16% | 2% | 0% |
| 2 average | before | 85 | 504 m | 95% | 92% | 60% | 22% | 14% |
| | after | 493 | 622 m | 94% | 92% | 82% | 27% | 7% |
| 3 strong | before | 67 | 489 m | 93% | 91% | 66% | 34% | 28% |
| | after | 406 | 749 m | 99% | 99% | 95% | 50% | 16% |

More of the after climbs (share reaching each height): weak 130 m 53%, 550 m 9%, 800 m 1%; average 500 m 75%, 550 m 67%, 600 m 55%, 800 m 19%; strong 550 m 86%, 600 m 80%, 800 m 37%.

- Silver (400 m) is now easier for the average and strong bots (82% and 95%, were 60% and 66%); for the weak bot it is about the same (16%, was 13%). Gold (750 m) is a little easier (average 27%, was 22%; strong 50%, was 34%). Without toys, nothing knocks a good climber off, and the bots only miss through aim and reaction.
- Bronze at 150 m is a bit harder for the weak bot (48%, was 60%). The weak bot is very sensitive to its 9-frame reaction lag.
- **Proposed goals (the integrator sets `GOALS`):** Bronze **120 m** (the weak bot's share goes back to 56%, near its old 60%). For Silver and Gold, either keep **400 / 750 m** (easier than before, in the spirit of Adam's "a little too much"), or use **550 / 800 m** to keep the bots' old shares (average 67% / 19%, weak 9% / 1%, strong 86% / 37%). The bots see every platform, so people get more out of the bigger view than the bots do.

## How to play (decision 0018 wording)
| Page | Labels | Tip |
|---|---|---|
| Bounce | `+  Move` / `edges wrap round` | You bounce by yourself. Don't fall! |
| Platforms | `Box  big jump` / `Cookie  breaks` / `Cloud  once only` | A reindeer gives you a free ride up! |
| Pause | `Start  Pause` / `How to play` | The higher you climb, the harder it gets. |

The Throw page is gone. Then the shared ornament card (its goal comes from `GOALS`). The results box shows the height and the best (the "Toys knocked out" line is gone).

## Testing
- Unchanged switches: `-DSB_TEST_GAME=3`, `-DCLIMB_TEST_START=<metres>`, `-DCLIMB_AUTOPILOT=1|2|3` (now logs `climb: run N end height H frames F springs S`). Dev ROM: R calls a reindeer.
- Dev log: `EV climb zone|ornament|reindeer|fell ...`; `EV climb fell <m> m <s>s springs <n> reindeer <n>` and `EV climb fell_detail last_land <m> m next_gap <px>`. Shots: `climb_ready`, `climb_spring`, `climb_reindeer`, `climb_zone`, `climb_results` (`climb_stomp` and `climb_knocked` are gone).

## Changing it
Add a new decision file. The chain promise (`MAX_GAP` at most `JUMP_HEIGHT` - 12) and the on-screen promise (`CAM_FEET` + `JUMP_HEIGHT` < 80) must hold for any change to the feel, the zoom or the generator.
