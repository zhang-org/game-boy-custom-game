# 0061: Ice Fishing, round 9: the Ice Shark only moves side to side, with no red mark

Date: 2026-12-06 · Status: accepted (Adam, v0.6 playtest) · **Replaces** these parts of [0033](0033-ice-fishing-shark.md): "When (round 6)" (the timing), "3. Lock and dash" (the red mark, the aimed dash and its speed), the bite box, and the Shark how-to page's words. The shadow, the telegraph, what a bite costs, the King and everything else in 0033 still apply.

Adam, after v0.6: the shark comes a little too often; don't show the target marker any more; it should only move side to side so its hitbox is simple, with the hitbox matching its body tightly; and it should come at you a tiny bit slower.

## The rule

- **Less often:** the first visit of a cast comes after 6-10 s of reeling with a fish on the line (`SHARK_FIRST_MIN` / `_MAX` = 360-600 frames, was 300-540), then every **12-17 s** (`SHARK_EVERY_MIN` / `_MAX` = 720-1020 frames, was 600-900), shadow to shadow.
- **No red mark:** `fishing_target` (the pulsing crosshair) is gone from the game, the how-to and `make_fishing.py`. The warning is the shadow, the "!", the growl and the shark itself, nosing in level with your bait.
- **Side to side only:** during the telegraph it still keeps level with the bait (it's sizing you up), and in its last 14 frames (the rev-up) it closes the random 14 px above / 18 px below gap so it lines up with the bait's row. Then it locks that row and **dashes straight across, never up or down** (`_shark_py` stays put; the old `_shark_vy` climb is gone). The camera follows the bait, so on screen it may look like it drifts a little as you reel; in the pond it's a flat line.
- **Slower:** the dash is **3.5 px a frame** (`SHARK_SPEED`, was 4).
- **Tight bite box:** the bait has to be inside the shark's **body**: from 28 px ahead of the centre of its 64x32 picture (the nose tip) to 12 px behind it (where the body narrows into the tail), and from 5 px above the centre to 8 px below (`SHARK_BODY_FRONT` / `_BACK` / `_TOP` / `_BOTTOM`, x 20-60 and y 11-24 of the picture), with 1 px for the bait itself (`SHARK_BAIT_PAD`). The fins and the tail don't bite. Before, only a 16 px box at its mouth bit, which was fine for an aimed dash but let the bait slip through its body on a flat one.
- **How to dodge:** reel up (Up is fast) out of its row before it gets to you. Steering left or right doesn't help any more, since it crosses the whole screen.

## Text

- Shark how-to page: `^ Reel up` / `out of its way` (was `+ Dodge the` / `red mark`), tip unchanged ("Shadow first. Its bite eats a fish."). The animation no longer draws the mark, the shark moves at the game's speed, and the hook reels up 33 px (was 18) so the trout hanging under it also clears the shark's row: it looks like a dodge, not a bite.
- The hints ("A shark's shadow! It's coming", "Shark! Get out of its way!") never mentioned the mark, so they're unchanged. The goals, the ornament card and Billy's lines don't describe the shark.

## Goals (unchanged: 200 / 400 / 600)

`FISHING_AUTOPILOT` bots (`SB_TEST_GAME=4`), one 600 000-frame run each (108-124 games per bot), on this branch ("round 9") and on `main` at 3220fb3 ("round 8", the 0033 shark plus round 7's pond). Share of games reaching Bronze / Silver / Gold:

| Bot | Shark | Games | Median score | 200 | 400 | 600 | Sharks / bites |
|---|---|---|---|---|---|---|---|
| weak (doesn't watch for the shark) | **round 9** | 113 | 180 | 41 % | 2 % | 0 % | 340 / 178 |
| | round 8 | 113 | 190 | 47 % | 3 % | 0 % | 411 / 233 |
| average (aims, waits for fish worth 25+, dodges) | **round 9** | 109 | 595 | 100 % | 92 % | **49 %** | 400 / 52 |
| | round 8 | 108 | 590 | 100 % | 93 % | 46 % | 483 / 83 |
| strong (waits for every fish, dodges) | **round 9** | 124 | 638 | 100 % | 98 % | 68 % | 373 / 22 |
| | round 8 | 124 | 625 | 100 % | 98 % | 62 % | 425 / 30 |

- About 17 % fewer visits (3.0-3.7 a game, was 3.4-4.5).
- **The average bot**, the closest to a real player, is bitten in 13 % of visits (was 17 %) and gets Gold in about half its games, a touch more than before. The strong bot gets Gold in 68 %. A run still takes a median of 80-90 s. Gold stays at 600.
- **The weak bot** never reacts. A flat dash through the bait's row with a full-body bite box catches it in about half its visits either way, so its Bronze share moves a little (41 % against 47 %). A player who sees the shadow, the "!" and the shark nosing in can reel up.

## Testing

As in 0033: `FISHING_TEST_SHARK`, `FISHING_NO_SHARK`, `FISHING_AUTOPILOT=1..3` with `SB_TEST_GAME=4`. The average and strong bots now reel up once the dashing shark's body row is near the bait and it hasn't passed yet. `EV fishing shark lock <x> <py> row <row>` adds the row it dashes along.
