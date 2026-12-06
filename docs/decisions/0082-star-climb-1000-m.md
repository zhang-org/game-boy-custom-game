# 0082: Star Climb: the 1000 m moment, a baby reindeer that catches you, and no more Stars

Date: 2026-12-06 · Status: proposed (Adam's answers after round 10) · **Replaces:** the list of places in [0062](0062-star-climb-200m-places.md) and [0077](0077-star-climb-clouds.md) (the Stars are gone), and the Stars' row of 0081

Adam: take out the place between the clouds and the aurora, so the Moon ends at 1000 m and the North Star is the endless one. At 1000 m, a big moment, once: a baby reindeer joins you. From then on it catches you once a climb and puts you on a solid platform. Shared by everyone, like Ma Long and the King of the Pond.

## The places
| From | Place |
|---|---|
| 0 m | Workshop |
| 200 m | Rooftops |
| 400 m | Clouds |
| 600 m | Aurora |
| 800 m | Moon |
| 1000 m | North Star, for ever |

The ornaments stay at 200 / 400 / 600 m. The Stars' backdrop and planks are gone from the code and the art. Their violet comet is now the North Star's one-jump block: it's easier to read than the pink glass star, and it fits the shooting stars.

**How hard** (the `PLACES` rows in `climb.cpp`):
- **Aurora**, now right after the gentle clouds: 60 % long sheets and 40 % shards (55 / 45), 38 % movers (45), a spare shelf in 40 % of the gaps (20). A step up, not a wall.
- **North Star**, now endless from 1000 m: 25 % small stars (55), 35 % big ones (25), gaps of 24-31 px (26-34), 32 % movers (45), spares in 40 % (20). It never gets harder than that.
- The Moon and everything below the Aurora are unchanged.

`SBT_CLIMB_BOT=4`, share of climbs that get 200 m up from the start of each place (no baby). Before is 0081's table, now is 120 climbs a number for the Aurora and 240 for the others:

| Bot | Clouds | Aurora | Moon | North Star |
|---|---|---|---|---|
| Weak | 77 → 75 % | 51 → 54 % | 70 → 74 % | 45 → 62 % |
| Average | 95 → 91 % | 90 → 90 % | 97 → 95 % | 67 → 82 % |
| Strong | 100 → 100 % | 95 → 97 % | 98 → 100 % | 80 → 88 % |
| Clumsy | 43 → 51 % | 29 → 35 % | 55 → 53 % | 17 → 48 % |

## The moment (the first time anyone reaches 1000 m)
`gift_scene` in `gba/src/games/climb_gift.cpp`. About 15 seconds plus reading time. You can't fall, and Start does nothing until it's over.
1. The music stops. You float to the middle of the sky, the platforms twinkle out, and the view moves in (your character at full size). If a big reindeer was towing you, it flies on home.
2. The sky fills with shooting stars, a music-box tune starts (`climb_gift_song`, our own) and "1000 m!" stamps down with a flash.
3. One of the stars isn't a star: the baby reindeer wobbles down, loops the loop by accident and bonks into you.
4. It talks (A or B for the next box), in front of the King of the Pond's light rays:
   - "Ow. Hi! That was my best landing ever!"
   - "I watched you climb! And fall. And climb. And fall. And climb! You're my favorite."
   - "I'm still learning to fly. Up is easy. Left is okay. Stopping is next week."
   - "Can I come with you? Please please please?"
   - "If you fall, I'll catch you! Once each climb. After that my legs go all noodly."
5. "A baby reindeer joined you!": laps round you, hearts, the jingle. Then you're set down on a wide golden ledge just above 1000 m, with easy shelves over it, and the climb goes on with the baby beside you.

## What you keep
- One flag for everyone: record slot **42** (`record_slot::CLIMB_BABY`, `progress::climb_baby_joined()`). It's saved at the start of the moment. Settings > Reset story clears it, like the King and Ma Long. 43 is the next free slot; the save version stays 8.
- The records and ornaments don't change.

## The catch (`start_catch()` in `climb.cpp`)
- The baby flies a little behind you, drawn behind every platform, so it never hides one. Seeing it there means the catch is still yours.
- The first time you fall off the bottom, it dives under you, carries you up ("Gotcha!") and sets you down. You stand still for about 0.7 s, then bounce on.
- **Where:** a still, whole shelf in the lower half of the screen, with another still one close above it, and no big reindeer on it. If there's none, the golden ledge (48 px wide, it never moves) appears 26 px under a platform that's easy to reach. In the North Star it's always the ledge, because the stars bob.
- Then it pants, waves and flies home. The next fall ends the climb. It's back for the next climb.
- If you miss the very first jump off that platform while the baby is still there getting its breath back, it has you again, one time, so a catch is never followed by a fall straight away.
- Being carried never adds to your height.
- The how-to pages say nothing until you have it. Afterwards the first page's line is "Fall once, and the baby catches you!".

## Dev ROM
On "Get ready": Up / Down has one more stop, **1000 m gift** (starts at 985 m and always plays the moment, saves nothing), and **L** switches the baby on or off from any height. A climb with the baby switched away from what the save says is a test climb too. Saves > Progress has a "Baby reindeer" row. Test switches: `SBT_CLIMB_BABY`, `SBT_CLIMB_FALLS` (DEVELOPMENT_NOTES §10 and §11).
