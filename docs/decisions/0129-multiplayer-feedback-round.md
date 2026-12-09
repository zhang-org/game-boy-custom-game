# 0129: Multiplayer feedback round (Adam, 2026-12-09)

Adam played multiplayer version 11 and gave feedback on every game. This file is the spec for multiplayer version 12. It replaces the parts of 0118, 0122 and 0124 that it contradicts.

## The rule for every game: chill mechanics, the crowd is the hard part

There will often be many people (up to 10) playing at once. Mechanics must be simple and easy to read, and difficulty must ramp up slowly. What makes a game hard should be that there are lots of people, not that the controls or rules are tricky. Fewer things on screen, slower, clearer signals.

## Everywhere

- **CPUs are too strong.** Make them weaker in every game, with one level and no new setting. A casual first-time player should beat a CPU about half the time. Test it with `sim.sh` win rates: a CPU against a "casual" bot (reaction delay, misses) should be about 50/50.
- **Results page shows the numbers.** When the places are shown after a game, every game that has a number shows it next to each place: time (races also show the gap to 1st, like `+0.42 s`), points, rows, goals, how far off the clock was, and so on.

## Removed

Avalanche Run, Gift Vault (`vault.c`), Toy Workshop (`workshop.c`), Roped Together, Giant Snowball (`bigball.c`) and Light Trails (`lights.c`). Their saved records can stay on the card; they're simply not shown.

## Changes to kept games

- **Present Stack:** use the 7 classic 4-block shapes (I, O, T, S, Z, J, L), still drawn as wrapped presents, one color per player. Rebalance the goals for the new shapes.
- **Cookie Grab:** simpler. Remove the B shove, star cookies, the giant gingerbread man, the tower on your head and the last-10-second rain. About half as many cookies fall, worth 1 point each. Coal is the only bad thing: -1 point and a short stun. Jumping on someone's head still makes them drop a cookie (keep that). Make the play area smaller, because it's too big now to get much done.
- **Sled Race:** remove snowball throwing (B) and flips. Keep A to jump (hold for higher) over logs and rocks, plus ramps, ice, stars, snow piles and catch-up speed. Results show each time and the gap to 1st.
- **Ice Hockey:** controls like Mario Party's Ice Hockey. With the puck: A passes to the nearest teammate, B shoots (hold for a hard shot). Without the puck: A is a stick poke that steals the puck only if you are in front of or beside the carrier, never from behind (both facing the same way). It has a short cooldown and a moment of safety after a steal so it can't be stolen right back. B is a short, slower skate burst that never knocks anyone over or knocks the puck loose. **Interceptions (added later the same day):** a loose puck, a pass or a shot that crosses the path of ANY player (either team, not the one who just hit it, for a few frames) is caught by them, so passes can be intercepted and shots blocked. Only a very hard shot may be too fast to catch (as now with HARD), but a slow or medium puck always stops at the first player in its path. Check that the stick reach for catching it is generous and the same for CPUs.
- **Snowball Dodge:** far too many balls, too fast, in both versus and endless. Move the arena's inner edge out to use more of the screen (there's unused room around it). About half as many balls, slower waves and more time between waves.
- **Ice Bumpers:** good game. The bump is a bit too strong (weaker, about 70%), and the CPUs were far too good.
- **Red Light, Santa:** CPUs were too good. Santa caught Adam when he wasn't moving, probably when he pressed B to ring the bell. Ringing must never count as moving. Make it obvious when you can move and when Santa starts watching: a clear warning before he turns, and a grace moment after he has fully turned before movement counts. Only real position changes count, not button presses.
- **Stop the Clock:** rewrite it like Pico Park's version. A timer counts down from about 10 and hides after a few seconds. Everyone tries to stop it as close to 0 as possible. Each player has their own button on the floor and walks around the room. You can walk to someone else's button and press it to stop THEIR clock early. Closest to 0 wins the round, with points per round over a few rounds. No round types, no fake "OK" sign, no B bluff.
- **Hot Present:** fun. Add several different maps (layouts and obstacles), a different one each round.
- **Ping Pong:** returning the ball is too hard. Give a bigger reach and more forgiving hit timing, and make the ball a bit slower at first. Multiplayer only; don't change the GBA game.
- **Paint the Snow:** good game. Leave it alone apart from the results numbers.
- **Snow Fort:** add a teams version for as many people as possible. Teams are random, and CPUs fill in automatically so the teams are equal. Free-for-all stays.

## New games (13)

All follow the chill rule above. Use our own art and names, and borrow mechanics only (CLAUDE.md section 6).

