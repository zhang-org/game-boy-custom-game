# 0022: Town map stage 3: house scale, 2-cell paths, chimney smoke, Billy's igloo, presents under the tree, NPC stand-ins

Date: 2026-12-05 · Status: accepted (Adam, stage 3 plan, "6. Town map") · Replaces the Chen deck and the house sizes in [0011](0011-family-house-signs.md). The rest of 0011 still applies: the signs, the last-names exception and no addresses.

## Part A: layout

### Houses at one scale
- The **Chen house is the reference**: 4 cells wide, two storeys, about 66 px tall.
- The **Zhang** and **Peng** houses are 5 cells wide, two storeys, about as tall as the Chen house. The Peng house takes a bite out of the eastern woods.
- The **Wang** house is 6 cells wide, a little bigger than the others. It's still a Cape Cod, so it's wide rather than tall, and it moved down a row.
- The **pony's paddock** sits right of the Wang house and behind the Stable (the Stable's roof hides its back fence). It's open on the right, where you walk up to the horse.
- The Toy Workshop (Qiu), the Roost, the Rec Hall and the Stable stay as they were.
- `FAMILY_HOUSES` in `make_world.py` has the footprints. The house art still follows the photos in Adam's private doc. There are no addresses anywhere.

### Every path is at least 2 cells wide
- Every path looks **36 px wide** (`PATH_WIDTH`). Each one is a rectangle of cells in `ROADS`, of one of two kinds:
  - **2 cells thick:** both rows (or columns) are the path.
  - **1 cell thick:** the short paths up to a door, and the north and south roads, which line up with the tree. They are painted 36 px wide, centred on their cell, and the cells on both sides must be free.
- **`check_paths()` in `make_world.py` enforces it.** The script stops if a lamp, snowman, tree, bench, sign or someone's spot pinches a path to one cell.
- To fit, several props moved: lamps, snowmen, benches (now on the plaza's edge, clear of the chimneys), signs and people's spots.

### The guides
- **Adam stands 1 cell right and Charly 1 cell left** of where they stood before: at the tree's bottom corners (13,16) and (17,16), in front of the tree and out of the walkway round the plaza. The tree's blocked cells shrank to make room.

### Chimney smoke
- **Every chimney smokes:** 3 puffs per chimney rise, drift a little to the right, grow, and fade from grey to white (`world_fx` frames 12-14).
- The painters list every chimney they draw (`CHIMNEYS`, then `world_chimneys` in `sb_world_layout.h`), so a new chimney smokes by itself. Today that's the Roost, the Rec Hall, the Chen house (its photo shows one) and the Zhang house.
- The smoke uses BG priority 1 and z -1, the pair the "!" bubbles already use, so it adds no new sprite sort layer, and it uses the world sprite palette.
- **The Zhang chimney** used to float beside the roof. It now stands on the left slope of the hip roof, and the roof hides its foot.

### The pond is the fishing spot: Billy's igloo
- **The Chen deck is gone.** Billy (`npc_role::IGLOO_FISHER`) fishes next to his **igloo** on the pond's shore, at `world_igloo_fisher_spot` (5,21). He faces his own hole in the ice (`world_igloo_hole`), beside a **bucket of fish**.
- Whoever stands at that spot holds a short rod (`world_fx` frame 15) over the hole.
- The **Ice Fishing doormat stays where it was**, at the end of the path down to the pond (7,21). A new **"Ice Fishing" sign** stands by the igloo.
- The igloo, the bucket and the hole are drawn on the ground layer: nobody can stand where they would overlap a person.

### The tree starts bare underneath
- The painted presents under the tree are gone. `world_tree_present_slots` gives 5 spots under the tree, one per hidden present in `world_present_spots` order (sprite centres, back row first). Part B fills them.

### VRAM
- The map's BG tiles are still within their blocks: ground **254 of 256**, top **438 of 448**. Several tricks made room:
  - Ground tiles that the top layer covers completely become plain snow.
  - The snow texture goes on last, only on plain snow cells.
  - The Snow Fort's blocks and the igloo's courses line up with the 8x8 tile grid.
  - The pond has two shine streaks instead of four.

### Dev ROM
- `SCENARIO=igloo`: stand right above the igloo's fisher, facing them.
- `SCENARIO=looks`: a camera tour (`world_look_spots`) that takes `SHOT look_<name>` of every house, the tree and the guides, the igloo and every path, then logs `EV dev looks done`.

## Part B: story and text

(Added by part B on the same branch: the presents under the tree, Billy and the King of the Pond, the NPC stand-ins, and the text sync.)

## Changing it
To move things, edit the lists in `gba/tools/art/make_world.py` and run `python3 tools/art/make_world.py`. It checks the paths, the pond puzzle and the draw order (`depth_audit.py`), and prints the tile counts. To change a rule above, add a new decision file.
