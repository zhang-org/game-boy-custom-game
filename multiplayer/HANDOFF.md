# Multiplayer handoff

For the Claude agent that builds this with Adam. Read [decision 0118](../docs/decisions/0118-multiplayer.md) first: it has what Adam decided, the game list and the lobby sizes.

## Where it stands

Built in `park/`: title screen, rooms, lobbies, Party Mode, 26 games (version 14, [0132](../docs/decisions/0132-multiplayer-third-feedback.md): X/Y reach the games, uneven teams with movable CPUs, per-person team results, Find the Elf and Road Crossing are versus, Gingerbread Race is new; version 13, [0130](../docs/decisions/0130-multiplayer-second-feedback.md): Jump Rope taken out, L/R reach the games; version 12, [0129](../docs/decisions/0129-multiplayer-feedback-round.md): 6 taken out, 14 new), teams, and three ways to connect (nearby, home Wi-Fi, far away). Decisions [0119](../docs/decisions/0119-multiplayer-connection.md) [0120](../docs/decisions/0120-multiplayer-other-networks.md) and [0122](../docs/decisions/0122-multiplayer-games-and-menus.md), [0123](../docs/decisions/0123-party-mode-for-ten.md), [0124](../docs/decisions/0124-cpu-players-and-lobby.md), [0125](../docs/decisions/0125-endless-tabs-connection.md), [0127](../docs/decisions/0127-waiting-pausing-records.md) say how. Adam has played version 7 a little, on two Miyoos over a hotspot. [PLAYTEST.md](PLAYTEST.md) is what Adam and Charly should try.

| Folder | What |
|---|---|
| `park/` | The whole thing. `core.c` menus, `room.c` lobby and Party Mode, `net.c` rollback, `link.c` sockets, home Wi-Fi search and relay, `games/*.c`, `wifi.sh` and `far.sh` on the Miyoo, `park.sh` opens it |
| `relay/` | The room code service for far away games |
| `pingpong/`, `core/`, `netplay-test/`, `wifi-test/` | The first two-player version and network measurements. `core/libretro.h` is still used |

- `park/build.sh` builds the card folder (Docker). `park/play.sh 2` opens two windows on the Mac. `park/check.sh NAME` tests one game, `check.sh net` the connection, with lost connections, pauses and random trouble (`ROUNDS=400` for more). `sim.sh` lets bots play (win rates, film strips), `screens.sh` makes pictures of every menu.
- `park/device/session.sh` plays on two real Miyoos by itself over SSH. Raise `PARK_VERSION` in `room.h` whenever the rules or packets change, so different versions refuse each other.
- All of this has only run on a Mac; CLAUDE.md asks for Windows versions too.

**Open problem:** over Adam's iPhone hotspot, two long runs lost the connection after about 10 minutes (10:07 and 10:24). The game code is fine for 25 simulated minutes, so it is probably the Wi-Fi. Since then nearby rooms don't renew their key, and a Miyoo that loses a room keeps trying to get back (0127). Still needed: a 15-minute Nearby run on two Miyoos (`device/session.sh 900 all 0 near`).

**The games in version 14, in one line each** (the full rules are at the top of each `games/*.c`; the list order is `games/list.h`)

