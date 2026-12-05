# 0025: Show Jumping, simpler: tap for small fences, hold for tall ones, count the poles knocked

Date: 2026-12-05 · Status: accepted (Adam, stage 4 plan) · Replaces the rules, fences, Cross-country and record-text parts of [0020](0020-show-jumping-auto-run.md) (the auto-run gallop, the jump physics and the retired slots stay as 0020 says) and the Show Jumping how-to rows of [0018](0018-howto-wording-king-bait-stand-ins.md)

## Why
Adam, after playing Preview 3: *"We don't know what these stumble terms are, what 5A 5B means. It should just be: there are fences, you jump over them, and you have to jump higher over the higher ones."*

## The rules
- **The horse gallops on its own** (unchanged from 0020). The jump is the same: A takes off, and holding A (up to 16 frames) makes the jump higher and longer.
- **Two kinds of fence.** Small fences (15 px, red or blue poles): **tap A**. Tall fences (25 px, blue or red poles) and the brick wall (29 px, the tallest): **hold A**. Same striped poles on white wing standards as before.
- **A jump that's too small knocks a pole down** (so does a takeoff that's too early or too late). The pole falls, a puff of snow, "Pole down!", and the horse ducks its head for a moment. It doesn't slow down.
- **A jump that's too big is fine.** No stumble, no heavy landing, no penalty of any kind.
- **Gone from what the player sees:** fence numbers and number boards, doubles and trebles ("5a 5b"), related lines, the water jump, the liverpool, oxers, the triple bar, planks, refusals, time faults, faults, "clear round", "knockdown", "stumble". The words on screen are plain: small fence, tall fence, knocked, pole down.
- **HUD:** "Knocked: N" at the top left (white, red once something is down). Easy keeps its two helpers: the yellow line "Small fence: tap A" / "Tall fence: hold A" and the takeoff pin.

## The levels (`horse_arena.cpp`: `EASY_COURSE` ...)
They differ by speed and by how many tall fences there are. The gap between fences always leaves room to land from a full hold and react (at least ~40 frames).

| Level | Fences | Tall (walls) | Gallop | Gap (middle to middle) |
|---|---|---|---|---|
| Easy | 8 | 2 (0) | 2.3 px a frame | 300 px |
| Medium | 10 | 4 (2) | 2.5 | 270-280 |
| Hard | 12 | 8 (4) | 2.7 | 250-260 |

## Ornaments
Finish a level with N or fewer poles knocked: Bronze on Easy, Silver on Medium, Gold on Hard. `award_ornament()` gets the number of poles knocked; the goal row is `AT_MOST`. The numbers are the integrator's (`GOALS` in `sb_progress.cpp`); this team's proposal, from the bots below: **Easy 2, Medium 1, Hard 0** ("Easy, up to 2 knocked", "Medium, up to 1 knocked", "Hard, nothing knocked").

