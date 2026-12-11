# 0140: Seventh multiplayer feedback: Snowman Defense King and endless waves, Volleyball set and jump, more high scores (Adam, 2026-12-11)

Adam's playtest of version 18 (decision 0139), with his answers.

## Snowman Defense
- **The Yeti King** was too easy because snowballs pushed him back. Now he only flinches when hit (a flash, no push).
- **Big yetis (4 hits)** are pushed back about a third as far as before: still a little.
- **Endless from about wave 10 on:** the difficulty came only from piling on random spawns. It ramped up very fast, and holding A was all it took, with no positioning. Now:
  - **A slower ramp:** fewer yetis per wave than before, growing more slowly. It must not get too slow either. Harder comes from speed and the wave shapes below.
  - **Big pushes:** a big group comes from one side or a corner, picked at random each time, with a warning arrow first. Then another big push comes from a different side or corner. The crowd has to move.
  - **Escorts:** sled yetis walk in front, shielding a big yeti or a purple splitter behind them.
  - **Fast small groups:** packs of 3 or 4 quick little yetis from one spot, one pack after another.
  - These shapes mix with ordinary waves and with the twists from 0139.

## Snow Volleyball
- **The set** happens too early: it looks and feels like the ball is hit far from you. Now the ball is set closer to the body and head.
- **The jump** gets a bit more height and hang time, and hangs a little at the top, to give more time to aim the spike.
- **CPUs spike now and then** when they get a good set: about 1 in 4. Otherwise they return normally. Their spikes stay easy to read.

## High scores and results
Adam: "see if there are more areas where we can add high scores and things to the results page, because it's always nice to see those." First a survey of every game: what each one's results page and high scores show now, and what more could be shown. Adam then picks.

As always: the how-to pages, goal lines, demos, results and dialogue change with the games, and tuning never changes points, tries or rounds.

## Built
- **Snowman Defense:** the King only flashes when hit. Since he can't be pushed off now, a hit no longer cancels his wind-up at the snowman: knock him out before he gets there ("Stop him early!"). His health is a little lower in the normal game (2 first-timers win about 87%, was 89%). Big yetis are pushed 2 px instead of 5. Endless grows slowly from wave 9 (wave 21 about 17 yetis, was 43) and gets quicker instead; from wave 7 some waves have a shape: big pushes from a random side or corner with an arrow, escorts, little packs. Good bots now reach about wave 11 / 15 / 22 with 2 / 4 / 8 people (was 10 / 11 / 13).
- **Snow Volleyball:** touches on the snow, sets too, are met at the head (about 23 px up and 4-7 px to the side, was 33 and 10-17). The jump is higher (20 px, was 16) and hangs near the top (about 46 frames in the air, was 31). CPUs spike about 1 in 4 good sets, aimed at the middle or near someone, never at the gaps. People's share of points about as before.
- `PARK_VERSION` 18 -> 19.

## Adam's picks
- **Yeti King:** keep it: hits don't stop his wind-up, so stop him early.
- **High scores and results, from the survey:**
  - **Personal bests and a Records tab:** games with a clear number (Sled, Skate and Relay times, Red Light, Road Crossing lanes, Gingerbread Race m, Cookie Grab, Hockey goals, Brawl KOs, Snow Fort hits, Bumpers, Paint %, Find the Elf fewest clicks) keep a best per crowd size; your own number gets a "Best!" tag on the results page, and a Records tab shows each game's best, with a top 5 per crowd size.
  - **A win count line** on the results page of versus and team games: "Adam's 5th win!" (wins are already counted).
  - **Own numbers in the together games:** Kitchen cookies served, Floe presents carried, Ornament Attack ornaments popped, Present Stack rows, and Snowman Defense endless hits.
  - **One fun stat line per game:** Volleyball and Ping Pong longest rally, Brawl most KOs in a row, Hockey hat trick, Cookie Grab most coal, Road Crossing closest call, and so on.
  - **Party Mode wins:** counted per person, on the podium ("Adam's 3rd Party win!") and as a Party row in the Wins tab.
  - **Your best on endless pages** that missed the top 5.
  - Every new line must be drawn properly: no overlap, nothing out of its box, nothing that changes how a game plays.
