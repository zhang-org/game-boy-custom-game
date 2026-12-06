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

## v0.6.1 fixes: A is the only reel

Adam, after playtesting the round 9 build: reeling with A should go at the speed Up does, and then Up should do nothing. Only A, Left and Right move the line. This **replaces** the two reel speeds of [0029](0029-king-of-the-pond-polish.md) (A slow, Up fast).

- **Controls:** holding A reels at **1.8 px a frame** (`REEL_SPEED`, Up's old speed; A was 0.5). Let go and the hook stays where it is, as before. Left / Right steer (1.3 px a frame, unchanged). Up does nothing in the game any more (the `up` control is gone). Down never did anything in Ice Fishing, so nothing to remove. A still skips the King's cutscene 4x once he's been caught (that's not the reel). To fish slowly now, you tap A or let go and wait for a fish to swim into the hook.
- **Shark dodge:** still "reel up out of its row", now with A. At 1.8 px a frame the bait clears the 14 px body band in about 8 frames, so it's as easy to dodge as it was with Up.
- **The shark's timing:** it counts reeling time with a fish on the line, and a reel now takes about 6-12 s instead of about 20 s, so with the old 6-10 s first visit it nearly never came (0.3-0.7 visits a game). Now it first comes after **3-5 s** (`SHARK_FIRST_MIN` / `_MAX` = 180-300 frames), then every **7-10 s** (`SHARK_EVERY_MIN` / `_MAX` = 420-600). That's 2.5-2.7 visits a game for the average and strong bots, a little fewer than round 9's 3.0-3.7 (Adam had asked for less often).
- **Bots:** they reel with A only and plan with the new speed. The average and strong bots (the ones that wait) also let go of A to steer first for a fish worth waiting for that they couldn't reach while reeling (up to 80 px to the side, `BOT_PAUSE_REACH`; the same 4 s patience). The weak bot still holds A all the time and doesn't plan. The dodging bots hold A to get out of the shark's row.
- **Text:** the Reel how-to page is `Hold A Reel` / `let go: stop` / `<> Steer` (the `^ Fast` row is gone); its animation reels with A, steers with only the D-pad, stops, then reels with A again ("Hold A: reel", "> steer", "Let go: stop", "Hold A: reel"). The Shark page is `Hold A Reel up` / `out of its way`, and its animation lights A, not the D-pad. The first cast's hint is "Hold A: reel    <>: steer" (was "^: fast"). DEVELOPMENT_NOTES says the bots reel with A only.

### Goals: kept at 200 / 400 / 600 (a 125 / 300 / 450 proposal was dropped)

With one fast reel, runs are about half as long (a median of 35-45 s, was 80-90 s) and a player who just holds A goes past most fish. `FISHING_AUTOPILOT` bots (`SB_TEST_GAME=4`), one 600 000-frame run each. Share of games reaching each score:

| Bot | Games | Median | 200 / 400 / 600 (old goals) | **125 / 300 / 450 (new)** | Round 9 with the old controls (200 / 400 / 600) | Sharks / bites |
|---|---|---|---|---|---|---|
| weak (holds A, never plans) | 271 | 100 | 13 / 0 / 0 % | **39 / 2 / 0 %** | 41 / 2 / 0 % | 327 / 27 |
| average (aims, waits for fish worth 25+, dodges) | 219 | 455 | 98 / 67 / 16 % | **100 / 89 / 54 %** | 100 / 92 / 49 % | 581 / 28 |
| strong (waits for every fish, dodges) | 234 | 565 | 100 / 93 / 41 % | **100 / 99 / 84 %** | 100 / 98 / 68 % | 589 / 1 |

Gold at 600 would have dropped from about half to a sixth of the average bot's games, and the weak bot's Bronze from 41 % to 13 %. The new goals give each bot about the share it had in round 9 (the strong bot finds Gold a little easier). Gold still gives the King bait. The goals are in `sb_progress.cpp` (its self-test checks 124 / 125 / 300 / 449 / 450) and the README; the level menu, how-to card and results read them from there. Records keep their scores; an ornament already earned stays.

