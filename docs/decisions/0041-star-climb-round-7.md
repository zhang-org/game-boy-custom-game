# 0041: Star Climb round 7: fairer clouds, a higher reindeer drop, three new zones, the family at the windows

Date: 2026-12-05 · Status: proposed (Adam's playtest of the 69 px bounce, PR #105) · Changes the level generator's numbers in [0027](0027-star-climb-camera-and-feel.md) from about 300 m up, and the reindeer's camera. The bounce, the camera while you bounce, the zoom and the two promises (0027, [0035](0035-star-climb-higher-bounce.md)) are unchanged.

(Decision 0035 was merged in Preview 5, so this is a new file. 0040 is taken by the Ma Long branch.)

## Why
Adam, after playing the 69 px bounce: "overall pretty good", but:
1. Once you reach the **clouds** it gets a little too hard: the platforms are too sparse. He likes the cloud puffs (one bounce, then they're gone), so they stay exactly as they are. Only the section gets easier.
2. The **reindeer** is cool, but when it lets you go you should be **higher on the screen**, so you have time to see the fall and catch a platform.
3. After the stars the climb should keep going, with **new areas**, each adding a small twist to the same bounce.
4. The **other family members** should be there as **decoration**. They must not get in the way, and it must be obvious they're not part of the game.

## 1. The clouds and above are fairer
The cloud puffs are unchanged. Every other change starts at about 300 m (`climb.cpp`, at the level generator):

| | Before | Now |
|---|---|---|
| Gaps between chain platforms | 28-40 px from 400 m | 26-36 px from about 330 m (`GAP_MIN_TOP`, `GAP_MAX_TOP`) |
| Moving trains and sleds | up to 55% (625 m) | up to 45% (495 m) |
| Gingerbread between | up to 45% (440 m) | up to 35% (320 m) |
| Gingerbread twins | up to 30% (650 m) | up to 20% (450 m) |
| Spare shelves (the safety net) | gone by 460 m | thin to 20% by 340 m and stay there |

`MAX_GAP` (40) is still the promise, and the dev ROM still checks every gap.

## 2. The reindeer drops you higher on the screen
- While the reindeer tows you, and while you coast up after it lets go, the camera rises at 0.8 x your speed. Your feet ride up to **`CAM_TOW` = 28 px above the middle** of the screen, and the camera then holds them there. Before, they stayed 10 px below the middle. At the top of the coast you see about **108 px below you (was 70)**, and you fall about 148 px before you're out (was 110).
- From your next landing, the camera catches up gently: at most 1.5 px/frame faster than you rise (`CAM_CATCH_UP`), so it never jumps.
- **Something to catch:** the shelves round where the coast tops out are easy, from 140 px below that point to 16 px above it (`CATCH_BELOW`, `CATCH_ABOVE`). They're all plain shelves (no movers, springs or twins), the gaps are at most 26 px (`CATCH_GAP`), and there's a spare shelf in every gap. The game works out where the coast tops out when the tow starts, using the Moon's gravity if you'll be on the Moon.
- The reindeer flying off no longer shows through the right-hand window. It's hidden once it's behind the panel.

## 3. New zones after the stars
Each zone has a banner, its own backdrop and its own platform look, all drawn by us in `make_climb.py`. The backdrops tile top to bottom like the others.

| Zone | From | Twist | Platforms |
|---|---|---|---|
| **Aurora: wind!** | 900 m | A gentle side wind, up to 0.35 px/frame (`WIND_SPEED`, a sixth of the top steering speed). It eases from one side to the other and back every 10 s (`WIND_CYCLE`). Streaks of snow drift with it. | Icy shelves with icicles; sleds |
| **The Moon: floaty!** | 1100 m | A floaty bounce: gravity x0.7 and bounce speed x0.837, so each bounce is **the same height** but about 20% longer. The game picks the gravity each time you leave a surface, so a jump never changes height halfway through. | Moon rocks; toy rockets that move |
| **North Star!** | 1300 m | The star platforms bob 3 px up and down every 2 s (`BOB_AMP`). | Gold stars that twinkle; rockets |

- **Promises:** the wind never makes a platform unreachable, because the wrap always offers a way round that the wind helps. The Moon keeps every bounce height, so the level and both promises hold. North Star chain gaps are at most `MAX_GAP` - 6 between the middles of the bobs, so they're never more than 40 px apart. A bobbing star is removed by the middle of its bob, so the one you bounced from is never taken early.
- The generator's difficulty is at its top from about 500 m, so the new zones are harder only through their twist.

## 4. The family at the windows (decoration only)
**The choice:** each side panel now has a **see-through window** at the bottom, with red curtains and a snowy sill (`climb_frame`). Family members look out of it. Each one is a 16x16 mini (`sb_characters_mini.h`, used as it is). It sits **behind** the panel layer, so the window frames them and the sill hides their legs. Their colours are dimmed by 20% through their palette's fade. Through the window you see the scenery of the zone you're in.

Why there and not in the playfield:
- In the playfield, anything that looks like a person can look like something to land on or dodge. The side panels are already where the HUD is. Nothing there is ever part of the climb.
- They never cover a platform. There's no collision and no effect on the game, and they use their own random numbers, so the level is the same with or without them.

**What they do:**
- At the start of every climb, one of the player's brothers or sisters is at the left window to see you off.
- During the climb, one person at a time pops up at a window, waves for 3 to 4 s and ducks down again. There are 3 to 7 s between visits at each window. **Every other visitor is the player's brother or sister** (the same pairs as Sled Dash's pushers, decision 0034: Cherry gets Charly, a Wang gets the other two). The others are anyone except the player.
- **At every ornament height**, both windows fill and the two people jump up and down with their arms up while "BRONZE!", "SILVER!" or "GOLD!" shows.
- **Budget:** at most 2 minis at once. 7 of the 16 sprite palettes are in use at a cheer (`EV climb family cheer sprite_palettes 7/16`).

## Bot heights (`CLIMB_AUTOPILOT`, 2 x 1 200 000 frames each, two start timings)
"Before" is main at 28a4d3d (Preview 5). "After" is this PR, with the reindeer camera and the new zones as well. The numbers are the share of climbs reaching each height.

| Bot | | Climbs | Median | 120 m | 150 m | 400 m | 550 m | **750 m** | 800 m | 900 m | 1100 m | 1300 m |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 weak | before | 1276 | 208 m | 69% | 61% | 28% | 15% | **4%** | 2% | 0% | 0% | 0% |
| | after | 1359 | 204 m | 69% | 61% | 26% | 11% | **3%** | 1% | 0% | 0% | 0% |
| 2 average | before | 587 | 664 m | 94% | 92% | 83% | 70% | **32%** | 22% | 10% | 1% | 0% |
| | after | 607 | 645 m | 94% | 92% | 78% | 62% | **35%** | 29% | 17% | 5% | 2% |
| 3 strong | before | 477 | 786 m | 99% | 99% | 95% | 91% | **59%** | 45% | 19% | 3% | 0% |
| | after | 466 | 821 m | 99% | 99% | 96% | 87% | **64%** | 56% | 35% | 13% | 4% |

- **Gold (750 m) is still a real challenge:** weak 3% (was 4%), average 35% (was 32%), strong 64% (was 59%). The higher you go, the more the change shows (900 m: average 17%, was 10%; strong 35%, was 19%). The **goals stay 120 / 400 / 750 m**.
- The average bot's shares from 400 to 550 m went down a little (400 m: 78%, was 83%), even though the level there has smaller gaps and more spares. Its falls in the clouds mostly have a **small** next gap (12-35 px): it misses through aim and lag, not because platforms are too far apart. As 0035 says, it always aims for the highest platform it can reach, and more platforms give it more far-off targets to change its mind about. A person who just aims for the next shelf up gains from the denser level. The weak and strong bots are about the same or better there.
- The new zones are reached by about 5-13% of the strong bot's climbs (1100 m: 13%) and 2-5% of the average bot's.

## Testing
- `-DCLIMB_TEST_START=<metres>` starts in any zone (880, 1080 and 1280 show the three new banners). In the dev ROM, R calls the reindeer.
- The dev log adds `EV climb family <name> waves|cheers left|right`, `EV climb family cheer sprite_palettes <n>/16`, and the shots `climb_family` (the first wave of a climb) and `climb_family_cheer`.

## How to play
The pages are unchanged and still true: the controls are still just Left/Right, and the new platforms behave like shelves and movers. The new twists are explained by their zone banners ("Aurora: wind!", "The Moon: floaty!"). The goals are unchanged, so the ornament card is unchanged. Adam reviews the how-to pages later.

## Changing it
Add a new decision file. The numbers are at the top of `climb.cpp` (`GAP_*_TOP`, `*_pct()`, `CAM_TOW`, `CATCH_*`, `REINDEER_*`, `ZONE_START`, `WIND_*`, `MOON_*`, `BOB_AMP`, `WATCH_*`). 0027's two promises still hold for any change.

## Follow-up: cookies, more reindeer, bigger wind (Adam's playtest of this PR)
Cloud difficulty is unchanged. Adam decides about it after his next playtest.

**1. Cookies look like cookies now.** The breaking gingerbread used to be a thin bar in the same browns as the wooden shelves, so at a glance it looked like a shelf. Now it's a **thick, dark, round-cornered cookie**. It has a scalloped underside, a white icing squiggle, red and green gumdrops, a crack already showing down the middle, and crumbs falling under it. When it breaks, the crack opens, more crumbs fall, and the two halves tip away (`gingerbread()` in `make_climb.py`). The shelves are still thin, light planks on brackets. The hitbox is the same: surface row 4, 24 px wide. The cookie looks the same in every zone, and none of the zones' own shelves look like it: light wood (workshop), snowy wood (rooftops, clouds, stars), ice (Aurora), grey moon rock (Moon), gold stars (North Star). The palette is unchanged.

**2. More reindeer, in more places.** The tow itself is exactly the same (`BOOST_FRAMES` x `BOOST_SPEED`).

| | Before | Now |
|---|---|---|
| The first one | from 250 m | from 120 m (`REINDEER_FIRST`) |
| Gap after one | always at least 250 m | a new random 150-230 m each time (`REINDEER_SPACE_MIN/MAX`) |
| Chance on each plain chain shelf after that | 4% | 6% (`REINDEER_PCT`) |
| Where | right over the shelf, 17 px up | up to 36 px to either side of the shelf (`REINDEER_DX`), kept clear of the side panels, and 17-40 px up (`REINDEER_DY_MIN/MAX`) |

- **Always reachable:** you touch it when your feet come within 28 px below its middle. So even the highest one (40 px up) needs only 12 px of a 69 px bounce from its shelf (`static_assert`). Sideways it's at most 36 px off, and there's a whole bounce to steer. It never comes inside the easy shelves where the last reindeer drops you, and never over a spring or a mover.
- **The bots now go for a reindeer** they can reach on the current bounce, as a person would (`autopilot()`). The log line ends `reindeer <n>`. The dev log adds `EV climb reindeer spawn <m> m dx <px> dy <px>` and the shot `climb_reindeer_seen`, taken when one first comes on screen.

**3. The Aurora's wind shows.** The streaks were 8x8 dots of five flakes. Now there are six 32x8 gusts, each made of two long dashed lines that brighten towards a flake at the front, so you can see which way the wind blows. They're still hidden while the wind turns round. That hiding used to be undone by `render()` every frame, which is fixed. The wind itself is unchanged.

**Bot heights** (same method as above: 2 x 1 200 000 frames per bot). "Seeking" is the bot that now goes for reindeer. "Old bot" is the bot from the table above, which only catches a reindeer by luck. Its "before" row is the "after" row of that table.

| Bot | | Reindeer per climb | 400 m | 550 m | **750 m** | 900 m |
|---|---|---|---|---|---|---|
| 1 weak, seeking | before / now | 0.27 / 0.74 | 29% / 34% | 15% / 19% | **4% / 6%** | 1% / 2% |
| 2 average, seeking | before / now | 0.93 / 1.89 | 78% / 80% | 68% / 67% | **40% / 42%** | 17% / 24% |
| 3 strong, seeking | before / now | 1.40 / 2.48 | 97% / 96% | 90% / 90% | **69% / 71%** | 41% / 42% |
| 1 weak, old bot | before / now | (not logged) / 0.45 | 26% / 32% | 11% / 15% | **3% / 5%** | 0% / 1% |
| 2 average, old bot | before / now | (not logged) / 1.06 | 78% / 78% | 62% / 65% | **35% / 38%** | 17% / 20% |
| 3 strong, old bot | before / now | (not logged) / 1.31 | 96% / 96% | 87% / 88% | **64% / 64%** | 35% / 31% |

- A climber who goes for them now meets about **twice as many reindeer**. Gold stays a real challenge: the average bot reaches 750 m in **42% of climbs (was 40%)**, and the old bot in 38% (was 35%). That's well under the 45% where we'd tone it down. The weak bot gains most lower down (400 m: 34%, was 29%), because the first reindeer now comes from 120 m. The goals stay 120 / 400 / 750 m.
- (About 600 climbs per row for the average bot, so a difference of 2 or 3 points is about the size of the noise.)

**How to play:** the Platforms page shows the cookie with the game's own sprite, so it shows the new cookie automatically. The words ("Cookie breaks", "A reindeer gives you a free ride up!") are still true.