Versus:
- **Ping Pong:** 1 against 1, first to 5 points, 2 ahead. Big reach, slow ball early on. The automatic swing waits until the ball is 4 px in front, like Christmas Park (its 0040), but still swings from 9 px if waiting would miss. The server must serve: it waits for ever on purpose.
- **Snow Fort:** Battle Royale from `gba/src/games/snowball.cpp`. Free-for-all or teams (team mates' snowballs miss; team results: team hits on top, each person's hits under it). People who are out aren't drawn at all; their Miyoo follows a teammate or whoever has the most hearts, Left/Right switch who you watch ("Out: watching NAME").
- **Stop the Clock:** seen from the side like Pico Park, one screen. Everyone's button is on the floor (drawn in front of the people; yours has a yellow rim and "you"). Walking onto one presses it: yours stops your clock, someone else's stops theirs. A jumps (also while getting ready); people block each other and you can stand on heads. The clock hides after 4, 3.5, then 3 s. The round ends the moment the clock reaches 0: a clock not stopped by then went over ("over" in red) and scores nothing; only stopped clocks are ranked for 3/2/1. 3 rounds; results show total seconds off. CPUs aim at 0 itself, so about half their rounds go over.
- **Red Light, Santa:** sneak right, let go when the yard turns yellow (a random warning of 0.3 to 1.2 s, then a grace moment); Santa looks for a random time, and 1 turn in 4 is a fake-out ("Ho ho!"). Only real steps get caught. B rings the bell. CPUs miss about 1 warning in 3 (more right after a fake) and get caught about twice a game.
- **Snowball Dodge:** full-screen ice, half as many slower balls. Last one standing.
- **Hot Present:** pass the ticking present before it pops. Four yards (Snowman Garden, Big Tree, Ice Pond, Snow Walls), one per round; the yard grows with more people.
- **Paint the Snow:** cover the most snow in your color. Up to 10, growing field with a camera, teams get a Hockey-style bar. Team results: each person's "spots" (every tile they painted, also ones painted over later).
- **Ice Bumpers:** knock the others off the pond, up to 10. Dash is 70% as strong; people who are out float in a tube. The present's big tube is hard to push, but its dash is weaker and it doesn't knock harder (0132).
- **Cookie Grab:** catch falling cookies (1 point each), dodge coal (-1); land on a head to make them drop one. Up to 10, the village grows with more people. Scores sit in a bar at the bottom, on the snow, so the sky is free (6+ people: one row of shape-and-number panels, clock at the right); watchers keep it at the top. The Finish! ribbon is at the top (`spots[]` in `room.c`). Team results: each person's own cookies.
- **Sled Race:** A jumps, hold A for higher. No snowballs, no flips. Up to 10: everyone has a lane, yours in front; above 4 the lanes get thinner. Results show times.
- **Skate Race:** mash Left and Right one after the other; every switch is a push (faster mashing is faster, levelling off), the same foot twice does nothing ("Other foot!"). No rhythm, no A or B, corners are plain ice. 3 laps on a rink that fits the screen. Results show times.
- **Penguin Slide:** hold A to belly-slide, let go to stop closest to the edge. 5 rounds.
- **Curling:** Up/Down aims, Left/Right picks the curl (strong left, left, straight, right, strong right; the name shows top left), hold A for power, mash B to sweep. The dotted line bends the way the stone will and ends in an arrow. Rings score 3/2/1, closest gets +1. Teams possible.
- **Snow Brawl:** a platform fighter for 10, faster since version 14. Damage %, knockback, 3 lives (2 with 7+). A hits at once (pushes chain, the 3rd is a finisher); Up+A hits up; Down+A in the air is a quick downward swing (no stomp); keep holding A after a hit and aim for a big hit that freezes both for a moment. X/Y jump twice, Up jumps from the ground. B throws a snowball the way you face (tap quick, hold strong; a wait of about 1 s or 1.6 s after, one in the air at a time, only a small push; the snowball in your hand comes back when you can throw). Up+B is the recovery uppercut. L/R shields (shrinks, breaks into a dizzy moment), L/R with Left/Right rolls. You grab the main floor's edge by yourself: X/Y/B jumps up, A climbs with a push. The present gives 10 s of power hits (1.6 times the knockback, gold glow). Each Miyoo's camera follows its own player (or cloud), clamped to the stage, with arrows for people just off the side. Growing stage, teams possible; team results list KOs per person.

- **Find the Elf:** everyone hunts the same poster; the first to press A on the right elf scores and a new poster with a bigger, harder crowd comes up (8 + 2 per poster + people/2 elves, at most 24; from the 3rd some elves walk). First to 3 wins. A wrong elf freezes your cursor for 2 s. No clock: it waits for people. Your cursor is outlined and on top, the others pale. Results: places by elves found, each person's clicks on elves.
- **Road Crossing:** one life each; a sleigh, the water or falling behind puts you out and you watch (the camera follows the leader). When one is left it ends (they cheer). Results: everyone's lanes, farthest first (ties: who stayed in longer). Harder every 12 lanes and the screen speeds up over time, so it always ends. No records.
- **Gingerbread Race:** Christmas Park's Gingerbread Jump as a 1-minute race up the same tower (platforms from the seed). You bounce by yourself, Left/Right steers, off one side back on the other; climbers pass through each other and nobody dies. Highest wins; results in metres. Each Miyoo's camera follows its own climber.