| Game | Tab | What |
|---|---|---|
| Curling | Versus (teams possible) | Take turns sliding stones to the target: D-pad aims, hold A for power, mash B to sweep. Closest to the middle scores. Calm, and good with many people. |
| Snow Volleyball | Teams | Like Mario Party's volleyball: 2 vs 2 (or 1 vs 1) over a net, side view. A to bump, set and spike, with a big snowball for the ball. |
| Tug of War | Teams | Two teams pull a rope over a line by mashing A. Random teams, and CPUs fill in to balance them. |
| Penguin Slide | Versus | Belly-slide down the ice toward the end of a dock and let go of A to stop. Closest to the edge without falling in wins. A few rounds. |
| Skate Race | Versus | Top-down speed skating around an oval. Press L and R (or left and right) in rhythm to skate: good rhythm is fast, mashing makes you slip. Lean into the corners. 3 laps. Results show times. |
| Reindeer Relay | Teams | Side view track, two random teams (CPUs fill in to balance them). Each person runs one leg by mashing A. At the handoff, press A as your teammate arrives: good timing is a boost, a miss is a short stop. The team whose last runner crosses first wins. Results show each leg time. |
| Snowman Defense | Together (+ endless) | Slow, grumpy yetis waddle in to knock over the big snowman. Throw snowballs with A. NOT chaotic: few enemies, slow, clear, with a gentle ramp over 5 waves. Endless: waves keep coming. |
| Jump Rope | Together (+ endless) | Two elves swing a big rope and everyone presses A to jump it. The rope speeds up slowly, and the group counts jumps in a row. One button. 10 people at once is the hard part. |
| Balance Floe | Together | Everyone stands on one tilting ice floe while presents and penguins land on it. Walk to keep it level. Tipping too far slides things off. Survive 90 seconds. |
| Cookie Kitchen | Together | Calm co-op kitchen: dough, cut, bake, ice, deliver. Orders come slowly, nothing catches fire, and a burnt cookie is just thrown away. The crowded kitchen is the hard part. |
| Find the Elf | Together | A crowd of elves and a description ("green hat and a cookie"). Everyone moves a cursor to find them, racing the clock together. Each level has a bigger crowd. |
| Ornament Invaders | Endless (together) | Rows of ornaments slowly come down and everyone shoots snowballs from the bottom. Waves get a little faster, and the shields are shared. |
| Road Crossing | Endless (together) | Hop across lanes of sleighs and rivers of ice floes while the screen moves forward. Score is lanes crossed by the group. Someone who's hit comes back at the next safe lane. |

## Process

All of it is built in one workflow on `adam/mp-feedback` and becomes one PR, with `PARK_VERSION` 12. Copying to the Miyoos needs Adam's OK each time.

## Added the same day: maps that grow, Snow Fort ghosts, Ice Bumpers for 10

- **Growing maps.** Adam loves how Snow Fort's arena gets bigger with more people while the camera follows you. Paint the Snow, Hot Present (every map), Cookie Grab (smaller than now for 2 to 4 people, wider for 5 to 10), Ice Hockey, Snowman Defense, Cookie Kitchen, Balance Floe (a bigger floe) and Road Crossing (wider lanes) do the same. Snowball Dodge doesn't: it only uses the full screen.
- **Snow Fort:** people who are out no longer drop snow lumps, because it's too distracting. Their cloud only watches.
- **Ice Bumpers:** up to 10 players. People who are out no longer throw snowballs. They float in the water where they fell. The ice gets bigger to use the room the shore throwers took, but stays one screen (no scrolling).
- **Snow Brawl (new, versus, teams possible):** a platform fighter for up to 10 people, using Smash-style mechanics (damage percent, knockback, knock people off the stage) with our own characters and stages. A hits (direction plus A for up or down, hold A for a big hit), B jumps (a double jump too). Lives, presents with snowballs, and 3 to 4 Christmas stages. The stage grows a little with more people, but the camera follows the middle of the fight so you see most of it.
- **Team scoreboard like Ice Hockey:** every sports or team game (Snow Volleyball, Tug of War, Reindeer Relay, Curling in teams, Snow Fort teams, Snow Brawl teams and other games played in teams) has Hockey's top bar: each team's name in its color, with "(you)" on your own team, its score next to it, and the clock in the middle. See the "top bar" in `games/hockey.c` `draw()`.
- **Character screens show the minis:** every multiplayer character screen (Who are you?, the lobby tiles, the menu cards, the room list) shows the character's mini at double size instead of the big face, and the whole mini is visible above the name label (`ui_face()` in `gfx.c`).

## Added later: music, Settings and one button scheme

- **SELECT turns the music on and off** anywhere in multiplayer (menus, rooms and games), with the same "♪ On/Off" note as single player. It's only for your own Miyoo and is saved on its SD card, like the other multiplayer saves.
- **Settings menu** with music on/off, sound effects on/off, music volume, sound volume, and "Change who you are". It opens from a 4th card on the Multi-player screen and from the START menu (rooms and games). It's saved on the Miyoo's SD card, and it never changes what the others hear or the game state (rollback-safe: sound settings live outside the state).
- **One button scheme on every multiplayer screen:** A OK/choose, B back, START the menu (pause or leave), SELECT music, L/R tabs, Y records or top 5, X filter (the game list's people filter, which used to be SELECT), D-pad move. Records on the Multi-player screen move from SELECT to Y. Every bottom hint line lists the buttons the screen uses, in the same order. What the games do with their buttons stays exactly the same.
- **Ping Pong over Wi-Fi:** a joiner's button guess in `net.c` was wrong whenever the host's row was late (it guessed "let go of everything"). That's fixed, the joiner keeps in step with the host, and during games the input delay leaves only about 1 frame to guess (3 in menus). Adam chose 1 frame.
