# 0035: Star Climb: a higher bounce

Date: 2026-12-05 · Status: accepted (Adam's Preview 4 playtest) · Replaces the "Gentler bounce, same reach" table, `JUMP_HEIGHT` and `CAM_FEET` in [0027](0027-star-climb-camera-and-feel.md). Everything else in 0027 (zoom, metres, the level generator's numbers, no toys, how to play) still holds.

## Why
Adam, after Preview 4: "looks much better, but the character needs to jump a little bit higher, it's a little too short right now." After trying the first version of this PR (60 px), he asked for **another 15% or so** on top.

## Decision
- **The bounce is about a third higher, in two steps of about 15%: `JUMP_HEIGHT` 69 px (was 52 in Preview 4, 60 in this PR's first version), about 9 m.** It takes only about 7% longer than in Preview 4 (Normal 1.03 s, was 0.97 s), so the gentle timing stays: gravity and the bounce speed both went up (a 33% higher bounce at the same gravity would have taken 15% longer). The jack-in-the-box still lifts you `SPRING_HEIGHT` (135 px, about 18 m); its speed is recomputed so it does. Steering is unchanged.

| Feel (`climb_feel`) | Gravity | Bounce | Spring | Max fall | Up and down | Preview 4 | First version (60 px) |
|---|---|---|---|---|---|---|---|
| A Normal | 0.1436 | 4.45 | 6.227 | 4.84 | 1.03 s | 0.97 s | 1.0 s |
| B Snappy | 0.1858 | 5.064 | 7.083 | 5.52 | 0.91 s | 0.85 s | 0.88 s |
| C Floaty | 0.11074 | 3.909 | 5.468 | 4.29 | 1.18 s | 1.1 s | 1.14 s |

- **The camera sits lower: `CAM_FEET` 10 (was 24 in Preview 4, 18 in the first version).** The on-screen promise (`CAM_FEET` + `JUMP_HEIGHT` < 80: the platform you bounced from stays on screen; platforms are removed 82 px below the middle) needs it: 10 + 69 = 79. The price: at the top of a bounce you see about 90 px above your feet (was 104 in Preview 4). That is still over two of the biggest gaps (40 px), and the zone screenshots look fine, but it is the one thing to watch in the playtest. If it feels cramped, the other way is to let the shelf you bounced from scroll off (and drop that promise), which is a bigger change.
- **The level generator is unchanged** (`MAX_GAP` 40, `SPRING_MAX_GAP` 35, the gap curve, movers, gingerbread, puffs, spares, twins). The higher bounce just gives every jump more room: the biggest gap is now 29 px under the top of a bounce (was 12 in Preview 4), and a jack-in-the-box lid at most 44 px up is 25 px under it (was 8). The `static_assert`s still hold (`MAX_GAP` <= 57, lid <= 61). Bigger gaps to keep the old difficulty were considered and left out: Adam asked for the jump, not a harder level, and the bots below say the difficulty only moved a little.
- The how-to's Bounce page animation bounces 29 px (was 22) to match; the character's head stays inside the little screen.

## Bot heights (goals unchanged)
`CLIMB_AUTOPILOT` 1 / 2 / 3, 2 x 1 200 000 frames each (two start timings). Share of climbs reaching each height. "Preview 4" is main at 87326a1 (52 px), "60 px" is this PR's first version, "69 px" is now. The 60 px and 69 px rows were run side by side on the same day (the 60 px numbers differ a little from the first version of this file because the builds differ, so the start timings land differently).

| Bot | | Climbs | Median | 120 m | 150 m | 400 m | 550 m | 750 m | 800 m | 900 m | Climb speed |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 weak | Preview 4 | 1364 | 144 m | 58% | 48% | 16% | 8% | 1% | 1% | 0% | about 7 m/s |
| | 60 px | 1276 | 184 m | 63% | 57% | 23% | 13% | 2% | 2% | 1% | 8.0 m/s |
| | 69 px | 1245 | 223 m | 71% | 63% | 31% | 17% | 4% | 2% | 1% | 9.1 m/s |
| 2 average | Preview 4 | 502 | 621 m | 95% | 94% | 80% | 62% | 25% | 18% | 8% | about 7 m/s |
| | 60 px | 511 | 680 m | 95% | 94% | 86% | 72% | 33% | 24% | 11% | 8.2 m/s |
| | 69 px | 613 | 660 m | 91% | 89% | 77% | 66% | 35% | 25% | 12% | 9.3 m/s |
| 3 strong | Preview 4 | 411 | 734 m | 100% | 100% | 94% | 84% | 48% | 34% | 12% | about 7 m/s |
| | 60 px | 423 | 769 m | 100% | 100% | 98% | 90% | 56% | 41% | 17% | 8.1 m/s |
| | 69 px | 479 | 778 m | 99% | 99% | 97% | 91% | 57% | 45% | 22% | 9.3 m/s |

- **The goals stay 120 / 400 / 750 m.** Against Preview 4, Bronze is easier for the weak bot (71%, was 58%), Silver is about the same for the average bot (77%, was 80%) and easier for the weak one (31%, was 16%), and Gold is a bit easier for everyone (strong 57%, was 48%; average 35%, was 25%). Nothing moved by more than about 15 points, and Gold still takes a good climb. You climb about 25% faster than in Preview 4 (about 9 m/s, was 7), so a climb to Gold takes about 80 s.
- The average bot falls early a little more often (11% of its climbs end under 150 m, was 6% at 52 and 60 px), and Silver is 9 points harder for it than at 60 px (77%, was 86%). Its logs show why: it always aims for the highest platform it can reach, and with a higher bounce that is often far round the wrap; it changes its mind near the top, misses, and the shelf it left is too far back. A person who just aims for the next shelf up doesn't do that. The dev ROM's fall audit still found no gap over 40 px (`SB_CHECK` never fired).

## Changing it
Add a new decision file. 0027's two promises still apply to any change: `MAX_GAP` at most `JUMP_HEIGHT` - 12, and `CAM_FEET` + `JUMP_HEIGHT` < 80.
