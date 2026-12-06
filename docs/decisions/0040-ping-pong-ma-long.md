# 0040: Ping Pong's secret opponent, Ma Long, and the golden paddle

Date: 2026-12-05 · Status: accepted (Adam, round 6) · Claims record slot 35 of [0017](0017-record-slots.md) (`FIRST_FREE` is now 36). Everything else in 0017, and all of Ping Pong (levels, ornaments, goals, records, the how-to pages Adam called perfect in [0018](0018-howto-wording-king-bait-stand-ins.md)), stays exactly as it is: this only **adds** an opponent.

Adam asked for a secret, just-for-fun opponent in Ping Pong, the way the King of the Pond ([0018](0018-howto-wording-king-bait-stand-ins.md), [0029](0029-king-of-the-pond-polish.md)) is a secret in Ice Fishing: MA LONG, the real table tennis legend (a public figure; this is an affectionate homage), and *"you get a golden paddle ... and you can see the difference when you're playing with it in the future."*

## Unlocking him

- **Ping Pong's Gold** (a win on Hard, `progress::earned_tier(GAME_PINGPONG) == TIER_GOLD`) opens him: `progress::malong_unlocked()`.
- He's a **third choice on the menu's Play row**: `Match  Training  Ma Long`. The Level row is gone while he's chosen, and he stands at the table behind the menu. Until he's unlocked the menu looks exactly as before; once he is, the box is one tile wider on each side (28 tiles from x = 1, was 26 from x = 2) so the three choices fit. The line under the box says "The legend! Beat him for a prize!", or "You beat him N times!" once you have.
- Training keeps its 3 levels and the robot; Ma Long is matches only.
- **Just for fun:** a match against him reports nothing to `sb::progress` (no ornaments, goals, levels or ending), records no win tally and has no record slot of its own beyond slot 35 below. The High scores screen doesn't show him.
- **The map** (later, the map team): Bo tells you about Ma Long after the Gold, once (`malong_announced()`), and a medal/trophy display outside the Ping Pong hall. This PR only provides the API; `world_map.cpp` is untouched.

## Who he is (the art, `tools/art/make_pingpong_malong.py`)

- `pingpong_malong`: a 16x32 character sheet in the family's frame order (down x3, up x3, side x3, sit, side sit, cheer), our own pixel art: short black crew cut, focused eyebrows, an athletic build with bare arms, a **red table-tennis shirt** with a white collar, black shorts, white shoes with a red flash, and **two gold medals on navy ribbons** round his neck (also on the side frames). No logos, flags or brand marks. Its own palette (15 colours): he takes the family opponent's palette slot, so a match uses the same number of sprite palettes as before.
- Named "Ma Long" everywhere (the names board, "Ma Long serves", "Ma Long wins!").
- Against him all 9 others would watch; the first 8 (in `sb::chr` order, without you) fit on the spectator spots.

## How he plays

Your side is exactly Hard's (smash meter, PERFECT window, serve bar). His side is `MALONG_LEVEL` plus `malong_plan()` in `pingpong.cpp`, which replaces the levels' attack / normal / floater choice for him:

