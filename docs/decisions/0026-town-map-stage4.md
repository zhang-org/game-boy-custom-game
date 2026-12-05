# 0026: Town map stage 4: no signs, door badges, house sizes, the pond's one hole, lamps in pairs, stone paths, a small plaza, 10 presents, the King trophy, soft smoke

Date: 2026-12-05 · Status: accepted (Adam, stage 4 plan, "3. Town map") · **Replaces the sign part of [0011](0011-family-house-signs.md)** (the family signs, and with them the last-names exception for house signs) and the Ice Fishing sign, the hole layout, the house sizes and the 5 presents of [0022](0022-town-map-stage3.md) (now 10), and the "5 hidden presents" of [0006](0006-story-and-town.md). The rest of 0011 and 0022 still applies: the houses follow the photos, there are no addresses or house numbers anywhere.

## Part A: layout

### No signs
- **Every sign is gone**: the five "<Last name> family" signs and the "Ice Fishing" sign. A game door's name already shows when you step on its doormat.
- So the map shows **no last names** any more. The exception in 0011 isn't needed: everywhere in the game and the repo, people are first names or nicknames only (CLAUDE.md section 6).
- `FAMILY_SIGNS`, `PLACE_SIGNS`, `SIGN_FONT` and the sign painter are deleted from `make_world.py`. It freed about 25 top-layer tiles.

### Badges over the game doors
- Every one of the 7 game doors has a **badge**: a round white badge with a red rim and a little point underneath, with the game's picture inside, bobbing gently (0, 1, 2, 1 px down, a step every 16 frames):

  | Game | Picture | Where |
  |---|---|---|
  | Jingle Flap | a reindeer's head | over the Reindeer Roost's door |
  | Ping Pong | a red paddle and a ball | over the Rec Hall's door |
  | Sled Dash | a red sled | over the doormat at the foot of the Big Hill |
  | Star Climb | a gold star | over the Toy Workshop's arch |
  | Ice Fishing | a fish | over the fishing hole, right below its doormat (it has no door) |
  | Show Jumping | a horseshoe | over the Stable's barn doors |
  | Snowball Fight | a flying snowball | over the Snow Fort's gate |

- They're sprites (`world_doors`, frame = game id, made by `make_world_sprites.py` in the shared world palette, so no new palette), on the pair the chimney smoke and the "!" bubbles use (BG priority 1, z -1): no new sort layer. `make_world.py` writes where each one floats (`world_door_markers`): `DOOR_MARKER_RISE` (26) px above the middle of its doormat's top edge, so its point sits just over the door and above the head of whoever stands on the mat.

