# 0074: Adam takes photos, Charly plays on his handheld, Lillian looks after her cats

Date: 2026-12-06 · Status: accepted (Adam asked for Charly's and Lillian's; a photographer is what he picked for himself) · Adds to [0039](0039-living-town.md), [0048](0048-living-town-2.md) and [0051](0051-living-town-3.md) (the living town)

## What they do
| Who | Where | What |
|---|---|---|
| Adam | left of the big tree | Holds a camera at his chest, lifts it, aims, flash, looks down at the photo, nods twice. One photo every 4 to 7 seconds: of you when you're near (not behind him), else of Cheng jogging past, else of the tree. Every third one is always the tree. |
| Charly | right of the big tree | Plays on a small grey handheld, thumbs going, the screen lit. Every 5 to 8 seconds the round ends: a fist in the air, or a wince at a dark screen. |
| Lillian | by the Chen house | Every 5 to 9 seconds (after the last one) it's the next of: a treat for Pepper, petting Begonia, a treat for Pepper, petting Begonia, and so on. After eating, Pepper is petted too. For a treat she crouches and holds it out until Pepper comes. They purr, eyes shut, and a heart floats up. Pepper gets her head scratched, Begonia gets her butt patted. |

## When they stop
- **At once**, with everything put away and a normal standing frame: when you talk to them or press A on anything, when they look at you because you walked up ([0072](0072-town-reacts.md)), in any scene or text box, when a snowball hits someone, and when the Start menu opens.
- **They start again** after 2 quiet seconds (`FAMILY_REST`, 120 frames) back on their own spot.
- The "!" over a guide shows as always and doesn't stop them.
- Only Adam, Charly and Lillian themselves, and never the one you play. Lillian standing in at the igloo (when you play Billy) just fishes. If you step between her and the cat, or face the cat, she lets it go and tries again later.

## How it works
- `photo_tick()`, `game_tick()` and `cat_time_tick()` in `gba/src/world_map.cpp` run only in the walk loop (`living_tick(true)`). In scenes `living_tick(false)` stops them.
- Text boxes freeze the map, so the map's `message()` is a local wrapper that calls `family_stop()` first. **A new scene that turns Adam, Charly or Lillian in the walk loop should call `family_stop()` before it turns them.**
- The art is extra frames on their own sheets (`make_characters.py` `PHOTO_KINDS`, `GAME_KINDS`, `CAT_KINDS`; the Santa hat copies have them too), in colours each of them already had. The flash and the treat are part of the frames. The heart is Easton's ([0073](0073-easton.md): the spare `effect` sprite, lent), and is skipped while something else has it. So: no new sprite, palette or sort layer.
- Lillian crouches 1 px lower than she stands, so she's drawn in front of the cat and her hand shows.

## Testing
- Log lines: `EV family idle: Adam takes photos`, `Charly plays on his handheld`, `Lillian calls Pepper for a treat`, `Pepper gets a treat`, `Begonia gets petted`, `<name> stops`.
- Checked: tour 17/17, `SBT_MAP_REACT_SWEEP` 0 wrong, `SB_PROGRESS_SELFTEST` 0 fails, 25 000 frames of random buttons on the map with 4 seeds as Bo and as Cherry. Peaks are the same as without this change: 110 sprites, 16 palettes, 389 sprite tiles.
