# 0047: Town map round 8: a Star Tower for Star Climb, the Reindeer Roost as a yard, family door messages

Date: 2026-12-05 · Status: accepted (Adam, round 8) · **Replaces these parts of earlier decisions:** in [0011](0011-family-house-signs.md), "the Toy Workshop is her family's house too" (the Qiu house is no longer a game entrance); the Reindeer Roost cabin and the Toy Workshop entrance in [0022](0022-town-map-stage3.md) and [0026](0026-town-map-stage4.md); Star Climb's place "the Toy Workshop" in [0021](0021-star-climb.md) (on the map only: the climb's first zone is still called "Workshop"); the Roost's snowman at (3, 6) in 0026. Everything else in those files still applies.

## 1. Star Climb gets its own building: the Star Tower
- Star Climb used to start from the Toy Workshop, which was also the Qiu family's house. Now it has its own building, between the Reindeer Roost and the Qiu house: **the Star Tower** (`STAR_TOWER` = cells 9-11, rows 3-5; `paint_star_tower()` in `make_world.py`).
- It looks like the climb: a tall, narrow tower (32 px wide) of cream boards on a stone foot, with two blue bands, two round windows one above the other, an arched blue door with a little gold star, Christmas lights under the eaves, and a pointed night-blue roof with snow down its sunny side and a few gold stars. A **big gold star** sits on top, above the woods. A **ladder** leans on its right side, and a **spring** waits by the door.
- Its doormat is **(10, 6)**, right under the door. The doormat's box says "Star Tower" (`sb_games.cpp`; it said "Toy Workshop"). The glint follows the doormat by itself (`world_doormats` comes from the layout).
- The Roost's snowman moved from (3, 6), where it hid the new hay shelter, to **(11, 6)**, beside the tower's door. Saves keep its outfit by index.

## 2. The Qiu house moved 2 cells right and is just a house now
- `QIU_HOUSE` = cells 14-20 (it was 12-18), same art (`paint_qiu_house()`, which was `paint_workshop()`). Its door is (17, 5).
- The workshop's present in the garage's gable is now a **wreath**, because this is a home now, not a workshop.
- Things that moved with it: its lamps (16, 6) and (18, 6), Cherry's spot (15, 6), and the two present piles (13, 6) and (20, 6). It moved 2 cells, not 1: with 1 cell, its right lamp would have stood in the same column as the plaza's lamp at (17, 9), and the depth audit refused that.
- Pines fill the gaps either side of the tower (column 8, columns 12-13) and the woods behind the house (row 2 up to cell 20), so there's no snow back there that looks walkable but can't be reached.

## 3. Jingle Flap: no cabin, just the reindeer's yard
- The Reindeer Roost cabin is gone. Now the yard (`REINDEER_YARD` = cells 3-7, rows 4-5, all blocked) has:
  - a little open **hay shelter** in its left cell: two posts, a snowy plank roof, a plank back wall and two bales of hay;
  - **Santa's sleigh** right over the doormat (5, 6), which hasn't moved;
  - the **two reindeer** (sprites) harnessed in front of it. Their positions are in the layout header now (`world_reindeer`, `REINDEER` in `make_world.py`); before, `world_map.cpp` and `depth_audit.py` each had them hard-coded.
- It's all on the ground layer: nobody can stand behind it, because the woods are right there.
- Walk onto the doormat under the sleigh and press A: Jingle Flap, as before. Facing the reindeer pets them, as before. Facing the hay shelter (`world_hay_cells`) says "A cosy hay shelter. The reindeer love a hay snack!".

## 4. Family houses say whose they are
- Walk up to a family house's front door, face it and press A: **"The Peng family's house."**. There's a select sound and a message box.
- 5 houses (`FAMILY_DOORS` → `world_family_doors`): Chen (12, 24), Zhang (18, 24), Peng (26, 14) and (27, 14) (the door is over the line between them), Wang (4, 12) and Qiu (17, 5).
- These are the family names decision 0011 already gives these houses (its exception for the house signs, which stage 4 took off the map). **No new surname**, and `check_family_doors()` stops the script if one appears. Dialogue stays first names only.
- The wall cell either side of a door counts too, because Lillian stands right in front of the Chen door. You press A facing up, from below.
- None of the family houses is a game entrance any more, so this never gets in the way of a game.

## Budgets
- **BG:** ground 316 tiles (10 blocks), top 374 tiles (12 blocks): still 22 of 22. The cabin's tiles paid for the tower. The tower's bottom 16 px go on the ground layer (`to_ground`), so both layers fit their blocks.
- **Sprites and palettes:** nothing new. The reindeer only moved.
- The depth audit passes (people, presents, the reindeer and the snowman outfits). So do the paths, the jog route and the ice puzzle (still 7 slides).

## Testing
- `python3 tools/art/make_world.py`: all checks pass, plus the new "family doors" line.
- `./build.sh all`.
- Dev tour (`SCENARIO=tour`): 15/15, 0 stuck, 0 `CHECK FAIL`. Its BFS walks to the new Star Climb doormat by itself.
- New dev scenario `doors`: you start right below the Wang door, facing it. Press A: "The Wang family's house." (`EV family door Wang at 4,12`). The looks tour has a new `star_tower` spot.
- New log lines: `EV family door <family> at x,y`, `EV hay shelter at x,y`.

## Changing it
- Positions: `STAR_TOWER`, `QIU_HOUSE`, `REINDEER_YARD`, `HAY_CELLS`, `REINDEER` and `FAMILY_DOORS` in `make_world.py`. Run it: every check must still pass.
- The art: `paint_star_tower()`, `paint_roost()`, `paint_qiu_house()`.
- To change a rule above, add a new decision file.
