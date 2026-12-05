# 0019: Ice Fishing, stage 3: three casts, a power meter, and the King of the Pond

Date: 2026-12-05 · Status: accepted (Adam, stage 3 plan) · Replaces the Ice Fishing parts of [0008](0008-game-redesigns.md) and all of [0010](0010-ice-fishing-bait-and-obstacles.md). Uses record slot 33 from [0018](0018-howto-wording-king-bait-stand-ins.md); slots 9 and 32 stay as [0017](0017-record-slots.md) says.

Adam asked for the depth idea to stay, but **chill and good-looking**. The old game (6 bait, steering down through rows of snags, a timing bar on the way up) is gone.

## A run

- **3 casts.** One mode, no levels. The run ends when the third cast is landed.
- **Cast:** a power meter swings up and down; A casts. The bait flies up from the rod and drops into the hole, then sinks. **Power sets the depth**: no power about 100 px under the ice, the top of the bar about 320 px.
- **Perfect:** a gold zone near the top of the bar, `PERFECT_LO`..`PERFECT_HI` = 86..96 of 100 (10 %). Not at the very top, so slamming A at the end of the swing doesn't hit it. The needle takes ~62 frames one way (`METER_SPEED` 1.6), so the zone lasts ~6 frames. A perfect cast sinks all the way to the bottom and shows "Perfect!" with a chime.
- **Reeling up:** the line rises slowly by itself (0.42 px a frame, ~16 s from the bottom). Left/Right steer, **Up** rises faster, **hold B** to wait. We picked B over Down: it reads as "stop", and the how-to shows `Hold B  Wait`.
- **Fish hook on touch.** Any number per cast.
- **The same fish mix at every depth.** Fish swim in 14 lanes, one each, picked at random by weight; a caught fish's lane gets a new fish from the side after 3-7 s. A deeper cast only means more time to fish.
- **Value is visible.** Bigger, brighter and sparklier means more points:

| Fish | Points | How often | Look |
|---|---|---|---|
| Snow Minnow | 10 | 30 % | small, plain silver-grey |
| Pine Perch | 15 | 25 % | olive and yellow, dark bars |
| Frost Trout | 25 | 18 % | bigger, pink stripe, spots |
| Berry Salmon | 40 | 13 % | big, rosy red |
| Golden Carp | 60 | 9 % | deep gold body, 1 sparkle |
| Aurora Pike | 100 | 5 % | the longest, glowing cyan-violet-pink, 2 sparkles |
| King of the Pond | 500 | only in his cutscene | huge, teal, golden crown |

- **Obstacles are mild:** 6 per run (a sunken branch, a rock by the wall, a swaying net, lost line), between the lanes and never in the top two. A bump knocks off **only your newest fish** (it swims away). Nothing else happens: an empty hook just bumps, and the hook blinks for a second so one obstacle can't take two fish.
- **Display:** up to 3 fish dangle on a chain under the hook, then a `+N` badge. When the hook comes out of the water, the fish fly one by one into the **cooler** in the top right corner, and the total next to it counts up. The 3 worms in the top left are the casts left.
- **Records** (unchanged slots): the best score (slot 9, `FISHING_BEST`) and the biggest single fish (slot 32, `FISHING_BIGGEST`, value = points × 16 + kind + 1). The kind order is saved in that value, so new fish go at the end of `FISH_TYPES`. Kind 5, the old Old Frostjaw's index, is now the King. The High scores rows show the short name ("Biggest  King  Alyssa") because the "Other modes" row is narrow.
- **Ornaments** go by score at any level (`goal_kind::SCORE`, level 0), like Jingle Flap. The integrator sets the numbers in `sb_progress.cpp`. The bot data is in the PR (#84).

## King of the Pond

- **Only with the King bait** (`progress::has_king_bait()`). Billy (or his stand-in) gives it on the map after the fishing Gold (town map team, decision 0022).
- With the bait, the **perfect casts of one run** count:
  1. Perfect cast 1: at the bottom, his dark shadow flickers past, far off, with a low rumble (`sfx_rumble`). "Something big swam by..."
  2. Perfect cast 2: a bigger, slower, closer shadow, two rumbles and a shaking screen. "Was that... the King?!"
  3. Perfect cast 3: the **cutscene, no input**. The King swims up and bites. The player hangs on and calls "Help!". Billy runs in from the right (or his stand-in: `npc_role_filler(npc_role::IGLOO_FISHER, player_character())`, so Lillian when you play as Billy). Together they pull him up, he leaps out of the hole onto the ice, and everyone cheers. Then a celebration box: the King at 2×, **+500**, "Landed with Billy!".
- With 3 casts a run, the King needs every cast of the run to be perfect. A cast that isn't perfect doesn't reset the count; it just can't add to it.
- He counts as the biggest fish (500 × 16 + 6). `progress::add_king_caught()` adds to the count in slot 33. The bait is kept, so he can be caught again.
- No pausing during the cutscene (its celebration uses the text box).

## Testing (DEVELOPMENT_NOTES section 10)

`FISHING_AUTOPILOT=1..3`, `FISHING_METER_SWEEP=<j>`, `FISHING_TEST_PERFECT`, `FISHING_TEST_KING_SCENE`, `FISHING_TEST_PLAYER=<id>`. Dev ROM keys while the meter swings: L+A a perfect cast, R+A the King's cutscene, L+B the bait on/off.

## Changing it
Add a new decision file. Tuning numbers (meter speed, depths, fish weights and points) can change in `fishing.cpp` without one, as long as the PR gives new bot numbers and this table stays roughly true.
