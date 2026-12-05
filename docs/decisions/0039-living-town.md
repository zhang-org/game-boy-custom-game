# 0039: The living town: Cheng jogs, Cherry knits, Lillian's cats; and the presents pile, the paddle sign and the north lane's ends

Date: 2026-12-05 · Status: accepted (Adam, round 6 playtest of the map) · **Replaces these parts of earlier decisions:** "5. Presents under the tree" in [0031](0031-town-map-polish-5.md) (the pile); "The big paddle lies on the roof" and the round gable window under "2. The Rec Hall" in 0031; the snowman "by the end of the northern lane (27,8)" in [0026](0026-town-map-stage4.md); Cherry's red scarf and Cheng's white sneakers in [0028](0028-sprites-from-photos.md). Everything else in those files still applies. Stacked on #108 (and so #103) and includes the sprites redraw #102.

## Part 1: map fixes from Adam's playtest

### a) The presents sit under the tree, never over it
- Adam saw the pile drawn over the tree. The big boxes (up to 14 px tall) reached up between the lowest branch tips, and the box colours showing in the gaps read as "drawn over the branches". The flying present also landed at the "!" bubbles' priority, over the branches and over Charly.
- Now the pile uses **smaller versions of the 10 presents** (`world_fx` 37-46, `pile_present()` in `make_world_sprites.py`: same wrapping, a 2-row lid and a little bow).
- They stand **entirely below the branches and between the guides**: 2 rows of 5 (`TREE_PRESENT_SLOTS`). The back row stands on y 267 and the front row on y 271, the bottom of the tree's blocked cells. They're still sprites between the two map layers (BG priority 3, z 2), so everyone is in front of them.
- **`depth_audit.py` checks every box pixel.** The script stops if a box touches the top layer (any branch), a guide (Adam's or Charly's frames at their spots), or a walkable cell other than the guides' spots.
- The flying present switches to its small frame and to the between-the-layers priority once it's within 48 px of its slot. It drops in under the branches and behind the guides.
- Checked in the emulator with 1, 5 and 10 presents, both guides, and the player at 12 spots round the tree. The dev ROM's `-DSB_LOOKS_TREE` turns the looks tour into a tour round the tree (`TREE_LOOK_SPOTS`). With `SB_TEST_PRESENTS=n` it uses exactly the first n presents.

### b) The paddle sign is on the Rec Hall's front
- The paddle on the roof couldn't be seen from the doormat. It's gone.
- A **big upright paddle sign** now hangs over the door, between the two windows: a round red blade with a shine, where the round gable window was, a wooden handle down to just above the door, and a white ball beside the blade (`paint_paddle_sign()`).
- It's ground-layer art with the rest of the hall's front, so it costs no sprite. Ground 302 tiles (10 blocks), top 377 (12 blocks): still 22 of 22.

### c) The northern lane ends like the southern one
- The southern lane ends under the Chen house's left wall and under the Snow Fort's right tower. The northern lane stopped in open snow at both ends: under the middle of the Roost, and just past the Big Hill's doormat with a notch.
- It now runs **from cell 3 to cell 28** (`ROADS`): flush with the Roost's left wall and with the Big Hill's right foot.
- The snowman that stood at (27,8) moved to **(29,8)**, just past the end of the lane. Saves keep its outfit, which is stored by index.

### #108 minor: the fisher calls only when you can see them
- The igloo fisher's "!" and "Hey, Ella! Wait up!" (and "Ella!! You did it!!") come **once the fisher is on the screen**, after the steps off the screen are skipped. If there's no way to you, there's no call at all. `fisher_walks_to_you(n, call)` now does the call.

