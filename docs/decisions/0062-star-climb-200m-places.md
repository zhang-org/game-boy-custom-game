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

## v0.6.1 fixes (Adam's playtest of the combined round 9 build)
Adam: "there should be no more cloud blocks at all please. And for the cookies and the blocks where you pass straight through them, make those into a jump once then it breaks, and make sure it's obvious that that happens."

- **No cloud puffs at all.** The once-only cloud puff (`PUFF`, `puff_pct()`: 15 % to 30 % of chain steps from 120 m) is gone from the game, the generator, the how-to page and the art (frames 5-6 of `climb_platforms` are now cookie frames). This also settles round 9's open question about puffs starting at 120 m. The rainbow (the clouds' shelf) stays: it never vanishes.
- **Cookies: one jump, then they break.** The pass-through blocks were the cookies (gingerbread) and the cookie "twins" level with a chain platform: before, landing on one broke it with no bounce and you fell through. Now you land and bounce off it normally, and it breaks as you leave. It cracks apart (3 frames), bursts with crumbs spraying out (6 frames), falls in two halves, then ends as a shower of crumbs (gone after 44 frames). The new `sfx_crumble` (a snap and a crunchy crumble, `gba/tools/music/sfx_climb.py`) plays with the bounce.
- **Obvious before you land:** a whole cookie has a bold zig-zag crack down the middle with side branches, a light broken edge and chips out of the top and bottom, and crumbs dropping under it. Every whole cookie also shivers 1 px side to side for 8 frames in every 64, each at its own time.
- **How often:** unchanged: cookies 10 % to 25 % (12 % in the clouds), twins 6 % to 14 % (5 % in the clouds). A cookie is still never part of the chain (it's gone once used), so the MAX_GAP promise is the same. The puffs' share now goes to the spare-shelf roll, and the cookies help you instead of tripping you, so overall the climb is about as hard as before (bots below).
- **How-to page 2 (Platforms):** "Box: big jump", "Cookie: 1 jump, breaks" (was also "Cloud: once only"). The animation shows the box, then the cracked cookie shivering, you landing and bouncing off it, the cookie bursting into crumbs, and you falling back through where it was.
- **Bot check** (CLIMB_AUTOPILOT, `SB_TEST_GAME=3`, 16 climbs each, from 2 start timings):

  | Bot | 200 m | 400 m | 600 m | before v0.6.1 (of 8) |
  |---|---|---|---|---|
  | Weak | 9 of 16 | 6 of 16 | 5 of 16 | 5 / 3 / 2 |
  | Average | 16 of 16 | 16 of 16 | 12 of 16 | 8 / 7 / 6 |
  | Strong | 16 of 16 | 16 of 16 | 15 of 16 | 8 / 8 / 8 |

  Every place can still be climbed (average and strong bots pass 2000 m; best 3060 m). The bots now aim for whole cookies too (they skip only a breaking one). The strong bot's one early fall (425 m) is within its normal spread; no `CHECK FAIL`.
