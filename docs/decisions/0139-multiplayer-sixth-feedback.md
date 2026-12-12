# 0139: Sixth multiplayer feedback: Hockey and Brawl CPUs, Present Stack room, Snowman Defense variety, Balance Floe, Penguin Slide countdown (Adam, 2026-12-11)

Adam's playtest of version 16, with his answers to the design questions.

## Ice Hockey: CPUs with roles, a little harder
Teams of 3 and 2 people beat 7 and 8 CPUs easily: the CPUs skate slowly and shoot badly.
- **Each CPU gets a role:** Shooter (goes for the net, shoots harder and more often), Defender (stays back, pokes better), Playmaker (passes more, quicker).
- **All CPUs skate a bit faster than now.**
- A little harder than now, not hard: the chill rule stands (weak CPUs; the crowd is the challenge). The rules stay the same: 3 minutes or first to 5.

## Present Stack: slower at first, more room
It's hard with more people.
- **The first speed is a little slower.**
- **Smaller presents, 9 px to 8 px:** 17 rows instead of 15, and up to 26 columns instead of 20 (the sleigh is wider for more people).
- The goals, the clock and the stars stay as they are.

## Snowman Defense: a busier start, more variety
It starts way too easy, and later it gets nearly impossible with nothing new.
- **The start:** waves 1 and 2 have about 50% more yetis and come a little quicker.
- **Power-ups** lie in the yard now and then. Whoever walks over one gets it for about 10 seconds:
  - **Rapid fire** (hot cocoa): about 3 times as fast while A is held.
  - **Shotgun** (snow shovel): each throw sprays 3 snowballs in a fan.
  - **Big snowball:** rolls through a line of yetis.
  - **Freeze** (an ice crystal, rarer): every yeti on screen stands still for 3 seconds.
  - **A heart** for the snowman (rare).
  - **A snowman helper:** a little snowman put down where you stand, which throws by itself for 15 seconds.
- **New yetis:**
  - **Shielded:** carries a sled as a shield, so only hits from the side or the back count.
  - **Splitter:** bursts into 2 or 3 little yetis when knocked out.
- **Boss:** the Yeti King, huge, with a health bar, who calls in helpers. In endless he comes every 10th wave. In the normal game, wave 5 is the Yeti King.
- **Wave twists** on some waves, not all, shown on screen when the wave starts: "All little!", "Fast yetis", "From the north only", "Big ones only".

## Balance Floe: more happens, harder
Not enough is going on.
- **Santa's sack in the middle is solid:** nobody walks through it. Presents still go in when you walk into it.
- **Seals** slide up and bump people and presents.
- **Big presents** are heavy and need 2 people to carry.
- **Wind gusts,** with a warning arrow first, push presents and people one way for a few seconds.
- **The floe melts:** its edge slowly shrinks over the 90 seconds.

## Penguin Slide: one countdown, not two
At the start it counts down twice: the room's countdown before every game (3, 2, 1), then the game's own "Ready... Set... GO!" for its first round.
- **The first round goes straight to "GO!"** after the room's countdown. Rounds 2 to 5 keep "Ready... Set..." (no room countdown comes before them).

## Snow Brawl: CPUs easier, and each one different
The CPUs all act the same, so many of them come at you the same way, which feels weird. They're also too hard.
- **A little easier.**
- **Each CPU plays its own way,** with more randomness: some rush in, some keep their distance and throw, some go after whoever is nearest or weakest, and some wander. They pause, miss and change targets now and then, so a crowd of CPUs doesn't all pick the same person at the same moment.

As always: the how-to pages, goals and lines change with the games (keep text in sync), and tuning never changes points, tries or rounds.

Version: `PARK_VERSION` 16 -> 17, since the rules of these games changed: a Miyoo with the earlier version 16 (like the third Miyoo's card from 2026-12-11) can't join a room of one with this, instead of falling out of step.

## Later the same day: Adam's playtest of the above
- **Snow Brawl:** better, but the thrower CPUs spammed snowballs (one every 20 frames, as fast as allowed) and knocked people off the stage, worst with several of them. A thrower now throws about every 1.5 seconds (2 in a crowd), the other styles now and then. People's own throwing is unchanged. Bots (a casual first-timer against CPUs): wins 52% -> 67% with 4, 39% -> 43% with 6, 24% -> 33% with 10, and about 12% less damage taken a minute.
- **Ice Hockey CPUs could be stronger:** in 2 against 8 they nearly always shot into the elf, and their defense was weak. A CPU now first looks (60 times in 100) for a shot that goes in past the elf: straight or diagonal, crossing the goal line inside the posts and farther from the elf than it can move in time. With none, it skates to the side away from the elf for an angle; now and then it shoots anyway. Bots (casual people, red wins): even teams 46-55% (was 48-53%), 3 v 7 CPUs 20% (was 29%), 2 v 8 10% -> 7%. Real players are better than the bots, so 2 v 8 should now feel harder. Their defense is unchanged for now: the shooting already makes big CPU teams harder.
- **Ice Hockey face-off jump:** there were 5 face-off spots per team, so with more than 5 on a team two started on one spot and were pushed apart as play began. Now 10 spots.
- `PARK_VERSION` 17 -> 18 (the CPUs run on every Miyoo, so all must have the same).
