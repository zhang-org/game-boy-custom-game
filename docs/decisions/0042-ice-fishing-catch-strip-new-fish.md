# 0042: Ice Fishing, round 7: the catch strip and three new fish

Date: 2026-12-05 · Status: accepted (Adam, round 7 requests) · Adds to [0019](0019-ice-fishing-casts.md), [0029](0029-king-of-the-pond-polish.md) and [0033](0033-ice-fishing-shark.md). It replaces 0019's "Display" line about the chain and the `+N` badge, and 0029's `CAST_MIX` table. Everything else still applies: 3 casts, the meter, the mild obstacles, the Ice Shark, the King of the Pond and his cutscene (unchanged), and the goals (200 / 400 / 600).

Adam: only the first 3 fish dangled under the hook, so after a bump or a shark bite you couldn't see what you'd lost. He picked these options: a strip of small fish icons along the top that shows every fish of the cast, and three new fish (one small and common, one mid-value, one rare and valuable with a special look).

## The catch strip

- **Every fish on the line this cast** shows as a 16x8 icon along the top of the screen, in the worms' row, between the worms (casts left, top left) and the cooler (top right). The oldest is on the left and the newest on the right. A new icon hops in (3 px up and back).
- **The cast's running total** is shown as a yellow `+N` at the right end of the strip, above the run total next to the cooler.
- **Losing a fish** (a bump or a shark bite): its icon flashes red for 20 frames, then drops off the strip and falls off the screen (48 frames in all). The `+N` turns red for a second. A red pop-up by the hook names the fish and its points: `-40 Salmon` for a bump, `Chomp! -40 Salmon` for a bite (the fish's short name: Minnow, Perch, Trout, Salmon, Carp, Pike, Smelt, Char, Angler). The hints don't change ("Bump! It got away", "CHOMP! Lost your Berry Salmon").
- **When there are many fish:** icons sit 12 px apart from x -80 to x 38 (`STRIP_X1`; it was 44 at first, but then with 12 fish and a 3-digit `+N` the newest icon almost touched the `+N`). A cast has at most 12 fish, so they always fit. From 11 fish on they squeeze closer together and overlap a few pixels, so there's no "+3 more". The strip can hold 16 icons (`STRIP_MAX`). A test with 10 to 18 fish stayed readable.
- **Landing:** as each fish flies into the cooler, its icon leaves the strip from the left and the rest slide over.
- **The hook still dangles 3 fish**, but now it's the **newest** three (newest at the bottom), so the fish a bump or a bite takes is the one you can see at the bottom. The old `+N` badge by the chain is gone, because the strip does that job.
- **Art:** each icon is the fish itself at half size (`make_icon()` in `make_fishing.py`), on the fish's own palette. The two smallest are drawn by hand instead (`make_small_icon()`), because shrunk they came out as the same pale grey sliver: the Minnow has a dark slate back, a silver side and a pale belly (3 rows), the Smelt is shorter and slimmer (2 rows), pale ice blue with a white stripe and a forked tail. Sheets: `fishing_icon_a` (Minnow, Perch, Trout, Smelt), `fishing_icon_b` (Salmon, Carp, Pike), `fishing_icon_c` (Char, Angler). `fishing_icon_lost` holds the red versions on the HUD's palette. So the strip needs no new sprite palette. The icons use the HUD's (priority 1, `Z_TACKLE`) pair and hide whenever the HUD hides (pause, pages, results).
- **Budgets:** bot runs peak at 68-76 of 128 sprites (66-69 before) and 0.84-0.857 CPU (0.71 before); the higher ends are from an independent bot rerun during review. There is still plenty of room on both. The busiest frames are most likely the ones where a fish is lost and the pop-up's longer text is drawn. An icon's tiles only change when it turns red.

## Three new fish

Bigger, brighter and rarer is still worth more:

| Fish | Points | Look | Where |
|---|---|---|---|
| **Ice Smelt** | 5 | the smallest: a slim, see-through pale-ice sliver with a silver stripe | one in every block (3 a cast) |
| Snow Minnow | 10 | small, plain silver-grey | |
| Pine Perch | 15 | olive and yellow, dark bars | |
| Frost Trout | 25 | bigger, pink stripe, spots | |
| **Candy Char** | 30 | trout-sized, white with slanting candy-cane red stripes and holly-green fins | middle block |
| Berry Salmon | 40 | big, rosy red | (only in the how-to now, as before) |
| Golden Carp | 60 | deep gold body, 1 sparkle | |
| Aurora Pike | 100 | the longest, glowing cyan-violet-pink, 2 sparkles | |
| **Star Angler** | 150 | rare: a round, deep navy fish whose belly glows in shifting rainbow bands, with rainbow fins, little white teeth and a lure that ends in a twinkling golden star; 2 sparkles | on **one random cast per run**, in the Aurora Pike's place |
| King of the Pond | 1000 | unchanged | his cutscene |

The new fish go at the end of `fish_kind` (`SMELT`, `CHAR`, `ANGLER`), after `AURORA`, following 0019's rule. The Smelt shares palette A with the Minnow, Perch and Trout. The Char and the Angler share a new palette C (the only new sprite palette). Ice Fishing's scenes use far fewer palettes than the town map.

### The fixed fish per cast (replaces 0029's table)

| Block | Lanes | Before (0029) | Now | Points |
|---|---|---|---|---|
| 1 | 0-6 | Minnow, Minnow, Perch, Perch, Trout (75) | Smelt, Smelt, Minnow, Perch, Trout | 60 |
| 2 | 7-13 | Minnow, Perch, Golden Carp (85) | Smelt, Minnow, Candy Char, Golden Carp | 105 |
| 3 | 14-20 | Minnow, Trout, Aurora Pike (135) | Smelt, Minnow, Aurora Pike (**Star Angler** on the rare cast) | 115 (165) |

A cast now holds 280 points (330 on the rare cast); it used to be 295. A run can hold at most 890 without the King (it was 885). The top block is worth a little less, so a weak cast gets a little less. The middle block is worth more, which rewards a decent cast. The Angler is only in the bottom block, so only a strong or perfect cast can reach it, and only on one cast in three. The log's `fishing: cast water ...` line now ends `rare 0|1`.

## Goals (unchanged: 200 / 400 / 600)

`FISHING_AUTOPILOT` bots, two runs of 150 000 frames each (harness starts at wait 30 and 77, 26-31 games of 3 casts per bot per run), share of runs reaching Bronze / Silver / Gold. "Before" is `main` at Preview 5 (28a4d3d) with the same scripts:

| Bot | | Runs | Median | 200 | 400 | 600 | Best |
|---|---|---|---|---|---|---|---|
| weak | before | 55 | 170 | 45 % (41 / 50) | 0 % | 0 % | 305 |
| | **now** | 54 | 160 | 41 % (42 / 39) | 4 % (8 / 0) | 0 % | 440 |
| average | before | 56 | 533 | 100 % | 86 % (86 / 86) | 27 % (21 / 32) | 755 |
| | **now** | 55 | 510 | 100 % | 82 % (86 / 78) | 29 % (21 / 37) | 760 |
| strong | before | 62 | 620 | 100 % | 95 % (94 / 97) | 65 % (61 / 68) | 775 |
| | **now** | 61 | 645 | 100 % | 97 % (97 / 97) | 67 % (60 / 74) | 810 |

Each run's own share is in brackets. The average bot is the closest to a real player, and its Gold share is 29 % against 27 % here. **An independent rerun during review found Gold a few points easier than that:** the average bot reached Gold in about 35 % of runs against about 30 % before, and the weak bot sometimes reached Silver (it never did before). So the new fish make the game slightly easier, not "unchanged". It is still a small shift, so 600 for Gold stays for now; if playtesting finds Gold too easy, that is the number to look at again. The average bot (it waits for fish worth 25 or more) and the strong bot (10 or more) never wait for a Smelt, so a Smelt is a "free" 5 when the hook passes one. The Star Angler was hooked in 8 of 54 runs by the weak bot, 34 of 55 by the average bot and 55 of 61 by the strong bot (counting fish that were knocked off or eaten later). A game still takes a median of about 5 000 frames (85 s).

## How to play

There's no page that lists the fish: the Pause page's tip still says "Bigger, shinier fish score more!". The **Bumps** page now shows the game's red loss pop-up, `-40 Salmon`, where it used to say "Bump!". The other pages, the goals, the card and the map dialogue don't name any fish, so they don't change. Billy and Lillian never list fish on the map. Ideas for map lines are in PR #117, and the map team decides whether to use them.

## Testing

- `FISHING_TEST_STRIP=<n>` (with `SB_TEST_GAME=4`, usually with `FISHING_AUTOPILOT` and `FISHING_TEST_SHARK`): every cast starts reeling with n fish already on the line, each kind in turn (Smelt, Minnow, Perch, Trout, Char, Salmon, Carp, Pike, Angler), to see a full strip.
- The dev log's shots: `SHOT fishing_strip_1` / `_5` / `_10` (when the cast's 1st, 5th or 10th fish is hooked), `fishing_strip_bump` (the moment of a bump), and `fishing_strip_lost_bump` / `fishing_strip_lost_shark` (12 frames after a loss: the icon flashing and the pop-up showing). They replace `fishing_chain_badge`.

## Changing it
Add a new decision file. These tuning numbers can change in `fishing.cpp` without one, as long as the PR gives new bot numbers and this file stays roughly true: the strip's layout (`STRIP_*`), the loss timings (`LOST_*`), `CAST_MIX`, `RARE_REPLACES` / `RARE_KIND`, and the fish points.
