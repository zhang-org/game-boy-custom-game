# 0069: Big Hill round 3: forest banks built from pieces, friend's visits, tricks together, the helper goes round everything

Date: 2026-12-06 · Status: accepted (Adam's playtest of the skiing build)

Replaces:
- [0067](0067-skiing-round-2.md): section 3 (calm stretches), section 4's side paths (`sled_path` art), how the helper skis in (section 1) and how the leaders peel off and stop (section 5).
- [0065](0065-skiing-gateless-levels-hidden-endless.md): the teacher slowing to a stop and waving at the start; golden gates in Endless.
- [0034](0034-sled-missed-gates-and-family.md): the openings in the bank trees for the family at the sides.

Everything else in them still applies (gates in the levels, the skis and slot 39, the help-up's poses, who comes by).

## Why
Adam's notes: the snow paths looked drawn over the trees; Cherry vanished before she was off the path; the leaders at the start just stopped; the jumps together were always the same; the helper was still drawn over things; and obstacles were laid over the trees painted into the hill.

## 1. The forest banks
- The hill picture has no trees any more. `sled_hill.bmp` holds the snow and a set of bank pieces (40x64 px). `sled_bank.h` puts random pieces together just below the screen, in a map in RAM, mirrored on the right. `make_sled.py` checks that every piece joins the next one.
- A path is a piece with **no trees in the way**: a real gap. There are also clearings, and open snow below a level's finish.
- Nothing from the play area is laid on the banks, and obstacles are no longer laid half over each other. Hitboxes and the playable width are unchanged.
- Endless moves distances back by 16320 px (was 16384), so the pieces line up before and after.

## 2. Coming and going
- Everyone comes and goes on a path and is drawn until they're fully off the screen. A sledder uses one path in and one out, with a clearing between; a walker comes and goes on one path.
- The leaders at the start (Cherry; Charly, Billy and Bo for Cherry) all take the **same path out, in a line**. Ski Endless starts with 340 px of open snow (was 220) to give them room.

## 3. A friend's visit replaces the golden gates (Endless)
- Riding through **10 gates** brings a friend (`VISIT_GATES`). Misses don't count and don't reset it. Gates ridden while you wait count towards the next visit. The HUD shows "Friend 4/10", and nothing while a visit is due or on.
- The visit replaces the hill that isn't on screen yet, so it starts within a few seconds. If someone in the family was about to come by, they stay home.
- A **Together!** jump is +100, once a visit, and every gate after it is worth 10 more ("Together! +100", then "Gates now +20!"). Miss it and the friend leaves: no bonus, no raise, no trick, 10 more gates. Other jumps stay +50.
- Speed and difficulty stay what your distance says.

### Ramps (random)
| Setup | What |
|---|---|
| Side by side | two pairs of ramps, yours and theirs; the second is another chance, or a plain +50 |
| One big ramp | both of you on one wide ramp |
| Follow the leader | one ramp, the friend goes first |
| Three small jumps | quick hops side by side; the first two are plain +50 jumps, the third is the Together! |

None has a log behind it: riding past is safe.

### Tricks (random, never the same twice in a row)
Matching, high five, switch sides, mirror. Only the drawing changes: your real place, steering and hitbox don't. **Follow the leader only goes with matching and mirror** (the other two need you side by side). Switch sides becomes matching when there's no room on your other side.

## 4. The helper at a ski wipeout
- The game works out a way down from the top of the screen that misses everything, row by row, for the friend's whole drawn shape, and picks the nearest clear spot for you to land that has a way to it.
- A friend who is already skiing with you when you crash slows down with you and helps from there.
- If there were no way at all, you'd get up on your own. It never happened in the tests below.

## 5. Records
Endless's best score moves to **record slot 40**; slot 24 is retired, so every save starts Endless with no record. `FIRST_FREE` is 41. The save stays version 8 and nothing else in it changes.

## Budgets
`sled_fx`, `sled_puff` and `sled_track` now share `sled_course`'s palette (3 fewer). As Cherry, with her three leaders, the pause menu, every how-to page and the Select music notice: 14 of 16 sprite palettes, 117 of 128 sprites, 576 of 2048 BG tiles.

## Tests
Bots, 100 runs a level (cleared %, hearts lost on average):

| Bot | Easy before | Easy now | Medium before | Medium now | Hard before | Hard now |
|---|---|---|---|---|---|---|
| weak | 100 %, 0.34 | 100 %, 0.28 | 40 %, 2.36 | 37 %, 2.45 | 0 %, 3.00 | 0 %, 3.00 |
| average | 100 %, 0.06 | 100 %, 0.06 | 99 %, 0.42 | 99 %, 0.45 | 80 %, 1.48 | 75 %, 1.66 |
| strong | 100 %, 0.02 | 100 %, 0.01 | 100 %, 0.25 | 100 %, 0.20 | 86 %, 1.01 | 92 %, 0.99 |

Ski Endless, 30 runs a bot:

| Bot | Score before | Score now | Best now | Distance before / now | First visit | Then every | Visits, with a Together! |
|---|---|---|---|---|---|---|---|
| weak (ignores gates) | 1806 | 1437 | 2472 | 1056 / 930 m | 42 s | 31 s | 30, all |
| average | 3486 | 3036 | 5218 | 1689 / 1640 m | 38 s | 26 s (15-48) | 84, all |
| strong | 5590 | 5686 | 13151 | 2085 / 2306 m | 26 s | 20 s (13-33) | 167, 161 of them |

Wipeouts (`SBT_SLED_WIPE_SEED`): 600 in plain Endless and 300 in the middle of a visit, as the default player and again as Cherry: the helper always found a way and was never drawn over anything. The busiest frame in Endless took 95 % of a frame (96 % before this change).
