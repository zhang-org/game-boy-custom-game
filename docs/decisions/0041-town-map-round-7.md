# 0041: Town map round 7: crossed paddles, the Peng house's middle, a real ice puzzle, a slower Cheng, grey Begonia, clearer knitting

Date: 2026-12-05 · Status: accepted (Adam, Preview 5 playtest of the map) · **Replaces these parts of earlier decisions:** "b) The paddle sign is on the Rec Hall's front" in [0039](0039-living-town.md) (the sign itself; it stays on the front, over the door); in 0039 "e) Cheng jogs", the speed "3 px a frame"; in 0039 "f) Lillian's cats", "Begonia, a slimmer brown tabby"; in 0039 "d) Cherry knits", the look of the knitting frames; in [0037](0037-king-story-on-the-map-and-ice-puzzle.md) "B. The ice puzzle is back", the boulders, the present's spot, "the quickest way takes 4 slides", `ICE_MIN_SLIDES`-`ICE_MAX_SLIDES` (3-5) and the moves; the Peng house's tall white entry in [0031](0031-town-map-polish-5.md). Everything else in those files still applies.

Adam kept as they are: the doormat sparkles, the Big Hill and Reindeer Roost path ends, the spot for talking to Billy, Pepper, the cats' lines and the presents.

## 1. The Rec Hall's sign: two crossed paddles
- The single paddle with a ball beside it is gone. The sign is now **two table tennis paddles crossed in an X**, the way a club hangs them: the left one with **red** rubber, the right one with **black** rubber, each with the wooden blade's edge showing round the rubber. The blades are at the top, leaning out; the wooden handles cross below them (the red one's in front). A small white ball sits in the gap between the two blades.
- Same place as before: on the hall's front, over the door, between the windows (`paint_paddle_sign()` in `make_world.py`). Ground-layer art, no sprite.

## 2. The Peng house's middle
- Adam: the tall white strip up through the roof, with a window at its top, looked odd. It's gone. The brick front now runs all the way across, with **three windows upstairs** (the middle one a little arched, like the photo's arched window, lined up with the other two) and a **white porch** round the front door: a flat white roof with snow on it, two white columns, a fanlight over the door.
- Same footprint (6 x 3 cells), same door position (over the path's middle), same path and walkways. It doesn't have to match the photo exactly.
- It stays inside the two 8 px tile columns over the door, so the top layer went *down* 2 tiles (377 to 375).

## 3. The ice puzzle is a real puzzle
- Adam: "way too easy, you kind of just walk over there". The present was at the pond's west edge, and the slides there were short.
- New boulders: **(6,24), (2,24), (6,26), (8,25)** (`ICE_ROCKS`). The present on the ice moved from (2,24) to **(6,25)**, the middle of the pond, **between two boulders**: (6,24) above it and (6,26) below. So only a slide along row 25 can pass it, and the boulder at (8,25) closes that row's east end. You have to come in from the west bank, which you only reach by touring the pond. Saves keep the present by index (`PRESENT_SPOTS[1]`, Charly's), found or not.
- The quickest way takes **7 slides**, and no shore cell does better (checked from every shore cell next to the ice: 7 from (9,23), 8 from the south shore, 9 or more elsewhere): from the east shore at (9,23), **Left** along the top row to the west bank (2,23), **Up** onto the little shore by the igloo (2,22), **Right** to the fishing hole (4,22), **Down** to (4,26) (stopped by the rock on the shore below it), **Left** onto the south-west bank (2,26), **Up** to the boulder at (2,24), then **Right** along row 25, over the present (picked up on the way; you stop at (7,25)).
- Why it isn't trivial: the present has no shore next to it (all four neighbours are ice or boulders), it can't be passed going up or down, and the east end of its row is closed. The obvious slides from the east shore (left along row 23 or 24, up from the south) only end on the far bank or back on the shore. The two little shores, by the igloo (2,22) and at the south-west (2,26), are both stepping stones of the solution.
- It still fits the pond: the same ice cells, Billy at (5,21), the 3-cell fishing hole, the igloo, the doormat.

