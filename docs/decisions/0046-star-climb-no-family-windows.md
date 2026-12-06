# 0046: Star Climb: no family at the side-panel windows

**Replaces:** section 4 of [0041](0041-star-climb-round-7.md) ("The family at the windows") and its dev-log lines. The rest of 0041 (fairer clouds, the reindeer drop, the Aurora / Moon / North Star zones) still holds.

## The choice
Adam playtested round 7: the family popping up, waving and cheering in the side panels pulls your eyes off the platforms. So they're gone, and so are the see-through windows they looked out of.

- `climb_frame` (`make_climb.py`, `bg_frame()`) is back to the solid panel art from before 0041: wood, plaques, the gold star and a holly sprig at the bottom of each panel (row 150), where the window was. The image is byte-for-byte the pre-0041 `climb_frame.bmp`. The zone backdrops are unchanged.
- `climb.cpp` no longer has the watchers, `climb_siblings()`, the mini sprites and their palette fade, the cheer at ornament heights, or the family's own random numbers (`_deco`). Nothing else used them.
- The dev log no longer has `EV climb family ...` or the `climb_family` / `climb_family_cheer` shots.

## The level is the same
The family never touched the level's random numbers. `CLIMB_AUTOPILOT=2` (average bot, `SB_TEST_GAME=3`, 300 000 frames) logs the exact same 81 `climb: run ...` lines before and after this change (median 688 m; 120 m 77/81, 400 m 66/81, 750 m 33/81).

## How to play
The how-to pages and goals never mentioned the family, so they're unchanged.
