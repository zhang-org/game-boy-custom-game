# Multiplayer handoff

For the Claude agent that builds this with Adam. Read [decision 0118](../docs/decisions/0118-multiplayer.md) first: it has what Adam decided, the game list and the lobby sizes.

## Where it stands

Built in `park/`: title screen, rooms, lobbies, Party Mode, all 18 games, teams, and three ways to connect (nearby, home Wi-Fi, far away). Decisions [0119](../docs/decisions/0119-multiplayer-connection.md) [0120](../docs/decisions/0120-multiplayer-other-networks.md) and [0122](../docs/decisions/0122-multiplayer-games-and-menus.md), [0123](../docs/decisions/0123-party-mode-for-ten.md), [0124](../docs/decisions/0124-cpu-players-and-lobby.md), [0125](../docs/decisions/0125-endless-tabs-connection.md), [0127](../docs/decisions/0127-waiting-pausing-records.md) say how. Adam has played version 7 a little, on two Miyoos over a hotspot. [PLAYTEST.md](PLAYTEST.md) is what Adam and Charly should try.

| Folder | What |
|---|---|
| `park/` | The whole thing. `core.c` menus, `room.c` lobby and Party Mode, `net.c` rollback, `link.c` sockets, home Wi-Fi search and relay, `games/*.c`, `wifi.sh` and `far.sh` on the Miyoo, `park.sh` opens it |
| `relay/` | The room code service for far away games |
| `pingpong/`, `core/`, `netplay-test/`, `wifi-test/` | The first two-player version and network measurements. `core/libretro.h` is still used |

- `park/build.sh` builds the card folder (Docker). `park/play.sh 2` opens two windows on the Mac. `park/check.sh NAME` tests one game, `check.sh net` the connection, with lost connections, pauses and random trouble (`ROUNDS=400` for more). `sim.sh` lets bots play (win rates, film strips), `screens.sh` makes pictures of every menu.
- `park/device/session.sh` plays on two real Miyoos by itself over SSH. Raise `PARK_VERSION` in `room.h` whenever the rules or packets change, so different versions refuse each other.
- All of this has only run on a Mac; CLAUDE.md asks for Windows versions too.

**Open problem:** over Adam's iPhone hotspot, two long runs lost the connection after about 10 minutes (10:07 and 10:24). The game code is fine for 25 simulated minutes, so it is probably the Wi-Fi. Since then nearby rooms don't renew their key, and a Miyoo that loses a room keeps trying to get back (0127). Still needed: a 15-minute Nearby run on two Miyoos (`device/session.sh 900 all 0 near`).

**The first 12 games, in one line each** (the new ones are in 0122)
- **Stop the Clock:** the timer disappears, closest press to the target time wins.
- **Red Light, Santa:** sneak toward the presents, freeze when Santa turns round.
- **Snowball Dodge:** snowballs from every side, last one standing.
- **Hot Present:** pass the ticking present before it pops, one person out each time.
- **Paint the Snow:** cover the most ground in your color before time runs out.
- **Ice Bumpers:** knock the others off a shrinking frozen pond. Bigger pond with more people.
- **Cookie Grab:** catch falling cookies, dodge coal, bump the others.
- **Sled Race:** one hill, side by side, jump logs, hit boosts.
- **Present Stack:** falling blocks, everyone drops pieces into the same sleigh.
- **Roped Together:** climb the gingerbread tower tied to each other. Someone falling pulls the rest.
- **Snow Fort:** Battle Royale from `gba/src/games/snowball.cpp`, without its computer players.

The inspiration is Pico Park and Mario Party. Borrow mechanics only: levels, art and music must be ours (CLAUDE.md, section 6).

## Rules every game must follow

Rollback copies and replays the game, so any slip makes the Miyoos disagree:
- Whole numbers or fixed point only. No floats, clocks, pointers in the state, or `rand()`. The random seed is in the state.
- `step` uses only the state and everyone's buttons. Which player is "me" changes the picture and sound, never the rules.
- Drawing and sound never write to the state. Sounds are noted in the state and played outside it (see `park/park.h`), so a rollback doesn't cut them off.
- Nothing ends, serves or plays because people do nothing. The room does the pausing and the CPU that stands in (0127): a game only needs `cpu()`, and must go on when `m->here[p]` becomes 0.

**Look.** The picture is 240x180, the GBA's 240 pixels plus 20 more rows, scaled in the core to fill 640x480. Copy the GBA game's title, boxes, font, snow, character select, sounds and songs: `gba/src/scenes.cpp`, `sb_ui.cpp`, `sb_text.cpp`, `sb_snow.cpp`.

**Menus.**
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