**Adam's call (2026-12-06): keep 200 / 400 / 600.** The bots hold A and rush past fish, but a real player can tap A to creep up and pick fish off, so the faster reel doesn't make the goals harder for people. The goals, self-test (199 / 200 / 400 / 599 / 600) and README are back to 200 / 400 / 600. The shark timing and the bots' steering from this section stay.

## v0.6.1 fixes: the seabed and the scuba divers

Adam: the bottom of the pond should have a wrecked small Titanic replica, the wreck of a tourist submarine, and maybe some other fun things, and some of the family should be scuba diving down there in the background: random people, never the one playing, and every character needs a scuba look.

- **The seabed** is drawn into `fishing_bg` on the sand (`seabed()` in `tools/art/make_fishing.py`), so it costs no sprites and no sprite palettes and is always behind everything. Left to right: a small wrecked tourist sub (a white tube lying tilted in the sand, its front dome broken off beside it, a bent thruster ring; generic, no names anywhere), an old boot, an anchor standing in the sand with a bit of chain, a little Titanic model broken in two (black hull, red below the waterline, white deck house, raked buff funnels, one lying in the sand between the halves, rust streaks), and an open treasure chest full of gold. Everything is tinted about 30 % towards the deep water colour so it reads as far away and never competes with the fish. It shows when the camera is near the bottom (the deepest view is rows 658-818). The background went from 469 to 513 unique tiles (of 1024) and 44 to 63 colours; Butano's 4bpp quantizer packs it fine.
- **The divers:** every character has a sprite, `fishing_diver_<name>` (32x16, 2 frames: a scissor kick), generated by `make_divers()`. The head is that person's own mini side frame (`chr_<name>_mini.bmp`: their hair, skin and hats, so Cheng dives in his Santa hat), with a dive mask over the eyes and a regulator; the wetsuit, fins, mask frame and strap are in their own colour (their coat, or their accent when the coat is too dark: Charly cream, Cherry red, Cheng red, Aiden light navy, Alyssa pink); a yellow air tank; long hair (Cherry, Lillian, Ella, Alyssa) streams out behind. Each diver has its own palette (12-15 colours, built from their mini and `CHARACTERS` in `make_characters.py`, which `make_fishing.py` imports and never edits). **Re-run `make_fishing.py` whenever a character's mini changes**, or their diver keeps the old look.
- **In the game** (`update_divers()` in `fishing.cpp`): two divers at a time, each a random person who is neither the player nor the other diver. They swim slowly across (0.18-0.32 px a frame, so about 15-25 s to cross) somewhere in rows 684-742 (below the meter, at least 26 px apart), drifting up and down a pixel and kicking, and every 2.5 s a bubble rises from the regulator. When one has left the screen, someone new comes in from a random side after 1-7 s. They swim all the time, but only have sprites while they're on the screen (and the pages drop them). Bg priority 3 and `Z_DIVER` (3): in front of the pond, behind the fish, the hook, the line, the obstacles and the shark's and the King's shadows. They never touch anything, and they use their own `bn::random`, so the game's random rolls (and the bot numbers above) don't change.
- **Budgets** (strong bot, 120 000 frames, dev ROM): sprites peak 74/128 (was 74), sprite palettes peak 10/16; with the King's cutscene every run (`FISHING_TEST_PERFECT`, `SB_TEST_KING_BAIT`) 76/128 and 11/16. CPU peak 0.71-0.79 (the round 9 strong bot peaked at 0.83; median 0.62, was 0.61). The dev log's run end line now also prints the sprite palette peak.
- **Test flag:** `-DFISHING_TEST_SEABED` keeps the camera at the bottom while the meter swings, and both divers start on the screen.
- **Text:** no how-to page or goal mentions the bottom (it's scenery), so nothing else changed.
