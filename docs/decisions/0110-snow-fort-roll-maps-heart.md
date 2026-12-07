# 0110: Snow Fort: A throws and charges, B rolls, new maps, an Endless heart; High Scores show every mode

Date: 2026-12-07 · Status: accepted (Adam, for v0.7.1) · Replaces the controls of [0024](0024-snowball-ab-throws-wall-hits.md) (its wall-hit rules stay) and changes [0090](0090-high-scores-top-5.md) and [0104](0104-simpler-high-scores.md)

## Snow Fort
- **A is both throws.** Tap: the quick throw. It leaves your hand sooner than before and never slows you down. Hold and let go: the charged throw, which works as it did on B (same strength curve, slow walk while charging, bar over your head). The slow walk starts only once the press is longer than a tap.
- **B rolls** the way you're walking (standing still: the way you face). A short, quick burst to get out of the way, then a cooldown. Walls and people stop it. **A snowball still hits you while you roll.** Rolling drops a charge. No throwing during a roll, and no rolling while you sit in the snow.
- **Bots never roll, and their quick throw is slower than yours** (a longer wind-up you can see, and a slower snowball), so you can dodge it.
- **Every level stays about as tough as in v0.7:** the bots' aim, dodging and timing are retuned to make up for your new moves.
- **More maps:** 3 new arenas, at least 2 of them asymmetrical. Picked at random with the old ones, in both modes.
- **Endless heart:** hits you land while you're missing a heart count; at 15 a heart appears far from you. Losing another heart doesn't restart the count. You have 10 seconds to get it, with an obvious countdown. It gives back one heart, never above 3. Taken or gone, the count starts again at 0; hits while it's on the map don't count toward the next one. Bots can't take it. Battle Royale has no hearts to pick up.

### Numbers
- **You:** a tap is A held up to 12 frames, throws 4 frames after the press at the earliest and flies 2.7 px a frame (was 2.2). A roll is 44 px in 14 frames, then a 45-frame cooldown.
- **Bots' quick throw:** at least 16 frames of wind-up, 1.9 px a frame.
- **Arenas:** Fort, Lanes, Yard, and the new Keep, Slope and Rooms.
- **Bots (`LEVELS` in `snowball.cpp`):** they react and throw sooner, and sidestep a little more on Easy and Medium. All levels now step away from the snowball's line (it was a random side), then stand still for 9 frames, which keeps the jitter near v0.7's. Who they go after didn't change.

Measured with the autopilot, which taps and rolls in the new version. 320 to 710 rounds per number, all arenas together. "Before the retune" has the new moves and maps with v0.7's bots.

| | v0.7 | Before the retune | Now |
|---|---|---|---|
| Decent player wins, Easy / Medium / Hard | 49 / 30 / 9% | 68 / 58 / 45% | 50 / 28 / 11% |
| Strong player wins, Easy / Medium / Hard | 58 / 40 / 14% | 79 / 68 / 59% | 63 / 43 / 18% |
| Endless hits, decent player, no heart | 5.2 | 7.1 | 5.3 |
| Endless hits, strong player, no heart | 6.0 | not measured | 6.2 |
| Endless hits with the heart, decent / strong | | | 5.3 / 6.3 |

Wins per arena, the levels together (decent / strong): Fort 29 / 45%, Lanes 22 / 31%, Yard 27 / 30%, Keep 38 / 50%, Slope 33 / 48%, Rooms 31 / 45%. The new ones are a little easier than the old ones. The bots rarely last long enough in Endless to see a heart, so what it's worth to a good player isn't measured.

## High Scores
- **Snow Fort's red record in the list is its Endless one** once there is an Endless score (before that, the hardest level with a win). Its page opens on Endless too.
- **A game with several levels or modes shows them all in a row** on its page, with the one you're looking at highlighted: `Easy Medium Hard Endless` for Snow Fort, `Easy Medium Hard Ma Long` for Ping Pong. Left / Right move along the row in that order. Hidden modes stay hidden until they're unlocked.

## King of the Pond lines
Billy and Lillian's lines and "How am I doing?" name whoever really caught the King, whoever you play as.

## Start menu
**B goes back one step everywhere in the Start menu**, until you're at the Start menu itself, on the item you came from: Ornaments, High scores, Change character (and Dev) go back to it, as Settings already did. B in the credits goes back to Settings. Start on a screen still goes straight to the map, where it did before, and so does choosing a character. The ornament screen opened at the tree still closes to the map.

## Alyssa
**Both of her arms are the same width now**, in every sheet made from her art (map, Santa hat, minis, skiing, Ping Pong crowd). The shade of her black jacket was exactly the outline colour, so one arm got no outline. Her jacket has its own shade (`coat_s:`), and `make_characters.py` stops if a coat colour ever equals the outline again.

## Small things
- **Your short charge is never slower than your tap:** a charged throw flies at 2.7 px a frame or more. A full charge is the same as before.
- **A game's card after its Gold says "You got the Gold here!"** ("You have every ornament." sounded like all 7).
