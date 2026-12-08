# 0118: Christmas Park gets multiplayer

Date: 2026-12-08 · Status: accepted (Adam) · Replaces the version numbers in [0012](0012-releases.md) from v1.0 on.

- **v1.0.0 is the finished single player game.** The gift is now single player plus multiplayer, so it will be a later version. v1.0.0 stays the safe fallback.
- **Multiplayer runs beside the GBA game, not in it.** A GBA game can't use Wi-Fi. The multiplayer games are a RetroArch core of our own, in `multiplayer/`.
- **One "Christmas Park" in Onion's menu** opens a title screen with Single player and Multiplayer. Single player opens the GBA game, with the same save, save guard and title rule (0113, 0117).
- **Menus, art, sounds and music are the GBA game's,** or made to match it.
- **Joining:** someone hosts a game, the others pick it from a room list. Each game has its own lobby size.
- **Real people only.** No computer players, not even in Snow Fort.
- **Party Mode:** random games in a row, points after each, a podium at the end. No board.

| Game | Lobby | Type |
|---|---|---|
| Ping Pong (playable) | 2 | versus |
| Snow Fort | 10 | versus |
| Stop the Clock | 10 | versus |
| Red Light, Santa | 10 | versus |
| Snowball Dodge | 10 | versus |
| Hot Present | 10 | versus |
| Paint the Snow | 8 | versus |
| Ice Bumpers | 8 | versus |
| Cookie Grab | 4 | versus |
| Sled Race | 4 | versus |
| Present Stack | 4 | together |
| Roped Together | 4 | together |
| Party Mode | 4 | every game except Ping Pong can come up |

What to build, how, and in what order: [multiplayer/HANDOFF.md](../../multiplayer/HANDOFF.md).
