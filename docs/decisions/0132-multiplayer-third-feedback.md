# 0132: Multiplayer third feedback round (Adam, 2026-12-10)

Adam and family played v2.1.0 (multiplayer version 13, decision 0130) and gave this feedback. This is the spec for multiplayer version 14. The rules from 0129 and 0130 still apply, and so do these:

- **Chill rule:** simple mechanics, gentle ramps, the crowd is the hard part.
- **Don't change a game's rules** (points to win, lives, tries, rounds, length) unless this file says so. Making something easier or a CPU weaker is tuning, not a rule change.
- **Text in sync:** every how-to line, goal and demo must match the game after these changes. Check every game's description, not just the changed ones.

## Shared

- **Choosing teams:** CPUs are clearly marked as CPU on the team screen, and the host can move them between teams like people. Teams can be uneven (Adam's example: Hockey 1 vs 4). Every team needs at least one player. Random teams still start even. The game's own fairness help for the smaller team (like Hockey's bigger elf) stays.
- **Results for team games show who did what.** At the end of every team game, each team lists its members with their own number (goals, points, pulls, cookies, hits...), best first, under the team's total. This covers Hockey, Volleyball, Tug of War, Relay, and the team versions of Cookie Grab, Paint the Snow, Snow Brawl and Snow Fort.
- **Snow Fort teams (Adam, 2026-12-10):** Snow Fort's team mode must work exactly like every other team game when choosing it: listed in the Teams tab, the teams button ("No teams", "Random teams", "Choose teams"), the choose-teams screen with movable CPUs and uneven teams, team colors in the game, and per-person results. The code already says TEAMS_CAN; check in screens/sim that every step really works (also when picked from the Teams tab, in Party Mode, and with exactly 3 people) and fix what doesn't.
- **Party Mode (Adam, 2026-12-10; done in room.c next_game, keep it):** only versus and team games, never together games. Games that can be played either way (TEAMS_CAN, like Snow Fort or Snow Brawl) are always everyone for themselves in Party Mode; only team-only games (TEAMS_ALWAYS) are played in teams.
- `PARK_VERSION` goes to 14.

## Games

- **Cookie Grab (teams):** the results show how many cookies each person got, in that order.
- **Paint the Snow (teams):** the results show how much each person painted, in that order.
- **Ice Bumpers (Adam, 2026-12-10; already done in bumpers.c, keep it):** the present's big tube was too strong. It stays hard to push, but its dash is weaker (2/3 as fast, half the extra knock) and it no longer knocks others harder.
- **Red Light, Santa:** CPUs get caught moving more often.
- **Stop the Clock:** rebuilt as a 2D side view (Pico Park style, no scrolling needed). Everyone's button is on the floor. Walking onto a button presses it: your own stops your clock, someone else's stops theirs. A jumps. Bodies block each other and you can stand on heads, so you can block people from their button. Rounds and the hiding clock stay as they are. **Rule change (Adam, 2026-12-10):** the round ends the moment the clock reaches 0. Anyone whose clock wasn't stopped before 0 gets nothing that round. Only clocks stopped before 0 (by yourself or by someone else) are ranked, closest to 0 first, for the 3/2/1 points. The results show who went over.
- **Sled Race:** up to 10 people (was 4).
- **Skate Race:** no more rhythm or holding A in corners. Mash Left and Right on the D-pad, alternating, as fast as you can. Laps stay.
- **Curling:** after aiming, pick the curl with Left/Right: strong left, left, straight, right, strong right. An arrow shows the bend. The stone curls that way as it slides.
- **Snow Brawl:** everything is too slow: ground hits, air hits (most of all), jumps, and movement get faster. New buttons:
  - A: hit. Up+A: hit upwards.
  - X or Y: jump (also double jump). Up on the D-pad also jumps when you're on the ground.
  - B: throw a snowball forward (tap: quick throw; hold: a stronger throw), in the direction you face.
  - **No snowball spam (Adam, 2026-12-10):** a real cooldown after each throw (about 1 s, longer after a held throw) and at most one of your snowballs in the air at a time. Snowballs push a little but don't knock far, so throwing can't be the main way to win. Show the cooldown on the player (e.g. the snowball in hand comes back). CPUs follow the same limits.
  - Up+B: the recovery move, an uppercut that flies up a little more than the old Up+A.
  - **Own camera (Adam, 2026-12-10):** every Miyoo's camera follows its own player the whole time (any number of people, also on small stages), so you're always on screen, clamped to the stage edges and blast zone sensibly. Also while you're out or respawning on the cloud: the camera follows your own cloud. The camera is drawing only (it reads "me"); it must never change the game state. If someone near you is off screen, a small arrow in their color at the screen edge shows where they are.
  - **No more stomp (Adam, 2026-12-10, replaces the "missed stomp" note):** Down+A in the air is just a quick downward swing, like the other air hits: it doesn't change how you fall, doesn't drive you down, doesn't bounce, and never leaves you stuck, whether it hits someone or not. You can jump or attack again right after it, as with any air hit. (Holding A to charge and aiming down stays as it is.)
  - L/R shield and roll stay.
  - The falling present now gives power hits: for about 10 s your hits knock people much farther, and you glow.
  - X and Y must reach the games (they may need adding like L/R in 0130).
- **Ice Hockey:**
  - Passing goes to the nearest teammate inside a cone in front of you, never behind. Show the cone lightly (not distracting). If nobody is in the cone, the pass goes straight ahead.
  - The pass leads the teammate: it aims where they will be from their speed at the moment of the pass. It doesn't home in on them afterwards.
  - A game lasts 2 minutes (was 1:30). Overtime goals no longer get wider.
  - CPUs act sooner: they pass to a human teammate more often and shoot when they have an open shot.
- **Snow Volleyball:**
  - Smaller people: use the mini sprites.
  - The same person can't touch the ball twice in a row: a bump or set must go to a teammate. (A team of one is exempt.)
  - Aim the spike with the D-pad.
  - CPUs close to the ball always bump or set it.
  - Results show each person's points.
- **Tug of War:** a bar shows how close each team is to falling, along with the rope.
- **Snowman Defense:** results show how many hits each person had.
- **Balance Floe:** A grabs a present and carries it (A again or walking into the sack drops it). B is a dash.
- **Cookie Kitchen:** B is a dash. Three kitchens with rising steps, host picks or random:
  1. The kitchen as it is now.
  2. Adds a gingerbread recipe with an extra step (dough plus ginger, then bake, then ice).
  3. A split room with a pass-through counter, so people must hand things across.
  Not too hard.
- **Present Stack:** the endless how-to says "Over the top 3 times: it ends!", but it ends the first time. Fix the text.
- **Ping Pong:** the automatic swing comes too early again. Christmas Park's single-player Ping Pong had it moved later on purpose; match that timing in multiplayer.
- **Find the Elf:** becomes versus (Versus tab). Everyone hunts the same poster; whoever clicks the elf first gets a point and a new, harder poster appears. First to 3 wins. A wrong click freezes your cursor about 2 s. Your cursor is highlighted and everyone else's is dimmed on your screen. Results show how many clicks each person made.
- **Road Crossing:** becomes versus (Versus tab), not endless, no records. One life each; last one standing ends it. More obstacles and faster ones. Results list everyone's distance, farthest first.

## New game: Gingerbread Race (Adam, 2026-12-10)

A versus climbing race based on Christmas Park's single-player Gingerbread Jump (gba/src/games/climb.cpp): same feel and art style (bounce by yourself, Left/Right steers, off one side back on the other, candy-cane platforms, cracked cookies, jack-in-the-box springs, moving platforms), redrawn for multiplayer/park.

- Everyone climbs the same tower (same platforms for everyone, made from the match's random seed), for 1 minute. Highest at the end of the minute wins; the results list everyone's height in metres, highest first.
- Each Miyoo's camera follows its own climber. Others are drawn where they are when they're on your screen.
- Climbers pass through each other (no contact).
- You never die: miss and you fall until you land on any platform below (the whole tower stays), never below the start floor.
- Cracked cookies break for everyone once anyone jumps off one, but there are always enough normal platforms to keep climbing without them.
- Extras: springs and moving platforms. No rockets, no birds.
- Up to 10 people, Versus tab, so also in Party Mode. Weak CPUs.

## Process

One workflow on `adam/mp-feedback-v14`, one PR. Afterwards a card zip, made with make-card (see decision 0131). Don't copy it to the Miyoos and don't merge until Adam says so.
