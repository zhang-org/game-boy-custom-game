# 0020: Show Jumping is a side-scrolling auto-run with real show jumping fences

Date: 2026-12-05 · Status: accepted (Adam, stage 3 plan) · Replaces the Show Jumping parts of [0008](0008-game-redesigns.md) and the Accumulator rows of [0017](0017-record-slots.md); the rest of 0017 still applies

## Decision

Adam's stage 3 note: *"Show Jumping (simplify)"*.

### Controls
- **The horse gallops on its own.** No speed control (the old "hold > / <" is gone), no refusals, no time allowed.
- **A jumps. Hold A longer for a higher, longer jump** (up to 16 frames, about a quarter of a second). Tap A for the low vertical; the planks and the liverpool want a short hold, the tall vertical a medium one; the oxer, square oxer, triple bar, wall and water need a long hold.
- **Too big lands heavy.** A jump more than 12 px higher than a low fence (the vertical, the planks, the liverpool; a log in cross-country) lands heavy: "Too big! Stumble", the stumble pose, and no takeoff for 24 frames. No faults by itself. But every course puts low fences in doubles, trebles and related lines (the next fence one stride on: 130-140 px middle to middle), where a heavy landing leaves no time to take off for the next one, so the horse gallops through it. The tall vertical, the spreads, the wall and the water can't be jumped too big. This is what makes the hold a choice: before it, holding A as long as possible was the best play at every fence (stage 3 review).
- How it works (`horse_ride.h`): A takes off at 2.3 px a frame upwards. While A stays down, rising, gravity is 0.06 instead of 0.17. After landing the horse takes a short stride (6 frames, or 24 after a heavy landing) before it can jump again; an A pressed up to 8 frames early still jumps then.
- Miss the takeoff and the horse crashes through the poles (a knockdown: the pole falls out of its cups) or splashes through the water.

### Main mode: "Show jumping" (Easy / Medium / Hard)
- Three courses, each a little faster: 2.3, 2.4 and 2.5 px a frame. Easy has 8 numbered fences (a double and two related lines), Medium 10 (two doubles, a related line, the water, the wall, the triple bar, the liverpool), Hard 12 (a treble, a double, three related lines, two walls, two liverpools, the triple bar, the water).
- The HUD's "Fence 3 of 8" and the results card's "Clear fences: 7 of 8" both count numbered fences: a double is one fence, clear only if both elements stay up.
- **Faults:** a knockdown 4, a foot in the water 4. Fewest faults is best; none is a clear round.
- **Ornaments** (the `GOALS` value is still the round's faults, so `report_result()` doesn't change): Bronze on Easy, Silver on Medium, Gold on Hard, each for few enough faults. The numbers are the integrator's (`sb_progress.cpp`); the proposal and bot data are in the PR.
- Easy keeps its helpers: the "what's next" line ("4: oxer, hold A long", "1: vertical, tap A") and the takeoff pin on the ground (placed for that fence's own hold).

### Endless: "Cross-country" (high score only)
- The same horse and jump, over logs, open ditches, post and rails, water, banks and stone walls, for ever. A log jumped too big lands heavy, as in the arena.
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
`USERFLAGS="-DSB_TEST_GAME=5 -DHORSE_AUTOPILOT=<1|2|3> -DHORSE_AUTOPILOT_LOOP"` rides round after round (strong / average / weak) and logs one line per round (DEVELOPMENT_NOTES section 10). Add `-DHORSE_AUTOPILOT_HOLD=20` for "always hold A" (the same takeoff error, a full hold at every fence).

Bot table after the "too big" change (dev ROM harness, 200 000 frames each, 42-44 rounds per level). Strong / average / weak: takeoff off by up to 2 / 4 / 6 frames, hold by 2 / 4 / 5, misreading 0 / 10 / 30 % of fences. "Hold N" bots hold A for N frames at every fence, with the average bot's timing unless named.

| Bot | Easy clear | Easy <= 4 | Easy <= 8 | Medium clear | Medium <= 4 | Hard clear | Hard <= 4 | Avg faults E / M / H |
|---|---|---|---|---|---|---|---|---|
| strong | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 0 / 0 / 0 |
| average | 59 % | 95 % | 100 % | 55 % | 81 % | 32 % | 76 % | 1.8 / 2.5 / 4.2 |
| weak | 2 % | 23 % | 65 % | 0 % | 18 % | 0 % | 2 % | 8.9 / 11.8 / 20.0 |
| always hold A (20), strong timing | 0 % | 13 % | 53 % | 0 % | 0 % | 0 % | 0 % | 9.3 / 16.0 / 20.0 |
| always hold A (20) | 0 % | 11 % | 67 % | 0 % | 0 % | 0 % | 0 % | 8.8 / 16.0 / 19.9 |
| always hold A (20), weak timing | 9 % | 30 % | 69 % | 0 % | 0 % | 0 % | 0 % | 7.6 / 15.3 / 19.4 |
| hold 11 everywhere | 41 % | 76 % | 97 % | 0 % | 6 % | 0 % | 11 % | 3.3 / 9.4 / 10.3 |
| hold 8 everywhere | 46 % | 100 % | 100 % | 0 % | 25 % | 0 % | 0 % | 2.1 / 8.5 / 14.1 |
| always tap (3) | 0 % | 0 % | 37 % | 0 % | 0 % | 0 % | 0 % | 11.2 / 22.8 / 34.4 |

Before the change, "always hold A" rode 100 % clear on every level with the average bot's timing. Now no single hold works past Easy: you have to read each fence. Easy stays forgiving for a one-hold beginner (it's mostly low fences), which is fine for Bronze.

## Changing it
Add a new decision file. New fence kinds: add an element to `FENCE_ELEMENTS` (make_horse.py) and the `element` enum and `TYPES` in `horse_arena.cpp`, in the same order.
