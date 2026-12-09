# Multiplayer handoff

For the Claude agent that builds this with Adam. Read [decision 0118](../docs/decisions/0118-multiplayer.md) first: it has what Adam decided, the game list and the lobby sizes.

## Where it stands

Built in `park/`: title screen, rooms, lobbies, Party Mode, 26 games (version 12, [0129](../docs/decisions/0129-multiplayer-feedback-round.md): 6 taken out, 14 new), teams, and three ways to connect (nearby, home Wi-Fi, far away). Decisions [0119](../docs/decisions/0119-multiplayer-connection.md) [0120](../docs/decisions/0120-multiplayer-other-networks.md) and [0122](../docs/decisions/0122-multiplayer-games-and-menus.md), [0123](../docs/decisions/0123-party-mode-for-ten.md), [0124](../docs/decisions/0124-cpu-players-and-lobby.md), [0125](../docs/decisions/0125-endless-tabs-connection.md), [0127](../docs/decisions/0127-waiting-pausing-records.md) say how. Adam has played version 7 a little, on two Miyoos over a hotspot. [PLAYTEST.md](PLAYTEST.md) is what Adam and Charly should try.

| Folder | What |
|---|---|
| `park/` | The whole thing. `core.c` menus, `room.c` lobby and Party Mode, `net.c` rollback, `link.c` sockets, home Wi-Fi search and relay, `games/*.c`, `wifi.sh` and `far.sh` on the Miyoo, `park.sh` opens it |
| `relay/` | The room code service for far away games |
| `pingpong/`, `core/`, `netplay-test/`, `wifi-test/` | The first two-player version and network measurements. `core/libretro.h` is still used |

- `park/build.sh` builds the card folder (Docker). `park/play.sh 2` opens two windows on the Mac. `park/check.sh NAME` tests one game, `check.sh net` the connection, with lost connections, pauses and random trouble (`ROUNDS=400` for more). `sim.sh` lets bots play (win rates, film strips), `screens.sh` makes pictures of every menu.
- `park/device/session.sh` plays on two real Miyoos by itself over SSH. Raise `PARK_VERSION` in `room.h` whenever the rules or packets change, so different versions refuse each other.
- All of this has only run on a Mac; CLAUDE.md asks for Windows versions too.

**Open problem:** over Adam's iPhone hotspot, two long runs lost the connection after about 10 minutes (10:07 and 10:24). The game code is fine for 25 simulated minutes, so it is probably the Wi-Fi. Since then nearby rooms don't renew their key, and a Miyoo that loses a room keeps trying to get back (0127). Still needed: a 15-minute Nearby run on two Miyoos (`device/session.sh 900 all 0 near`).

**The games in version 12, in one line each** (the full rules are at the top of each `games/*.c`; the list order is `games/list.h`)

