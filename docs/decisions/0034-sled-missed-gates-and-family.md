# 0034: Sled Dash: a missed gate costs a heart in the levels, and the family pushes you off and cheers at the finish

Date: 2026-12-05 · Status: accepted (Adam, Preview 4 playtest) · Adds to [0023](0023-sled-hearts-levels.md) and [0030](0030-sled-level-scoring-removed.md); everything else in them still applies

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
- When the countdown starts, the player's **sibling** stands right behind the sled with their hands on it. At "GO!" they run with the sled for half a second (`PUSH_FRAMES`). The sled starts from a standstill and is pushed up to 1.5 px/frame (before, it started at half the top speed). Then they let go and stay put, waving, and the hill carries them off the top of the screen. It adds no time: you can steer from "GO!" as before.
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
- **Hearts** labels: `+ Dodge / Crash lose a @ / Miss gate lose a @`. The demo now dodges a bush, rides past a gate ("Missed!", a heart), hits a boulder ("Crash!", another) and reaches the finish with one heart left.
- **Endless** tip: "No finish line: faster and faster! Missing a gate costs no @."
- The ornament goals ("Reach the finish on Easy" ..., `GOALS` in `sb_progress.cpp`) are still true and are unchanged.

## Test switches
- `SLED_TEST_MISS=0..3`: skips the pages and menu and starts that level (3 = Endless) with three gates far off to the side of the sled's way down. A level loses a heart at each one (`SHOT sled_missed`), and the third is the wipeout. Endless loses none.
- `SLED_TEST_PLAYER=<id>` (an `sb::chr` id): ride as that character, to see who pushes and who cheers.
- In every run the dev ROM logs `EV sled push <names>` and `SHOT sled_push`. At a level's finish it logs `EV sled finish crowd 9` and `SHOT sled_cheer`. A miss that costs a heart logs `EV sled gate missed heart ...`.

## Changing it
The numbers are at the top of `sled.cpp` (`MISSED_GATE_COSTS_HEART`, `SLALOM_SWING_PCT`, `JUMP_GATE_SHIFT`, `PUSH_*`, `CROWD_*`, `FINISH_STOP`, `CHEER_*`, `BANKS_END_BEFORE`). Change the how-to pages along with the miss rule. Anything new on screen during the cheer needs a palette: the crowd leaves only one free.
