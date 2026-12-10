# 0134: Multiplayer fourth feedback round (Adam, 2026-12-10)

Adam played v2.2.0 (multiplayer version 14, decision 0132) and gave this feedback. This is the spec for multiplayer version 15. The rules from 0129, 0130 and 0132 still apply:

- **Chill rule:** simple mechanics, gentle ramps, the crowd is the hard part.
- **Don't change a game's rules** (points to win, lives, tries, rounds, length) unless this file says so.
- **Text in sync:** every how-to line, goal and demo must match the game. Check every game, not just the changed ones.

## Shared

- **Play again:** on the results screen of a single game (not Party Mode), the host can choose to play the same game again with exactly the same teams, CPUs and settings. Back to the lobby stays possible.
- **Host skip:** the host holding A to skip waiting for everyone (how-to, teams, results) no longer asks "are you sure"; the filling bar is enough.
- `PARK_VERSION` goes to 15.

## Games

- **Stop the Clock:**
  - Buttons much smaller, smaller than a person, and clearly pressed down when someone stands on one.
  - Everyone starts right next to their own button.
  - More than 5 people: a second level (a raised platform) holds some of the buttons. Launch pads on the left and right sides launch you up onto it. You get down by walking off its edge.
  - Rules from 0132 stay (the round ends at 0, late means nothing).
- **Snow Brawl:** more like Smash.
  - Attacks: A alone is a jab. Already holding a direction, then A: a tilt (Up+A up tilt, Side+A forward tilt, Down+A down tilt). Pressing a direction and A at the same moment (within a few frames): a smash attack in that direction, held A charges it. Holding A alone never charges.
  - Up on the D-pad no longer jumps. Jump is X or Y only. Up aims: Up+A up tilt, Up+B the recovery move.
  - Up+B goes higher.
  - Snowballs: shorter wait between throws, more responsive. Still at most one of yours in the air, so no spam.
  - Air attacks have bigger hit boxes.
  - Damage percent like Smash: when you hit someone, their percent pops up on your screen; when you're hit, your own percent shows on your screen.
  - Generally faster and more like Smash.
- **Ice Hockey:**
  - Games last 3 minutes (was 2).
  - Remove the passing cone. Instead, the teammate you would pass to (in range, in the direction you face) gets a green ring under them.
  - Whoever has the puck gets a clear marker on or above them.
  - Keep the passing itself as it is (nearest teammate in front, leading them).
  - CPUs: keep their current strength (Adam: a bit strong but good because they do more).
  - Bug: in 1 v 1 it kept resetting to "Face-off". Find and fix.
- **Snow Volleyball:** make it play like the volleyball in Mario Party (research it). Most different now: the ball's flight and speed, the timing of hits, and the serve and spike.
  - Spike: aim with the D-pad, and the pink landing circle moves with your aim. You can aim it out.
  - CPUs almost always give a good set when the ball comes straight to them, unless it's a fast spike.
  - Keep the current character size.
- **Curling:** like real curling.
  - Only 2 or 4 players. 1 v 1: 4 stones each per end. 2 v 2: 2 stones each per end. 2 ends.
  - Only two stone colors (one per team).
  - Real scoring: only the team with the stone closest to the middle scores, one point for each of its stones closer than the other team's best, inside the house.
  - The team that didn't score throws last in the next end. With no score, the team that threw last keeps that.
  - A third, stronger curl in each direction.
  - The power meter moves slower.
- **Ping Pong:**
  - The automatic swing and "too late" feel too early, mostly far away. Make the automatic swing happen when the ball is as many frames away as in Christmas Park's single-player game (time, not pixels: the multiplayer ball is slower). Judge your A press by the frame you pressed it, so the connection's button delay doesn't make you late.
  - Someone standing next to the scoreboard is drawn over its bottom edge. Fix.
  - Play it in Christmas Park's arena (Ma Long's TV hall from the single-player game), not the rec hall with the tree.
- **Christmas Park (single-player) Ping Pong:** the presents under the tree in the rec hall look bad. Redraw them.
- **Cookie Kitchen:** walking into a wall sometimes slides you along. Remove that.
- **Skate Race:** 2 laps (was 3).
- **Red Light, Santa:** good as is.
- **Gingerbread Race:** your height when time runs out counts (the last platform you bounced on), not the highest you reached. Done in climb.c already, keep it.
- **Cookie Kitchen extra rules (0132) and Snowman Defense's in-game hits panel:** leave as they are.
- **Ice Bumpers:** results show how many people you knocked in (you gave the last hit), not wins. Scoring unchanged.
- **Road Crossing:** when only one person is left but someone who is out got farther, the game doesn't end yet: the last one keeps going to try to beat it. If they're hit first, the farthest one wins. If they pass it, the game ends at once with them one lane ahead.
- **Balance Floe:** the floe tips more from less weight, so balancing matters more.
- **Reindeer Relay:** results show everyone's time for their leg (splits), not km/h.
- **Paint the Snow:** remove throwing and the "they paint for you" rule completely. Just walk to paint.
- **Ornament Attack:** your own player has an aiming line and your shots have a different color, so you can tell where you are. Ornaments start higher up; they came too low too soon.

## Process

One workflow on `adam/mp-feedback-v15`, one PR. A card zip at the end, made with make-card. Don't copy it to the Miyoos and don't merge or release until Adam says so.
