# 0035: Star Climb: a higher bounce

Date: 2026-12-05 · Status: accepted (Adam's Preview 4 playtest) · Replaces the "Gentler bounce, same reach" table, `JUMP_HEIGHT` and `CAM_FEET` in [0027](0027-star-climb-camera-and-feel.md). Everything else in 0027 (zoom, metres, the level generator's numbers, no toys, how to play) still holds.

## Why
Adam, after Preview 4: "looks much better, but the character needs to jump a little bit higher, it's a little too short right now."

## Decision
- **The bounce is about 15% higher: `JUMP_HEIGHT` 60 px (was 52), about 8 m.** It takes only about 4% longer, so the gentle Preview 4 timing stays (both gravity and the bounce speed went up a little). The jack-in-the-box still lifts you `SPRING_HEIGHT` (135 px, about 18 m). Steering is unchanged.

| Feel (`climb_feel`) | Gravity | Bounce | Spring | Max fall | Up and down | Was |
|---|---|---|---|---|---|---|
| A Normal | 0.1333 | 4.0 | 6.0 | 4.35 | 1.0 s | 0.97 s |
| B Snappy | 0.1719 | 4.542 | 6.813 | 4.95 | 0.88 s | 0.85 s |
| C Floaty | 0.10275 | 3.511 | 5.267 | 3.85 | 1.14 s | 1.1 s |

- **The camera sits a little lower: `CAM_FEET` 18 (was 24).** The on-screen promise (`CAM_FEET` + `JUMP_HEIGHT` < 80, the platform you bounced from stays on screen; platforms are removed 82 px below the middle) needed it: 18 + 60 = 78. You now see about 98 px above your feet at the top of a bounce (was 104): about 1.6 bounces, or two and a half of the biggest gaps.
- **The level generator is unchanged** (`MAX_GAP` 40, `SPRING_MAX_GAP` 35, the gap curve, movers, gingerbread, puffs, spares, twins). The higher bounce just gives every jump more room: the biggest gap is now 20 px under the top of a bounce (was 12), a jack-in-the-box lid at most 44 px up is 16 px under it (was 8), and the falls are longer, so you can steer further. The `static_assert`s still hold.
- The how-to's Bounce page animation bounces 25 px (was 22) to match.

## Bot heights (goals unchanged)
`CLIMB_AUTOPILOT` 1 / 2 / 3, 2 x 1 200 000 frames each (two start timings), before (main at 87326a1) and after, run side by side:

| Bot | | Climbs | Median | 120 m | 150 m | 400 m | 550 m | 750 m | 800 m | 900 m |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 weak | before | 1364 | 144 m | 58% | 48% | 16% | 8% | 1% | 1% | 0% |
| | after | 1233 | 195 m | 64% | 58% | 25% | 14% | 3% | 1% | 1% |
| 2 average | before | 502 | 621 m | 95% | 94% | 80% | 62% | 25% | 18% | 8% |
| | after | 528 | 657 m | 94% | 93% | 82% | 68% | 33% | 25% | 10% |
| 3 strong | before | 411 | 734 m | 100% | 100% | 94% | 84% | 48% | 34% | 12% |
| | after | 437 | 751 m | 100% | 100% | 97% | 88% | 51% | 38% | 16% |

A bit easier, mostly for the weak bot, and about 10% faster climbing (8.0-8.2 m/s, was 6.9-7.4). The goals stay **120 / 400 / 750 m**: none moved by more than about 9 points, and Gold still takes a good climb.

## Changing it
Add a new decision file. 0027's two promises still apply to any change: `MAX_GAP` at most `JUMP_HEIGHT` - 12, and `CAM_FEET` + `JUMP_HEIGHT` < 80.