Versus:
- **Ping Pong:** 1 against 1, first to 5 points, 2 ahead. Big reach, slow ball early on. The server must serve: it waits for ever on purpose.
- **Snow Fort:** Battle Royale from `gba/src/games/snowball.cpp`. Free-for-all or teams (team mates' snowballs miss). People who are out fly a harmless cloud.
- **Stop the Clock:** everyone has a floor button. The clock hides after 4, 3.5, then 3 s; A on your button stops your clock near 0, A on someone else's stops theirs early. 3 rounds; results show total seconds off.
- **Red Light, Santa:** sneak right, let go when the yard turns yellow (1 s warning, then a grace moment). Only real steps get caught. B rings the bell.
- **Snowball Dodge:** full-screen ice, half as many slower balls. Last one standing.
- **Hot Present:** pass the ticking present before it pops. Four yards (Snowman Garden, Big Tree, Ice Pond, Snow Walls), one per round; the yard grows with more people.
- **Paint the Snow:** cover the most snow in your color. Up to 10, growing field with a camera, teams get a Hockey-style bar.
- **Ice Bumpers:** knock the others off the pond, up to 10. Dash is 70% as strong; people who are out float in a tube.
- **Cookie Grab:** catch falling cookies (1 point each), dodge coal (-1); land on a head to make them drop one. Up to 10, the village grows with more people.
- **Sled Race:** A jumps, hold A for higher. No snowballs, no flips. Results show times.
- **Skate Race:** Left/Right in rhythm, hold A in the corners. 3 laps on a rink that fits the screen. Results show times.
- **Penguin Slide:** hold A to belly-slide, let go to stop closest to the edge. 5 rounds.
- **Curling:** aim, hold A for power, mash B to sweep. Rings score 3/2/1, closest gets +1. Teams possible.
- **Snow Brawl:** a platform fighter for 10. Damage %, knockback, 3 lives (2 with 7+). A hits (hold for a big hit), B jumps twice, Up+A flies up. Growing stage, teams possible.

Teams:
- **Ice Hockey:** A passes or pokes from the front, B shoots (hold: hard) or bursts. Rink grows with more people.
- **Snow Volleyball:** up to 2 against 2. The ball bounces off your head by itself; A jumps, by the net a spike. First to 7.
- **Tug of War:** mash A to pull, B as the ring closes for a Heave!. Best of 3 rounds, up to 5 against 5.
- **Reindeer Relay:** mash A to run your leg, A on the green to start fast. With 2 people a reindeer runs the middle leg.

Together:
- **Present Stack:** the 7 four-block shapes, everyone drops into one sleigh. Endless ends the first time anything goes over the top.
- **Snowman Defense:** throw snowballs at yetis walking to the snowman. 5 waves; endless too.
- **Jump Rope:** A jumps the rope together; everyone must clear it. Idle people rest instead of tripping. Endless too.
- **Balance Floe:** walk to keep a tipping ice floe level, push presents into Santa's sack.
- **Cookie Kitchen:** dough, cut, oven, icing, window. Orders by color, a bigger kitchen with more people.
- **Find the Elf:** everyone moves a cursor and presses A on the elf on the poster. A wrong one costs 2 s.

Endless only:
- **Ornament Attack:** a Space-Invaders-style block of ornaments; A throws snowballs up, hide from bells behind snow walls.
- **Road Crossing:** hop across sleigh roads and icy rivers together, sharing hearts. Idle people cost no hearts.

The inspiration is Pico Park and Mario Party. Borrow mechanics only: levels, art and music must be ours (CLAUDE.md, section 6).

## Rules every game must follow

Rollback copies and replays the game, so any slip makes the Miyoos disagree:
- Whole numbers or fixed point only. No floats, clocks, pointers in the state, or `rand()`. The random seed is in the state.
- `step` uses only the state and everyone's buttons. Which player is "me" changes the picture and sound, never the rules.
- Drawing and sound never write to the state. Sounds are noted in the state and played outside it (see `park/park.h`), so a rollback doesn't cut them off.
- Nothing ends, serves or plays because people do nothing. The room does the pausing and the CPU that stands in (0127): a game only needs `cpu()`, and must go on when `m->here[p]` becomes 0.

- **Results numbers:** set `.shows` (`SHOWS_SCORE`, `SHOWS_NUMBER`, `SHOWS_TIME`, `SHOWS_SECONDS`) and `.unit` in the GameDef, and fill `m->shown[p]` if it isn't the score; or write the text yourself with `.result`. See `park.h`.
- **Even teams:** `.balance = 1` makes the room add a CPU to the smaller team (and take it away after), for games where uneven teams aren't fair.
- **Unused buttons:** `.unused = BTN_B` (or `BTN_A | BTN_B`) leaves that button out of the Miyoo picture on the how-to page.
- **Bot files** go in `park/build/NAME-bots/`. Don't name a game's own helper `marks()`: room.h already has one.

**Look.** The picture is 240x180, the GBA's 240 pixels plus 20 more rows, scaled in the core to fill 640x480. Copy the GBA game's title, boxes, font, snow, character select, sounds and songs: `gba/src/scenes.cpp`, `sb_ui.cpp`, `sb_text.cpp`, `sb_snow.cpp`.

**Menus.**
- **One button scheme** on every screen (0129): A OK/choose, B back, START the menu (pause or leave), SELECT music on/off, L/R tabs, Y records or a top 5, X the filter (the game list's people), d-pad move. Only A, B and the d-pad (`held & 63`) ever reach the room and the games; START becomes `BTN_PAUSE`/`BTN_GO`, the others stay in `core.c`. The key table is in `retro_run()`.
- **Bottom hint line:** always in the order A, B, X, Y, L/R, START, SELECT, with the same words ("B: Back", "Y: Top 5", "Y: Records", "X: People", "L/R: Tabs", "START: Menu", "B: Who you are"). A hint must be at most 236 pixels: `screens.sh` prints a warning otherwise. When it doesn't fit, leave out L/R (the tab bar shows L and R) or SELECT (Settings says it).
- **SELECT** toggles the music anywhere (`music_key()` in `core.c`) and shows a "♪ On/Off" tag in the bottom right for 75 frames (`music_note()`; `}` is the font's note). Nothing else may use SELECT.
- **Settings** (`draw_settings()`, `settings_keys()` in `core.c`): music on/off, sound effects on/off, music and sound volume (1 to 5, 5 = as loud as before), and "Change who you are". It opens from the 4th card on the Multi-player screen (`SETTINGS`) and from "Settings" in the START menu (`leaving == 5`). It only changes this Miyoo's mixing in `play_sound()`, never the room, so rollback is untouched. In a room, "Change who you are" sends the lobby's own B (`hold = BTN_B`), so it only works in the lobby (otherwise grey: "In the lobby"); opening Settings from the START menu keeps the shared pause as it is. Saved as `who.txt.settings` next to `who.txt` and `who.txt.scores` (lines of "name number", written to `.new` and renamed).
- Going forward starts on the first item; B goes one step back, onto the item you came from. On "Who are you?" in a room, B opens the START menu.
- Holding the D-pad repeats in the menus and the game list in a room (after 24 frames, then every 8), never in a game.
- A press left over from the screen before must not do anything: see `since < 20` in `core.c`, and `readable()` in `room.c` for results and the podium.
- No screen goes on by itself: the how-to, teams, results and podium wait for everyone (`waits()` in `room.c`). What the host decides (START menu, or holding A: `hold_on()`) travels as `Row.order`.
- A guest's game list in the lobby is only on their own Miyoo (`ui_browse`). Just the wish is sent, as one byte (`BTN_WISH`) that says the whole wish, so a repeat or rollback can't undo it.
- A goal is at most 165 pixels wide, so it fits in the lobby (`check.sh NAME` warns).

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

## State on 2026-12-09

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
