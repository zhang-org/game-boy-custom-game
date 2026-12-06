# 0060: Show Jumping: the garland's near post in front, a crouch with no holes, chimney smoke, plain Cross-country score

Date: 2026-12-06 · Status: proposed (Adam's v0.6 playtest; Adam to confirm by playtest in the PR) · **Replaces:** Cross-country's scoring in [0025](0025-show-jumping-simple.md) and [0020](0020-show-jumping-auto-run.md) ("times the bonus for jumps in a row") and its Knocks page tip in [0025](0025-show-jumping-simple.md) / [0032](0032-show-jumping-rings-and-garlands.md). **Adds to** [0032](0032-show-jumping-rings-and-garlands.md): the crouch looks the same (the rider stays seated and leans 75 degrees forward over the neck); only how it's drawn changes.

## Why
Adam played v0.6 and asked for four things in Show Jumping:
1. Under a garland the depth looked wrong: the horse and rider were drawn in front of the whole garland, both posts included.
2. Some riders showed a big hole when ducking. Check every horse and every rider.
3. The farmhouse's chimney smoke was painted on and never moved.
4. Cross-country: take away the "in a row" count in the bottom right.

## The garland's depth (`horse_jumps.cpp`, `horse_howto.cpp`, `make_horse.py`)
- The garland is now two sprites, like the rings. Everything is drawn behind the horse as before, and then the **near post**, plus the **near half of the strand** while it's strung up, is drawn again in front of the horse and rider (z 0, the same as the ring's near half). So the horse runs *between* the posts and the ducking rider passes under the strand. Once the garland is torn down or lying on the ground, only the near post is in front.
- The art: 3 more frames at the end of `horse_fences` (`GARLAND_FRONT_FRAME` = 18, one for each garland state), made by `garland(state, front=True)`. The first 18 frames are unchanged.
- The Duck how-to page draws the near post in front of its little horse too.

## The crouch (`horse_ride.cpp`: `rider`, `crouch_tiles()`)
- It used to be two sprites: the legs (the bottom 8 rows of the sitting frame), and the head and body as a separate affine sprite turned 75 degrees about the waist. Now the crouch is drawn **once, when the ride starts, into one 64x32 sprite**: the same legs, the same 75 degree turn and the same 3 px drop. Then any see-through pixel shut in by the rider is filled with the colour beside it. Every rider gets a crouch with no gaps, from their own sitting frame, so a redraw (a new hat, new hair) gets one too.
- No affine sprite is needed at full size any more (the controls pages still scale it to 3/4).
- The dev ROM logs `EV horse crouch <name> holes_filled <n>` each time a crouch is drawn.
- **The audit.** `USERFLAGS="-DSB_TEST_GAME=5 -DHORSE_TEST_DUCK_SHEET"` runs a duck sheet before the game. Every rider rides under a garland ducking, ducking on magenta with only the sprites showing, and sitting up on magenta. Each ride has 8 shots, and the 5th one knocks, so the horse's head-down pose is shot too. Then each rider is shown alone, crouched and sitting, full size and at 3/4. `python3 gba/tools/art/horse_duck_audit.py <shots>` finds every see-through pixel shut in by the rider or horse. Result: **0 holes in 90 shots**, for all 10 riders, with today's art and with the Santa-hat PR's art (#131).
- Show Jumping has one horse coat: the chestnut. The grey rival palette (`horse_rival_pal`) isn't used in the game. So "every horse colour" means every horse pose here: the 4 gallop frames, the stand and the knocked head-down pose.
- What I couldn't find: on main the old two-sprite crouch also showed no see-through holes in this audit. The only gaps were a pixel at the chin for two riders at full size, and none at all during the ride. If Adam still sees a hole, a screenshot of which rider and which moment will pin it down. One possibility: the pale glasses of Cherry, Billy and Charly, and the white brim of Cheng's Santa hat, can look see-through against the snow when the head is turned sideways.

## Chimney smoke (`horse_ride.cpp`: `draw_smoke()`, `make_horse.py`)
- The three painted smoke circles are gone from `horse_mid`. Instead, **4 puff sprites** rise from the chimney. They're timed like the town map's chimneys (`world_map.cpp`): each puff rises for 120 frames, 0.3 px up and 0.2 px right a frame, grows every 36 frames and fades before it starts again, and the 4 are 30 frames apart.
- They use 3 new frames at the end of `horse_puff` (3-5, the same palette as the landing puffs, so no new palette), on BG priority 3. That puts them over the hills and behind the track, the horse and the HUD. They're only made while the chimney is on screen (4 sprites), are dropped on the controls pages, and keep puffing during the countdown.
- The chimney's place in `horse_mid` (88, 41) is in `horse_ride.cpp` (`CHIMNEY_X`, `CHIMNEY_Y`). `make_horse.py` prints it, so if the farmhouse moves, update both.

