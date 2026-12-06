# 0062: Star Climb round 9: 200 m places, ornaments at 200 / 400 / 600 m, no wind, each place its own platforms

Date: 2026-12-06 · Status: proposed (Adam's v0.6 playtest) · **Replaces:** the zone heights and the Aurora's wind in [0041](0041-star-climb-round-7.md) (section 3 and the follow-up's "bigger wind"), the goals 120 / 400 / 750 m (0021, 0027, 0041), the cookie rates of 0041's follow-up, and the reindeer's place ("hovers up to 36 px to the side and 40 px above a shelf", 0041's follow-up). The bounce, the camera, the gaps, the movers' speed (0056) and the tow are unchanged.

Adam, after playing v0.6:
1. Take the wind out completely.
2. Every level is 200 m long, with the ornaments at 200, 400 and 600 m.
3. Each level's platforms get their own graphics that match the level.
4. Keep the breakable platforms (cookies), but make them a bit rarer, most of all in the clouds.
5. Reindeer must sit on top of platforms, so they're easy to get.

## The rules
- **Places (levels):** every place is **200 m** tall (`ZONE_HEIGHT` in `gba/src/games/climb.cpp`): Workshop 0, Rooftops 200, Clouds 400, Stars 600, Aurora 800, Moon 1000, North Star 1200 m (they started at 0 / 120 / 350 / 700 / 900 / 1100 / 1300).
- **Ornaments** (`GOALS` in `gba/src/sb_progress.cpp`): Bronze **200 m** (the top of the workshop), Silver **400 m** (the top of the rooftops), Gold **600 m** (the top of the clouds). The ornament card and next-goal text read from that table.
- **No wind.** The Aurora is just a place to see now: its banner says "Aurora!" (was "Aurora: wind!"). The wind code, its streaks of snow and the `climb_wind` sprite are gone.
- **Each place's platforms** (`ZONE_SHELF` / `ZONE_MOVER`):

  | Place | Shelf (stays put) | Mover |
  |---|---|---|
  | Workshop | toy shelf | toy train |
  | Rooftops | snowy red roof ledge with a gutter and icicles (new) | flying sled |
  | Clouds | rainbow between two cloudlets (new) | paper plane (new) |
  | Stars | night-blue plank with gold stars (new) | flying sled |
  | Aurora | icy shelf | flying sled |
  | Moon | moon rock | toy rocket |
  | North Star | gold star (bobs) | toy rocket |

  The **cookie** (breaks) and the **cloud puff** (once only) look the same everywhere, so you always know them. The rainbow is bright and striped so it never looks like a puff.
- **Cookies are rarer:** 10 % of chain steps at 80 m rising to 25 % from 320 m (was 15 % to 35 %); cookie twins 6 % to 14 % (was 10 % to 20 %). In the **clouds** only 12 % cookies and 5 % twins.
- **Reindeer stand on a shelf:** it stands in the middle of a plain shelf, hooves on the surface (new standing frames, with a nod now and then). Landing anywhere on the middle of that shelf touches it (`REINDEER_TOUCH_X` = 15 px either side). On a bobbing North Star it bobs with the star. How often they come and the tow are unchanged.

## Bot check
CLIMB_AUTOPILOT bots (`SB_TEST_GAME=3`), 8 climbs each, heights in metres:

| Bot | Heights | 200 / 400 / 600 m reached |
|---|---|---|
| Weak | 52, 310, 82, 656, 334, 113, 578, 22 | 5 / 3 / 2 of 8 |
| Average | 1882, 936, 1205, 220, 731, 1740, 480, 1395 | 8 / 7 / 6 of 8 |
| Strong | 1225 to 3286 | 8 / 8 / 8 of 8 (all past 1200 m) |

Every place can be climbed (bots pass 1200 m and reach the North Star). Bronze 200 / Silver 400 / Gold 600 are what Adam asked for. Gold is clearly easier than the old 750 m (the old comment in sb_progress.cpp had average bots at 27% for 750 m; now 6 of 8 reach 600 m).

## How-to and text
- How-to page 3 (Pause) now says "A new place every 200 m!" (was "The higher you climb, the harder it gets."). Pages 1 and 2 are unchanged and still true (the cookie still breaks, the cloud is still once only, a reindeer still gives a free ride).
- The ornament card and the map's next-goal text come from the goal table, so they now say "Reach 200 m" / "Reach 400 m" / "Reach 600 m".
- No dialogue in the town mentions the wind or the old heights.
