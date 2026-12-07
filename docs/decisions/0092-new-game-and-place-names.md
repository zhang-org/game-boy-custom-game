# 0092: New names for games and places

Date: 2026-12-06 · Status: proposed (Charly picked the names, Adam asked for the change)

| Was | Now |
|---|---|
| Ping Pong Pals | Ping Pong |
| Sled Dash | Snow Dash (it has skiing too) |
| Big Hill | Cascade Mountain |
| Star Climb | Gingerbread Jump (short: Gingerbread) |
| Star Tower | Gingerbread Tower |
| Show Jumping | Winter Derby |

- The other games and places keep their names. Inside Winter Derby the two modes are still "Show jumping" and "Cross-country".
- Only names change: saves, records, scenario names (`sled`, `climb`, `horse`) and code names stay. Older decision files keep the old names, and so does the GBC Ping Pong Pals.
- The names are in `gba/src/sb_games.cpp`. The map's info box uses the short name when the place and the game don't both fit.
- The gingerbread look: [0093](0093-gingerbread-climb.md) (the climb and Crumb) and [0094](0094-gingerbread-tower.md) (the tower).