## Cross-country (Endless)
- The same mechanic over country fences: the **log** is small (tap A), the **post and rails** and the **stone wall** are tall (hold A). The open ditch, the water and the bank are gone (they asked for a long jump, not a high one).
- **Knock 3 and you're out** (the three horseshoes at the top go grey). No other way to lose.
- Every 8 fences is a stage: the gallop goes from 2.3 to 2.9 px a frame, the fences come closer, more of them are tall (stage 1: 25 % tall, no walls; stage 7: 65 % tall), and from stage 4 two sometimes come one stride apart (120-140 px edge to edge).
- Score: 1 per fence jumped without a knock, times the bonus for jumps in a row (x2 from 5 in a row ... x5 from 20). The best score stays in slot 27 (`HORSE_ENDLESS`).
- **One name everywhere: "Cross-country"**: the mode menu, the how-to card, the High scores "Other modes" page and the details page (`horse_mode_record()` returns the mode menu's name, so the card finds the record by name).

## Records (slots 18-20, `HORSE_FIRST` + level)
- Fewest poles knocked, stored as `3000000 - knocked * 10000`, shown as "0 knocked", "3 knocked". The High scores line reads "Easy 2 knocked  Ella".
- Older records were in faults (stage 3: `2000000 - faults * 10000`; the speed version below 1000000). They are always lower, so the first new round on a level replaces them; until then they show as poles knocked (faults / 4, rounded up). The save version stays `SNOWBRY7`.

## High scores: the holder's name
- The widest realistic line is now "Easy 12 knocked  Alyssa" (143 px), which fits next to "Show Jumping" (stage 3's "Easy Clear round  Alyssa", 150 px, dropped the name). `SB_TEST_LONG_RECORDS` writes 12 knocked.
- On the "Other modes" page, "Show Jumping Cross-country" is too wide to leave room for a score and its holder. When a mode's full name doesn't fit next to its record, the row shows the mode's name alone ("Cross-country  123  Ella"), so the holder's name still shows (`world_map.cpp`, `show_high_scores()`).

## How to play (`horse_howto.cpp`, decision 0018's style)
| Page | Rows | Tip | Acted out |
|---|---|---|---|
| Jump | `Tap A  small fence` / `Hold A  tall fence` | "Jump higher over the tall fences!" | a tap over a small fence, a long hold over a tall one |
| Knocked | `Too small  pole down` / `Too big  fine!` | "Knock as few poles as you can." | a tap at a tall fence knocks it ("Too small!", 1); a long hold over a small one is "Too big: fine!" |
| Pause | `Start  Pause` / `How to play` | "Easy: a pin shows where to jump." | the pin, a jump, then Start |
| Cross-country: Jump | `Tap A  log` / `Hold A  tall fence` | "Rails and walls are tall fences." | a log, then a post and rails |
| Cross-country: Knocks | `3  knocked: out` / `Start  Pause` | "Jumps in a row score more." | a late tap rolls the log, the horseshoes go grey |

## Art (`tools/art/make_horse.py`)
- `horse_fences`: 5 elements (small red, small blue, tall blue, tall red, wall), 3 frames each (standing, a pole falling, down), in the order of `horse_arena.cpp`'s `kind` enum.
- `horse_xc`: the log and the knocked log only. `horse_water`, `horse_ditch` and `horse_xc_ditch` are deleted (and the bank pieces), with the code that drew them.

## Testing
`USERFLAGS="-DSB_TEST_GAME=5 -DHORSE_AUTOPILOT=<1|2|3> -DHORSE_AUTOPILOT_LOOP"` rides round after round, Easy, Medium, Hard (strong / average / weak: takeoff off by up to 2 / 4 / 6 frames, hold off by up to 2 / 4 / 5, misreading 0 / 10 / 30 % of the fences; the weak one also lets go 3 frames early). The log line is `Show jumping round: <level> knocked <n> of <fences> ...`; the dev ROM logs `EV horse knock|pass <n>-<small|tall|wall> ...`. `-DHORSE_AUTOPILOT_HOLD=<frames>` holds A that long at every fence.

Bot table (dev ROM harness, 600 000 frames each, 138 rounds per level). Share of rounds with at most that many poles knocked:

| Bot | Easy 0 | Easy <= 1 | Easy <= 2 | Medium 0 | Medium <= 1 | Medium <= 2 | Hard 0 | Hard <= 1 | Hard <= 2 | Avg knocked E / M / H |
|---|---|---|---|---|---|---|---|---|---|---|
| strong | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 0 / 0 / 0 |
| average | 94 % | 100 % | 100 % | 86 % | 98 % | 100 % | 75 % | 96 % | 100 % | 0.06 / 0.16 / 0.29 |
| weak | 52 % | 84 % | 98 % | 9 % | 37 % | 70 % | 6 % | 27 % | 55 % | 0.66 / 1.94 / 2.36 |
| always hold A (20), average timing | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 100 % | 0 / 0 / 0 |
| always hold A (20), weak timing | 100 % | 100 % | 100 % | 88 % | 99 % | 100 % | 84 % | 99 % | 100 % | 0 / 0.13 / 0.17 |
| always tap (3), strong timing | 0 % | 0 % | 100 % | 0 % | 0 % | 0 % | 0 % | 0 % | 0 % | 2 / 4 / 8 (every tall fence) |

What this means:
- **Holding A at every fence works**, because a jump that's too big is fine (Adam's rule). Tapping is only a choice on small fences; a tap at a tall fence always knocks it. So the skill is timing the takeoff and not letting go early on the tall ones. The weak bot's knocks come from reading a tall fence as small (30 %) and letting go too soon.
- The levels separate through the walls: a full hold clears a 25 px fence with an 18-frame timing window but the 29 px wall with only ~11 frames (at 2.4 px a frame), and Hard has four walls.

Cross-country (Endless), 300 000 frames each: strong average score 490 (median 442, best 1075, reaches stage 7), average 166 (median 154, stage 6), weak 23 (median 16, stage 2-3, about 34 seconds a ride).

## Changing it
Add a new decision file. New fence looks: add an element to `FENCE_ELEMENTS` (make_horse.py) and to `kind` and `TYPES` in `horse_arena.cpp`, in the same order.