### `check_ice()` (in `make_world.py`) now checks more
It stops the script if:
- the present can be walked to, or **has any shore cell next to it**;
- the fewest slides, counted from any shore cell, is outside `ICE_MIN_SLIDES`-`ICE_MAX_SLIDES` (**5-8**);
- **anyone could get stuck**. This closes the gap the #108 review noted: the old check only asked that every ice cell could reach *some* shore cell, but a little shore pocket reached over the ice could have been a dead end. Now every cell you can reach at all (the pockets too), and every ice cell, must have a way back to the shore you can walk to from the start.

It writes the solution to `sb_world_layout.h` (`world_ice_start` = (9,23), `world_ice_moves` = "LURDLUR"). The dev ROM's tour and `SCENARIO=ice` play it (the tour's ice step: "slid to 7,25, ice present found").

## 4. Cheng jogs slower than you walk
- He moves **1 px a frame** (`JOG_SPEED`; it was 3). You walk at 2 and run at 4, so you can always overtake him. One cell takes him 16 frames.
- He keeps the jogging pictures; each stride picture now shows for 8 frames (`JOG_STRIDE_FRAMES`, it was 5), 2 strides a cell, so his legs match his speed.
- Everything else is the same: the loop round the Rec Hall, jogging on the spot when you're in the way and then turning round, stopping for a chat. `check_jog_route()` still makes sure he can't trap you.

## 5. Begonia is a grey tabby
- She was drawn brown. From Adam's photo she's a **greyish striped tabby**: now grey fur with dark stripes (the "M" on her forehead, bands across her back, rings on her tail), a white muzzle, chest and paws, and a pink nose. All 6 frames are redrawn; same sizes and poses.
- Pepper is unchanged.
- Still the shared world palette (`GREY` for her fur, the outline colour for her stripes, `WHITE`), so no new palette and no new colour. The photo stays out of the repo.

## 6. Cherry's knitting is easier to read
- Adam: "kind of hard to understand". The red knitting vanished into her red scarf, the white needles into its white stripes, and the red ball into her trousers.
- Now (`knitting()` in `make_characters.py`, `chr_cherry` frames 12-15): her hands are up in front of her chest, each holding a **white needle**, and the two cross in an **X** over the work on her black coat (the scarf's ends tuck behind her arms in these frames). Under the needles hangs a **bright sky-blue** piece of knitting (`YARN`, #38b0f8) with a row of stitches. A blue strand runs from it to a **big blue ball of yarn on the snow** by her right foot.
- The animation: one hand dips while the other rises (a stitch moving across), the stitch being made moves along the top row, the strand twitches and the ball turns. Same timing as before (8 frames a stitch for 3 seconds, then a second's rest).
- Blue is Cherry's 15th colour (the most a sprite palette holds). Only the map uses these frames.

## Budgets
- **Sprites, palettes:** nothing new.
- **BG:** ground 301 tiles (10 blocks), top 375 (12 blocks): still 22 of 22.
- **CPU:** the same code paths; the tour is 15/15.

## Testing
- `make_world.py`: paths, jog route, pond (7 slides from (9, 23)), the depth audit. All pass.
- `./build.sh all`.
- Dev tour (`SCENARIO=tour`): 15/15, 0 stuck. `SCENARIO=looks` for the sign, the Peng house, the pond, Cherry and the cats.

## Changing it
- The puzzle: `ICE_ROCKS` and `PRESENT_SPOTS[1]` in `make_world.py`. Run it: `check_ice()` must still pass.
- Cheng's speed: `JOG_SPEED` and `JOG_STRIDE_FRAMES` in `world_map.cpp`. Keep him slower than `WALK_SPEED`.
- Begonia: `CAT_ART["begonia"]` and `CAT_LEGENDS` in `make_world_sprites.py`. Cherry's knitting: `knitting()` and `YARN` in `make_characters.py`.
- The sign: `paint_paddle_sign()`; the Peng house: `paint_peng_house()`.
- To change a rule above, add a new decision file.
