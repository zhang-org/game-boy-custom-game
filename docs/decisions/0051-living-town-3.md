# 0051: Living town 3: no paddock (the pony is ridden on open snow), a better pony, Aiden kneels, Lillian out of her doorway

Date: 2026-12-05 · Status: accepted (Adam, playtest of living town 2) · **Replaces these parts of earlier decisions:** in [0048](0048-living-town-2.md), "2. Ella brushes the pony, Alyssa rides it" (the paddock, its fence, the mini rail, the spots inside it) and Aiden standing by his snowman; Lillian's spot (12, 25) from [0031](0031-town-map-polish-5.md) / 0048; the pony art from [0022](0022-town-map-stage3.md). Everything else in those files still applies.

Adam's playtest: the paddock's fence and Ella beside it cut off the way across the west of the map; the pony's head looked bad from the side; Aiden looked like he was walking into his snowman; Lillian stood in the Chen doorway, so you couldn't read the door.

## 1. No paddock: the pony is ridden on open snow
- The fence, the hay ground and the mini rail are gone. The lamp at (13, 9) is back.
- Alyssa (or whoever stands at her spot, now **(10, 11)**) rides the pony back and forth along a lane, row 11 from cell 9 to cell 12 (`RIDE_LANE`; the pony's centre goes from `world_horse` to `world_horse_far`). The pony walks (new frames 3-4) at half a pixel a frame.
- **It blocks only the cells it stands on** (2 or 3, it's 32 px wide: `pony_covers()`, used by `blocked()`), so you can walk all round it and across that part of the map.
- **It never walks into anyone.** Someone in its way, it stops (head up) and waits; after a second it turns round (like Cheng). It only starts moving in the walk loop, so scenes' paths stay right.
- After 4 runs it rests at the east end, where **Ella** stands (13, 11) and brushes its neck, as before. Without a rider it rests there all the time.
- Face any cell the pony stands on and press A: the rider talks (or, with no rider, feed or pat it). A snowball that reaches the pony gets the pony's line.
- You standing in front of the pony are drawn in front of the rider too (the player goes to z -2 there).

## 2. A better pony
- `horse()` in `make_world_sprites.py` is redrawn. It has an arched neck with the mane down its back edge, an ear and forelock, and a long face tapering to a pale muzzle with a nostril (`PONY_HEADS`). The pale belly is smaller, and the saddle blanket has a gold edge.
- There are 5 frames now: head up, eating, chewing, and 2 walking frames where the legs swing.

## 3. Aiden kneels by his snowman
- New frames `chr_aiden` 12-13 (`BUILD_KINDS`, his `snow_builder` extra in `make_characters.py`): kneeling in the snow, facing right, arms out with his hands on the snowman. In 13 his hands are lower (a pat).
- On the map he kneels 3 px closer to the snowman, so his hands touch it, and pats it every few seconds (with the snow puff). A stand-in there sits instead (`FRAME_SIDE_SIT`).

## 4. Lillian stands in front of the Chen garage
- Her spot is **(10, 25)** (it was (12, 25), in front of the door). Face the door from below and press A: "The Chen family's house.". Her cats wander round her new spot.

## Budgets
- BG: ground ~301 tiles (it was ~316), top 374: still 22 of 22 blocks.
- Sprites: one fewer (the rail). Palettes: none new.
- Sort layers: +1 (the player's z -2, only by the pony).

## Testing
- `make_world.py`: every check passes (paths, jog route, pond, family doors, depth audit).
- `./build.sh all`. Dev tour: 15/15, 0 stuck, no `CHECK FAIL`.
- `SCENARIO=looks`: the `pony` spot (it was `paddock`) and `aiden_snowman`.
- New log line: `EV living town: the pony turns round at x,y`.

## Changing it
- The lane: `RIDE_LANE` in `make_world.py`. The ride: `RIDE_RUNS`, `REST_FRAMES`, `PONY_PATIENCE` in `world_map.cpp`.
- The art: `PONY_HEADS` and `horse()` in `make_world_sprites.py`; `BUILD_KINDS` in `make_characters.py`.
- To change a rule above, add a new decision file.
