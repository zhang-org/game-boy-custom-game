# 0052: Riding things by the pony, a carrot to feed it, hoofprints and Cheng's footprints

Date: 2026-12-05 · Status: accepted (Adam picked these from a list of options) · **Replaces this part of an earlier decision:** in [0048](0048-living-town-2.md), feeding the pony an *apple* (it's a carrot now). Everything else in 0048 and [0051](0051-living-town-3.md) still applies.

Adam wanted a little more round Ella and Alyssa to match their riding, but kept light: the area must stay open and easy to walk through (his paddock-fence feedback in 0051).

## 1. Alyssa's riding things
- A row of three on the snow between the north road and the pony's lane (`SADDLE_RACK`, `PONY_HAY`, `CARROT_BUCKET` in `make_world.py`: (8, 9), (9, 9), (10, 9)). Each is a blocked 'B' cell drawn on the ground layer:
  - **saddle rack** (8, 9), by the Wang house's corner: a wooden beam with a red, gold-edged saddle (like the pony's) and a bridle hanging from it.
  - **hay** (9, 9): a big bale with a small one on top (`hay_bale()`, like the Roost's).
  - **carrot bucket** (10, 9): a wooden tub with carrots and their green tops.
- Press A facing one: "Alyssa's spare saddle and / bridle, polished and ready.", "Two bales of hay: the / pony's winter snacks.", "A bucket of carrots. / The pony's favourite treat!".
- **Why there:** right above Ella, at (8, 10), her head covered the rack. Below the lane, the Stable's roof (top layer) covers the bottom half of the cells. Every path stays 2 cells wide (`make_world.py`'s checks).

## 2. Feed the pony a carrot
- The pony's menu says "Feed a carrot" (it was an apple). The carrot (world_fx 63) flies to its mouth, on the side it faces. It chews, head up and half down, not the grazing frame with its grass tuft. A heart floats up: "Crunch crunch! Yum!".
- **While it rests with Alyssa on it** (at Ella's end), talking to it gives a menu: "Feed a carrot", "Pat the pony", "Talk to Alyssa" (whoever rides). While it's moving, the rider just talks, as before.

## 3. Prints in the snow
- The pony leaves **hoofprints** (world_prints 4-5, a little horseshoe seen from above, its toe pointing the way it walks: mirrored when it walks left): one every 12 px, near and far side in turn (Adam: every 6 px was too many, and the old print didn't show the direction).
- **Cheng** leaves footprints (your footprint frames) on each snow cell of his jog, left and right in turn. On the paved path he leaves none, just like you.
- Like yours, they're on fresh snow only, under everyone (BG priority 3, z 2: no new sort layer). They turn pale after 4 s (`TRAIL_FRESH_FRAMES`) and vanish after 7 s (`TRAIL_GONE_FRAMES`). There are at most 12 at once (`TRAIL_POOL`; the oldest goes first).

## Budgets
- BG: ground ~312 tiles (it was ~301), still 10 blocks; top layer unchanged (374). 22 of 22 blocks.
- Sprites: up to 12 prints. Palettes: none new (the carrot is gold and green, the prints the snow shade).

## Testing
- `make_world.py`: every check passes. Dev tour: 15/15, 0 stuck.
- New log lines: `EV riding things: the saddle rack` / `the hay` / `the carrots`, `EV living town: fed the pony a carrot`.

## Changing it
- The props' places: `SADDLE_RACK`, `PONY_HAY`, `CARROT_BUCKET`; their art: `paint_riding_props()` in `make_world.py`. The carrot: `carrot()`; the hoofprint: `prints()` in `make_world_sprites.py`.
- The prints' timing and pool: `TRAIL_*` in `world_map.cpp`.
- To change a rule above, add a new decision file.