Teams:
- **Ice Hockey:** A passes or pokes from the front, B shoots (hold: hard) or bursts. Rink grows with more people. The pass goes to the nearest teammate in a cone in front of you (shown faintly on your screen while you have the puck), aimed where they're skating to; nobody in the cone: straight ahead. 2:00 games, overtime goals no longer widen. CPUs take open shots and pass to people more often (they press new buttons only every 3rd frame, which is how the game tells people from CPUs: `Hockey.people`). CPU strength is tuned per team size. Uneven teams: the smaller team keeps its bigger elf. Results list each person's goals (own goals don't count).
- **Snow Volleyball:** 1v1 to 3v3 (also uneven, up to 1 v 5) on a court seen from the side like Hockey, moving in all directions, with mini people. The ball has a shadow and a pink ring where it lands. A: bump, set, over (3 touches max); nobody touches twice in a row (a team of one may): who just touched it has a grey ring, the friend it goes to a blinking pink one, "Not twice!". B jumps, B then A by the net spikes, and the D-pad aims the spike. Hold A and let go to serve. CPUs near the ball always hit it. First to 5, 2 ahead, 2:00 clock (then "Next point wins!"). Results list each person's points (the last one on the team to touch it).
- **Tug of War:** mash A to pull, B as the ring closes for a Heave!. Best of 3 rounds, up to 5 against 5. A danger bar on each team's side fills as the bow nears the other team's line. Results: rounds won on top, each person's pulls under it.
- **Reindeer Relay:** mash A to run your leg, A on the green to start fast. With 2 people a reindeer runs the middle leg. Results: the team's time on top ("-" if it didn't finish), each person's speed in km/h under it ("-" for someone who never ran: `OWN_NONE`).

Together:
- **Present Stack:** the 7 four-block shapes, everyone drops into one sleigh. Endless ends the first time anything goes over the top (the how-to says so now).
- **Snowman Defense:** throw snowballs at yetis walking to the snowman. 5 waves; endless too. Normal: more people bring more yetis, a little quicker (up to +12% from 6 people), and above 4 people CPUs get a bit lazier, so 10 is about as hard as 2. Endless is unchanged. Everyone's hits show at the end, on the game's last picture and on the results page, best first.
- **Balance Floe:** walk to keep a tipping ice floe level. A picks up a present (wide reach) and carries it over your head; A again puts it down, walking into Santa's sack puts it in. B is a short dash that can't take you off the floe. No more pushing. A carried present still weighs where you stand. A present next to someone doesn't slide; only a tilt slides one off. Presents by the rim creep back in. More presents land with more people (about 14 with 2, 37 with 10).
- **Cookie Kitchen:** dough, cut, oven, icing, window; B dashes. Orders by color, a bigger kitchen with more people. Each game is one of three kitchens at random, named on a banner at the start: Star Cookies (as before), Gingerbread (gingerbread-man orders: dough + A at a ginger jar first), Two Rooms (gingerbread too; a middle counter splits dough and boards from ovens, icing and window, so things are handed over). The star targets grow with the cooks (Star Cookies 2: 5/9/14, 10: 17/20/24; the other two ask for fewer). A second A on the same spot within 0.4 s does nothing, and dough no longer goes back in the bowl.

Endless only:
- **Ornament Attack:** a Space-Invaders-style block of ornaments; A throws snowballs up, hide from bells behind snow walls.

The inspiration is Pico Park and Mario Party. Borrow mechanics only: levels, art and music must be ours (CLAUDE.md, section 6).

## Rules every game must follow

