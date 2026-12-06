# 0067: Skiing round 2: gates back in the levels, the help-up, calm stretches, side paths, Cherry's three ski buddies

Date: 2026-12-06 · Status: accepted (Adam's playtest of PR #140) · Replaces these parts of [0065](0065-skiing-gateless-levels-hidden-endless.md): "The levels have no gates" (and its bot numbers), the how-to "Steer" and "Hearts" pages, the results line, "At a wipeout" and "Playing as Cherry" under "Skiing in Endless", and the budgets line. Changes [0034](0034-sled-missed-gates-and-family.md)'s side family: how they come and go. Everything else in 0065 (the skis, slot 39, Endless hidden until the skis, Cherry's walk-up, skiing Endless's look and frames) still applies. (Decision number 0066 is the save converter's, PR #141.)

## Why
Adam played the skiing build and asked for five things:
1. Cherry's help-up at the final wipeout was drawn over trees and rocks. Fix the layering, make her ski in slower and actually help you up.
2. Put the poles back in the levels (never golden there), a missed one costs a heart again, and take away 0065's extra difficulty.
3. In ski Endless, now and then a short, calm stretch where Cherry skis in along a side path, skis beside you, jumps with you ("Together!"), then leaves.
4. The family member who sleds alongside at a side opening slid in sideways over the trees. Give the openings real snow paths that join the hill, for coming in and going out.
5. Playing as Cherry, her ski buddies are Charly, Billy and Bo (her three Sled pushers), not Charly alone. The side family stays as it is (random others still come by to cheer her on).

Adam answered the design questions up front: the help-up only at the final wipeout (ordinary crashes unchanged); the levels' obstacles back to the old amount; Together! is +100 with the tricks automatic; calm stretches sporadic, about every 30 s, short, same speed.

## 1. The help-up (ski wipeout, last heart only)
- **Layering.** Things on the hill used to be in front of the rider or behind (by their foot against the sled's line), and the teacher and helper were drawn at fixed layers on top. Now `depth_z()` also knows the first buddy's foot: with a buddy further up or down the hill than you, the things between her line and yours get a middle layer, so she sorts against trees, rocks, logs and gates the way you do (`buddy_z()`; beside you she sorts like you). During the wipeout your line is where you lie (the rider is over everything only while tumbling through the air). It uses 10 of Butano's 16 sort layers at most (with the HUD, the stamp, the snow and the paths). The HUD, the stamp and the results box are on higher BG priorities, so she stays under them.
- **The scene** (frames from the crash): "WIPED OUT" stamps down at 100 as before and slides up to the top of the screen from 144 (16 frames) so the help-up shows. From 96 your buddy skis down from above the screen in easy swings that die away as she slows (74 frames, was 48), stops in a snowplough beside you on the middle's side at 170, holds out her hand at 182 (new `reach` frame), you sit up and take it at 192 (new `sit` frame), stand on your skis at 210 (snowplough frame and the long skis), she waves, and the results box comes at 252 (`WIPE_SKI_END`; a level's sled wipeout still ends at 176). The A button still skips as before. The bots skip the scene.
- New ski frames (every sheet, `make_ski.py`, still the same files on every run): 11 `sit` (sitting up, legs and skis out in front, the screen-right hand up) and 12 `reach` (snowplough, the screen-right hand held out low); both are mirrored with the sprite's matrix when the other one is on the left. No new colours.

## 2. The levels have their gates back
- `LEVEL_GATES = true`: Easy, Medium and Hard lay out their red and blue gates as before 0065. **Never a golden gate in a level** (`gate_item()`: golden only in Endless, where gold raises the points; a level has no points).
- Riding past a level's gate costs a heart (`MISSED_GATE_COSTS_HEART`, as in 0034): "Missed!", the hearts blink.
- `LEVEL_SQUEEZE` and `LEVEL_EXTRA_OBSTACLES` are gone: the obstacles are the pre-0065 amounts, so the levels play as they did before skiing (0034's bot numbers hold again).
- How to play: "Steer" is `+ Steer / through gates` with the gates demo (red, blue, red, blue: no gold), tip "Miss a gate and you lose a @. Dodge the trees and rocks. There's no brake!"; "Hearts" is back to `Dodge / Crash -1 @ / Miss gate -1 @` with its "Missed!" demo. The results box counts gates again ("12 gates  2 tricks").

## 3. Calm stretches (ski Endless only)
- A new section type, `SEC_CALM`, picked like the others (only in ski Endless, which is all Endless now): from the 4th section of a run, never within 5 sections of the last calm one, and only when no family opening is in the way, each section has a 20 % chance (`CALM_PCT`, `CALM_FIRST`, `CALM_GAP`). **Bot check** (strong bot, 8 Endless runs, 16.7 minutes): 28 calm stretches, one every 35.8 s on average counting the start of each run; between two in the same run 29.3 s on average, from 14 s to 62 s, never at a fixed interval.
- **Layout** (620-720 px, about 4-5 s): the bank trees on one side (random) open from 40 px above it (with a side path in, as in 4) to its end (a path out). Two pairs of ramps side by side, at 200 and 460 px: yours on the safe line near the middle (no further than 12 px over to her side), hers on her side at x 56; **no logs**. A few obstacles (1 + tier / 3), all on the other half of the hill (30 px or more over). **No gates.** Speed and tier stay what your distance says.
- **Your buddy** (Cherry; for Cherry see 5) comes down the path at your height on the hill, so she slides in from the edge as the path goes by, then skis beside you (40 px over if she can, always 46-84 px out on her side, lined up with her ramp as it comes), takes her ramp with a trick of her own (not yours, if you're in the air too), and from 70 px above the way out heads out along the bottom path. She's scenery: no collision, never among the obstacles.
- **Together!**: jump off your ramp within 20 frames of her (`TOGETHER_FRAMES`) and the landing scores **+100** ("Together! +100", `TOGETHER_POINTS`) instead of +50. The tricks are automatic as always. The "Ski Endless" page: labels `Gate +10 / Gold gates +10 / Jump +50 / Together +100`, tip "Every 10th gate is gold: gates then score 10 more. Misses cost no @. A friend skis with you now and then: jump together!".
- Budgets: one buddy (2 sprites, her sheet's palette) plus her shadow in the air; the paths share `sled_course`'s palette. The bot runs peaked at 14 of 16 sprite palettes and 78 of 128 sprites.

## 4. Side paths (levels and Endless, sled and ski)
- Every opening in the bank trees (0034's family openings and the calm stretches) gets a pair of snow paths (`sled_path`, 64x64, unzoomed, drawn by `make_sled.py` with `sled_course`'s palette, so no new palette): one in at its top, one out at its bottom (the same art upside down; mirrored on the left). A path runs 80 px down the hill from off the screen (x 172) to the side of the hill (x 104, `SIDE_SPOT_X`, was 114), cutting through the background's bank pines, and fans out onto the hill.
- **Sledders** sled down the top path onto the side of the hill, ride along beside you (a little faster than your top speed) and go out down the bottom path. **Walkers** walk down the top path to its foot, wave as you go by and walk back up it. Still scenery: no collision, out at the bank.
- Who comes is unchanged (`side_family_pick()`), and still nobody who skis with you right now. A family opening can't overlap a calm stretch's (`edge_trees::reserve()` moves it after), and nobody comes while Cherry's three teachers are still on the hill ("stays home"; palettes).

## 5. Playing as Cherry on skis
- At the countdown **Charly, Billy and Bo** wait down the hill in a little V (Charly in front, Billy left and Bo right, 16 px further up), lead her off together in easy swings after "GO!", then peel off: Charly away from her, Billy left, Bo right, each slowing to a stop and waving. (0065 had nobody lead her.)
- At the calm stretches they take turns, one per stretch, in the order **Charly, Billy, Bo** (one at a time keeps the sprite palettes comfortable: 14 of 16 at most).
- At her final wipeout the one who skied with her last (Charly if none has yet) skis in and helps her up.
- Everyone else's buddy is Cherry. The side family is unchanged for everyone.
- While skiing, the hidden sled holds `sled_course`'s art instead of `sled_sled`'s, so it takes no palette of its own (that's what keeps the three teachers at 14 of 16).

## Dev
- `SLED_TEST_CALM` (with `SB_TEST_GAME=2 SB_TEST_SKIS`): ski Endless with no teacher, sections calm, open, calm ... straight down the middle (ramps at x 0) for a skier who isn't steered.
- Logs: `EV sled calm <name> skis in left|right at <m> m frame <f> n <n>`, `EV sled calm <name> jumps <trick>[ with you]`, `EV sled together <n>`, `EV sled calm <name> gone`, `EV sled ski teachers Charly Billy Bo`, `EV sled ski <name> skis in to help you up`, `EV sled side <name> stays home`. Shots: `sled_calm_opening`, `sled_calm_path_in`, `sled_calm_alongside`, `sled_calm_together`, `sled_calm_together_points`, `sled_ski_helper_coming`, `sled_ski_helper`, `sled_ski_helper_pull`, `sled_ski_helper_up`, `sled_side_path_in`, `sled_side_path_out`, `sled_side_walk_in`.
