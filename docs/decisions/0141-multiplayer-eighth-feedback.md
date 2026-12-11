# 0141: Multiplayer eighth feedback (version 19 playtest)

Adam played version 19 on the Miyoos (2026-12-11).

## What he said
- **Ice Hockey:** good now. **Snow Brawl:** much better.
- **Snow Volleyball:**
  - CPUs that aren't playing the ball should move around a bit, adjusting to where it's going before it's hit, so it looks smoother.
  - Spikes are far too fast, from both sides.
  - A spike's speed should depend on when you press at the top of your jump.
- **Snowman Defense:**
  - Too easy now. Adam likes the new shaped waves, but you get to a much higher wave and it feels repetitive.
  - He wants longer waves, and each wave should ramp up more than now, so the difficulty speeds up.
  - In a big push, another group could start rushing before the first one is finished.
  - The "Big ones only!" and "All little!" waves feel much easier than the others.

## Adam's picks
- **Defense endless ramp:** waves about 1.5 times longer, and it gets harder on three fronts:
  - **more groups per wave:** pushes, escorts and packs come in 3, then 4, then 5 groups as the waves go up;
  - **bigger groups:** one more yeti about every 5 waves (packs 3, 4, 5, 6; later escorts guard a second big or purple yeti);
  - **overlapping pushes:** from about wave 12, the next push's arrow and crowd can come before the last push is cleared, from another side.
  - Not chosen: yetis faster than the 250% they stop at now.
- **Big-only and all-little waves:**
  - **Big-only:** as many big yetis as it takes to make the hits of a normal wave, from 2 sides at once.
  - **All-little:** twice as many, faster, coming in packs.
- **Volleyball spikes, speed by timing:**
  - A spike pressed right at the top of the jump is about as fast as today's.
  - An earlier or later one is about 1.6 times slower.
  - CPUs time theirs only so-so, so most of their spikes are the slower kind.
- **Volleyball CPUs off the ball:** while the ball flies, the CPUs not playing it slide a step or two toward where it is heading, then drift back to their spot.

Rules that stay: no change to points, rounds or time; CPUs stay beatable (decision 0127 chill rule).

## Built (version 20)
- **Defense endless:**
  - From wave 7, waves have 1.5 times the yetis with shorter gaps, and they grow by 1 a wave from wave 9.
  - Pushes come in 3 groups, 4 from wave 13, 5 from wave 19.
  - Packs are 3, then 4, 5 and 6 yetis. Escorts get a 4th sled, then a second big or purple yeti.
  - From wave 12, the next push's arrow comes while the last push is still coming in, from at least 2 spots away. Only one arrow shows at a time.
  - "Big ones only!" comes in pairs from opposite sides. "All little!" is twice as many, in quick packs, 20% faster (still at most 250%).
  - Good bots now reach 71% / 63% / 61% of the waves they reached before (2 / 4 / 8 people). The normal game is unchanged.
- **Volleyball:**
  - A spike pressed within about 3 frames of the top of the jump is as fast as before and says "Smash!" in yellow. Pressed earlier or later it gets slower, up to 1.6 times the frames ("Spike!"). A press is judged by the frame it was made in (LAG).
  - About 1 in 5 CPU spikes is well timed.
  - CPUs not playing the ball move a third of the way toward its landing spot (at most 14 px), then go back.
  - How-to line: "B: Jump. A at the top: Spike!".
  - In the bots, the people's share of points is the same or a little higher, rallies are longer, and more spikes are returned.
