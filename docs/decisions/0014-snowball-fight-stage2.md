# 0014: Snowball Fight after Adam's checkpoint playtest

Date: 2026-12-04 · Status: accepted

Changes the Snowball Fight part of [0008](0008-game-redesigns.md) (section "Snowball Fight: Battle Royale arena"). Everything there that isn't named below still holds. The record slots are those of [0017](0017-record-slots.md) (15-17, 25, 26): Battle Royale's (15-17) hold the most wins one person has on that level, from the win tally `SNOWBALL_ROYALE` (slots 33-40).

## Why
Adam played the checkpoint build (`b8034dc`) on 2026-12-04 and beat Hard on his first try. His notes:
- the CPUs felt clueless: they bumped into each other, jittered between directions, and only sometimes went for him;
- 8 people was crowded;
- the throw direction was locked while charging;
- he wanted more than one arena.

His second play (build `3226948`, 18:45): movement was "a lot better", but the CPUs were still too easy on every level (they mostly knocked each other out), you could throw while blinking after a hit, and he settled the records and the wall rule (below).

## What changes
- **Battle Royale is 6 people in total:** you and 5 of the family, picked at random. Team 3v3 stays 3 + 3. Endless starts with 2 against you and grows to 5.
- **Charging:** you still walk slowly while you hold A, but you turn the way you walk, so you can charge, step round a corner, turn and let go. The throw goes the way you face when you let go.
- **3 hand-made arenas** (Fort, Lanes, Yard), one picked at random each round. There's no menu row for it. The dev ROM's variant "Snowball arena" can pin one.
- **B does nothing** (Adam's choice).
- **No throwing while you blink** after a hit: you can't be hit then, so you can't throw either (a press then, still held, starts the wind-up when the blink ends). CPUs neither. The how-to's Dodge page says so.
- **Walls:** every snowball that reaches a wall knocks it (4 knocks break it), a tap or a charged one, near or far, also one whose throw ends on the wall.
- **Battle Royale records = the person with the most wins on each level**, like "Hard 7 wins by Bo" ([0017](0017-record-slots.md), `sb::record_win`). Every win counts for the person playing. Team 3v3 still counts your team's wins, and Endless keeps the best hits.
- **The people are the 16x16 minis** (from #64), with an arrow and a ring for you. In Team 3v3 the rings and scarves are the team colours.
- **CPUs, harder but fair.** The no-cheating rules stay: CPUs never see through walls, and they press the same buttons as you through the same code, so they never throw faster than you can. Within those rules they:
  - **walk like you:** they plan a way round walls and round each other, in a few straight legs (the long way first, a last few px to put right at the end), and finish a step once they start it. They don't turn again within 18 frames of a turn (24 to turn right round), so at most about 3 turns a second (dodging aside); people who end up on top of each other drift apart;
  - **aim:** they lead a steady walker's shots, and aim at where a zigzagger hangs about;
  - **defend:** they sidestep throws they see coming and hide behind walls after a throw;
  - **attack:** they come at you from the side (on Medium and Hard) and pick on you more than on each other, on every level (most on Hard);
  - **share you out:** only 2 go after you at once;
  - **look for hiders:** in Battle Royale, if you stop throwing for a while (Easy 8 s, Medium 5 s, Hard 4 s), any CPU that isn't already fighting someone close by (attacking someone far off, resting behind a wall or looking round) goes and looks where it last saw you (everyone sees where everyone starts). At most 3 come for you at once, counting the ones already after you. Twice that long and they leave even a fight nearby to come and look. They only go to where they saw you, so hiding all round doesn't win.

  The numbers per level are the `LEVELS` table at the top of `gba/src/games/snowball.cpp`.
- **Endless:** 1 hit knocks a CPU out and someone new walks in. They play like Easy until 10 hits, like Medium until 20 hits, then like Hard. There are 3 of them from 6 hits, 4 from 12 and 5 from 20. Broken walls are built again after 20 s.
- **How to play** is the picture controls pages plus the shared next-ornament card ([decision 0008](0008-game-redesigns.md), DEVELOPMENT_NOTES section 12). The mode page follows the mode being played.

## How we check it
The autopilot (`-DSNOWBALL_AUTOPILOT`, see the top of `snowball.cpp`) plays Battle Royale with 4 bots: decent, strong, camper and masher. After Adam's second play the goal is lower on every level: about 45% / 25% / 12% wins for the decent bot, with the strong bot (closer to Adam) a little above. A camper should (almost) never win and should place low, and a masher should do no better than the decent bot. The dev ROM logs `CHECK WARN snowball jitter` if a CPU turns 5 times within 1 second (standing still between turns still counts), and the autopilot logs the CPUs' turns a minute and those jittery seconds. `-DSNOWBALL_TRACK` logs every CPU's position, facing and plan every frame (`TRK ...` lines) for a closer look.
