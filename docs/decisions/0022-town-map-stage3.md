# 0022: Town map stage 3: house scale, 2-cell paths, chimney smoke, Billy's igloo, presents under the tree, NPC stand-ins

Date: 2026-12-05 · Status: accepted (Adam, stage 3 plan, "6. Town map", parts A and B) · Replaces the Chen deck and the house sizes in [0011](0011-family-house-signs.md). The rest of 0011 still applies: the signs, the last-names exception and no addresses.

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

### Five different presents, and they go under the tree
- The 5 hidden presents are no longer golden. Each has **its own colour and size** (`world_fx` 16-20, glinting 21-25, in `world_present_spots` order):

  | # | Where | Present | Under the tree |
  |---|---|---|---|
  | 0 | near the Roost (2,4) | tall red box, green ribbon | back left |
  | 1 | on the ice (8,24) | long flat blue box, white ribbon | back right |
  | 2 | the eastern clearing (30,21) | green box, red ribbon, gold bow | middle |
  | 3 | south of the Snow Fort (28,27) | small pink box, white ribbon | front left |
  | 4 | by the Big Hill (21,2) | white box with red candy stripes | front right |

- They stay where they were (spread round town; one on the ice). Their draw order is checked with each present's own shape (`depth_audit.py`).
- **The tree starts bare underneath** (part A). When you find a present, it rises over your head, you see "You found a present! (n/5) It goes under the tree!", and it **flies to its slot under the tree** (`world_tree_present_slots`). The camera follows it there and back, like an ornament's flight: about 2 s, and A or B skips it.
- The presents under the tree are sprites, not BG art (the map's BG tiles are full). They use the ornaments' draw pair (top layer priority, z 2): in front of the tree, behind the people in front of it. Big ones go in the back row and small ones in front.
- **All 5 still turn the star golden.** Every "golden present" line is now just "present": the guides' hints, "How am I doing?", "ALL FIVE?! ... What a pile!", the README.

### Billy at the igloo and the King of the Pond
Billy (`npc_role::IGLOO_FISHER`) fishes by his igloo. Talking to him (`talk_to_igloo` in `world_map.cpp`) depends on the save, and the lines rotate each time you talk:

| When | What he says |
|---|---|
| Before your Ice Fishing Gold | Something huge lives under the ice, the King of the Pond, and nobody's caught him. Win Gold and he'll tell you his secret. (Third turn: the old ice tip, "you slide until something stops you".) |
| Gold earned, no bait yet | He gives you his **King bait** (`progress::give_king_bait()`). It rises over your head with a jingle: "You got the King bait! Take it to Ice Fishing!" Then he tells the mystery: the biggest fish in the world, he's fished here all his life and never caught him. Hit the gold zone 3 times in one go and he might bite, and he'll come running to help. |
| You have the bait | "Hit the gold zone 3 times in one go!", "Seen a big shadow? Felt a rumble? That's the King!" (Ice Fishing's hints, decision 0019), the ice tip. |
| The King was caught (`king_caught_count() > 0`) | "You caught the KING OF THE POND!", "We reeled him in together!" (Ice Fishing's cutscene has him run in to help), "Caught the King: n times!" |

- The guides say "Billy has something for you, at the igloo by the pond!" after your Gold until you have the bait (in their hints and the post-game greeting). They name whoever runs the igloo.
- The bait is a sprite (`world_fx` 26). It's given once and never taken back (decision 0018).

### NPC stand-ins
- `assign_people()` uses the foundation's table (`npc_role_filler()`, decision 0018) for every spot: each townsfolk spot's role is the one whose default person is the spot's favourite (`NPC_SPOTS`), and the guides are `GUIDE_ADAM` / `GUIDE_CHARLY`.
  - **Playing as Billy, Lillian minds the igloo.** Her lines talk to you: "Hi Billy! I'm minding your igloo", "Gold at Ice Fishing, Billy! You left this in the igloo:" (the bait), "Billy, you caught the KING!". The Chen house is empty then.
  - **Playing as Adam or Charly, the other brother is the only guide** (no stand-in), as before.
  - The igloo is never empty, and its fisher holds the rod whoever they are.
- **The SELECT and START tips are always spoken.** They belong to the first two spots (the Chen house and the Peng house). If one is empty (as Billy: the Chen house; as Bo: Cheng's spot, because Cheng stands in at Bo's), the nearest person in town says that tip instead of their own line. The igloo's fisher never does: they keep their King of the Pond talk.

### Text sync
- **Star Climb** (decision 0021, the Toy Workshop jumper that replaces Gift Tower): the guides' intro now says "Ice Fishing and Star Climb go by score too!", and "Most played" says "Up, up, up to the stars!". The doormat, hints and handovers read the game's title from `sb_games.cpp`, so they follow the rename.
- **Show Jumping** (decision 0020, auto-run): Alyssa says "Show Jumping is easy: the pony runs, you press A!" (it said "Try Pony Gallop").
- **Ice Fishing** (decision 0019, 3 casts): Billy's lines above. No map line counts casts or bait any more.
- **Sled Dash** (decision 0023, hearts and finish line): no map line talks about times or ghosts, so nothing changed.
- The intro's order changed a little: the level rules first, then which games go by score.

### Dev ROM
- `SCENARIO=presents`: all 5 found (mid-game), a step in front of the tree, `SHOT scenario_presents`.
- `SCENARIO=kingbait`: Ice Fishing Gold, no bait, right above the igloo. A, and Billy gives the bait (`EV king bait`, `SHOT igloo_king_bait`). A Billy player plays as Ella here, so Billy is there.
- `SCENARIO=asbilly`: the same, played as Billy: Lillian gives him the bait.
- `SCENARIO=kingcaught`: bait and the King caught once: the fisher's reaction.
- `present5` now also shows the flight: `SHOT present_tree_4` when the fifth present lands under the tree.
- `EV igloo fisher <name> [(stand-in)]` when the map builds, `EV present under the tree <i>`.

## Changing it
To move things, edit the lists in `gba/tools/art/make_world.py` and run `python3 tools/art/make_world.py`. It checks the paths, the pond puzzle and the draw order (`depth_audit.py`), and prints the tile counts. To change a rule above, add a new decision file.
