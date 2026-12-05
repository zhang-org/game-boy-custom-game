# 0032: Show Jumping gets rings and garlands, and Cross-country uses the same obstacles

Date: 2026-12-05 · Status: proposed (Adam's Preview 4 playtest; Adam to confirm in the PR) · Adds to [0025](0025-show-jumping-simple.md): its tap-small / hold-tall fence rule, the "Knocked" counter, the records and the scoring all stay. Replaces 0025's Cross-country fence set (the log, the post and rails and the stone wall), its level table and its how-to table.

## Why
Adam, after Preview 4: *"I like how simple show jumping is now, but I think we can try to add some more simple features into it that make it a little more interesting and difficult. Maybe like the horse has to duck, or you have to jump through rings that are at certain heights so you have to get the holding A correct. ... Also the endless should have the same obstacles as the easy medium hard and maybe more later."*

Since 0025, holding A at every fence always worked (a jump that's too big is fine). The new obstacles are what make the tap vs the hold matter, without touching the fence rule Adam likes.

## The obstacles (`gba/src/games/horse_jumps.cpp`, shared by both modes)
| Obstacle | What to do | Knocked when |
|---|---|---|
| Small fence (red, blue) | tap A | too low (unchanged) |
| Tall fence (blue, red), wall | hold A | too low (unchanged) |
| **Garland**: a green garland with baubles strung between two tall white posts, at a sitting rider's head height (its lowest point 38-41 px up) | **hold B** to duck (the rider stays in the saddle and folds forward over the horse's neck) until you're past it | the rider is sitting up, or jumping, within 8 px of its middle |
| **Low ring**: a big wreath hung on a long red ribbon, its middle 40 px up | **tap A** and jump through it | the hooves are below 8 px or above 27 px as the horse's middle passes the ring's middle |
| **High ring**: the same wreath, 58 px up | **hold A** | hooves below 26 px or above 42 px |

- A tap tops out at ~21 px and a full hold at ~35, so a low ring wants a tap (a full hold goes over the top unless it's badly timed) and a high ring wants a hold (a tap can't reach it).
- Duck is the **B button** (Adam's playtest of PR #107: it was Down on the d-pad). B does nothing else while riding: A jumps, Start pauses, and B only means Back in menus and on the how-to pages.
- No takeoff while ducking (so you can't just hold B all the time). An A pressed while ducking is dropped, so letting go of B never sets off a late jump (review of PR #107; it used to still jump up to 8 frames later).
- The crouch (Adam's playtest: the old duck slid the whole rider 11 px down, so they looked like they were getting off the saddle). The rider now stays seated: the legs (the bottom 8 rows of the character's own sitting frame) stay on the saddle, and the head and body (the 24 rows above) turn forward 75 degrees about the waist, so the rider lies along the horse's neck, head down, and the whole rider sinks 3 px into the saddle (`rider` in `horse_ride.cpp`, `CROUCH_ANGLE` / `CROUCH_DROP` in `horse_ride.h`). It is made from the character's own frame at run time, so it works for every character and any later redraw (hats and long hair too) without new art, and the how-to page uses the same code at 3/4 size.
- Clearance: the garland is unchanged (lowest point 41 px up at its middle). Sitting up, heads reach ~44-45 px (Cheng's hat ~50), so they hit it; crouched, the top of the head is ~33 px up and Cheng's hat tip ~38-39, so everyone passes under with a few px to spare (checked by eye with Adam, Cheng, Lillian, Alyssa, Ella, and Cheng, Billy, Ella and Bo from the sprites redraw branch).
- The ring's near half draws in front of the rider and its far half behind, so horse and rider go through it. A knocked ring's ribbon snaps and the wreath drops to the ground. A knocked garland falls off its near post.
- Every miss counts the same as a pole: "Knocked" in the arena, one of the 3 horseshoes in Cross-country. The banner says what happened: "Pole down!", "Brick down!" (the wall), "Too high! Missed the ring", "Too low! Missed the ring", "Duck! Hold B", "Don't jump: duck!".
- Easy keeps its helpers for the new ones: the hint line ("Low ring: tap A", "High ring: hold A", "Garland: hold B") and the takeoff pin (rings get one, garlands don't).

## The levels (`horse_arena.cpp`)
| Level | Obstacles | Mix | Gallop | Gap (middle to middle) |
|---|---|---|---|---|
| Easy | 10 | 6 small, 2 tall, 1 low ring, 1 garland | 2.3 | 300 |
| Medium | 12 | 3 small, 2 tall, 2 walls, 1 low ring, 1 high ring, 2 garlands | 2.5 | 270-280 |
| Hard | 14 | 1 small, 2 tall, 4 walls, 2 low rings, 3 high rings, 2 garlands | 2.7 | 250-260 |

The results card now says "Obstacles 10" and "Knocked 1" (it said "Fences" and "Poles knocked"), and "1 knock too many".

## Cross-country (`horse_xc.cpp`)
- The same obstacles as the arena, same art and same rules. The log, the post and rails and the stone wall are gone (`horse_xc` and `horse_course` art deleted; their drawing code stays in `make_horse.py`, unused).
- Mix per stage (small / tall / wall / garland / low ring / high ring, %): stage 1 55/20/0/10/15/0, stage 2 40/20/5/10/15/10, stage 3 30/20/10/12/13/15, stage 4 25/20/15/12/12/16, stage 5 20/20/20/12/12/16, stages 6-7 20/18/22/12/12/16. Speed, gaps, pairs, the 3 knocks and the score are as in 0025 (a ring or garland cleared scores like a fence).
- The results line is "Obstacles N, knocked K".

## Ornaments: the goals stay
Proposal: keep `GOALS` as it is (Easy up to 2 knocked, Medium up to 1, Hard nothing). The courses are harder, which is what Adam asked for. Bot table (dev ROM harness, 600 000 frames each, ~120 rounds per level; the bots now also duck, starting ~8 frames early give or take their timing, and their misreads include doing another kind's move):

| Bot | Easy <= 2 | Medium <= 1 | Hard 0 | Avg knocked E / M / H | Before (0025): Easy <= 2 / Medium <= 1 / Hard 0 |
|---|---|---|---|---|---|
| strong | 100 % | 100 % | 100 % | 0 / 0 / 0 | 100 / 100 / 100 % |
| average | 100 % | 93 % | 55 % | 0.23 / 0.57 / 0.62 | 100 / 98 / 75 % |
| weak | 85 % | 18 % | 1 % | 1.51 / 2.93 / 3.78 | 98 / 37 / 6 % |
| always hold A (20), average timing | 100 % (exactly 2) | 0 % (3) | 0 % (4) | 2 / 3 / 4 | 100 / 100 / 100 % |
| always tap (3), strong timing | 0 % (3) | 0 % (7) | 0 % (11) | 3 / 7 / 11 | 100 / 0 / 0 % |

"Always hold A" no longer wins Silver or Gold: it misses every low ring and garland. It still scrapes Bronze on Easy (1 low ring + 1 garland = 2 knocked), which is fine for a beginner.

Cross-country, 300 000 frames: average bot median score 104 (was 154; mean 138, best 457, median stage 6), weak median 17 (was 16), strong mean ~3700 (reaches stage 7 and rarely goes out).

## How to play (`horse_howto.cpp`)
| Page | Rows | Tip | Acted out |
|---|---|---|---|
| Jump | `Tap A  small fence` / `Hold A  tall fence` | "Jump higher over the tall fences!" | as before |
| Rings | `Tap A  low ring` / `Hold A  high ring` | "Jump through the middle!" | a tap through a low ring, a hold through a high one |
| Duck | `Hold B  duck` / `under garlands` (B lit) | "Hold B until you're past it." | the rider crouches under a garland (B lights up while held) |
| Knocked | `Too low  knocked` / `Too high  fine, but` / `rings: knocked` | "Knock as few as you can." | in turn: a tap at a tall fence ("Too low!"), a hold over a small one ("Fine!"), a hold at a low ring ("Too high!", the wreath drops) |
| Pause | unchanged | unchanged | unchanged |

Cross-country: Jump, Rings, Duck (the same pages), then Knocks (`3  knocked: out` / `Start  Pause`, "Jumps in a row score more."; a late tap knocks a small fence).

## Art (`tools/art/make_horse.py`)
- `horse_fences`: a 6th element, the garland (3 frames: up, falling, down), so it shares the fences' palette and code.
- `horse_rings` (32x64: far half, near half, on the ground) and `horse_ribbon` (8x32 frames: a ribbon piece, and the ribbon's top end on a small gold hanger). The pieces stack up from the ring and the hanger sits at y -50, just below the HUD ("Knocked" and the Easy hint line), so the ribbon never crosses the HUD text (review of PR #107; it used to run to the top of the screen), both in `FENCE_PAL` (no new palette).

## Testing
`HORSE_AUTOPILOT=1|2|3` now ducks too; `HORSE_XC_ONLY=<kind>` takes `horse_jumps.h`'s kinds (5 garland, 6 low ring, 7 high ring). The dev ROM logs `EV horse knock <n>-<kind> low|high|noduck ...`, `EV horse xc knock ...` and `SHOT horse_knock`.

## Map line (for the map team)
Alyssa's map line (`world_map.cpp` line 91, "Tap A, hold A for big fences!") still only talks about fences. This PR leaves `world_map.cpp` alone (the map team owns it). Suggested second line: `"Jump rings, hold B to duck!"` (27 characters, shorter than the current one).

## Changing it
Add a new decision file. A new obstacle: add it to `obstacle_kind` and `TYPES` in `horse_jumps.*` (and to `FENCE_ELEMENTS` in `make_horse.py` if it's a fence-sheet element, in the same order), then to the courses, the Cross-country `WEIGHTS`, a how-to page and the bots.
