# 0031: Town map polish 5: doormat glints, a narrower and deeper Rec Hall, a symmetric Peng house, Billy away from the doormat, presents under the branches

Date: 2026-12-05 · Status: accepted (Adam, Preview 4 playtest) · **Replaces these parts of [0026](0026-town-map-stage4.md):** "Badges over the game doors", the Rec Hall and Peng house bullets under "Houses", Billy's bullet under "Who stands where", the hole under "The pond", and "Under the tree" under "Presents". Everything else in 0026 still applies: no signs, the stone paths, the smoke, the snowmen, 10 presents.

Adam's playtest of Preview 4: no signs is "much much better", the paths are "super super good", the new smoke "looks great", the snowmen are fine. These five things changed.

## 1. A glint on the doormat instead of a badge over the door
- The bobbing badges caught the eye too much and looked unnatural. They're gone (`world_doors` is deleted).
- Now **a small glint twinkles on every game's doormat** now and then: a white sparkle with pale gold tips that grows and fades (`world_door_glint` frames 0, 1, 2, 1, 0, 5 frames each), then a second one at another spot on the mat 32 frames later. All 7 doormats work the same way, each one out of step with the others.
- **A little more often when you're near:** one pair of glints every 170 frames, or every 70 frames when you're 3 cells or less from that doormat.
- It sits on the doormat itself, so it says "stand here". The game's name still shows when you step on it.
- Budget:
  - 7 sprites of 8x8, so 7 sprite tiles (the badges were 7 of 16x16).
  - The world sprite palette, so no new palette.
  - The footprints' pair (BG priority 3, z 2), so no new sort layer. That pair is under everyone and behind the top layer.
  - The tiles change only when a glint's frame changes.
- `sb_world_layout.h` has `world_doormats[7]` (cells, in game order) in place of `world_door_markers`.

## 2. The Rec Hall (Ping Pong): 3 cells wide, 5 deep
- The way up the plaza's east side was 1 cell wide. Charly stands at (17,16) and the hall's west wall was at cell 19.
- The hall is now **cells 20-22** (it was 19-22), so cells 18-19 are free from the east road all the way up to the northern lane. That's a 2-cell walkway everywhere, Charly's spot included. Charly doesn't move.
- It **grew north instead: rows 10-14** (it was 12-14), a long hall seen from its gable end (`REC_HALL` and `paint_rec_hall()`):
  - The blue roof runs back from the front gable, with snow along the ridge and the back edge.
  - The big paddle lies on the roof.
  - The front is left-right symmetric: the door in the middle of cell 21, a window either side, a round window up in the gable, and Christmas lights along the eaves.
  - The doormat (21,15), its lamps (20,15) and (22,15), and its path are where they were. The hall has no chimney any more, so there's one less smoke.
- **No L-shaped wing towards the Peng house.** Any wing to the right would pinch the 2-cell walkway between the hall and the Peng house (cells 23-24) to 1 cell. So the hall grew north only.
- The hall is on the ground layer below its back edge (`to_ground` from row 10): people behind it stand in row 9 and only overlap the roof's top strip and the paddle. This keeps the top layer within its blocks.

## 3. The Peng house: the brick part is symmetric
- Still 6 cells (25-30). It can't grow a cell to the left: the 2-cell walkway (23-24) and the narrower hall (20-22) use all the room, and on the right the house already reaches the forest edge at cell 30.
- Instead, **the brick part is 4 cells wide** (it was 58 px). The brick either side of the tall white entry is now exactly the same: 26 px, with a window upstairs and downstairs 8 px from the entry. The garage gable on the right is 2 cells wide (it was 38 px).
- The door didn't move (over the line between cells 26 and 27), so its 2-cell path (26-27) is still centred on it.

## 4. Billy at the pond: away from the doormat
- Billy stood right beside the Ice Fishing doormat, so trying to talk to him often started the game.
- Now **Billy stands at (5,21)**, by the igloo's doorway, two cells left of the doormat. **His cooler (6,21) stands between him and the doormat.**
- You talk to him from the cell above him, **(5,20)**. That cell isn't next to the doormat, and the cooler blocks the way round, so you don't end up on the doormat by mistake. Coming down the path you go two steps left, then face down.
- **The pond's one hole is now a long hole three cells wide** (5-7, row 22, all blocked):
  - Billy's rod drops into its left end (`IGLOO_HOLE` (5,22), right below him).
  - Its right end is right below the doormat, so the path still ends at the doormat and you can't step past it onto the ice.
  - The ice puzzle is unchanged: every ice cell can get back to the shore, and the present on the ice takes 1 slide.
- The King trophy still hangs over the igloo's doorway, right next to Billy. The `igloo`, `kingbait`, `asbilly` and `kingcaught` scenarios put you at (5,20).

## 5. Presents under the tree: under the branches, in front of the trunk
- The pile was drawn over the tree's lowest branches, because the presents were on the top layer's priority.
- The found presents are now sprites **between the two map layers** (BG priority 3, z 2, the footprints' pair):
  - They're in front of the ground. `make_world.py` now puts the trunk below the branches on the ground layer, so the presents are in front of the trunk.
  - They're behind the top layer, so the lowest branches hang over the back row's tops, like real presents under a tree.
  - The guides and anyone in front of the tree are drawn in front of them. People behind the tree never overlap them.
- New slots (`TREE_PRESENT_SLOTS`), the same pile shape: 4 big ones at the back, 3 in the middle, 3 small ones in front. The boxes stand on the ground at the foot of the tree, between the guides, from y 265 (back) to y 272 (front, the bottom of the tree's blocked cells), so none is in a cell anyone walks on. Any number from 1 to 10 looks right, because each present has its own slot.

## VRAM
- Ground **308** tiles (10 blocks), top **379** (12 blocks): still **22 blocks**, and the dev ROM's resource log still shows `bg_tiles 1472/2048` at the peak.
- Most of the hall and the trunk moved to the ground layer, so the top layer now has 5 tiles to spare and the ground 12.

## Changing it
To move things, edit the lists in `gba/tools/art/make_world.py` and run `python3 tools/art/make_world.py`. To redraw the glint, edit `door_glints()` in `make_world_sprites.py`. To change a rule above, add a new decision file.
