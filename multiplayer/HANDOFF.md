# Multiplayer handoff

For the Claude agent that builds this with Adam. Read [decision 0118](../docs/decisions/0118-multiplayer.md) first: it has what Adam decided, the game list and the lobby sizes. This file has what we know and a proposed way to build it. "Proposed" parts are Claude's, not Adam's: change them if you find something better.

## Where it stands

- **Works on two real Miyoos:** Ping Pong, linked directly over Wi-Fi. Adam says it feels instant. Adam hasn't played it much yet, so its balance is untested with people.
- **Not built:** the title screen, room list, lobbies, Party Mode and the other 11 games.
- **Never tried:** three or more Miyoos. Adam expects two more soon, so 4 for testing. The gift is for about 10, all the original Mini Plus.

| Folder | What |
|---|---|
| `pingpong/` | The game. `game.c` rules, `core.c` drawing, sound and RetroArch, `test.c` rollback test, `pingpong.sh` Wi-Fi link and launch, `app/` Onion menu entries. `./build.sh` tests and builds it. |
| `core/` | `libretro.h` (MIT-style license) and Two Dots, a tiny core for network tests |
| `netplay-test/`, `wifi-test/` | Network measurements, on the Mac and between Miyoos |

`pingpong/assets/` is made from `gba/` by `make_assets.py` (Pillow, ffmpeg, Docker) and isn't in git. Extend that script for the other games. These tools have only run on a Mac so far; CLAUDE.md asks for Windows versions too.

## Build order (Adam)

1. Title screen, room list and lobbies
2. The eight smaller games: Stop the Clock, Red Light Santa, Snowball Dodge, Hot Present, Paint the Snow, Ice Bumpers, Cookie Grab, Sled Race
3. Party Mode
4. Present Stack, then the two biggest: Snow Fort and Roped Together

**The games, in one line each**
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

## Saving tokens (Adam: use workflows, this is big)

- **Write the shared part yourself first,** with one small game (Stop the Clock) as the example: drawing, text, sound, menus, the game interface and the generic test. Then freeze the interface.
- **Then one workflow, one agent per game.** Each agent gets the interface header, the example game and a short brief, and writes only its own file. Keep it to a few agents at a time and no agents inside agents.
- **Don't have agents read all of `pingpong.cpp` or `snowball.cpp`** (6,000+ lines each). Name the parts they need.
- **Light checks only.** Adam doesn't want long bot runs or playtesting. For each game: it compiles without warnings, a minute of random buttons with 2 and with the most players under the sanitizers, the rollback check, and two or three pictures you look at. No review agents on top. Adam playtests.

## Proposed design

**One core with everything in it.** Title, room list, lobbies and all games. Each game is one file with the same few functions (start, step, draw) and a small state struct.

**Rules every game must follow.** Rollback copies and replays the game, so any slip makes the Miyoos disagree:
- Whole numbers or fixed point only. No floats, clocks, pointers in the state, or `rand()`. The random seed is in the state.
- `step` uses only the state and everyone's buttons. Which player is "me" changes the picture and sound, never the rules.
- Drawing and sound never write to the state. Sounds are noted in the state and played outside it (`play_sound` in `pingpong/core.c`), so a rollback doesn't cut them off.
- A player who stops responding must not block a game for the others.

**Starting a session.** RetroArch 1.15 starts netplay from its command line, so:
1. The core runs alone for the title, menus and room list.
2. Hosting or joining writes the choice to a file in `/tmp` and closes.
3. The launch script links the Wi-Fi and starts the core again with netplay, straight into the lobby.
4. Single player does the same, but starts the GBA game.

**Look.** The picture is 240x180, the GBA's 240 pixels plus 20 more rows, scaled in the core to fill 640x480. Copy the GBA game's title, boxes, font, snow, character select, sounds and songs: `gba/src/scenes.cpp`, `sb_ui.cpp`, `sb_text.cpp`, `sb_snow.cpp`.

## Solve these first, before any new game

1. **Every joiner uses the same address** (192.168.100.150), so a third Miyoo can't join today. Onion has `dnsmasq`, which can give out addresses.
2. **Nobody knows which player they are.** Host is 1 and join is 2, set by the script (`PINGPONG_SIDE`). With more, the host must give each joiner a number, and RetroArch must use that same controller. Look at `netplay_request_device_p1` to `p16`.
3. **RetroArch's connection limit.** Check `netplay_max_connections`: its default is probably too low for 10.
4. **Room list.** Proposed: each host's Wi-Fi name says who hosts and which game, and joiners scan for those names. Use our own config files in `/tmp`, and leave Onion's hotspot files alone.
5. **Opening from Onion's menu.** Today Christmas Park is a GBA game in Favorites and Recents. Moving it to our own title screen touches the MENU button, the GameSwitcher, `christmas_park_title.sh`, the save guard and `make-card`. The existing save file must keep working.
6. **Someone leaves or runs out of battery.** The core isn't told. The host's script can see who is still connected.

When the extra Miyoos arrive, run Two Dots or Ping Pong's lobby with 3 and 4 **before** polishing games. RetroArch sends over TCP, so one weak connection may slow everyone. If it does, the next step is our own UDP netcode.

## What we measured (two Miyoos, direct link, 2026-12-08)

- RetroArch netplay: 59.7 fps, no gap over 31 ms, never out of step. A press reached the other Miyoo in 19 ms on average, 46 ms at worst.
- Ping Pong uses 19% of one processor core when run alone, scaling included.
- Paper limits: RetroArch allows 16 players, and the Wi-Fi chip probably about 15 connections.

## Things that cost us time

- **Wi-Fi power saving must be off** while playing. On, the link froze 10 to 15 times a minute. `iw` needs Onion's `lib/parasyte` in `LD_LIBRARY_PATH`.
- **Link up only after Onion's MainUI has closed.** It restarts the normal Wi-Fi by itself.
- **Never `kill -9` hostapd.** It leaves `/var/run/hostapd/wlan1` behind, which blocks the next start.
- **Netplay needs the core's `.info` file** with `savestate_features = "deterministic"`.
- **Put the normal Wi-Fi back afterwards.** Gift cards have Wi-Fi off, and it should be off again after a game.
- **Starting something over SSH:** write it to `/tmp/cmd_to_run.sh`, then `killall MainUI` (see `netplay-test/start.sh`). The command must not contain `retroarch/cores` or `/mnt/SDCARD/Roms/`, or Onion treats it as a game and turns SSH off.
- **SSH drops while the Miyoos are linked** to each other. Check a new build alone on one Miyoo first (`--max-frames`, and read `/dev/fb0` for a picture).
- **Good players never miss with the GBA's Ping Pong rules.** They were made for playing the computer. See the top of `pingpong/game.c` for the fix, and expect the same in other games.

## Working with Adam

Adam is new to networking, so use plain words. You can't see the Miyoo's screen: after each change, say exactly what to try and what should happen. Both Miyoos must stay identical, and Onion must keep working the way it does now.
