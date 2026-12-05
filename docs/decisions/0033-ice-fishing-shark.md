# 0033: Ice Fishing, rounds 5-6: the Ice Shark (with a shadow warning) and slightly deeper casts

Date: 2026-12-05 · Status: accepted (Adam, Preview 4 playtest and round 5 feedback) · Adds to [0029](0029-king-of-the-pond-polish.md) and replaces its depths ("Depth and catching": the pond, the cast depths and the lane rows). Everything else in 0029 and in the parts of [0019](0019-ice-fishing-casts.md) that 0029 kept still applies: 3 casts, the meter, the fixed fish per cast (`CAST_MIX`), the mild obstacles, the King and his cutscene, the goals.

Adam liked the catching, the controls and the deeper casts ("maybe could go even a tiny bit more"). He asked for "a shark or something that's obviously bad" that goes for where your hook is at some random moment, quickly, but **doesn't follow your movement**, so it's easy to dodge: "just adds some more things to be aware of and to make you reel up."

After trying round 5 he added: "if you see it in the background go across once as like a shadow, then you know that it's about to come attack you very soon. It should also come more than just once ... every like 10-15 seconds per reel." He also didn't notice what the bite cost him, so the penalty is now shown much more clearly.

## The Ice Shark

- **Looks bad at a glance:** our own 64x32 sprite (`fishing_shark`, `tools/art/make_fishing.py`), about 54x22 px, much bigger than any catchable fish. It's dark slate blue with a pale belly, a tall dorsal fin and scars on its back. It has a red eye under an angry brow and a wide-open red mouth full of white teeth. It's drawn on the obstacles' palette (3 colours added), so it needs no new sprite palette. It's never caught.
- **When (round 6):** every cast. It counts reeling time (RISE) **with at least one fish on the line** and the hook at least 60 px under the water. The first visit of a cast comes after 5-9 s of that (`SHARK_FIRST_MIN` / `_MAX` = 300-540 frames). After that it comes back **every 10-15 s** (`SHARK_EVERY_MIN` / `_MAX` = 600-900 frames, measured from one shadow to the next), for as long as the cast lasts. A reel takes about 20 s, so it's about once or twice a cast: 1.05-1.37 visits a cast for the bots, 3-4 a run. It comes only while reeling, so never during the cast, the sink, the King's hints or the **King's cutscene** (that starts from the sink). With no fish on the line the clock stops, so a bite always costs something.
- **1. The shadow (the warning, round 6):** first its dark silhouette (`fishing_shark_shadow`: the shark's shape at 3/4 size, in the darkest outline colour, with its tall fin and open jaws) glides across the **background**, behind the fish, the obstacles and the line (sprite priority 3, the pair the King's shadow uses). It goes at 2.5 px a frame (about 2 s across) and keeps 34 px above the bait, so it stays on screen while you reel and doesn't hide behind your fish. It goes out on the side farther from the hook. The hint says "A shark's shadow! It's coming". It doesn't flicker (the King's hint shadow does), and its shark shape can't be mixed up with the King's round one.
- **2. Telegraph (`SHARK_WARN` = 56 frames, about 1 s):** `SHARK_GAP` (24 frames) after the shadow has gone, the shark noses in **from the side the shadow went out on**, keeping level with the bait (with a random 14 px above to 18 px below). It shows a red "!" over its head, plays a low growl (`sfx_shark`, our own sound with no tune), and the hint says "Shark! Get out of its way!". For the last 14 frames it jerks back and forth ("revving up").
- **3. Lock and dash:** it then locks onto **where the bait is at that moment**. A pulsing red crosshair (`fishing_target`) marks the spot, and it darts at the spot in a straight line at 4 px a frame (`sfx_whoosh`), on past it and off the other side of the screen. It never turns to follow the hook. Reeling up (fast with Up) or steering moves the bait out of its way. The crosshair goes when its mouth passes the spot.
- **The bite:** if its head (from the mouth back 16 px, 9 px above and below) touches the bait, it **eats your newest fish** (`SHARK_EATS` = 1). Round 6 makes this obvious: `sfx_chomp` and a bigger shake, the eaten fish **wriggles in the shark's jaws as it swims off the screen**, a red **"-25"** (the fish's points) pops up by the hook for over a second, and the hint names the fish: "CHOMP! Lost your Frost Trout". The hook then blinks like after a bump, so an obstacle can't take a second fish straight away. It only bites once per dash. A dodge says "Phew! Dodged it!".
- **Why it eats the newest fish and doesn't snap the line:** a snapped line would lose the whole cast, which is far too harsh for a "chill" game in which Gold is a 3-cast score. It would also make one late moment cost more than the rest of the run. Eating the newest fish costs about the same as a bump, so the goals stay fair. But a branch sits still, while the shark comes for you, so you have to watch for it and move. It's drawn behind the fish on the line (it goes for the bait); the fish in its jaws is drawn in front of it.
- **Out of the water first:** if the hook leaves the water during the shadow or the telegraph, the shark turns away. A shark already dashing swims on off the screen but can't bite. Landing a cast stops the clock; the next cast starts it again from its 5-9 s.
- **Budgets:** at most 3 more sprites on screen (the shark, the crosshair and the fish in its jaws; the shadow is never on screen with the shark; the "!" reuses the King's bite bubble). They use existing (priority, z) pairs: the shark on the obstacles' pair, the shadow on the King's shadow's pair, the fish on the fishes' pair, the crosshair on the sparkles' pair. Bot runs peak at 66-69 of 128 sprites and 0.68-0.73 CPU (0.52-0.56 without the shark). The how-to Shark page peaks at 79 of 128.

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

The **Shark** picture page comes after Bumps: `+  Dodge the` / `red mark`, tip "Shadow first. Its bite eats a fish." It loops: a trout on the line, the shark's shadow gliding past behind it ("Its shadow..."), then the shark nosing in from the side the shadow went ("Shark!"), the red mark, the hook reeled up out of the way and the shark shooting past ("Phew!"). Ice Fishing has 5 pages plus the card. The goals, the card and the map dialogue don't describe the hazards, so they're unchanged. Billy's lines are about the King: he never mentions bumps, so he doesn't mention the shark either.

## Goals (unchanged: 200 / 400 / 600)

`FISHING_AUTOPILOT` bots, two runs of 150 000 frames each (25-31 runs of the game per bot per run), share of runs reaching Bronze / Silver / Gold. The bots' shark dodge only starts once the red mark shows (they don't use the shadow), so this is the harder case. "No shark" is round 5's same-pond build with `FISHING_NO_SHARK` (unchanged by round 6), and "round 5" is the one-shark-on-60 %-of-casts version:

| Bot | Shark | Median score | 200 | 400 | 600 | Sharks / bites |
|---|---|---|---|---|---|---|
| weak (never waits, doesn't watch for the shark) | **round 6** | 170-205 | 36-52 % | 7-8 % | 0 % | 195 / 123 |
| | round 5 | 220-248 | 58-69 % | 0-4 % | 0 % | 81 / 50 |
| | no | 210-245 | 53-71 % | 0 % | 0 % | |
| average (aims, waits for fish worth 25+, dodges) | **round 6** | 525-555 | 100 % | 82-90 % | **28-32 %** | 228 / 28 |
| | round 5 | 520-545 | 100 % | 85-93 % | 26-30 % | 99 / 9 |
| | no | 570-580 | 100 % | 93-100 % | 44-48 % | |
| strong (waits for every fish, dodges) | **round 6** | 595-625 | 100 % | 90-100 % | 48-58 % | 201 / 11 |
| | round 5 | 615-680 | 100 % | 100 % | 61-77 % | 111 / 0 |
| | no | 638-650 | 100 % | 97 % | 61-63 % | |

Stage 4 (0029) had 58 / 3-6 / 0 % (weak), 100 / 93-96 / 20-26 % (average) and 100 / 94-100 / 39-50 % (strong).

- **The average bot, the closest to a real player, is where it was** in round 5 and Preview 4 (Gold in 28-32 % of runs, against 26-30 % and 20-26 %). It meets about twice as many sharks and gets bitten by about 1 in 8.
- **The weak bot** never reacts, so it's bitten in most visits; its Bronze share drops to 36-52 %. A real player who sees the shadow, the "!" and the red mark does much better than a bot that ignores all three.
- **The strong bot** gets Gold in about half its runs, back to stage 4's level. A very good player still gets Gold, so we kept 600.
- A run takes a median of 4 700-5 900 frames (80-100 s). The best run was 795 (the maximum without the King is still 885).

## The King's crown (round 6)

Adam: "the King of the Pond's crown should be fixed and put on his head, the positioning is off." The crown was drawn into the King's picture as his dorsal fin, halfway down his back. It is now a real crown on top of his head: a flat golden band with three points and three jewels, whose bottom row sits 1-4 px inside his forehead, with a dark rim where it rests. A red dorsal fin with golden rays takes its old place on his back. The crown is part of `fishing_king` (and of his shadow, `fishing_king_shadow`), not a separate sprite, so it moves, flips and animates with him in every scene. The igloo's King trophy on the town map (`trophy()` in `make_world_sprites.py`) is separate art and still has its crown on the back.

## Testing

`FISHING_TEST_SHARK` (the shadow comes half a second after the first fish is hooked, then again every 4 s of reeling) and `FISHING_NO_SHARK` (none, for comparing), with `SB_TEST_GAME=4` and `FISHING_AUTOPILOT=1..3`. The average and strong bots reel up fast once the shark has locked on near the bait; the weak one doesn't watch for it. The run line ends `sharks <n> bites <n> eaten <n>` (`sharks` counts shadows). The log has `SHOT fishing_shark_shadow / _warn / _dash / _pass / _bite / _ate` and `EV fishing shark shadow|warn|lock|ate|dodged`. DEVELOPMENT_NOTES section 10 has the details.

## Changing it
Add a new decision file. The tuning numbers (`SHARK_FIRST_*`, `SHARK_EVERY_*`, `SHADOW_SPEED`, `SHADOW_ABOVE`, `SHARK_GAP`, `SHARK_WARN`, `SHARK_SPEED`, the bite box, `SHARK_EATS`, the depths) can change in `fishing.cpp` without one, as long as the PR gives new bot numbers and this file stays roughly true.
