# 0050: Ma Long is beatable by a person (slower balls, a fairer kill, a human-like test bot)

Date: 2026-12-05 · Status: proposed (Adam playtests) · Replaces the **"How he plays"** speeds and the **kill** in [0040](0040-ping-pong-ma-long.md). Everything else in 0040 (unlocking, the art, the golden paddle, slot 35, the API, the intro message) stays as it is.

Adam played Ma Long and said: *"As a human you just cannot react fast enough to his hits. His balls come way too fast. I think the difficulty of the hard bot is nice, as in when they hit it faster, it's kind of nice to react to it. Please make it easier against Ma Long, the bots you used to test were too good I guess. Right now his hits are too fast for you to get a perfect smash reasonably or to even return it at all, since you have to move then start charging."*

He was right about the bots: 0040 was tuned with bots that react **6 frames** after his hit, about a tenth of a second. A person needs 15-20 frames just to see where the ball is going, then has to walk there, and only then can start holding A/B (charging slows you to 0.4x, so you move first).

## What changed (only Ma Long's side; `pingpong.cpp`)

| | 0040 | now | Hard, for comparison |
|---|---|---|---|
| his drive (`normal_frames`) | 30 | **40** | 46 |
| his smash (`attack_frames`) | 20 | **32** | 34 |
| his serve (`serve_frames`) | 38 | **42** | 44 |
| the kill: flight (`MALONG_KILL_FRAMES`) | 18 | **40** | |
| the kill: how wide (`MALONG_KILL_AIM`) | 40 | **36** | |
| the kill: when | any plain return of yours, 50 % | a plain return of his **drive or serve**, 50 %; **never** of his smash | |

What that means as time to react: frames from his hit until the ball first reaches your hitting spot (measured by the bots, `PPFLIGHT`, average / quickest):

| | Ma Long 0040 | Ma Long now | Hard |
|---|---|---|---|
| smash | 24 / 21 | **35 / 29** | 37 / 32 |
| drive | 40 / 33 | **49 / 39** | 63 / 47 |
| kill | 28 / 26 | **52 / 49** | |
| serve | 74 / 63 | **79 / 68** | 82 / 71 |

So his smash is now as fast as Hard's (a touch faster), his drive is between Hard's smash and Hard's drive, and the kill is slower than his drive: it wins by **where it goes** (short, angled to the far edge, with sidespin that kicks it further out), not by speed. Blocking his smash with the automatic swing is fine: there's no time to charge on that ball, so he doesn't punish it. Not charging on a drive or a serve, when there was time, is what he punishes.

He's still clearly harder than Hard through everything else from 0040, all unchanged: he runs 1.6 px/frame and reacts in 6 frames (Hard 1.3 and 8), turns to show his shot only 12 frames before he hits (Hard 16), smashes 70 % of easy balls to 20-38 px wide with topspin and 40 % sidespin, makes only 2 % unforced errors, gets most of your smashes back (you have to make him lob, then smash the lob), and kills lazy returns.

Your side is untouched: serve bar, smash meter, PERFECT window, `AUTO_HIT_FRONT` (4) are all Hard's, as before. Easy, Medium and Hard don't change at all (see "Hard is unchanged" below). The how-to pages and the intro message ("He smashes hard. Make him lob, then smash it!") are still true, so they don't change.

## The human-like bot (`PINGPONG_AUTOPILOT=4`)

A new bot level next to 1-3 (weak / average / strong, unchanged). It plays like a skilled person:

- it reacts **15-20 frames** after his hit (a new random delay every ball), instead of 6;
- it **moves first, then charges**: it doesn't hold A/B until it stands where it wants to be (or at the rug's edge), so it only gets a full meter when there's time to walk and then charge;
- it stands within 4 px of the right spot, lets go up to 3 frames off the PERFECT window, serves topspin up to 3 px off the line, charges 90 % of balls when there's time (all lobs), aims away from him, and for a ball wide of the rug uses the swing that reaches further that way (forehand right, backhand left);
- it doesn't read his turn (the strong bot does).

`PINGPONG_AUTOPILOT=4 -DPINGPONG_BOT_NOCHARGE` is the same person never pressing a button.

Every bot run now also logs `PPFLIGHT <serve|normal|attack|kill|lob> n <count> avg <frames> min <frames>`: the time to react, as in the table above.

## Bot numbers

60 matches per bot (first to 5, win by 2), final tuning:

| Bot | vs Ma Long, 0040 | vs Ma Long, now |
|---|---|---|
| **human-like** (4) | 0 of 40 (30-200) | **19 of 60, 32 % (206-271)** |
| **human-like, no buttons** | 0 of 40 (11-200) | **0 of 60 (25-300)** |
| strong (3), no buttons | 0 of 60 (23-300) | **1 of 60 (93-308)** |
| average (2), no buttons | 0 of 60 (14-300) | **0 of 60 (86-303)** |
| strong (3) | 24 of 60 (224-252) | 60 of 60 (300-22) |
| average (2) | 0 of 60 (61-301) | 18 of 60 (212-279) |
| weak (1) | 0 of 30 | 0 of 60 (49-301) |

The human-like bot wins about a third of the matches and 43 % of the points: it wins plenty of games, loses most matches. Its points come from making him lob and smashing the lob (73 of its 206 points) and from his errors. Standing there and only walking to the ball still loses everything, even with the strong bot's superhuman footwork: the kill goes where the automatic swing can't reach. The strong bot (6-frame reactions, reads his turn) now beats him every time; a real person is nowhere near it.

How it got there (human-like / human no buttons / strong no buttons, 40-60 matches): slower drive and smash alone (40 / 30), kill unchanged but 32 frames: **0 %** / 0 % / 0 % (the kill went off the end of the rug and the bot never got to charge); kill 32 frames, 32 px wide, 20 px deep: 15-20 % / 0 % / **100 %** (the strong bot's footwork reached every kill, so no-buttons beat him); kill 40 frames, 36 px: 2 % / 0 % / 0 % (every plain return a coin flip, and a person can't charge his smash in time, so lots of plain returns); kill 36 px at 15-35 %: 2-10 % / 0 % / 0-5 % (34 px at 30 %: 15 % / 0 % / 20 %); **kill only after his drive or serve, 40 frames, 36 px, 50 %: 22 %** / 0 % / 3 %; then smash 32 instead of 30: **32 %** / 0 % / 0-2 % (kept).

For a little easier: `MALONG_KILL_PERCENT` 35, or `attack_frames` 34 (Hard's). For harder: `MALONG_KILL_PERCENT` 65, or `MALONG_ERROR_PERCENT` 1.

## Hard is unchanged

`LEVELS` and every player-side constant are untouched; only `MALONG_*` and the test bot changed. The old bots draw no new random numbers, so their matches replay exactly: the strong, average and weak bots on Hard played the **same 30 matches, point for point**, before and after this change (strong 150-1, average 150-6, weak 4-150). The human-like bot on Hard: 60 of 60 (300-4); Hard's smash reaches you in 37 frames, its drive in 63.

## Testing

- Bots: `./build.sh dev -u "-DSB_TEST_GAME=1 -DPINGPONG_AUTOPILOT=4 -DPINGPONG_BOT_LEVEL=3 -DPINGPONG_BOT_MATCHES=60"`, harness `waitlog PPBOT done level 3000000`. Add `-DPINGPONG_BOT_NOCHARGE` for no buttons.
- `./build.sh all` builds; the dev tour still passes (15/15 steps ok, 0 stuck).
- Adam: play him yourself (dev scenario `malong`). Tuning numbers can change without a new decision file, as 0040 says, as long as the PR gives new numbers from the human-like bot.