Rollback copies and replays the game, so any slip makes the Miyoos disagree:
- Whole numbers or fixed point only. No floats, clocks, pointers in the state, or `rand()`. The random seed is in the state.
- `step` uses only the state and everyone's buttons. Which player is "me" changes the picture and sound, never the rules.
- Drawing and sound never write to the state. Sounds are noted in the state and played outside it (see `park/park.h`), so a rollback doesn't cut them off.
- Nothing ends, serves or plays because people do nothing. The room does the pausing and the CPU that stands in (0127): a game only needs `cpu()`, and must go on when `m->here[p]` becomes 0.

- **Results numbers:** set `.shows` (`SHOWS_SCORE`, `SHOWS_NUMBER`, `SHOWS_TIME`, `SHOWS_SECONDS`) and `.unit` in the GameDef, and fill `m->shown[p]` if it isn't the score; or write the text yourself with `.result`. See `park.h`.
- **Team results (0132):** set `.own` (the unit, "goals") and fill `m->own[p]`, each person's own part, bigger is better (`OWN_NONE`: no number, shown "-" and listed last). In teams the results page has a column per team: the team total on top (what `.shows`/`.result` gives, so in teams that must be the team's number, the same for everyone on it; with `SHOWS_NOTHING` and no `.result` the sum of `own`), then everyone, best first. A together game with `.own` (Snowman Defense) lists it at the right of each row, best first. See `park.h`, TEAM RESULTS.
- **Even teams:** `.balance = 1` makes the room add a CPU to the smaller team (and take it away after), for games where uneven teams aren't fair. Only for **random** teams (they start even). Teams chosen by hand stay as chosen, uneven on purpose (0132); every team needs at least one player. A game's own help for the smaller team (Hockey's bigger elf, Cookie Grab's double cookies) stays.
- **Buttons in a game:** `m->held[p]` and `m->pressed[p]` are `uint16_t`: never keep buttons in a `uint8_t`, or X and Y get lost.
- **Unused buttons:** `.unused = BTN_B` (or `BTN_A | BTN_B`) leaves that button out of the Miyoo picture on the how-to page.
- **Bot files** go in `park/build/NAME-bots/`. Don't name a game's own helper `marks()`: room.h already has one.

**Look.** The picture is 240x180, the GBA's 240 pixels plus 20 more rows, scaled in the core to fill 640x480. Copy the GBA game's title, boxes, font, snow, character select, sounds and songs: `gba/src/scenes.cpp`, `sb_ui.cpp`, `sb_text.cpp`, `sb_snow.cpp`.