### The King of the Pond trophy matches the King you catch
- Adam: the trophy over the igloo must look like the King in Ice Fishing. That King now wears a small golden crown **on his head** and has a red back fin with golden stripes (PR #106, `king_picture()` in `make_fishing.py`). The trophy still showed the old golden fish with a crown for a back fin.
- `trophy()` in `make_world_sprites.py` is redrawn by hand to match (a scaled-down `king_picture()` was too blurry at 32x16). Same 32x16 frame, same place over the door, still mounted on the dark wooden plaque with a gold name plate. He faces right like the fishing King, with a green body, a pale belly, gold-rimmed scales, a forked red tail with golden rays, a red back fin with golden stripes, a gold pectoral fin, a red belly fin, white whiskers, and a 5 px crown with red and blue jewels. The crown sits on his head, sunk in with a dark rim.
- It uses the shared world palette, so there's no new sprite palette (the map has none to spare). The palette has no teal, so `GREEN` stands in for his teal body. To get the exact teal, a shared colour would have to be swapped out, and `GREEN` is also the presents' and holly's green.

## Part 2: the living town

A small system so more people and animals can move later (`world_map.cpp`, "the living town").

- **Movers step from cell to cell like the player**, on whole pixels, so the depth table sorts them against the houses and trees, and `sort_people()` sorts them against everyone else. `sort_people()` now compares feet, because the cats are 16 px tall, and it works the boxes out once a frame, which also made it cheaper.
- **They only start a new step in the walk loop** (`living_tick(true)`). In a scene (`idle()`) they finish the step they're on and wait, so a scene's paths stay right.
- **People who move stay in `npcs`.** `n.x`, `n.y` is the cell they're in or stepping into, and the cell they're leaving stays blocked until the step ends. So talking, bumping, snowballs and the guides' paths treat them like anyone else. `settle(n)` finishes a stride at once when you talk to them or hit them with a snowball.

### d) Cherry knits
- Her **handmade scarf** shows in all her art: bold red (#e82838) with white knitted stripes, both ends hanging down the front with fringe (one end down the back, one blowing behind from the side). It's `knit_scarf` in `make_characters.py`, also on her Snowball mini and her Ping Pong spectator.
- On the map she **knits while she stands**: two white needles crossing over a little piece of red knitting with a white stripe, and the yarn running to a ball by her feet. That's 4 frames (`chr_cherry` 12-15, `KNIT_KINDS`): 8 frames a stitch for 3 seconds, then a second's rest. When you talk to her she turns to you, then goes back to knitting. Everything else (character select, the games) uses her normal frames.

### e) Cheng jogs
- He wears **bright orange running shoes with white soles** in all his art (`runners:#f87818`).
- On the map he **jogs round the Rec Hall**: a 26-cell loop (`JOG_CORNERS` → `world_jog_route`). It runs along the snow north of the hall, the walkway between the hall and the Peng house, the east road and the snow beside the plaza's east walkway. He moves 3 px a frame with jogging frames (`chr_cheng` 12-17, `RUN_KINDS`: a longer stride, the body bouncing up a pixel, the lifted foot higher).
- **You in his way:** he jogs on the spot facing you for 40 frames, then turns and runs the loop the other way. He never walks into you.
- **`check_jog_route()` in `make_world.py`** stops the script if a cell of the loop is a doormat, ice, a door path, a present or someone's spot. It also stops it if Cheng standing on any one cell would cut a walkable cell off from the rest. So he can never trap you or block a door.
- **Talk to him:** face him and press A. He stops (finishing his stride), turns to you and says his line (the START tip). Then he jogs on.
- He picks up where he was on the loop each time the map opens (`g_jog_index`, `g_jog_way`; Reset progress forgets them).
- **Playing as Cheng, he doesn't jog** (you're him). His spot follows the stand-in rules (decision 0018).

### f) Lillian's cats
- **Pepper**, a fat white cat with grey and orange calico patches, and **Begonia**, a slimmer brown tabby. They're our own pixel art from Adam's photos; the photos aren't in the repo.
- `world_cats` is 16x16, 6 frames each: sitting, 2 walking, grooming, asleep, and purring with the eyes shut. It's in the shared world palette, so it needs no new palette. They're 2 sprites.
- **Round Lillian:** they stay within 2 cells of her (`world_cat_home_radius`), on snow or paths. That means no ice, doormat, present or anyone's cell. Now and then they stroll somewhere, groom or curl up for a nap.
- They're **in nobody's way**. A cat never blocks a cell, and if you walk onto one it hops aside, to the free cell beside it furthest from you.
- Wherever Lillian stands, they're with her. Playing as Billy, she minds the igloo, so the cats wander on the shore there.
- **Talk to a cat** (face it, A): it purrs at you, and the lines rotate: "Pepper purrs. Prrrrrr...", "Pepper rolls over for a belly rub!", "Pepper: Mrrp? (She wants a snack.)", "Begonia blinks slowly at you.", "Begonia rubs against your legs.", "Begonia: Mew! (So polite.)".
- **Playing as Lillian, they follow you** around the map along your footsteps: Pepper a step behind, Begonia further back. They trot to keep up and run when they fall behind. They wait at the shore when you go on the ice. Their first line adds "She loves you most!" or "She follows you everywhere.".

## Budgets
- **Sprites:** +2 (the cats). The tour's peak on the map is 92/128.
- **Palettes:** none new. The map is still 15/16.
- **Sort layers:** none new. The cats use the people's z -1/0/1 and the pile uses the footprints' pair.
- **BG:** 22/22 blocks, `bg_tiles 1472/2048`.
- **CPU:** the tour's map scenes are 0.47-0.71, the same as before (0.46-0.73), because `sort_people()` got cheaper. The high scores screen peaks at 0.94, as before.

## Testing
- `make_world.py`: paths, jog route, pond, depth audit (including the pile). All pass.
- `./build.sh all`.
- Dev tour (`SCENARIO=tour`): 15/15, 0 stuck, as Billy, as Lillian (the cats follow) and as Cheng (no jogger).
- Depth sweep (`SCENARIO=depth`): clean.
- Log lines: `EV living town: Cheng jogs from x,y`, `EV living town: Cheng turns round at x,y`, `EV living town: 2 cats by Lillian | follow you`, `EV living town: talked to <cat>, turn n`.

## Changing it
- The loop: `JOG_CORNERS` in `make_world.py` (run it: `check_jog_route()` must pass).
- The cats' range: `CAT_HOME_RADIUS`.
- The pile: `TREE_PRESENT_SLOTS` and `PILE_SIZES` (the depth audit checks them).
- The art: `CAT_ART` in `make_world_sprites.py`, `knit_scarf`, `runners`, `KNIT_KINDS` and `RUN_KINDS` in `make_characters.py`.
- Someone new who moves: give them a mover like `jog_tick()` and call it from `living_tick()`.
- To change a rule above, add a new decision file.