- **Comfortable** (an easy ball of yours): a **smash** 70 % of the time (`MALONG_SMASH_PERCENT`), else a fast drive. His smash is fast (20 frames, landing deep at 26-33 px from the net, 20-38 px out on the side away from you) and has heavy **topspin**: it dips (`MALONG_SMASH_DIP`, like your PERFECT topspin serve), so it can be fast and still clear the net, then kicks up high off the table. It leaves a ghost trail. 40 % of his smashes and drives carry **sidespin** (`MALONG_SPIN`): the ball curves and kicks sideways off the bounce.
- **Under pressure** (your shot's difficulty, computed as for the other levels: power + how far he has to run): from 105 his chance of having to **LOB** grows to 100 % at 170; from 185 he misses. His lob is the slow, high floater: "Ma Long lobs! Smash it!". A PERFECT serve of yours makes him lob 25 % of the time.
- **Your smash of his lob:** he's stranded: it wins the point 60 % of the time (a PERFECT one 85 %); otherwise he scrambles another lob back.
- **Your plain return gets killed:** when you return with the automatic swing (you didn't charge), half the time (`MALONG_KILL_PERCENT`) he kills it: a short, sharp-angled smash (18 frames, landing 16 px from the net, 40 px out on the side away from you; the table's edge is at 44) with sidespin (`MALONG_KILL_SPIN`, 0.04) that kicks it further out off the bounce. He still turns to show the side first, as for every shot. So just walking to the ball never beats him: you have to charge. See "Just standing there" below.
- **Fast, not perfect:** 2 % of comfortable balls still go in the net or long.
- He runs 1.6 px/frame (Hard 1.3), reacts in 6 frames (Hard 8), dives 1.6x for your smashes, turns to show his shot only 12 frames before he hits (Hard 16) and serves faster.

Before the first match against him on each visit, one message: "Ma Long, the table tennis legend!" / "He smashes hard. Make him lob," / "then smash it!". The how-to pages don't change (Adam will review them later).

### Bot numbers

`PINGPONG_AUTOPILOT=1|2|3` (weak / average / strong, test builds only) plays your side with your buttons. It sees a ball only after a reaction delay (14 / 9 / 6 frames), stands where it will reach you (give or take 8 / 5 / 3 px), charges a smash on 20 / 55 / 95 % of balls when there's time (always on a lob, except the weak one), aims away from the CPU (average and strong) and lets go up to 5 / 3 / 2 frames off the PERFECT window. It serves topspin, letting go up to 7 / 4 / 2 px off the line (the PERFECT box is 1 px). The strong one also leans towards the side the CPU turns to. Matches are first to 5, win by 2.

Final tuning, 60 matches per bot (30 for the weak one):

| Bot | vs Ma Long: matches won | points | his lobs | your smashes of a lob he couldn't return |
|---|---|---|---|---|
| strong | **24 of 60 (40 %)** | 212-250 | 120 | 105 |
| average | **1 of 60 (2 %)** | 79-303 | 45 | 37 |
| weak | 0 of 30 | 12-150 | 6 | 0 |

For comparison, the same bots on Hard (unchanged by this PR apart from the later automatic swing below), 30 matches each: strong 30 of 30 (150-0), average 30 of 30 (150-4), weak 0 of 30 (6-150). A match against him takes about 4 500 frames (75 s).

How it got there: his first version never won a point (a "20-frame" smash was really a 32-frame arc, because a plain ball must arc over the net); the topspin dip fixed that. Then, with the strong / average bots: smash 20 frames and 75 % smashes: 30 % / 0 %; 21 frames, 75 %: 45 % / 2 %; 21 frames, 70 %: 50 % / 3 %; **20 frames, 70 %: 40 % / 2 %** (kept). For a little easier, make `attack_frames` 21; for harder, `MALONG_SMASH_PERCENT` 75.

### The automatic swing waits longer (all levels)

After review Adam asked for the automatic swing (your paddle hitting by itself when you aren't charging) to go **later**, when the ball is closer, so there's more time to start a charged hit. `AUTO_HIT_FRONT` in `pingpong.cpp`: it now swings when the ball is **4 px** in front of you (was 12, the full `PLAYER_REACH_FRONT`), so about 4 frames later on a normal Hard ball (about 2 px per frame), 2 on Ma Long's smash. That's inside the PERFECT window (6 px in front to 1 behind), where a good charged hit meets the ball too. It's the same everywhere: Easy, Medium, Hard, Ma Long and training (one shared check, `check_hits()`). Its reach behind you (6 px) and to the sides (22 px), and a charged swing's reach, don't change. A charged swing still starts after holding A/B for `CHARGE_START_FRAMES` (8); until then, a ball that gets close is still hit automatically.

The no-input check, `-DPINGPONG_BOT_NOCHARGE`: the bot moves to every ball but never presses A or B in a rally. A rally of plain pushes against Easy-Hard never ends, so this stops after 3 000 automatic swings (`PPBOT done nocharge ... hits 3000 whiffs W close_whiffs C`; `PPNC whiff` / `PPNC lost` lines for each miss). At 4 px: **0 whiffs and 0 points lost in 3 000 swings** each on Easy, Medium and Hard (strong bot's positioning) and on Hard with the weak bot's sloppier positioning. Against Ma Long it had 0 whiffs too (and, before the kill below, won 30 of 30). At 12, 6 and 2 px it was the same: 0 whiffs everywhere (the weak bot loses to Ma Long either way, by standing in the wrong place: every whiff was more than 22 px to the side).

The same bots as above, 60 matches each, before (12 px) and after (4 px). Your side is still exactly Hard's against Ma Long; only his side differs.

| Bot | vs Ma Long, 12 px | vs Ma Long, 4 px | vs Hard, 12 px | vs Hard, 4 px |
|---|---|---|---|---|
| strong | 24 of 60 (212-250) | **26 of 60 (241-263)** | 60 of 60 (300-1) | 60 of 60 (300-3) |
| average | 1 of 60 (79-303) | **0 of 60 (57-300)** | 60 of 60 (300-8) | 60 of 60 (300-8) |

The bots charge on their own schedule (they don't start later because they could), so these numbers show the change doesn't break anything; the gain is for a person who starts a charge late. ### Just standing there (fixed: the kill)

With only the changes above, a bot that walks to every ball and never presses a button (the no-input check with the strong bot's footwork) **beat Ma Long 30 of 30, 150-0**, before and after the auto-swing change. All his smashes were reachable and every plain return came back, so his 2 % unforced errors decided every point. Wider or faster smashes alone can't fix that: the strong bot reacts in 6 frames and covers 22 px of reach plus 1.6 px a frame. So now he **kills your plain returns** (the bullet under "How he plays"). Only his side changed: your side is still exactly Hard's, `AUTO_HIT_FRONT` stays 4, and Easy-Hard don't change at all (the kill is Ma Long only).

Final numbers, 60 matches per bot (30 for the weak one), auto-swing at 4 px:

| Bot | vs Ma Long, before the kill | vs Ma Long, with the kill | vs Hard (unchanged) |
|---|---|---|---|
| no buttons, strong footwork | 30 of 30 (150-0) | **0 of 60 (23-300)** | never misses: 0 whiffs in 3 000 swings |
| no buttons, average footwork | (not run) | **0 of 60 (14-300)** | |
| strong (charges) | 26 of 60 (241-263) | **24 of 60, 40 % (224-252)** | 60 of 60 (300-3) |
| average | 0 of 60 (57-300) | **0 of 60 (61-301)** | 60 of 60 (300-8) |
| weak | 0 of 30 (12-150, at 12 px) | 0 of 30 (10-150) | 0 of 30 |

The no-buttons bot lost every one of its 300 points to "Missed it!" (the kill), so the kill lands in; the points it won are his unforced errors. The charging bots barely change, because they return with the automatic swing only now and then. For a little easier, lower `MALONG_KILL_PERCENT` (it only matters for balls you don't charge); for harder, raise it or lower `MALONG_KILL_FRAMES`.

The strong bot plays near-perfect timing on every ball, far beyond what a child manages; real players land between the average and the strong bot. Beating him should take a lot of practice: smash, make him lob, smash the lob.

## Beating him: the golden paddle

- A win calls `progress::set_malong_beaten()` **before** anything is shown (saved: beaten + 1 win; it returns true the first time).
- Then **the celebration**: the crowd cheers, Ma Long applauds, "You beat MA LONG!" with the record jingle. **The first time** he says "Ma Long: Take my GOLDEN PADDLE!", holds it up (it grows to twice its size, shining, three sparkles circling), and sends it spinning over the table in an arc into your hand: a white flash, a shake, a star, "GOLDEN PADDLE!" and "Yours now, in every match!" while sparkles circle you (about 6 s; A goes on after the first 1.5 s). After that, a win shows "Ma Long: What a match!" (about 2 s).
- Then a result box of its own: "You beat Ma Long 5-3", "Wins against him: N", "The golden paddle is yours!" (or "You play with his golden paddle." / "Make him lob, then smash!"), and Play again / Back to map.
- **From then on your paddle is golden in every Ping Pong match** (all levels, Ma Long and training): `pingpong_gpaddle`, the normal paddle's 5 poses in gold with a pale gold rim, a white shine that sweeps across the blade every 110 frames (frames 5-9 and 10-14) and a little twinkle (`pingpong_gsparkle`) at its tip right after. Cosmetic only. The golden paddle and the sparkle use the small ping pong sprites' shared palette (the script checks it), so they cost no sprite palette, and they reuse your paddle's (priority, z) pair; the prize in the scene uses the burst's. The how-to pages keep the normal paddle.
- `malong_beaten()` implies the paddle: `has_golden_paddle()` is the same flag, for the map team.

## Save: record slot 35 (`record_slot::PINGPONG_MALONG`)

| Bits | What |
|---|---|
| 0 | beaten at least once (= the golden paddle) |
| 1 | announced on the map (Bo told you about him; the map team's flag) |
| 2-9 | wins against him, everyone together (stops at 255) |
| 10-31 | stay 0 |

- 0 means "nothing yet", so **the save version stays `SNOWBRY7`**: older saves read as "not beaten, not announced". Reset progress clears it with every slot; the dev ROM's `dev_clear()` (every preset and scenario) clears it too.
- The dev ROM's progress check flags bits above 9, and "beaten" without wins (or wins without "beaten").
- Slot 33 is not used: PR #108 takes its bits 9-12 for the King's trophy.

## API (`gba/include/sb_progress.h`)

```cpp
bool malong_unlocked();         // Ping Pong Gold earned: he's in the menu
bool malong_beaten();           // beaten at least once ...
bool has_golden_paddle();       // ... = the golden paddle
int  malong_wins();             // 0..MALONG_WINS_MAX (255)
bool set_malong_beaten();       // a win: saved; true the first time (Ping Pong calls it)
bool malong_announced();        // the map's "Bo told you" flag
void set_malong_announced();    // saved, once
// Dev ROM only:
void dev_set_malong_beaten(bool beaten);
void dev_set_malong_wins(int wins);     // > 0 also sets beaten, 0 clears it
void dev_set_malong_announced(bool announced);
```

Log lines: `EV malong beaten wins <n>[ first: golden paddle]`, `EV malong announced`, `EV pingpong golden paddle given`. Shots: `SHOT pingpong_menu_malong`, `pingpong_malong_beaten`, `pingpong_golden_paddle`.

## Testing

- Dev scenarios: `malong` (Ping Pong Gold just earned, Silver handed over, on the Ping Pong doormat: the guides hand over the Gold, then go in: Ma Long is on the Play row) and `malongbeat` (the same with Ma Long beaten once: the golden paddle in every match). The dev menu's progress page has a "Ma Long beaten" row (wins 0-3).
- Bots: `./build.sh dev -u "-DSB_TEST_GAME=1 -DPINGPONG_AUTOPILOT=3 -DPINGPONG_BOT_LEVEL=3 -DPINGPONG_BOT_MATCHES=60"`, harness `waitlog PPBOT done 3000000`. `PINGPONG_BOT_LEVEL` 0-2 plays Easy-Hard, 3 Ma Long (default). It logs `PPBOT match <n> ... won|lost a-b lobs <n> lob_points <n> frames <n>` and `PPBOT done ... won W of N`. Add `-DPINGPONG_BOT_POINTS` for a line per point (`PPPOINT`) and per shot of yours (`PPSHOT`: kind, power, difficulty, his plan).
- The progress self-test (`SB_PROGRESS_SELFTEST`) covers slot 35: fresh, the paddle given once, announced, reload, the win cap, reset.

## Changing it

Tuning numbers (`MALONG_LEVEL`, the `MALONG_*` constants) can change in `pingpong.cpp` without a new decision file, as long as the PR gives new bot numbers and this file stays roughly true. Changing what unlocks him, the prize or slot 35's bits needs a new decision file.
