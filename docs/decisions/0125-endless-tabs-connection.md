# 0125: Endless games, tabs, a steadier connection, and Multi-player in Settings

Date: 2026-12-08 · Status: decided by Adam unless marked · Adds to [0119](0119-multiplayer-connection.md) to [0124](0124-cpu-players-and-lobby.md).

- **Endless versions, everyone together for a high score:** Present Stack (one present over the top ends it), Avalanche Run, Toy Workshop, Roped Together, Snowball Dodge. Party Mode keeps the short versions. On its own, Present Stack is always endless; the other four have both.
- **Alone** is allowed in all of them except Roped Together.
- **High scores:** a top 5 per group size (1, 2, 3, 4, 5 or more), with who played. Runs with CPUs have their own lists. Every Miyoo that finishes the run saves it, in `who.txt.scores`. The host stopping a run counts as its end (Claude's choice).
- **Game picker:** tabs with L and R: All, Versus, Teams, Together, Endless. Games that don't fit the people in the room are hidden. Before a room is open, SELECT filters by 1, 4, 8 or 10 people (every game fits 2, so there's no 2; Claude's choice).
- **Connection:** the host measures how late people's buttons arrive. On a slow connection everyone's buttons count up to 0.1 s later, and buttons more than 0.15 s late are dropped (up to 0.3 s if a connection is always that slow). A good connection has no delay. Ping Pong has no special rules.
- **Connection bars** in the lobby, and in a game only for someone whose connection is bad.
- **Far away codes are 4 digits.** The room service and the cards must both be new; letters no longer work.
- **Names:** Single-player and Multi-player.
- **GBA game, Settings > Multi-player:** the game saves and leaves a note in SRAM: 8 letters at byte 27648, "SBMULTI" and a letter that changes each time. `park.sh` only reads it, closes the emulator the way Onion does, and opens Multi-player. It takes up to about 7 seconds. Without multiplayer on the card, the game says so after 20 seconds and goes on.
- `PARK_VERSION` is 8.
