# 0043: Show Jumping's duck dash, and Cross-country spacing that scales with speed

Date: 2026-12-05 · Status: proposed (Adam's request; Adam to confirm by playtest in the PR) · Adds to [0032](0032-show-jumping-rings-and-garlands.md): the duck itself (hold B, the rider stays seated and folds forward) is unchanged. Adds a floor under 0032's Cross-country gap table; the table itself stays.

## Why
Adam liked the new duck and asked that holding B also speeds the horse up a little, in every Show Jumping mode, and that Cross-country never lays out something impossible at the higher speed (always room to land, duck, and jump the next thing).

## The duck dash (`horse_ride.cpp` / `horse_ride.h`, shared by every mode)
- While ducking, the horse gallops **20 % faster** (`DUCK_BOOST`): Easy 2.3 -> 2.76 px a frame, Medium 2.5 -> 3.0, Hard 2.7 -> 3.24, Cross-country 2.3 -> 2.76 up to 2.9 -> 3.48 in its last stage.
- It eases in over 12 frames (`DUCK_BOOST_IN`) and out over 8 (`DUCK_BOOST_OUT`) once B is let go or the horse leaves the ground, on an S curve, so the speed never jerks. Small snow kicks fly up behind the hooves while it's at least half on.
- It's a risk, not a free win: there is still no takeoff while ducking (0032), so you have to let go of B before each jump.
- Works the same in the arena (Easy, Medium, Hard) and in Cross-country, because both ride with the shared `ride`. The how-to's Duck page says "Hold B: duck under garlands and go faster", and its little horse speeds up while it ducks.

## Spacing scales with speed (`min_gap()` in `horse_jumps.cpp`)
- Between landing from one obstacle (or sitting up past a garland) and the next takeoff (or duck), there are always at least **26 frames on the ground at the dash's top speed** (`MIN_GROUND_FRAMES`; 0.43 s, about 0.52 s at the plain gallop). The 6-frame stride after landing is part of it.
- The gap is measured on the safe side: the jump over the first obstacle as a full hold (too big is allowed over a fence) plus a few px for the dash still easing out in the air, and the takeoff for the next one as early as a full hold needs.
- Cross-country: a gap from 0032's table that's tighter than that floor becomes the floor plus 0-24 px (0-8 for a "one stride apart" pair), using the next stage's pace in case it speeds up before the horse gets there. Example floors (edge to edge): tall fence -> tall fence 165 px at 2.3, 212 px at 2.9; tall fence -> garland 116 / 149 px; garland -> tall fence 123 / 156 px. So stages 1-3 barely change; from stage 5 most gaps sit at the floor, wider than the old 120-180 px, but they still come quicker in time (stage 7 ~75 frames apart, stage 1 ~115) because the horse is faster.
- The arena's three fixed courses already have the room. The dev ROM checks every course against `min_gap()` when it's laid out (`CHECK FAIL horse course ...`).

## Tested
`HORSE_AUTOPILOT_DASH=<frames>` makes the autopilot hold B everywhere except that many frames before each takeoff (see DEVELOPMENT_NOTES section 10). The round / run log lines end `ground_min <frames>`.
- Arena, strong bot dashing until 1 frame before each takeoff: 196 rounds (Easy, Medium, Hard), 0 knocked, no course check failures; shortest ground time 74 / 50 / 38 frames. Rounds take ~1300 frames instead of ~1450.
- Cross-country, strong bot dashing until 1 frame (and 6 frames) before each takeoff: no knocks in 150 000 frames (over 2 000 obstacles in a row, all at stage 7's 2.9 / 3.48 px a frame).
- Cross-country, average bot (25 runs each): dashing until ~4 frames before takeoff, average score 248 and 19 of 25 runs reach stage 7; without dashing, 264 and 18 of 25. Faster, a little riskier: about what we want.
