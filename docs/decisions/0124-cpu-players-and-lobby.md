# 0124: CPU players, and the character screen is the lobby

Date: 2026-12-08 · Status: decided by Adam unless marked · Adds to [0122](0122-multiplayer-games-and-menus.md).

- **The lobby is the character screen.** Everyone sees all 10 characters: people, CPUs and free ones. The host also has Start, Games, CPUs and teams (or the number of Party Mode games).
- **CPU players are part of the gift.** Only the host adds them, up to the game's limit, in every game and in Party Mode. One person plus CPUs can play.
- **People go first.** Choosing a CPU's character replaces that CPU. CPUs don't count as people for "room full". Someone who joins during a game can take over a CPU (Claude's choice).
- **How it works:** a CPU is a seat in `Room`, and each game's `cpu()` presses its buttons, the same on every Miyoo, so nothing extra is sent. It aims at a normal person's level.
- `PARK_VERSION` is 7.
