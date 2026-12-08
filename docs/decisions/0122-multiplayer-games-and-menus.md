# 0122: 18 multiplayer games, teams and new menus

Date: 2026-12-08 · Status: decided by Adam unless marked · Adds to [0118](0118-multiplayer.md) and [0119](0119-multiplayer-connection.md).

- **Six new games:** Ice Hockey (up to 10, two teams), Light Trails (8), Toy Workshop (4, together), Gift Vault (4, together), Giant Snowball (4, together), Avalanche Run (10, together).
- **Ping Pong and Snow Fort: numbers only** for now (speeds, timings, sizes). Their moves and rules stay like single player. Pictures and sounds may change.
- **Teams.** The host chooses: everyone for themselves, random teams, or pick your team. Which games (Claude's choice): Ice Hockey always; Paint the Snow, Ice Bumpers, Cookie Grab and Light Trails can. Party Mode mixes in team rounds with new random teams.
- **Menus:** joining shows big room cards (host, game, people, JOIN / PLAYING / FULL). The host picks from a grid of pictures. Every game has two how-to pages like single player, with the game acting itself out, and one press skips them.
- **Tuning:** a mix of easy, lucky games and skill games. Watch for chaos with many people, and for things drawn in the wrong order.
- **Sound:** 7 new songs and 30 new effects, made from code (`make_audio.py`).
- **Party Mode still holds 4 people.** Open question for Adam; it's `PARTY_MAX` in `room.h`.