### Houses
- The **Ping Pong hall (Rec Hall) is 4 cells wide** (it was 5): cells 19-22, its door at (21,15), right of its middle, with a window either side and a lamp either side of the doormat. The paddle on its roof and the door work as before.
- The **Peng house is 6 cells wide** (25-30, rows 12-14), like the Zhang house: the brick two-storey part with the tall white entry over the line between cells 26 and 27, and the garage gable on the right. Its door path is 2 cells wide (26-27, rows 15-16). The pine at (30,15) is gone (it covered the garage's bottom right corner: blocked snow now). A **2-cell walkway** (cells 23-24) runs between the hall and the Peng house.
- The **Zhang house is 6 cells wide** (17-22): the garage on the right is two cars wide (42 px) and a storey tall under its own hip roof, to scale with the rest of the house.
- The **Chen and Zhang houses stand one row higher** (rows 22-24), so each has a **front yard** (row 25) between it and the southern lane, like the Peng and Wang houses.

### Who stands where
- **Lillian** stands in her front yard, right in front of the Chen house's door (12,25).
- **Bo** stands by the Peng house's door, right of its path (28,15). Cheng is by the garage (29,16).
- **Billy** fishes right beside the Ice Fishing doormat (6,21), next to his bucket (5,21). Talk to him from the cell above him (6,20), at the bottom of the path.

### The pond
- **One fishing hole**, two cells wide (6-7, row 22, both blocked; `IGLOO_HOLE_CELLS`). Billy's rod drops into its left half (`IGLOO_HOLE`, right below him), and its right half is right below the Ice Fishing doormat. So the **path down to the pond ends at the doormat**: you can't step past it onto the ice. You get onto the ice from the shore beside it, as before (the present on the ice still takes 1 slide).
- The bucket no longer stands in the way to Billy. Two stray pebbles on the shore are gone.

### Lamps, snowmen, the Snow Fort
- **Lamps stand in pairs**: either side of the plaza's north entrance (13,9) and (17,9), and either side of the Toy Workshop's, the Rec Hall's and the Stable's doormats. None stands on a path or beside a 1-cell one (`check_paths()`). The lamp between the tree and the Rec Hall that blocked the way up the plaza's east side is gone, and so is the snowman next to it.
- **Snowmen** decorate a yard: the Roost's (3,6), the Wang house's (6,16), the Zhang house's (17,25, beside the front door and clear of the garage door), and the snow at the foot of the Big Hill, by the end of the northern lane (27,8).
- The **benches** moved to either side of the south road (11,20) and (19,20), clear of the Chen and Zhang roofs.
- **Snow Fort**: the pine on its right side (29,22) is gone, so you can walk down that side and out.

### VRAM
- Ground **251 of 256**, top **413 of 448** 8bpp tiles (were 254 and 438).
- New trick: a building's lower part that goes on the ground (`to_ground`, the Stable and the Rec Hall) is painted there whole, even where a lamp in front of it covers it later (`LayerCanvas.set()`), so those tiles still repeat.

## Part B: visuals

### Stone paths
- The paths are **rounded stones** in two courses, offset like a wall (an 8 px course of a wide and a narrower stone, a 6 px course of a short and a long one), each stone its own shade of tan (`STONES`, `STONE_COLS` in `make_world.py`). They were bricks in perfect rows.
- The **edges are slightly uneven**: along an edge, each 16 px stretch is either straight or the snow reaches 1-2 px further in (`EDGE_SHAPES`, `EDGE_PICK`), with a soft snowy rim, and the stones by the snow look rounder.
- Here and there a stone has **snow on it** or is a darker, worn one (`STONE_VARIANTS`, only where a whole block is stones).
- The **walkable cells are the same**. The roads into the plaza are a little longer (they used to end inside the big oval), so the 2-cell rule (`check_paths()`) covers them too.
- Everything repeats every 16 px and reads the same backwards and upside down, so mirrored tiles are shared. Even so the paths need ~59 ground tiles (they took ~35); every extra edge shape would cost ~25 more.

### The tree plaza
- The plaza is **one small oval round the tree** (`PLAZA`: 120 x 112 px, centred on the tree's foot; it was 152 x 176). The roads reach it; its edge follows the stones like every path's. Cells off the stones are snow now (footprints show there), still walkable.

### Presents: 10, one for each of the family
- **10 hidden presents** (`PRESENT_COUNT` 10). Present i is for character i (`sb::chr`: Adam, Charly, Billy, Bo, Cherry, Lillian, Cheng, Ella, Aiden, Alyssa). When you find one it says who it's for: "A present for Bo!" ("A present for you!" if it's yours), "3 of 10 found.", "It goes under the tree!".
- The first 5 keep their spots, so saves keep the ones found. The new ones (`PRESENT_SPOTS` 5-9): above the Wang house's roof (2,9), between the Zhang garage and the Snow Fort (23,22), behind the Big Hill (29,3), the top of the walkway between the Rec Hall and the Peng house (24,12), and the south-west corner below the pond, in a gap in the woods (5,27).
- **New art**: classic gift boxes seen a little from above (a lit lid that overhangs, a ribbon down and round the box, a bow), in red, blue, green, gold, pink and white, some with dots or stripes or candy stripes, all different sizes (`world_fx` 16-25, glinting 26-35; the King bait moved to 36). The world sprite palette's BLACK (almost the same as the outline colour) became BLUE for them.
- **Under the tree** they make a little pile between the guides: 4 big ones at the back, 3 in the middle, 3 small ones in front (`TREE_PRESENT_SLOTS`).
- **All 10 still turn the star golden.** The counts in the text say 10 ("All 10 presents found!", "ALL TEN?!", "Psst! 3 presents are still hidden", the ornament screen's "Presents 2/10").
- **Save**: presents 0-4 stay in slot 22 (bits 16-20); presents 5-9 are in **record slot 34**, `PRESENTS_MORE` (bits 0-4). This decision claims slot 34 (slots: [0017](0017-record-slots.md)). No conversion: an old save has 0 there.

### Billy's fish cooler
- Billy's bucket was a grey pail that looked like a flower pot. It's now a **red fish cooler like the one in the Ice Fishing game** (its HUD cooler, `make_cooler()`): a red box with a white band and a handle, the white lid open and leaning back, and blue, gold and pink fish tails sticking out. On the ground layer, same cell (5,21).

### The King of the Pond trophy
- Once the King has been caught (`progress::king_caught_count() > 0`), a **mounted King of the Pond trophy** hangs over the igloo's doorway from then on: the golden King with a crown for a back fin, leaping across a dark wooden plaque with a gold name plate (`world_trophy`, 32x16, shared world palette; `world_igloo_trophy` in `sb_world_layout.h`). It's on the smoke's pair (BG priority 1, z -1): no new palette or sort layer.
- The igloo's fisher shows it off (the first of the three post-King turns, after the existing line): Billy says "See him over my door? Best trophy in the whole town!"; when you play as Billy, his stand-in says "Look up, Billy! Your King hangs right over your door!".
- Dev: `SCENARIO=kingcaught` (add `PLAYER=billy` for the stand-in) shows it.

### Chimney smoke
- The smoke now looks and moves like the **Ice Fishing cabin's** (`fishing.cpp` `update_smoke()`, `make_fishing.py` `make_smoke()`): 4 soft round puffs per chimney, one every 30 frames, each rising 0.3 px and drifting 0.2 px a frame (sub-pixel, so it's smooth), growing in 3 sizes every 36 frames and thinning out, gone after 110 frames of its 120. White with a pale blue-grey rim (no dark outline), so it reads on the roofs and the snow. It was 3 grey-outlined puffs per chimney rising 48 px in 120 frames in whole-pixel steps with a wobble.

### VRAM
- Ground **~275** tiles (9 blocks of 32), top **~413** (13 blocks): **22 blocks**, the same as Preview 3 (8 + 14). The dev ROM's resource log shows `bg_tiles 1472/2048` at the peak, as before, and the tour, intro, handover and post-game boxes still fit. `make_world.py` now prints the blocks and stops above 22.
- The pond moved 2 px to x = 88 (a tile edge), so its left and right halves share tiles: the ice cells are exactly the same, and it saved 12 ground tiles.
- The top layer has only 3 tiles to spare (a 417th takes a 14th block).

### Dev ROM
- `present5` is now **`present10`**: 9 of 10 found, standing next to the 10th (Alyssa's, (5,27)). `presents` has all 10. The Progress page lists all 10 presents with who each is for; the checklist's present items cover two presents each (still 30 items).

## Changing it
To move things, edit the lists in `gba/tools/art/make_world.py` and run `python3 tools/art/make_world.py`. It checks the paths, the pond puzzle and the draw order (`depth_audit.py`), and prints the tile counts. To change a rule above, add a new decision file.
