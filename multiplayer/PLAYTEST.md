# Playtest sheet

For Adam and Charly. Bots found what was broken or unfair; only you can tell if it's fun. Write one word per game: **keep**, **fix** or **drop**, and what bothered you.

## First: does it connect?

1. **Nearby** (both in one room): one opens a room, the other joins. Nothing needs Wi-Fi.
2. **Direct** (each at home; called "Far away" before version 25): both Miyoos on Wi-Fi first (Onion's Settings). Whoever opens the room picks Direct and reads out the code.
3. **Park server** (each at home, only when the server is on): like Direct, but the room is on our server. See "New in version 25".
4. Back on the park map, press A at the game cabinet and play **Party Mode** with 3 games.
5. Press START in a room, and leave. Then join again.
6. Short press on POWER in a room: tell Claude what happens. It probably ends the room.

## Alone, with CPUs

Open a room, press A at the game cabinet in front of the tree, choose CPUs and press A on some characters. Then Start.

- Is it clear how to add a CPU, without reading this?
- Which CPUs are too good, too bad or odd? Since version 12 a first-time player should beat a CPU about half the time.
- Now someone else joins and chooses a CPU's character. Does that feel right?

## With two people

| Game | What to judge |
|---|---|
| Ping Pong | Can you return a perfect A serve now? Is it fun when both are good? Is a match to 5 about 1.5 to 2 minutes? (With 3 or more people it's teams since version 24: see "New in version 24".) |
| Snow Fort | Do the dots that show your throw help, or make it too easy? Does the blizzard come too early? |
| Stop the Clock | It's silent on purpose. Tense or dull? Walk onto someone else's button in round 2 or 3: does it stop their clock early, and does their bottom line say who did it? |
| Red Light, Santa | Running against sneaking: is either always better? Is the bell fun? |
| Snowball Dodge | Are the rounds long enough? |
| Hot Present | Do you throw it, or only chase and touch? |
| Paint the Snow | Walking only since version 15 (no throwing). Is it still fun with 2? |
| Ice Bumpers | Dash is 70% as strong now. Too soft? People who are out float in their tube: funny or confusing? |
| Cookie Grab | Every cookie is 1 point, coal -1. Is landing on a head (they drop one) worth doing? |
| Sled Race | No snowballs or flips now. Does holding A for a higher jump feel different enough from a tap? Try it with up to 10 too. |
| Ice Hockey | Passing against shooting. Can you follow the puck (the orange bubble is over whoever has it)? |
| Present Stack | The 7 classic shapes now, goals 10 rows (1-2 people) and 12 (3-4). Too easy or too hard? |

## Later, with four or more

- Can everyone find themselves at once, and say why they were hit?
- How long do the first ones out wait? Do they keep playing (snowballs, clouds), or look away?
- Teams: are 2 against 1 and 3 against 2 fair?
- Hand it to someone who never played, and say nothing. Where do they get stuck?

## New in version 25: the Park server
Decision 0147. A Park server room is played through our server in Chicago, not through anyone's Miyoo. Only for the holidays: someone presses "on" first (the GitHub button, see `docs/park-server-setup.md`).
1. **The tabs:** "Join a room" has four tabs now: Nearby, Home Wi-Fi, Direct (Far away's new name) and Park server, each with one line saying what it is. "Open a room" has the same four. Is each line clear? With the server off, the Park server tab says "The server is off. It runs over the holidays. Try Direct.", and opening a Park server room says the same. Try that first, before the server is on. With the server on, the line says "Best for people in different houses"; if the Miyoo couldn't ask the server (Wi-Fi trouble), it says "Couldn't check the Park server. Check the Wi-Fi, or try Direct."
   **Before copying a new version onto the Miyoos, run the server's button with on again** (it builds the new version). A Miyoo and a server with different versions say "The Park server has a different Christmas Park version. Ask Adam or Charly."
2. **Opening and joining:** turn the server on. Open a Park server room on Miyoo 1: it shows a code, like Direct. Join with Miyoo 2 on the Park server tab with that code. A wrong code says "No room has that code".
3. **Nobody is the host:** open a Park server room on Miyoo 1 and join with Miyoo 2. Both are just people on the park map. START shows "Leave the room" on both, never "Close the room". Leave with Miyoo 1 (who opened it): the room goes on for Miyoo 2.
4. **Ping Pong 1 against 1 with 2 Miyoos:** pick Ping Pong at the cabinet. It's 1 v 1 at once (no CPU, the server takes no place).
5. **Removing the opener:** whoever picked a game can remove anyone in that game, also the one who opened the room. They see "removed" and can join again with the code.
6. **The long run:** Miyoo 1 on a phone's hotspot, Miyoo 2 on home Wi-Fi, 15 minutes of games. Who sees jumps, and how big? Then ask Claude to read the server's log line for that room: "games that differed" should be 0.
7. **Compared with Direct:** the same two Miyoos, the same game, once Direct and once on the Park server. Which feels better? Does it matter who opens the room on Direct, and not on the Park server?

## New in version 24
The park map is the lobby (decision 0145). Only a few things here need more than one Miyoo:
1. **A full room:** with 10 real people in a room (no CPUs), an 11th Miyoo presses "Join a room". It should say the room is full. With 9 people and a CPU, the 10th person takes the CPU's seat (a puff of snow) and gets in. Bots can't test 11 Miyoos, so only you can.
2. **CPU tags in a crowd:** add many CPUs and let them walk round the cabinet. CPUs standing close share one tag ("CPU x2", "CPU x3"), and tags step aside or up so they never cover each other or the cabinet. Is "PLAY" on the cabinet still easy to see? Can you tell who is a CPU?
3. **Ping Pong with 3, 5 and 10 people** (decision 0146): with 3 a CPU joins so it's 2 v 2, with 5 it's 3 v 3. First a pick screen: everyone picks whom on the other team they play, first come (a pick that lost the race is just a miss sound, pick again). Whoever picked the game can hold A to pair the rest. Then every pair plays its own match at once; after yours, Left/Right watches the others. Results: matches won per team, each person's "won 5-3" or "lost 2-5". With 2 people it's still plain 1 v 1.
4. **Curling 2 v 2, someone leaves mid-end:** in 2 v 2 each of you throws 2 stones in a row (R1 B1 R1 B1 R2 B2 R2 B2). Leave with one Miyoo in the middle of an end, also while aiming: the teammate throws the rest.
5. **Snow Brawl Up+B:** on the ground press Up+B, then Up+B again in the air: the second does nothing. You get it back after landing, a hit or the edge grab.
6. **Present Stack's look:** every cell is its own bevelled block with a thick outline round the whole shape, in your color; the "next" preview too. Easy to read?
7. **Snow Volleyball's picture** in the game list is new. Does it look like the game?
8. **Take a break** (decision 0148): START > "Take a break" on the map. You sit on a bench (the others see a small "BREAK" tag over you) and a CPU plays every game for you. Press any button: "NAME is back!" and you stand up. On the how-to, results and podium your hint says "A CPU plays for you  A: I'm back!". Turn the Wi-Fi off and on for a few seconds while on a break: you stay on it. If everyone takes a break, the results wait instead of starting new games. Try it in a game too (START, then "Take a break": the pause lifts, a CPU plays). Whoever has the cabinet open can also put someone on the map on a break (START > "Someone can't play?").
9. **Going on for someone who walked off:** one Miyoo opens the cabinet and then presses nothing. Another walks to the cabinet: after a minute the hint says "Hold A: go on for NAME"; hold A until the green bar is full, and you have the cabinet ("Adam goes on for Charly"). While the picker keeps pressing buttons this never comes, also buttons in START > Settings or Records. The same on the how-to, the teams screen, a pause, the results and Party Mode's pages after 30 seconds without a button from whoever picked the game: everyone sees "Charly can go on", then "Hold A to go on" (on the how-to and teams screen 60 seconds if the boss is ready and also waits for someone slow).
10. **"Don't wait any longer"** on the how-to (or the picker holding A): a CPU now plays for everyone who wasn't ready; they take it back with any button.
11. **The room opener:** you start facing down like everyone else, so your first A throws a snowball. "Close the room" asks again: "This ends the room for everyone.", on No.
12. **Joining and leaving:** the picker leaves during "starts in 3...": the game starts anyway. A room full of people and CPUs while a game is on: a new Miyoo says "Joining after this game..." and gets in on the results. Switch a Miyoo off on the park map and leave it off: after a minute its person vanishes in a puff of snow (on a break: after 10 minutes).
13. **Ping Pong in teams, after your match** (0148): you start out watching the closest match still on; the line over the hint says "Waiting for 2 matches" (Left/Right shows the other tables). Whoever picked the game can, after their own match, hold A ("Hold A: CPUs finish the rest", a green bar): CPUs finish every match still on from the score as it is, and the people at those tables see "A CPU finishes your match". Fair? Is the waiting short enough now?
14. **Ping Pong with 2 people and a CPU:** random teams always put the two of you on opposite sides (2 v 2, each with a CPU), so you can play each other. Ping Pong is on both the Versus and the Teams tab of the game list.
15. **Sounds:** a snowball that hits someone on the park map makes its own thud (a miss still lands softly). The teams screen ("Choose teams") plays the park's song; the game's song starts with the how-to. Does the thud sound like snow?
16. **Curling 2 v 2:** the box at the start of each end says who throws first on each team ("Red: Bo, then Cherry"), and after your first stone you see "You're up again!" instead of "You're next!". Clear who's up?
17. **Small looks:** "NAME joined!" shows in the hint line while the cabinet's menu or the game list is open (it no longer covers the top row); the "3, 2, 1" over Ping Pong's pick screen sits on its bottom line instead of over the names; Snow Volleyball's news line ("CPU plays for...") goes under its banner; the Snow Brawl how-to says "Up+B: Fly (once)" (and "B: Throw" moved to the first line).

## Listen

Nobody has heard the new songs and sounds yet. Which ones are too loud, ugly or annoying? Least sure: the crowd's cheer and "aww", and the rumbles.

## New in version 8
1. **Endless:** in the game list press R until Endless. Play Present Stack and Snowball Dodge. Does each get hard at a nice pace? Also try one alone (no CPUs).
2. **High scores:** after a run, is the top 5 right on both Miyoos? On the Multi-player menu, Y shows them all.
3. **Direct** (was Far away): the code is 4 numbers. Play Snow Fort as the one who joined. Do people still jump around? Do your buttons feel slow? Do the bars match how it feels?
4. **Single-player:** choosing it opens the game at once, never RetroArch's menu. In the game: START, Settings, Multi-player. It must open within about 7 seconds, and your progress must still be there afterwards.

## New in version 9 to 11
1. **Menus:** hold the D-pad in the game list and on the code screen. Is the speed right?
2. **"Who are you?" in a room:** B now opens the menu to leave. Closing that menu with B must not give up your character.
3. **Results:** keep tapping A when a game ends. Can everyone still read the points? After any game, A on Start! plays it again.
4. **Paint the Snow and Hot Present:** walk diagonally, let go, and throw. It should go diagonally.
5. **Nothing happens by itself:** in Ping Pong with 2 people, don't serve for 2 minutes. It should just wait.
6. **START in a game** pauses it for both. The other one sees who paused. Try it while holding A for a smash, as the host and as the one who joined.
7. **Lost connection:** walk far away with one Miyoo, or turn it off in the middle of a game. After 2 seconds the other one says "Waiting for...". Come back (after turning it off: join the same room again). You should have your place and score, after 3-2-1. Too fast, too slow, too often?
8. **The third time in one game** a CPU plays for you until you are back. Is it clear who is played by a CPU?
9. **The boss's START menu** (since version 24 the boss is whoever picked the game, not the one who opened the room): "Someone can't play?" is only there in a game, from the 3-2-1 to the results. Try all three choices. Are the words clear?
10. **Results:** since version 24 only the boss chooses; everyone else just waits. Annoying or nice?
11. **Records:** Y on the Multi-player menu (SELECT before version 12), then L and R: endless games and wins. Y shows the top 5 in the game list and the lobby.
12. **Wishes:** while someone else is at the game cabinet, press A at it too (or START, Games), look through the games and press A on one. Does the picker see your face on it, and "Wish:" at the top of the cabinet's menu? Press A again to take it back.
13. **Holding A:** as the boss (whoever picked the game), be ready on a how-to while the other one isn't, then hold A. A bar fills and it asks if you're sure. Is 1.5 seconds right?
14. **CPUs:** go Up to the characters, press R, then L.
15. **Room code:** A goes to the next number. Does it feel natural?
16. **Leave a room and press "Join a room":** the cursor should go to that room by itself.
17. **Snow Fort with two people:** 5 hearts each. Long enough, or too long?

## New in version 12
This section and the next are history: Find the Elf (item 23 and v13 item 11) and Road Crossing (item 25 and v13 item 12) work differently since version 14, see the end.

Everything below was tuned with bots only. **The big question for every game: does a first-time player beat a CPU about half the time?** Say "too strong" or "too weak" per game. Also: on the how-to page, games that don't use B (or A) no longer show that button.

**Changed games**
1. **Stop the Clock:** everyone stands on their own colored button. The clock hides after about 4 s, then 3.5, then 3. Walk to someone else's button and press A to stop their clock early. Results show "x.xx s off", never more than 5 s a round.
2. **Red Light, Santa:** hold Right, let go when the yard turns yellow. You should never be caught after letting go or for pressing B. Some CPUs start fast, some slow; now and then one walks into the warning and gets a snowball.
3. **Snowball Dodge:** calmer, fewer balls, the ice fills the screen. Endless alone: does it get hard too late?
4. **Hot Present:** a new yard every round (name at the top). With 5+ people the yard is bigger than the screen; faces at the edge show where the others are. Nobody shows "0 rounds" on the results.
5. **Paint the Snow:** try 10 people (CPUs) and teams. In teams the top bar says "Red"/"Blue", "(you)" and each team's %.
6. **Ice Bumpers:** up to 10. Fall in: you splash, then bob in your tube. With 10, do the tubes pile up at the top?
7. **Cookie Grab:** up to 10, the village grows and scrolls. At most 3 faces on each edge. Against 1 CPU you should win about half.
8. **Sled Race:** B does nothing. Results: winner's time, then "+0.85 s" gaps.
9. **Ice Hockey:** with the puck, A passes, B shoots (hold for hard). Without it, A pokes from the front only (never from behind), B is a short burst that knocks nobody over. Try 5 against 5.
10. **Ping Pong:** first to 4. Just pushing returns without charging: do you beat the CPU about half the time?
11. **Snow Fort:** host picks teams (Random or Choose). Your team's snowballs fly through you. Out? Your cloud does nothing now.
12. **Present Stack:** new shapes (the 7 classic ones); endless still ends the first time anything goes over the top.

**New games**
13. **Snow Brawl** (Versus, up to 10): A hits, hold A for a big hit, B jumps twice, Up+A flies you back up, Down+A stomps. Presents give a snowball. Does it feel like a fighter? Can you find yourself with 10? Does the CPU fight back but still fall sometimes?
14. **Skate Race:** Left/Right in the green part of the bar, hold A in the lilac corners. Is a race about 50 s? With 10, do skaters step aside to pass?
15. **Penguin Slide:** hold A to slide, let go to stop just before the red line. With 10, are the 13-pixel lanes still readable?
16. **Curling:** aim with Up/Down, hold A and let go when the ring is on the middle, mash B to sweep. Do nothing on your turn: "Too slow!" after 12 s.
17. **Snow Volleyball** (Teams): walk under the ring; the ball bounces off your head. A by the net: spike. It waits for the server's A.
18. **Tug of War** (Teams): mash A, B when the ring closes. Mashing fast and steady should give about the same "pulls" on the results.
19. **Reindeer Relay** (Teams): mash A, press A when your teammate is on the green. With 2 people a reindeer runs the middle leg.
20. **Snowman Defense** (Together): hold A to keep throwing at yetis. Does a CPU partner actually help?
21. **Balance Floe** (Together): standing still should lose presents; walking to the high side and pushing presents into the sack should win 2-3 stars.
22. **Cookie Kitchen** (Together): only 3 tickets at first, more every 15 s. Is the order of steps clear without reading?
23. **Find the Elf** (Together): are the hats and things in their hands easy to tell apart on the Miyoo, even at level 5 with 10 people?
24. **Ornament Attack** (Endless): hide from the bells behind the walls. Does a CPU help without carrying the game?
25. **Road Crossing** (Endless): a first-timer should reach about 30 to 50 lanes. Put the Miyoo down while CPUs play: after 3 s you stop costing hearts.

**Music, Settings and buttons**
- **SELECT** anywhere (menus, lobby, in a game): the music stops or starts, and a small "♪ Off"/"♪ On" tag shows for about a second, in the bottom line left of the hints, or at the top right when the hints are too wide. The game itself must not notice: SELECT in the middle of Ping Pong does nothing to your paddle. Only your Miyoo goes quiet.
- **Settings:** the 4th card on the Multi-player screen, and "Settings" in the START menu in a room or a game. Try music off, sound effects off, and both volumes (Left/Right, or A for louder). Turn the Miyoo off and on: the settings must still be there.
- **Settings in a game:** START (the game pauses for everyone and says who paused), Settings, change the volume, B, then START: the game goes on with the 3-2-1 as before. "Change who you are" is grey there ("In the lobby").
- **Settings in the lobby:** "Change who you are" puts you on "Who are you?", like B does.
- **Buttons:** Records moved from SELECT to Y on the Multi-player screen. In the game list before hosting, X changes how many people (it was SELECT). Every bottom line lists A first, then B, then X, Y, L/R, START. Does any hint run off the screen?

**Records:** Y on the Multi-player menu: old records of removed games (Avalanche Run, Gift Vault...) are not shown, but must not break anything.

## New in version 13
From Adam's second feedback round (decision 0130). Again tuned with bots only: say "too strong" or "too weak" for the CPUs, and "too easy" or "too hard" for the Together games with many people.

**Menus and buttons**
1. **START on a how-to page** opens the START menu (Settings, Back to the park...), and no longer skips. The bottom line says "A: Next  START: Menu". Whoever picked the game (the boss) still skips by holding A.
2. **Teams button** in the game cabinet's menu: press A on it a few times. It reads "No teams", "Random teams", "Choose teams", and all four buttons stay on the screen.
3. **Jump Rope** is gone from the game list.

**Games**
4. **Red Light, Santa:** the yellow warning is sometimes long, sometimes very short (0.3 to 1.2 s), and Santa looks for a random time. About 1 turn in 4 he fakes it: the bar runs out, he turns back and says "Ho ho!". 1 against 1 CPU you should win about half the time; against 4 CPUs now and then. CPUs still get caught sometimes, especially just after a fake.
5. **Snow Brawl** (uses L and R now):
   - Tap A three times on someone: "2 hits!", "3 hits!", and the 3rd sends them further.
   - Hold A until the arrow shows, hold Up and let go: they fly up. In the air, hold Down: a spike. A big hit freezes both of you for a moment.
   - Hold L or R: a bubble that shrinks. Hits on it do no damage. Hold it about 4 s and it breaks: stars, 1.5 s without control.
   - L or R plus Left/Right: a roll that hits miss.
   - Get knocked off next to the floor: you hang on the edge ("B: Jump up  A: Climb"). Down lets go; after 5 s you let go by yourself.
   - With 10 people: can you still tell who shields or hangs? Is it something you can get good at?
6. **Cookie Grab:** the scores and clock are in a strip at the bottom, under everyone's feet. Nothing falling is hidden; "Finish!" shows at the top. Try 2 and 10 people.
7. **Snow Volleyball** (rebuilt, 1v1 to 3v3): hold A and let go to serve (longer is deeper). Run under the pink ring (Up and Down work too) and press A when your ring turns yellow: "Bump!", "Set!", "Over!". When a set comes down by the net, B to jump, then A: "Spike!". First to 5, 2 ahead. Is the thin net easy to see? With 6, can you find yourself?
8. **Snowman Defense** (normal): with 2 people it's as before. With 1 or 2 people plus CPUs filling 10 seats, it should end around 2 stars, not an easy 3. Endless is unchanged.
9. **Balance Floe:** walk straight at a present: it goes in front of you and glides into the sack easily. Walking out to the edge with it, you stop behind it and it never falls in because of you. With 6 to 10 people more presents land; it should feel about as hard as with 2.
10. **Cookie Kitchen:** with 2 people the target is still 0/5. With 8 to 10 it starts at 0/16 or 0/17. Are stars reachable but not automatic?
11. **Find the Elf:** with 2 people 30 s as before. With 10 people the clock starts at 22 s and level 1 has 17 elves. Does a big group still have to look?
12. **Road Crossing** (3 or more): lose all the hearts and let two people get hit. Their faces wait at the top, the first one with a yellow ring. At the next heart lane the first one out comes back ("NAME is back!"), and the ring moves on. With nobody out, it's "A heart back!".
13. **Snow Fort:** get knocked out early with 5 or more people. No clouds anywhere. After a second the camera follows someone ("Out: watching NAME"), and Left/Right go through everyone still in. Nothing in the fight reacts to your presses.

## New in version 15
From Adam's fourth feedback round (decision 0134). Tuned with bots only again: for the CPUs say "too strong" or "too weak" (a first-timer should win about half), and "keep", "fix" or "drop" for every changed game. Nothing has run on a Miyoo yet.

**Menus**
1. **Play again:** finish any single game (not Party Mode). In the bottom line the boss (whoever picked the game, since version 24) has "Play again" and "Back to the park": Left/Right picks, A asks a second time ("This is for everyone."), A again chooses, B takes it back. It starts on Play again. Only the boss chooses; everyone else sees "Next: ..." with the boss's choice and presses nothing. Play again starts the same game at the how-to, with the same people, CPUs and teams (also the CPU that evened the teams). Next time the choice is already on Play again.
2. **Skip by holding A:** on a how-to, teams or results page, whoever picked the game (the host before version 24) holds A until the green bar is full: it goes on at once, no "are you sure?". (START, "Don't wait any longer" still asks.)
3. **Button delay:** on Direct, the Park server or a slow hotspot, the games below that judge timing (Ping Pong, Stop the Clock, Curling, Volleyball) should feel as on one Miyoo. Snow Brawl doesn't correct for it: say if it feels slow.

**Versus**
4. **Ping Pong** (1 v 1; for 3 or more see "New in version 24"):
   - It is in Christmas Park's arena now: dark TV hall, banner, your names on the bar at the top, a LIVE light that blinks, camera flashes in the far stands, the family on the side stands, one filming behind the TV camera bottom right.
   - Stand still where a plain ball comes: the automatic swing comes just before the ball reaches you, later than before, also far left and far right. Does it feel like Christmas Park's?
   - Hold A as the ball passes: "Too late! Weak return" only once it is clearly past you.
   - Walk to the bottom left next to the score panel: the panel stays on top of you.
   - Over a slow connection, let go of A exactly as the ball arrives: "PERFECT SMASH!" or "Smash!", not "Late". Let go of the serve bar in the red box: "Perfect serve!".
5. **Stop the Clock:**
   - The buttons are small, smaller than a person, and press flat with white click lines when someone stands on one. You start right next to your own. How-to line 2 is "A: Jump over buttons".
   - Jump over a button: nothing. Land on it: it presses.
   - With 6 or more (CPUs count): a wooden shelf across the middle holds half the buttons. Green pads at the left and right of the room throw you up onto it (green dots show the arc). Walk off its edge to get down; you can also jump up through it from below. In round 2 the ready line says "Green pads launch you up top!". Too crowded with 10?
   - Rules as before: 3 rounds, 3/2/1, not stopped by 0 gets nothing.
6. **Snow Brawl** (like Smash), 1 against 1 with a CPU, then 4 or more:
   - Tap A: quick jabs, the 3rd in a row is a finisher. Hold A alone: only one jab, never a charge.
   - Hold Right, then A: a forward tilt. Hold Up, then A: a hit in an arc over your head. Hold Down, then A: a low kick.
   - Let go of the d-pad, then press Right and A together: a forward smash. Keep holding A: crouch, meter and arrow; it swings when you let go or when full. Up+A together: up smash; Down+A together hits both sides.
   - In the air: A alone hits all round you, Right/Up/Down with A the forward, up and down aerials. Do they reach farther than before?
   - Up on the d-pad no longer jumps; X or Y jumps (twice). Up+B lifts you clearly higher than a jump, once per time in the air, also from the ground; you get it back after landing, a hit or the edge grab (version 24).
   - B throws at once; you can throw again soon, but never two of yours in the air.
   - Hit someone: their percent pops up big next to them, on your screen. Get hit: your own percent pops up.
   - Down on a thin platform drops through.
   - The how-to no longer mentions shield (L/R) and roll; they still work.
7. **Curling** (like real curling), 1 v 1, then 2 v 2:
   - Only on the Teams tab now, at most 4 people. With 3 a CPU joins so it's 2 v 2; the teams button is gone (always random, even teams).
   - Only red and blue stones, yours with a white ring. 2 ends of 8 stones, the teams taking turns; in 2 v 2 each of you throws 2 stones in a row (R1 B1 R1 B1 R2 B2 R2 B2). Dots in the bottom bar show the stones left.
   - The box at each end's start: "End 1 of 2", then who throws last.
   - Left/Right: 7 curls, Very strong left to Very strong right. The power marker moves slower.
   - Scoring: a white circle through the other team's best stone, "+1" on each of yours inside it, "Charly: 2 points!", "A tie: no points" or "Nobody in the rings". Next end the team that didn't score throws last.
8. **Skate Race:** 2 laps now (the counter shows 1/2).
9. **Ice Bumpers:** the results number is how many people each one knocked in (gave the last hit), not wins.
10. **Road Crossing:** get one person out after a few lanes while the other has fewer. The last one keeps going: a gold dashed line across the road, "Beat N lanes!" (the others see "NAME: beat N lanes!"). Hop past it: it ends at once, "You beat it!", one lane ahead. Get hit first: "NAME got the farthest!". If the last one is already farthest it ends as before.
11. **Paint the Snow:** A and B do nothing; no snowballs, nobody covered in paint. Walking paints; the star, skates, presents and the present rain still work. The how-to shows only the d-pad. In teams (3 v 2) the 2 have a wider brush: fair?
12. **Gingerbread Race:** your height when time runs out counts, not the highest you got. A fall at the end costs you.

**Teams**
13. **Ice Hockey:**
    - Games are 3:00.
    - No cone. With the puck, the teammate A would pass to gets a green ring under them (your screen only); A passes to them.
    - Whoever has the puck has an orange bubble with a puck above them, on every Miyoo.
    - 1 v 1 against a CPU: wrestle for the puck at the boards for a while. It should no longer keep going back to "Face-off". Still about even?
14. **Snow Volleyball** (like Mario Party), 1 v 1 against a CPU, then 3 v 3:
    - Serve: A tosses the ball up, A again hits it. At the very top (the ball glows yellow): a fast "Power serve!"; earlier: a high lob. The d-pad moves the pink ring in the other court during the toss.
    - Receiving a plain serve near the ring should be easy.
    - Passing: run under the pink ring, A as it comes down. Pressing a little early still hits.
    - Spike: B jumps by the net, the d-pad moves a pink aim ring on their side (everyone sees it), A spikes exactly there. Aim it outside the lines: "Out!" and the point goes to the other team.
    - CPUs almost always pass a ball that comes straight to them (not a spike).
    - Tell us: about half against the CPU in 1 v 1? Too many CPU spikes? Do points end in rallies, not on serves?
15. **Reindeer Relay:** under each team's time everyone shows their leg's time, "5.4 s", fastest first; "-" for someone who never ran. With 2 people your number is both your legs together.

**Together**
16. **Balance Floe:** the floe tips noticeably more from the same weight. Still chill, 2 or 3 stars reachable? Try 2, 4 and 10.
17. **Cookie Kitchen:** walk into a counter, also diagonally: you stop instead of sliding along it, but still get round corners and into doorways easily.

**Endless**
18. **Ornament Attack:** on your own screen a dotted gold line rises from you with a ring on the ornament you'd hit; your snowballs are gold, the others' white. The ornaments start right under the top line. In Party Mode later waves start only a little lower.

**Audit fixes** (small things found after the round; say if any looks wrong)
- Title screen: the snow below the menu box keeps its diagonal pattern instead of turning into vertical stripes.
- Play again after someone left or joined on the results: random teams are evened out again (no more 1 v 2 Curling or Volleyball). If too few are left during the how-to or 3, 2, 1, everyone goes back to the lobby ("Not enough people left").
- The yellow news line ("CPU plays for Adam") sits under the top line, so scores and the clock stay visible. In 3, 2, 1 the "You are RED/BLUE" tag no longer covers Curling's or Volleyball's own text.
- The "Finish!" ribbon sits on the ice in Curling (the score bar stays readable) and at the top of the rink in Skate Race (the pack at the line stays visible).
- After an endless run, "Good try! Once more?" and "Top 5" have a dark band behind them.
- Teams screen and team results with 9 or 10: faces no longer overlap. In-game Settings skips the grey "Change who you are" line.
- Stop the Clock: every time can be read after a round (the "+3"s no longer cover them); the results say "4 pts 13.05 s off" with 6 or more, so the order makes sense.
- Penguin Slide: your lane is tinted gold. Skate Race: you have a yellow outline and are drawn on top. Sled Race: with 7 or more the sleds stand in a slanted line, not a pile. Cookie Grab: you are drawn on top.
- Hot Present results: the winner says "Last in!" instead of the same "5 rounds" as second place.
- Paint the Snow with 9 or 10: the counting box fits on screen. Present Stack: the goal is shorter ("Fill rows with presents"), "Next" no longer touches the wall.
- Defense: "Wave N" no longer covers the top bar. Cookie Kitchen: the top message is centred between stars and clock; people walk on top of the opening boxes.
- Ornament Attack and Balance Floe: nothing shows through the top bar; "Tipping!" is on a dark box.
- Tug of War: on a slow connection a Heave! press is judged by when you pressed (like Volleyball). Snow Brawl: "Knock them off!" shows under the stage, not where people drop in.
- Reindeer Relay: someone watching no longer sees "You!" on the reindeer's lane. Volleyball: "Bump!" and the others float over whoever said them.

**Christmas Park (single-player)**
19. **Ping Pong** in the rec hall (the room with the tree): the presents under the tree are four wrapped boxes now (blue, white, green, gold) with ribbons and bows. The tree lights still twinkle above them, no tile has wrong colors, and switching rooms and back still looks right.

## New in version 14
From Adam's third feedback round (decision 0132). Again tuned with bots only: say "too strong" or "too weak" for the CPUs (a first-timer should win about half), and "keep", "fix" or "drop" for every changed game.

**Teams and results**
1. **Choosing teams:** host Ice Hockey, press A on the teams button until "Choose teams", add some CPUs. CPUs have a grey row and "CPU". Up/Down moves the red frame onto a CPU (or yourself), Left/Right moves it to the other team. Try 1 against 4: it starts with no extra CPU. Put everyone on one team: "Each team needs a player!".
2. **Team results:** after any team game each team has a column: the team's total on top, then everyone with their own number, best first (goals, points, pulls, cookies, spots, KOs, hits, km/h). Try 5 v 5 and 1 v 4. Can you read it?
3. **Snow Fort in teams:** pick it from the Teams tab with exactly 3 people, Choose teams, play, and check the results show everyone's hits under the team's total. In Party Mode it is everyone for themselves.
4. **X and Y** work in games now (Snow Brawl jumps). Pause with START in the middle of a jump: after the 3-2-1 a held X does nothing until pressed again.

**Games**
5. **Stop the Clock** (rebuilt, seen from the side): with 10 (CPUs are fine), find your button in the get-ready picture (yellow rim and "you"), hop with A without moving. Step on your button a little before 0: the round ends the moment the hidden clock reaches 0, and anyone not stopped shows "over" in red and gets nothing ("Too late: you went over 0!"). Have someone walk onto your button early: "You were 9.66 seconds off", the real time. The how-to demo shows one person going over.
6. **Snow Brawl** (faster): tap A next to someone, the hit comes at once; Up+A on the ground hits up without jumping. X jumps, Y double jumps, Up on the ground jumps. In the air mash A and Down+A: you keep falling normally (no stomp). Tap B for a quick snowball, hold B for a strong one; the snowball in your hand comes back after about 1 s, mashing doesn't throw more, and they only push a little. Off the side: double jump, then Up+B flies you back (higher than the old Up+A). On the edge X jumps up. Hold A after a hit, aim Up, let go: a big hit. The present: a gold glow for 10 s, "Power hits!". The camera keeps you on screen (also on the cloud), with small colored arrows for people just off the side.
7. **Ice Hockey:** with the puck you see a faint cone in front of you; A passes to the teammate in it (white ring), aimed where they're skating to; nobody in it: straight ahead. Games are 2:00, overtime goals no longer widen. You plus 2 CPUs against 3 CPUs: your CPU teammates should pass to you clearly more often than to each other. 1 v 1 against a CPU should feel about even.
8. **Snow Volleyball:** smaller people. Bump it: your ring turns grey, a friend's ring blinks pink; A again near the ball: "Not twice!" (alone on a team you may touch it again). Spike with the D-pad held: toward them lands deep, back lands short, Up/Down pick the line. A CPU the ball passes close to always hits it. Try 1 v 4.
9. **Tug of War:** a bar under the top bar on each side fills as the bow nears the other team's line, blinking near the end.
10. **Snowman Defense:** at the end everyone's hits show on the game's last picture and on the results page, best first.
11. **Reindeer Relay:** results show the team's time (or "-"), and everyone's speed in km/h ("-" for someone who never ran).
12. **Balance Floe:** next to a present press A: it goes over your head. Walk into the red sack: it goes in. A again puts it down in front of you. B is a short dash with colored lines; it stops at the rim. Pushing presents is gone.
13. **Cookie Kitchen:** play a few times, the kitchen is random and named on a banner at the start. B dashes (half a second before the next). Gingerbread: take dough, A at a ginger jar (it turns brown), then cut, bake, ice, hand in. Two Rooms: grey counters split the room; hand things over the middle (the free counters blink). Put a cookie in an oven and tap A again fast: it stays in. Are the stars too easy or too hard, especially Two Rooms with 2 people?
14. **Find the Elf** (now Versus): everyone hunts the same poster. Your cursor is bold and on top, the others pale. A wrong elf freezes your cursor about 2 s. The first to find it scores and a bigger crowd comes; first to 3 wins. Leave it alone: no clock, it just waits. Results: each person's clicks, places by elves found.
15. **Road Crossing** (now Versus): one life. Get hit: "You're out! N lanes" (1 lane: "1 lane"), then "Out: watch the others", your face at the top gets a red X and the camera follows the leader. When one is left: "NAME is the last one!". Results: everyone's lanes, farthest first. 1 v 1 against a CPU lasts about 15 to 30 s: too short? The last one standing can finish below someone who went out farther: odd or fine?
16. **Sled Race** with 6 to 10: everyone has a lane, yours in front, the back ones below the top bar; your place shows past 4th ("8th!"). With 2 to 4 it looks as before.
17. **Skate Race:** mash Left, Right, Left, Right. Same direction twice: "Other foot!". No button in the corners. The how-to Miyoo shows no A or B.
18. **Curling:** after aiming with Up/Down, Left/Right picks the curl (the name shows top left, each step ticks). The dotted line bends and ends in an arrow; the stone bends that way. The next player still sees "You're next!".
19. **Red Light, Santa:** CPUs get caught about twice a game now.
20. **Ping Pong:** the automatic swing comes later (the ball 4 px in front, like Christmas Park). Does it feel right, and do you still beat the CPU about half the time?
21. **Present Stack** endless how-to: "Over the top once: it ends!".
22. **Ice Bumpers:** the present's big tube is still hard to push, but its dash is weaker.
23. **Gingerbread Race** (new, Versus): bounce up the same tower for a minute, Left/Right steers, off one side back on the other. Highest wins. Fun? Fair against CPUs?