## Cross-country score (`horse_xc.cpp`, `horse_howto.cpp`)
- **Score = obstacles cleared, 1 point each.** No multiplier, no "N in a row" label in the bottom right, no "10 in a row! x3" banner, no "x2" next to the score.
- The result box says "Score N", "Obstacles N, knocked N" and "Reached stage N" (it used to say "Most in a row N, stage N").
- The Knocks how-to page tip "Jumps in a row score more." is now "1 point for every clear obstacle."
- The log line drops "best in a row": `Show jumping endless: score S, up U of P, stage N, knocked K, frames F, ground_min G` (score = up now).
- **The record.** Old records were scored with the streak bonus (up to x5), so they were worth more than the same ride is now (an average-bot ride scored 41 on main; the new rules give 23 for those 23 clears). Adam decided on 2026-12-06 to reset them: see "The Cross-country record is reset" in the v0.6.1 section below.

## v0.6.1 fixes: every obstacle's depth
Adam played the combined round 9 build and saw the depth drawn wrong when the horse runs through (or over) the fences: the horse and rider were drawn in front of the whole fence, near standard and wing included. Only the garland and the standing rings had a near half in front.
- **Every obstacle is now two sprites**, like the garland and the rings: the whole thing behind the horse (as before) and, drawn again in front of the horse and rider (z 0, `Z_RING_FRONT`), the part nearer than the middle of the track. So the horse runs between the near and far standards, over the poles or (knocked) through them, and the falling and fallen pole's near half is in front of the hooves.
  - Fences and the garland: everything left of the middle column (`FENCE_CX`): the near standard and its wing, the near halves of the poles, the garland's near post and strand. A torn garland's strand hanging towards you is in front too (its near half), not only the post.
  - The wall is thick, so its near half is the wall drawn only up to the middle of the track: the near face, and the top and right side up to the middle (`brick_wall(state, DEPTH_X, False)` as a mask). Run into it and the horse goes behind the near face. On a clean jump the hooves are above it, so nothing changes.
  - A knocked ring lying on the ground keeps its near half in front (`horse_rings` frame 3), so the hooves run over the wreath, not on top of it.
- The art: `horse_fences` frames 18-35 are the near halves of frames 0-17 (`FRONT_FRAME + kind * 3 + state`; this replaces `GARLAND_FRONT_FRAME`, whose 3 frames were the garland's near post: they're now frames 33-35 and the same picture apart from a torn garland's near strand). `make_horse.py` copies them pixel for pixel from the full frames (`near_half()`), so drawn over the full frame nothing shows except where the horse is in between. `horse_rings` gets frame 3.
- The controls pages do the same: every fence is two props (`add_fence()`), a knocked fence changes both (`set_fence_state()`), and a dropped ring's near half stays on the ground in front.
- Cost: one more sprite per fence on screen (at most about 4 more), one more 32x64 tile set each. No new palette.
- Check: `HORSE_TEST_FENCE_SHEET` (DEVELOPMENT_NOTES) shoots every kind cleared, run through and jumped too low, before and after: `~/.claude/plans/v061-shots/horse/`.

## v0.6.1: the Cross-country record is reset (`gba/include/sb_save.h`)
Adam answered "Reset the horse records yes" (2026-12-06): the old Cross-country best was scored with the streak bonus and is out of reach under the new scoring.
- **`record_slot::HORSE_ENDLESS` moves from slot 27 to slot 38**, a slot no save has ever written. So every existing save simply has no Cross-country record (High scores > Other modes shows "---", and the first Cross-country ride shows its how-to pages again, as on a new cartridge), and the next ride saves there. No migration code, no save version bump, and nothing else in the save changes.
- **Slot 27 is retired:** never reuse it. Nothing reads or writes it any more; old saves keep their old number there, unused.
- Everything uses the name (the result box, High scores and its details page, the ornament card's mode record, the first-time pages check, `SB_TEST_LONG_RECORDS`), so nothing else changed. Settings > Reset story (decision 0064) keeps records, this one included.
- **Slot claims:** 37 is the Santa hat's (`SANTA_HAT`, decision 0058, PR #131), 38 is `HORSE_ENDLESS`, `FIRST_FREE` = 39. This replaces the "27 `HORSE_ENDLESS`" row of [0017](0017-record-slots.md).
- Check: an old save with a Cross-country record of 73 in slot 27 shows "73 Adam" on the old ROM and "---" on the new one; a ride of 67 on the new ROM is a NEW RECORD and logs `EV record extra 38 67 Adam`. Shots in `~/.claude/plans/v061-shots/horse/endless-reset/`.