**Menus.**
- **One button scheme** on every screen (0129): A OK/choose, B back, START the menu (pause or leave), SELECT music on/off, L/R tabs, Y records or a top 5, X the filter (the game list's people), d-pad move. A, B and the d-pad (`held & 63`) reach the room; in a game L, R, X and Y do too (`BTN_L`, `BTN_R`, version 13, 0130; `BTN_X = 256`, `BTN_Y = 512`, version 14, 0132; all of them `GAME_KEYS = 1023`), while in menus L and R stay tabs, X the filter and Y records. After a pause L, R, X and Y are muted like A and B until pressed again. On a how-to page a line starting "X: " or "Y: " gets a button picture, and the little Miyoo shows X and Y while the demo presses them. START becomes `BTN_PAUSE` (1024)/`BTN_GO` (2048; `BTN_TAB` 2048 and `BTN_WISH` 3072 too; Row.in is 16 bits, those codes are never a game's button); core keys are `KEY_X = BTN_X`, `KEY_Y = BTN_Y`, `KEY_START` 1024, `KEY_SELECT` 2048, the others stay in `core.c`. START on the how-to pages opens the START menu too; only the host's held A skips a how-to. The key table is in `retro_run()`.
- **Bottom hint line:** always in the order A, B, X, Y, L/R, START, SELECT, with the same words ("B: Back", "Y: Top 5", "Y: Records", "X: People", "L/R: Tabs", "START: Menu", "B: Who you are"). A hint must be at most 236 pixels: `screens.sh` prints a warning otherwise. When it doesn't fit, leave out L/R (the tab bar shows L and R) or SELECT (Settings says it).
- **SELECT** toggles the music anywhere (`music_key()` in `core.c`) and shows a "♪ On/Off" tag in the bottom right for 75 frames (`music_note()`; `}` is the font's note). Nothing else may use SELECT.
- **Settings** (`draw_settings()`, `settings_keys()` in `core.c`): music on/off, sound effects on/off, music and sound volume (1 to 5, 5 = as loud as before), and "Change who you are". It opens from the 4th card on the Multi-player screen (`SETTINGS`) and from "Settings" in the START menu (`leaving == 5`). It only changes this Miyoo's mixing in `play_sound()`, never the room, so rollback is untouched. In a room, "Change who you are" sends the lobby's own B (`hold = BTN_B`), so it only works in the lobby (otherwise grey: "In the lobby"); opening Settings from the START menu keeps the shared pause as it is. Saved as `who.txt.settings` next to `who.txt` and `who.txt.scores` (lines of "name number", written to `.new` and renamed).
- Going forward starts on the first item; B goes one step back, onto the item you came from. On "Who are you?" in a room, B opens the START menu.
- Holding the D-pad repeats in the menus and the game list in a room (after 24 frames, then every 8), never in a game.
- A press left over from the screen before must not do anything: see `since < 20` in `core.c`, and `readable()` in `room.c` for results and the podium.
- No screen goes on by itself: the how-to, teams, results and podium wait for everyone (`waits()` in `room.c`). What the host decides (START menu, or holding A: `hold_on()`) travels as `Row.order`.
- A guest's game list in the lobby is only on their own Miyoo (`ui_browse`). Just the wish is sent, as one byte (`BTN_WISH`) that says the whole wish, so a repeat or rollback can't undo it.
- A goal is at most 165 pixels wide, so it fits in the lobby (`check.sh NAME` warns).
- **Tabs:** Versus (versus games and TEAMS_CAN games), Teams (every game that can be played in teams), Together, Endless. Find the Elf and Road Crossing are in Versus since version 14; their wins count on the Records page (old endless Road Crossing records stay in the file, not shown).
- **Party Mode (0132):** only versus and team games, never together ones. TEAMS_CAN games (Snow Fort, Snow Brawl, Curling, Paint the Snow, Cookie Grab) are played everyone for themselves; only TEAMS_ALWAYS games in teams (`next_game()`, `team_mode()` in `room.c`).
- **Choosing teams:** CPUs (and people a CPU stands in for) have a grey row and a "CPU" tag. The host moves a red cursor with Up/Down over themselves and the CPUs, and Left/Right moves whoever it is on (`Room.pick`). Hint: "A: Ready  +: Move yourself or a CPU". With 6 or more on a team the rows are closer. The game starts only when both teams have a player ("Each team needs a player!"); if the host goes on without waiting, someone is moved onto the empty team.

## What we measured (two Miyoos, direct link, 2026-12-08)

- RetroArch netplay: 59.7 fps, no gap over 31 ms, never out of step. A press reached the other Miyoo in 19 ms on average, 46 ms at worst.
- Ping Pong uses 19% of one processor core when run alone, scaling included.
- Paper limits: RetroArch allows 16 players, and the Wi-Fi chip probably about 15 connections.

## Things that cost us time

- **Wi-Fi power saving must be off** while playing. On, the link froze 10 to 15 times a minute. `iw` needs Onion's `lib/parasyte` in `LD_LIBRARY_PATH`.
- **Link up only after Onion's MainUI has closed.** It restarts the normal Wi-Fi by itself.
- **Never `kill -9` hostapd.** It leaves `/var/run/hostapd/wlan1` behind, which blocks the next start.
- **Put the normal Wi-Fi back afterwards.** Gift cards have Wi-Fi off, and it should be off again after a game.
- **Starting something over SSH:** write it to `/tmp/cmd_to_run.sh`, then `killall MainUI` (see `netplay-test/start.sh`). The command must not contain `retroarch/cores` or `/mnt/SDCARD/Roms/`, or Onion treats it as a game and turns SSH off.
- **SSH drops while the Miyoos are linked** to each other. Check a new build alone on one Miyoo first (`--max-frames`, and read `/dev/fb0` for a picture).
- **Good players never miss with the GBA's Ping Pong rules.** They were made for playing the computer. See the top of `pingpong/game.c` for the fix, and expect the same in other games.

## Working with Adam

Adam is new to networking, so use plain words. You can't see the Miyoo's screen: after each change, say exactly what to try and what should happen. Both Miyoos must stay identical, and Onion must keep working the way it does now. Keep bot tests short: Adam playtests.

## State on 2026-12-10 (version 14)

Version 14 is built on `adam/mp-feedback-v14` from Adam's third feedback round (decision 0132): X and Y reach the games, CPUs can be moved between teams and teams can be uneven, every team game lists each person's own number under the team's total, Find the Elf and Road Crossing became versus games, Gingerbread Race is new, and the game changes in the list above (Stop the Clock rebuilt from the side, Snow Brawl faster with new buttons and its own camera, Hockey's pass cone, Volleyball's no-double-touch, three kitchens, Floe carrying, Skate Race mashing, Sled Race for 10). Every game passes `check.sh`, `check.sh net` and `screens.sh`, and `build.sh` has no warnings. CPU strength was tuned with bots only. What to try: [PLAYTEST.md](PLAYTEST.md), "New in version 14".

## State on 2026-12-09 (version 13)

Version 13 is built on `adam/mp-feedback` from Adam's second feedback round (decision 0130): L/R reach the games (Snow Brawl's shield and roll), START on a how-to opens the menu, the teams button reads No teams / Random teams / Choose teams, Jump Rope is gone, Snow Volleyball is rebuilt like Mario Party's, and the game changes in the list above. Every game passes `check.sh`, `check.sh net` and `screens.sh`, and `build.sh` has no warnings. CPU strength and the new scaling were tuned with bots only. What to try: [PLAYTEST.md](PLAYTEST.md), "New in version 13".

