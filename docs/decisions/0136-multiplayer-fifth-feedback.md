# 0136: Multiplayer fifth feedback round (Adam, 2026-12-10)

Adam played v2.3.0 (multiplayer version 15, decision 0134) and gave this feedback. This is the spec for multiplayer version 16. More feedback may follow and gets added in a later file. The rules from 0129, 0130, 0132 and 0134 still apply:

- **Chill rule:** simple mechanics, gentle ramps, the crowd is the hard part.
- **Don't change a game's rules** (points to win, lives, tries, rounds, length) unless this file says so.
- **Text in sync:** every how-to line, goal and demo must match the game.

(0135, the gift settings keeping the Miyoo's Wi-Fi, is on its own PR #186.)

## Shared

- `PARK_VERSION` goes to 16.

## Games

- **Snow Brawl:** the damage percent that pops up (0134) has no box behind it, just the number. (Done.)
- **Snow Volleyball:** it still feels clunky. Volleyball in Mario Party is the model.
  - **Jump with momentum:** B keeps the speed you were running at, so you can jump *into* the ball. In the air the d-pad steers a little (much less than running). No more jumping straight up only.
  - **Spike aim, like Mario Party Superstars:** in the air the d-pad direction picks where the spike goes, read at the moment A is pressed: no direction = straight ahead, deep into the middle; toward their back line = deep; back toward the net = short; up/down = the far or near side, and diagonals combine. A small pink marker on their side shows that spot live while you're in the air by the net. You no longer drag an aim ring around. The serve's aim stays as it is.
  - **CPUs return normal balls:** bumps, sets and plain overs (and plain serves) that come to a CPU's side are almost always reached and passed. CPUs stay weak against spikes and power serves, and their own spikes stay rare, so a casual player still wins about half the time. This is CPU skill only: no rule changes.
  - **Scale, medium change:** the court gets bigger (about 200 x 88 instead of 176 x 80), the people smaller (1.25x the mini size, about 20 px tall, instead of 1.5x), the ball smaller (radius 4 to 5 instead of 6). Reach, arms, speeds, heights and the net scale to match, so it plays the same, just less cramped. Everything must still fit the screen (240 x 180 with the top bar), including the arrow over the ball when it's high.
