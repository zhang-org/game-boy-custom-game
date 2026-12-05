# 0020: Show Jumping is a side-scrolling auto-run with real show jumping fences

Date: 2026-12-05 · Status: accepted (Adam, stage 3 plan) · Replaces the Show Jumping parts of [0008](0008-game-redesigns.md) and the Accumulator rows of [0017](0017-record-slots.md); the rest of 0017 still applies

## Decision

Adam's stage 3 note: *"Show Jumping (simplify)"*.

### Controls
- **The horse gallops on its own.** No speed control (the old "hold > / <" is gone), no refusals, no time allowed.
- **A jumps. Hold A longer for a higher, longer jump** (up to 16 frames, about a quarter of a second). A tap clears a low vertical; the tall vertical needs a short hold; the oxer, square oxer, triple bar, wall and water need a long hold.
- How it works (`horse_ride.h`): A takes off at 2.3 px a frame upwards. While A stays down, rising, gravity is 0.06 instead of 0.17. After landing the horse takes a short stride (6 frames) before it can jump again; an A pressed up to 8 frames early still jumps then.
- Miss the takeoff and the horse crashes through the poles (a knockdown: the pole falls out of its cups) or splashes through the water.

### Main mode: "Show jumping" (Easy / Medium / Hard)
- Three courses, each a little faster: 2.3, 2.4 and 2.6 px a frame. Easy has 8 numbered fences (one double), Medium 10 (two doubles, the water, the wall, the triple bar), Hard 12 (a treble, a double, two walls, two triple bars, the water, the liverpool).
- **Faults:** a knockdown 4, a foot in the water 4. Fewest faults is best; none is a clear round.
- **Ornaments** (the `GOALS` value is still the round's faults, so `report_result()` doesn't change): Bronze on Easy, Silver on Medium, Gold on Hard, each for few enough faults. The numbers are the integrator's (`sb_progress.cpp`); the proposal and bot data are in the PR.
- Easy keeps its helpers: the "what's next" line ("4: oxer, hold A long") and the takeoff pin on the ground.

### Endless: "Cross-country" (high score only)
- The same horse and jump, over logs, open ditches, post and rails, water, banks and stone walls, for ever.
- **3 strikes and you're out:** a knockdown, a fall (into a ditch, or into a bank's face) or a splash.
- The gallop goes 2.3 px a frame at stage 1 to 2.9 at stage 7. Score: 1 per clear obstacle, times the clean-streak bonus (x2 from 5 in a row ... x5).

### The fences (`tools/art/make_horse.py`, `graphics/horse/horse_fences.bmp` + `horse_water.bmp`)
Real show jumping fences, drawn at a slight angle so you see the length of the poles and both wing standards:
- striped poles, red/white and blue/white, in cups on white standards with wings;
- vertical, tall vertical, planks, oxer, square oxer, triple bar, a painted brick wall with coping blocks, a liverpool (a vertical over a water tray) and the water jump (a brush fence at takeoff, a white lath at the landing);
- every pole element has 3 frames: standing, falling (one end out of its cup), down. A knocked pole shows the falling frame for 10 frames, then lies on the ground. The wall's coping blocks fall the same way.
- One palette (`FENCE_PAL`) for all of them. The arena no longer uses the old 16 px painted fences or the stone-wall and ditch sprites.

### Records (decision 0017's slots)
| Slot | What |
|---|---|
| 18-20 `HORSE_FIRST` + level | Main mode: fewest faults, stored as `2000000 - faults * 10000`, shown as "Clear round" / "8 faults". The speed version stored `1000000 - (faults * 10000 + hundredths)`, always lower, so the first auto-run round on a level replaces an old record (its text still reads "Clear 41.3s" until then). |
| 27 `HORSE_ENDLESS` | Cross-country: best score (unchanged). |
| 29-31 `HORSE_ACCUM_FIRST` | **Retired.** The Accumulator format is gone. Never reuse these slots. The name stays in `sb_save.h` only because the dev ROM's long-records test in `world_map.cpp` still writes it. |

The save version stays `SNOWBRY7`: nothing moved.

### Gone
- The Accumulator format and its joker, the `horse_format` variant (now hidden, so `variant()` always gives "Course", and `sb_progress.cpp`'s `HORSE_ACCUMULATOR_GOAL` is never used: delete both in the next goal-table change), `HORSE_TEST_FORMAT`, `HORSE_TEST_REFUSE_B`, the speed bar (`horse_stamina`), refusals, run-outs, combination retakes, the time allowed and time faults.

## Why
Adam asked for Show Jumping to be simpler: the speed control plus the takeoff spot was two things to get right at once, and the Accumulator was a second set of rules to learn. One button (how long you hold it) keeps the skill: reading the fence and timing the takeoff.

## Testing
`USERFLAGS="-DSB_TEST_GAME=5 -DHORSE_AUTOPILOT=<1|2|3> -DHORSE_AUTOPILOT_LOOP"` rides round after round (strong / average / weak) and logs one line per round (DEVELOPMENT_NOTES section 10).

## Changing it
Add a new decision file. New fence kinds: add an element to `FENCE_ELEMENTS` (make_horse.py) and the `element` enum and `TYPES` in `horse_arena.cpp`, in the same order.
