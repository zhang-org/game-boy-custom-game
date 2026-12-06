# 0072: The town reacts when you can press A

Date: 2026-12-06 · Status: accepted (Adam picked "the world reacts to you", "right next to it and facing it", "every time") · Adds to [0031](0031-town-map-polish-5.md) (the doormats' glint) and [0039](0039-living-town.md) (the living town)

## Why
Nothing showed which things in town you can press A on. Adam wanted a signal that looks natural, not like a tips guide: no icons and no text.

## What happens
When you stand next to something A works on **and face it**:

| What | How it reacts |
|---|---|
| Everyone in town, the guides and the igloo's fisher | turn to look at you and do a 3 px hop (about 1/6 s), then keep looking until you turn or step away |
| Pepper and Begonia | sit up, look at you, hop |
| The pony (and its rider) | head up, the rider looks your way, both hop |
| The reindeer (any cell of their yard, the sleigh too) | the one A would pet puts its head up and hops |
| The big tree, the family doors, benches, snowmen, the hay shelter, the saddle rack, the pony's hay, the carrots, the igloo's plaque (once the trophy hangs), a hidden present | one quick gold glint (25 frames) |
| Game doormats | nothing new: they keep their own glint and the info box |

- Once per approach: again only after you turn or step away and come back. No sound.
- Only when your step is finished. Nothing reacts while you walk or run past, slide, or during scenes, text boxes and menus.
- Cheng, the ridden pony and the cats finish the step they're on, look at you for 1.5 seconds, then go on their way, so standing by the lane never stops the town. Everyone else goes back to what they were doing when you leave (rod, knitting, paddle, brush, snowman).
- A hidden present glints only where A would pick it up.
- The glint is gold: the doormats' white one can't be seen on snow or a snowman, and looks like a snowflake. Only the golden trophy gets the white one.

## How it works (`gba/src/world_map.cpp`)
- `target_at(x, y, dir)` is the one list of everything A does on the map. The A button and the reactions both use it. **Add new A things there** (and a `twinkle_spot()` if the default spot looks wrong).
- `react_tick()` runs once a frame in the walk loop, after `sort_people()`. The hop is only drawn: `react_lift(0)` puts them down at the top of the next frame, so nobody's cell or draw order changes. The guides' "!" follows the hop.
- No new sprite: the twinkle borrows the glint of the doormat furthest from you, which is off the screen (`world_door_glint` frames 3-5 are the gold ones). No new palette or sort layer.
- Check: `SBT_MAP_REACT_SWEEP` (DEVELOPMENT_NOTES §11) tries every free cell and facing, really presses A, and fails if something reacts where A only throws a snowball or the other way round.
