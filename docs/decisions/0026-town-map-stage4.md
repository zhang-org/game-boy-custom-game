# 0026: Town map stage 4: no signs, door badges, house sizes, the pond's one hole, lamps in pairs

Date: 2026-12-05 · Status: accepted (Adam, stage 4 plan, "3. Town map") · **Replaces the sign part of [0011](0011-family-house-signs.md)** (the family signs, and with them the last-names exception for house signs) and the Ice Fishing sign, the hole layout and the house sizes of [0022](0022-town-map-stage3.md). The rest of 0011 and 0022 still applies: the houses follow the photos, there are no addresses or house numbers anywhere.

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
- **Snowmen** decorate a yard: the Roost's (3,6), the Wang house's (6,16), the Zhang house's (21,25), and the snow at the foot of the Big Hill, by the end of the northern lane (27,8).
- The **benches** moved to either side of the south road (11,20) and (19,20), clear of the Chen and Zhang roofs.
- **Snow Fort**: the pine on its right side (29,22) is gone, so you can walk down that side and out.

### VRAM
- Ground **251 of 256**, top **413 of 448** 8bpp tiles (were 254 and 438).
- New trick: a building's lower part that goes on the ground (`to_ground`, the Stable and the Rec Hall) is painted there whole, even where a lamp in front of it covers it later (`LayerCanvas.set()`), so those tiles still repeat.

## Part B: visuals

(Builder B adds the paths, the tree plaza, the chimney smoke, the 10 presents, the fish bucket and the King of the Pond trophy here.)

## Changing it
To move things, edit the lists in `gba/tools/art/make_world.py` and run `python3 tools/art/make_world.py`. It checks the paths, the pond puzzle and the draw order (`depth_audit.py`), and prints the tile counts. To change a rule above, add a new decision file.
