# 0080: Walking speed, Charly's handheld, no friend counter

Date: 2026-12-06 · Status: accepted (Adam). Changes parts of 0045 (speeds), 0069 (the counter) and 0074 (the handheld).

**Town map speeds** (`world_map.cpp`, pixels a frame):

| | Before | Now |
|---|---|---|
| Walking (`WALK_SPEED`) | 2 | **1**, as fast as Cheng jogs |
| Holding B (`RUN_SPEED`) | 4 | **2** |
| Sliding on the ice | 3 | 3 |
| People (and you) walking in a scene (`SCENE_SPEED`) | 2 | 2 |
| Cheng running up with Bo's news | 4 | 2 |

- One step and one footprint a cell at both speeds, so the feet match the ground. There are no footstep sounds.
- The game now tells you about B: one more line at the end of the intro, and Cheng's own line.
- Cheng's and the pony's patience stay (40 and 60 frames): walking across their way takes 32.

**Charly's handheld** is tilted to him. From our side the controls are on top, by his chest and under his thumbs, and the screen is below them, upside down (`gamer()` in `make_characters.py`, frames 12-15).

**Ski Endless** doesn't say how many gates bring a friend: no "Friend n/10" on the screen, no "10 gates" on the how-to page or in the README. The page only says that tricks with your friend make every gate worth more. The rule itself is unchanged (`VISIT_GATES`, 10).
