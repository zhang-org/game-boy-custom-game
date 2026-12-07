# 0104: Simpler High Scores, no Team 3v3, a rocket sound

Date: 2026-12-06 · Status: accepted (Adam, after playing v0.6.4) · Changes [0090](0090-high-scores-top-5.md), [0101](0101-gingerbread-rocket.md) and [0103](0103-dragon-smash-punishes-auto-hits.md)

- **Winter Derby's Easy / Medium / Hard keep no score any more:** no record, no top 5, no "Best" on the results. Cross-country is the game's only record. (Snow Dash's levels already kept none, decision 0030.) Slots 18-20 and top 5 boards 6-8 are retired: never reuse them.
- **Ma Long has a High Scores page** like Ping Pong's other levels: each person's wins, in record slots 43-45 (`progress::malong_wins_of()`). It counts from now on: older wins didn't say whose they were. Reset story keeps it, like the other win counts.
- **Hidden until unlocked:** Ma Long's page (until he's in Ping Pong's menu) and Snow Dash's Endless (until the skis).
- **Winter Derby's Cross-country and Snowball Fight's Endless open with their game's Gold** (`progress::endless_unlocked()`). Before that they're not in the menu, on the map or in High Scores; an older score comes back with the Gold. The Gold banner says "Cross-country is now open!" and so does the handover at the tree.
- **Team 3v3 is gone from Snowball Fight.** What's left: Battle Royale on Easy / Medium / Hard (each person's wins) and Endless (hits). Slot 26 is retired. `SBT_SNOW_BOT_MODE` is now 0 Battle Royale, 1 Endless.
- **The Dragon Smash comes after 3** returns in a row without a timed swing (it was 4). Automatic returns still count, and every serve starts again. Bots, 10 matches each: weak 48 smashes (won 0), average 18 (won 9), strong 0 (won 10).
- **The gingerbread rocket has an engine sound** for the whole tow (`sfx_climb_rocket`). The 1000 m moment cuts it off. `sb::sfx()` now returns the sound's handle.
- **Dev ROM, practice climbs:** L (Crumb on / off) and Up / Down (start height) on "Get ready" make a climb that saves nothing, and Play again keeps it that way. That is the likely reason a 2900 m climb of Adam's wasn't saved. "Get ready" and the results now say so, and the ornament pop-ups stay away. Normal climbs do save: one from the floor to 2847 m gave the record and Gold.
