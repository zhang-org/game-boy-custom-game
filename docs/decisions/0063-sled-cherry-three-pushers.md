# 0063: Sled Dash: Charly, Bo and Billy push Cherry off

Date: 2026-12-06 · Status: accepted (Adam, v0.6.1 playtest of the round 9 build) · Replaces the Cherry row of [0034](0034-sled-missed-gates-and-family.md)'s push table; everything else in 0034 still applies

## Why
Adam, after playing the round 9 build: "For the sled game for Cherry, it should be that Charly, Bo, and Billy push her." Decision 0034 had Charly alone push Cherry, because she has no siblings.

## What changes
- Playing as **Cherry**, three people push the sled at the top of the hill: **Bo** at the left back corner, **Billy** at the right back corner (the same spots as the Wangs' two pushers), and **Charly** in the middle, right behind her (`PUSH_BEHIND_MIDDLE`, 14 px up the hill instead of `PUSH_BEHIND`'s 6). During the countdown and the push Cherry hides Charly's body, so you see his head above hers. When they let go he's in full view, waving with the other two as the hill carries them off.
- Everyone else's pushers are unchanged: the other 9 rows of 0034's table still apply.
- **Family on the sides** (0034 round 2): every other side cameo is one of the player's pushers, taken in turn. For Cherry that's now Bo, Billy and Charly in turn, not Charly every time. The random cameos in between never pick any of the three.
- The finish crowd doesn't change. It's still the other 9 family members.

## Budget
Three pushers plus the rider and the hill come to **14/16** sprite palettes and 57 sprites at most during the push (`SB_RESOURCE_LOG`, Cherry). The Wangs' two pushers use one palette less. Openings and side cameos start at least 600 px down the hill, so the pushers are long gone before one can appear. The finish crowd's 15/16 doesn't change.

## Code
- `family_pushers()` in `sled.cpp` now fills up to `MAX_PUSHERS` (3) and returns 1 to 3. The third pusher always stands in the middle (`place_pushers()`). `_pushers` holds up to 3.
- The dev log says `EV sled push Bo and Billy and Charly`, and `SHOT sled_push` as before.
- No how-to page, goal or dialogue mentions who pushes, so no text changed.

## Test
`./build.sh dev -u "-DSB_TEST_GAME=2 -DSLED_TEST_MISS=0 -DSLED_TEST_PLAYER=4"` (4 = Cherry), harness `waitlog sled push 3000` then `wait 150`, with `--shot-on-log`.
