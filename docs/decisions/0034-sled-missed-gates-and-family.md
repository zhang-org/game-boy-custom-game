# 0034: Sled Dash: a missed gate costs a heart in the levels, the family pushes you off, waves from the sides and cheers at the finish, and Endless gates go up in value

Date: 2026-12-05 · Status: accepted (Adam, Preview 4 playtest; second round from Adam's PR review the same day) · Adds to [0023](0023-sled-hearts-levels.md) and [0030](0030-sled-level-scoring-removed.md), and replaces 0023's Endless gate points; everything else in them still applies

## Why
Adam, after playing Preview 4: in Easy / Medium / Hard "the poles don't do anything at all": they should cost a heart if you miss them, in the levels only, not in Endless, where gates work differently (points). And: "the person you're related to will push your sled down to get you started, and then everyone will also be at the bottom to cheer you for making it". Cherry has no siblings, so Charly pushes her. The Wangs are three, so both of the other siblings push.

## Missed gates (Easy, Medium, Hard)
- Riding **past** a gate instead of between its poles costs a **heart**: a red "Missed!" pops up under the sled, the miss sound plays and the lost heart blinks in the HUD for a moment (`HEART_BLINK_FRAMES`). Unlike a crash, you keep your speed. The golden gate counts like any other gate.
- **No heart while you're still blinking from a crash**: the crash throws you sideways and you can't steer back in time, so you don't lose two hearts for one mistake.
- Losing the last heart to a miss is a wipeout, with the same scene as a crash (0030).
- **Endless doesn't change:** a missed gate costs nothing and just scores no points. "Missed the gold!" still shows for the golden gate.
- `MISSED_GATE_COSTS_HEART` at the top of `sled.cpp` turns it off.
- The results box is unchanged. "made it, @@ left" counts every heart lost, to crashes and misses alike. The dev log's `EV sled ... over` line now says `crashes <n> miss_hearts <n>`.

### Fair gates (levels only, Endless unchanged)
A miss now costs something, so a level's gates must always be reachable at its top speed:
- **Wider at the high tiers:** the gate half width is `30 - tier / 2` (30 down to 27) instead of `30 - tier` (down to 24). Open-section and run-in gates stay 4 px wider than that, as before.
- **Slalom:** the next gate is never further across than **45 %** of the way down to it (`SLALOM_SWING_PCT`). The first gate of a slalom is at least 3x its sideways distance down the hill (Endless: 2x).
- **After a jump:** you land just before the gate, so it's at most **12 px** off the ramp's line (`JUMP_GATE_SHIFT`; Endless: 24).
- **Chute:** the gate inside it is 2 px wider (`wall - 6`).

### Bot numbers
`SLED_BOT_LOOP`, 30 runs per cell. A miss costs a heart, so in the levels every bot now aims for the gates (gate weight `skill + 1`; Endless keeps 0 / 1 / 3).

| Bot | Easy cleared | Medium cleared | Hard cleared |
|---|---|---|---|
| weak | 100 % (was 100 %) | 47 % (53 %) | 0 % (7 %) |
| average | 100 % (100 %) | 100 % (100 %) | 73 % (60 %) |
| strong | 100 % (100 %) | 100 % (97 %) | 97 % (83 %) |

Easy is still cleared by everyone, and no bot lost a heart to a missed gate on Easy. The weak bot (14 frames late, 80 px look-ahead) loses about half a heart per Medium run to misses. Endless is unchanged: the average bot's median score is 2818 (0023: 2750), with no hearts lost to gates. Before the fairness changes, with the old gates, the average bot cleared Hard only 43 % of the time, mostly because it lost hearts to slalom gates that were too far across.

## The family
### The push (every run, Endless too)
- When the countdown starts, the player's **sibling** stands at the sled's back corner with their hands on it: beside it and a little up the hill (`PUSH_SPREAD` 17 px to the side, `PUSH_BEHIND` 6 px up), so you see all of them, not just a head. One pusher stands on the left; two (the Wangs) stand one on each side. At "GO!" they run with the sled for half a second (`PUSH_FRAMES`). The sled starts from a standstill and is pushed up to 1.5 px/frame (before, it started at half the top speed). Then they let go and stay put, waving, and the hill carries them off the top of the screen. It adds no time: you can steer from "GO!" as before.
- Who pushes (`family_pushers()`):

  | Player | Pushed by |
  |---|---|
  | Adam | Charly |
  | Charly | Adam |
  | Billy | Lillian |
  | Lillian | Billy |
  | Cheng | Bo |
  | Bo | Cheng |
  | Cherry | Charly (she has no siblings) |
  | Ella | Aiden and Alyssa |
  | Aiden | Ella and Alyssa |
  | Alyssa | Ella and Aiden |

  Billy and Lillian are siblings by household: they share the Chen house (decision [0011](0011-family-house-signs.md)). The same goes for Cheng and Bo (the Peng house).
- If the how-to pages open during the countdown or the push, the pushers give up their sprites while the pages are open and come back after.

### The finish crowd (Easy, Medium, Hard)
- After the finish line, the sled glides to a stop `FINISH_STOP` (84 px) past it, at any speed. The other **9** family members run in from both sides of the screen and stand in a shallow V below the sled, then jump up and down with their arms in the air, each in their own time. It's about 3 s in all (`CHEER_FRAMES`). From 80 frames on, **A** skips to the results box. The pause menu waits until the results, as it does for the wipeout scene.
- **Palettes:** 9 people plus the rider are 10 of the 16 sprite palettes, so the crowd waits until the hill's other palettes are gone. A level's bank trees now end 110 px above the finish line (`BANKS_END_BEFORE`). The last obstacles were already 200 px above it. No new tracks are drawn after the line, and the crowd comes once the last track and the banner have scrolled off the top, about 25 frames after the line. Then the tracks, puffs and hearts give up their sprites (a new run makes them again). Peak with the crowd: **15/16** palettes and 53 sprites. The crowd is gone before the results box and the ornament banner.

## How to play (text in sync)
- **Steer** tip: "Miss a gate and you lose a @. Every 10th gate is gold."
- **Hearts** labels: `+ Dodge / Crash -1 @ / Miss gate -1 @` (shortened in round 2: "lose a @" touched the panel's border). The demo now dodges a bush, rides past a gate ("Missed!", a heart), hits a boulder ("Crash!", another) and reaches the finish with one heart left.
- **Endless**: see round 2 below.
- The ornament goals ("Reach the finish on Easy" ..., `GOALS` in `sb_progress.cpp`) are still true and are unchanged.

## Test switches
- `SLED_TEST_MISS=0..3`: skips the pages and menu and starts that level (3 = Endless) with three gates far off to the side of the sled's way down. A level loses a heart at each one (`SHOT sled_missed`), and the third is the wipeout. Endless loses none.
- `SLED_TEST_PLAYER=<id>` (an `sb::chr` id): ride as that character, to see who pushes and who cheers.
- In every run the dev ROM logs `EV sled push <names>` and `SHOT sled_push`. At a level's finish it logs `EV sled finish crowd 9` and `SHOT sled_cheer`. A miss that costs a heart logs `EV sled gate missed heart ...`.

## Changing it
The numbers are at the top of `sled.cpp` (`MISSED_GATE_COSTS_HEART`, `SLALOM_SWING_PCT`, `JUMP_GATE_SHIFT`, `PUSH_*`, `CROWD_*`, `FINISH_STOP`, `CHEER_*`, `BANKS_END_BEFORE`). Change the how-to pages along with the miss rule. Anything new on screen during the cheer needs a palette: the crowd leaves only one free.

## Round 2 (Adam's PR review)

### Endless: gates go up in value
Adam: "normal gates start at +10. Each golden gate you pass raises the value of all following gates by 10."
- A gate you ride through is worth **+10** to start (`GATE_POINTS_START`). Every **golden gate you ride through** (every 10th gate) makes every gate after it worth **10 more** (`GATE_POINTS_RAISE`): +20 after the first gold, +30 after the second, and so on. There's no cap.
- **The golden gate itself scores the new value**: the first one gives +20, the second +30. A yellow "**Gates now +20!**" shows a little longer than the usual popup. The old flat +100 for a golden gate is gone; the raise is what makes it worth riding for.
- **Missing a golden gate raises nothing.** You have to ride through it, and the next gold is 10 gates later. "Missed the gold!" still shows. Missed gates still cost no heart in Endless.
- Tricks stay **+50** (`JUMP_POINTS`), and you still get a point per metre.
- You see the current value in every gate's "+20" popup and in the "Gates now ..." banner.
- **Results:** the Endless box's gold line now says what gates were worth at the end, e.g. "2 gold gates: gates +30". The record is still Endless's best score in the same slot. Old scores came from +20 gates and +100 golds, and the totals come out about the same (strong bot, one Endless ride: 51 gates, 5 golds, 8 jumps = 2020 bonus; the old points would have given 1820).
- **How to play, Endless page:** `Gate +10 / Gold gates +10 / Jump +50` (round 3: was "Gold gate gates +10"), tip "Faster and faster! Each gold gate makes every gate worth 10 more. Misses cost no @." The demo shows "+10", "+10", "Gates +20!" at the golden gate, then "+20".
- `gate_value()` in `sled.cpp`, and the dev log says `EV sled gates now <value>`. The first raise also logs `SHOT sled_gates_now`.

### Family on the sides
Adam: the sides of the course are blocked off, so add openings where other family members come through or sled or walk alongside, mostly the player's siblings. It's just for show.
- Now and then the bank trees on **one side** stop for `OPEN_LEN` (360 px, a bit more than a screen), which makes an **opening**. The first one is at least 600 px down the hill. After that, each one is 650 to 1000 px after the end of the last (`OPEN_GAP_*`). That's **3 on Easy, about 4 on Medium and 5 on Hard**, and about one every 1100 px in **Endless**. In a level, no opening starts within 600 px of the finish (`OPEN_END_BEFORE`), so they never get in the way of the finish crowd. The openings use their own random numbers, so the trees are otherwise the same as before.
- Someone in the family comes through each opening. The two kinds mix:
  - **Walker:** walks in from off screen to the edge of the run (x 114, out at the bank), waves both arms as you go by, and walks off once you're past. They set off in time to arrive about 90 px before you reach them, at any speed: when you're slow you see them walk in.
  - **Sledder:** sleds in from the side as the opening reaches you, rides along beside you a little faster than your top speed, waving now and then, and turns off before the trees start again.
- **Who:** every other one is the player's **brother or sister**, the same people as the pushers (`family_pushers()`). Cherry has no siblings, so she gets Charly, and a Wang gets the other two in turn. The ones in between are **anyone else**, picked at random, never the same person twice in a row (`side_family_pick()`).
- **Never in the way:** there's no collision and no effect on the run. They stay out at the bank (the sled reaches x 84, the bank trees stand at 100 to 138), never among the obstacles. There's one at a time, with 1 to 2 sprites (the person, plus a sled from the player's sled palette) and **1 extra palette**.
- They give their sprites up for the how-to pages and come back after. In a wipeout they stand still and turn grey with the hill. They're gone before the finish crowd.
- `SIDE_FAMILY` at the top of `sled.cpp` turns it off. The dev log says `EV sled side <name> walks|sleds at <d> left|right`, then `SHOT sled_side_walk` / `sled_side_sled`.

### Note for Adam: who counts as siblings
The code has no sibling table. Billy and Lillian count as siblings because they share the Chen house, and Cheng and Bo because they share the Peng house (decision 0011). If that's wrong, change `family_pushers()`: it decides both who pushes and who comes to the sides most.

## Round 3 (Adam's second review)

### The hearts at the finish
Adam: "The hearts left didn't seem to be right for when you finished" (Easy, Medium, Hard).
- **The bug:** the HUD hearts stop updating once you cross the finish line (`end_run()` draws them one last time). A heart lost just above the line (a missed gate or a crash, about the last 40 frames: the generator's last gate is only 160 px above the line) was still blinking then, and if the blink was on its "shown" half the HUD **froze showing one heart too many** for the whole celebration, until the crowd came. The results box ("made it, @@ left") was right, so the two disagreed. A crash just above the line had a second symptom: the sled and rider froze on the hidden half of the crash blink and **disappeared** for the celebration.
- **The fix:** `end_run()` stops both blinks (`_heart_blink = 0`, `_crash = 0`) before that last HUD update. The count itself (`crash_count()`: crashes plus a level's missed-gate hearts) was always right and is unchanged; a miss while you're still blinking from a crash still costs nothing.
- **Checked:** with `SLED_TEST_FINISH_LOSE` (below), on Easy, Medium and Hard: 0 lost; 1 lost (a miss, a crash, each right above the line); 2 lost (crash + miss, miss + crash, miss + miss, crash + crash, at several distances). The HUD at the line, the HUD during the coast and the results box all agree every time. Weak bot, 20 rides per level: every finish agrees too. The dev ROM now checks it: `CHECK FAIL sled finish_hearts` / `sled cheer_hearts` if the HUD ever disagrees with the hearts left, and `EV sled results hearts <n> lost <n>` in the results.

### Test switch
- `SLED_TEST_FINISH_LOSE=<digits>` (with `SLED_TEST_FINISH`): one thing per digit on the run-in to the finish, 80 px apart from 140 px below the start (the line is 480 px below it): `1` a boulder straight ahead (a crash), `2` a gate far to the side (a miss), anything else nothing. `99992` = a miss 20 px above the line, `99912` = a crash then a miss right above it. Logs `EV sled finish line hud hearts <shown> left <real>`.

### Review nits
- The `OPEN_GAP_MAX` comment now says 3 / about 4 / 5 openings a ride (Easy / Medium / Hard), as above.
- The Endless how-to row is `Gold  gates +10` (it was `Gold gate  gates +10`, which nearly touched the panel's edge).
