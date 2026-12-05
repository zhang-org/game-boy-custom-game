# 0033: Ice Fishing, round 5: the Ice Shark and slightly deeper casts

Date: 2026-12-05 · Status: accepted (Adam, Preview 4 playtest) · Adds to [0029](0029-king-of-the-pond-polish.md) and replaces its depths ("Depth and catching": the pond, the cast depths and the lane rows). Everything else in 0029 and in the parts of [0019](0019-ice-fishing-casts.md) that 0029 kept still applies: 3 casts, the meter, the fixed fish per cast (`CAST_MIX`), the mild obstacles, the King and his cutscene, the goals.

Adam liked the catching, the controls and the deeper casts ("maybe could go even a tiny bit more"). He asked for "a shark or something that's obviously bad" that goes for where your hook is at some random moment, quickly, but **doesn't follow your movement**, so it's easy to dodge: "just adds some more things to be aware of and to make you reel up."

## The Ice Shark

- **Looks bad at a glance:** our own 64x32 sprite (`fishing_shark`, `tools/art/make_fishing.py`), about 54x22 px, much bigger than any catchable fish. It's dark slate blue with a pale belly, a tall dorsal fin and scars on its back. It has a red eye under an angry brow and a wide-open red mouth full of white teeth. It's drawn on the obstacles' palette (3 colours added), so it needs no new sprite palette. It's never caught.
- **When:** each cast has a 60 % chance (`SHARK_CHANCE`) of one shark, and **never more than one**. It comes after 30-360 frames (`SHARK_WAIT_MIN` / `_MAX`) of reeling time **with at least one fish on the line** and the hook at least 60 px under the water. A cast with no fish on the line never sees it. It comes only while reeling (RISE), so never during the cast, the sink, the King's hints or the **King's cutscene** (that starts from the sink).
- **Telegraph (`SHARK_WARN` = 56 frames, about 1 s):** it noses in from the side of the screen farther from the hook, keeping level with the bait (with a random 14 px above to 18 px below). It shows a red "!" over its head, plays a low growl (`sfx_shark`, our own sound with no tune), and the hint line says "Shark! Get out of its way!". For the last 14 frames it jerks back and forth ("revving up").
- **Lock and dash:** it then locks onto **where the bait is at that moment**. A pulsing red crosshair (`fishing_target`) marks the spot, and it darts at the spot in a straight line at 4 px a frame (`sfx_whoosh`), on past it and off the other side of the screen. It never turns to follow the hook. Reeling up (fast with Up) or steering moves the bait out of its way. The crosshair goes when its mouth passes the spot.
- **The bite:** if its head (from the mouth back 16 px, 9 px above and below) touches the bait, it **eats your newest fish** (`SHARK_EATS` = 1), with `sfx_chomp`, a little shake and "CHOMP! The shark ate a fish!". The hook then blinks like after a bump, so an obstacle can't take a second fish straight away. It only bites once per dash. A dodge says "Phew! Dodged it!".
- **Why it eats the newest fish and doesn't snap the line:** a snapped line would lose the whole cast, which is far too harsh for a "chill" game in which Gold is a 3-cast score. It would also make one late moment cost more than the rest of the run. Eating the newest fish costs about the same as a bump, so the goals stay fair. But a branch sits still, while the shark comes for you, so you have to watch for it and move. Because it only comes when you have a fish on the line, the bite always costs something. It's drawn behind the fish on the line (it goes for the bait).
- **Out of the water first:** if the hook leaves the water during the telegraph, the shark turns away. A shark already dashing swims on off the screen but can't bite.
- **Budgets:** 2 more sprites on screen at most (the shark and the crosshair; the "!" reuses the King's bite bubble). They use the existing (priority, z) pairs: the shark is on the obstacles' pair, the crosshair on the sparkles' pair. Bot runs peak at 66 of 128 sprites (63-65 without the shark) and 0.57-0.61 CPU (0.52-0.56 without).

## Deeper casts (replaces 0029's depths)

About 12 % more water under the hole:

| | Stage 4 (0029) | Round 5 |
|---|---|---|
| Strongest normal cast (`DEEP_PY`) | py 540 | py 600 |
| Perfect cast (`HOOK_FLOOR`) | py 684 | py 758 |
| Sandy floor (`POND_FLOOR`) | 700 | 774 |
| Background | 256x768 | 256x1024 (a Butano big map is a multiple of 256 px; the camera stops above the floor, so the plain sand under it never shows) |
| Lanes (21, `CAST_MIX` unchanged) | 28 px apart, py 104-664 | 31 px apart, py 104-724 |

The fish per cast stay the same 295 points: the lanes are only spread out, so a deeper cast means more water and time to fish, not more points. The weakest cast (`SHALLOW_PY` 170) is unchanged. The water gradient is stage 4's, stretched to the new floor. The background has 469 unique tiles (it was 459).

## How to play

There's a new picture page, **Shark**, after Bumps: `+  Dodge the` / `red mark`, tip "Its bite eats your newest fish." It shows a trout on the line, the shark nosing in ("Shark!"), the red mark, the hook reeled up out of the way and the shark shooting past ("Phew!"). Ice Fishing now has 5 pages plus the card. The goals, the card and the map dialogue don't describe the hazards, so they're unchanged. Billy's lines are about the King: he never mentions bumps, so he doesn't mention the shark either. The telegraph is the real shark with a "!", never a shadow, so it can't be mixed up with the King's shadow hints.

## Goals (unchanged: 200 / 400 / 600)

`FISHING_AUTOPILOT` bots, two runs of 150 000 frames each (26-31 runs of the game per bot per run), share of runs reaching Bronze / Silver / Gold. "No shark" is the same build with `FISHING_NO_SHARK`, so you can see what the deeper pond and the shark each change:

| Bot | Shark | Median score | 200 | 400 | 600 | Sharks / bites |
|---|---|---|---|---|---|---|
| weak (never waits, doesn't watch for the shark) | yes | 220-248 | 58-69 % | 0-4 % | 0 % | 81 / 50 |
| | no | 210-245 | 53-71 % | 0 % | 0 % | |
| average (aims, waits for fish worth 25+, dodges) | yes | 520-545 | 100 % | 85-93 % | 26-30 % | 99 / 9 |
| | no | 570-580 | 100 % | 93-100 % | 44-48 % | |
| strong (waits for every fish, dodges) | yes | 615-680 | 100 % | 100 % | 61-77 % | 111 / 0 |
| | no | 638-650 | 100 % | 97 % | 61-63 % | |

Stage 4 (0029) had 58 / 3-6 / 0 % (weak), 100 / 93-96 / 20-26 % (average) and 100 / 94-100 / 39-50 % (strong).

- **The average bot, the closest to a real player, is where it was in Preview 4** (Gold in 26-30 % of runs against 20-26 %). The deeper pond on its own made Gold easier (44-48 %), because the same fish are spread out and there's more time to reach each one. The shark's bites (about 1 in 10 sharks for this bot, which sometimes looks away) bring it back.
- **The weak bot** is bitten in most shark visits (it never reacts), but the bites mostly cost a minnow or a perch, so its Bronze share is the same.
- **The strong bot** always dodges and gets Gold a little more often than in stage 4 (61-77 % against 39-50 %), because the pond is deeper. A very good player should get Gold, so we kept 600.
- A run takes a median of 4 800-5 700 frames (80-95 s). The best run was 820 (the maximum without the King is still 885). Peak 66 of 128 sprites and 0.61 CPU.

## Testing

`FISHING_TEST_SHARK` (a shark on every cast, soon after the first fish), `FISHING_NO_SHARK` (none, for comparing), with `SB_TEST_GAME=4` and `FISHING_AUTOPILOT=1..3`. The average and strong bots reel up fast once the shark has locked on near the bait; the weak one doesn't watch for it. The run line ends `sharks <n> bites <n> eaten <n>`. DEVELOPMENT_NOTES section 10 has the details.

## Changing it
Add a new decision file. The tuning numbers (`SHARK_CHANCE`, the wait, `SHARK_WARN`, `SHARK_SPEED`, the bite box, `SHARK_EATS`, the depths) can change in `fishing.cpp` without one, as long as the PR gives new bot numbers and this file stays roughly true.
