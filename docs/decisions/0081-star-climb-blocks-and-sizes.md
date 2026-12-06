# 0081: Star Climb: each place its own one-jump block, different sized platforms, cookies sit still

Date: 2026-12-06 · Status: proposed (Adam's v0.6.1 playtest, round 10) · **Replaces:** "the cookie looks the same everywhere" and the cookies' shiver in [0062](0062-star-climb-200m-places.md), and the clouds' 55 % spare rainbows in [0077](0077-star-climb-clouds.md)

Adam: the cookies shouldn't jiggle, the crack is enough; the clouds are good now but could have "just a little bit less" solid platforms; cookies make no sense above the clouds, so think of other one-time blocks for each place; and different sized platforms up there would make the places differ.

- **No shiver** (game and how-to).
- **Clouds:** a spare rainbow in 45 % of the gaps (was 55 %). Nothing else.
- **One-jump blocks:** the rules, how often they come and the 24 px size are the cookie's (one bounce, then it breaks, never part of the chain). Colours no solid platform there has, and a bold crack.

  | Place | Block | Breaks | Sound (no new ones) |
  |---|---|---|---|
  | Workshop, Rooftops | cookie | crumbs | `sfx_crumble` |
  | Clouds | none | | |
  | Stars | violet comet | bursts into stardust that hangs in the air | `sfx_hb_perfect`, lower |
  | Aurora | thin, bright, cracked ice | shatters, the splinters drop fast | `sfx_crumble`, higher |
  | Moon | moon cheese | crumbles, the dust drifts down slowly | `sfx_crumble`, lower |
  | North Star | pink glass star | pops into sparkles | `sfx_hb_perfect`, higher |

- **Sizes:** small 16 px, normal 24 px, wide 48 px (two sprites). You land on exactly what's drawn, plus the same 6 px reach as always.

  | Place | Shelves | Gaps |
  |---|---|---|
  | Stars | 45 % small, 55 % normal | as before |
  | Aurora | 55 % long sheets, 45 % short shards | as before |
  | Moon | 55 % big rocks, 45 % tiny ones | 34-40 px up to a big rock, 24-32 px to any other |
  | North Star | 55 % small stars, 20 % normal, 25 % big | as before |

  Movers are always normal. A box or a reindeer never stands on a small one. Where the reindeer drops you, the shelves are all normal. Spare shelves are never wide.
- **How-to page 2:** "Cracked: 1 jump only" (was "Cookie"), so it's true everywhere.
- **Fixed:** a bobbing North Star could slip up past your feet between two frames, so you fell through it.
- **One row per place:** everything about a place is one row of `PLACES` in `gba/src/games/climb.cpp`, and nothing else names a place or knows the order. Move, add or take out a row to change the climb; the last row goes on for ever. What happens at 1000 m, and which place is the last one, is still to be decided.

## Bot check
`SBT_CLIMB_BOT=4` (new): every bot from the start of every place, until it falls or is 200 m up. Share that get there, about 125 to 145 climbs per number, before → now:

| Bot | Workshop | Rooftops | Clouds | Stars | Aurora | Moon | North Star |
|---|---|---|---|---|---|---|---|
| Weak | 56 → 53 % | 62 → 61 % | 67 → 77 % | 53 → 52 % | 56 → 51 % | 70 → 70 % | 31 → 45 % |
| Average | 92 → 84 % | 89 → 94 % | 93 → 95 % | 88 → 89 % | 86 → 90 % | 95 → 97 % | 65 → 67 % |
| Strong | 100 → 99 % | 100 → 100 % | 100 → 100 % | 98 → 92 % | 97 → 95 % | 96 → 98 % | 74 → 80 % |
| Clumsy (20 px aim error) | 44 → 52 % | 40 → 44 % | 58 → 43 % | 31 → 23 % | 32 → 29 % | 54 → 55 % | 16 → 17 % |

Differences of up to about 12 points are chance (the Workshop and Rooftops didn't change).