## State on 2026-12-09, earlier

Version 12 is built on `adam/mp-feedback` from Adam's feedback on every game (decision 0129): CPUs weaker everywhere, simpler games, numbers on the results page, growing maps, and 14 new games (13 from 0129 plus Snow Brawl). Avalanche Run, Gift Vault, Toy Workshop, Roped Together, Giant Snowball and Light Trails were taken out; their records stay in the card's file but aren't shown. Every game passes `check.sh`, `check.sh net` and `screens.sh`, and `build.sh` has no warnings. Nothing of version 12 has been played on a Miyoo yet: CPU strength was tuned with bots only. What to try: [PLAYTEST.md](PLAYTEST.md), "New in version 12".

## State on 2026-12-08, 15:15

- v2.0.0 is the first release with multiplayer: version 11. It is on both of Adam's Miyoos. Charly needs the v2.0.0 card zip (Adam passes it on): older versions can't play with version 11.
- Adam saw pausing and reconnecting work on his Miyoos. The last four changes (Avalanche Run, Toy Workshop, Snow Fort, Gift Vault; end of 0127) have not been played yet. What to try: [PLAYTEST.md](PLAYTEST.md).
- Not tested: reconnecting Far away, far away from two houses, more than two real Miyoos, a new card in Charly's Miyoo, and a room on battery for more than 15 minutes (Onion's sleep timer). The drops after 10 minutes over the hotspot are not explained.

## To do: copy the hotspot fixes to the Miyoos

The fixes in [decision 0128](../docs/decisions/0128-far-away-hotspot.md) are built, but **not on any Miyoo yet** (2026-12-08: Adam's two weren't connected). When Adam says they are on and connected:

1. Turn on both Miyoos and connect them and the Mac to Adam's iPhone hotspot. Keep the phone unlocked.
2. `multiplayer/park/build.sh`, then `multiplayer/park/device/deploy.sh`. The three checksums it prints must be the same.
3. Try Far away on both. Then delete this section.

Until then, Charly should host Far away games. Afterwards Adam can host from the hotspot, also with Charly on v2.0.0. Tested on a Mac through the real relay, with the host's connection changing in the middle of a game; not on a phone network.
