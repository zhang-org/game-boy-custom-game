# 0090: High scores: a top 5 for every game, and "New high score!" during a run

Date: 2026-12-06 · Status: proposed (Adam asked for it and picked the options)

- **Start > High scores** is one list of the 7 games: each one's best and who got it. A opens that game's top 5; Left/Right there shows its other levels and modes, Up/Down the other games. The old "Other modes" page is gone.
- **Top 5:** the 5 best runs, so one person can be on it more than once. Gold, silver and bronze medals, faces next to the names, and the character you play as is highlighted. Records from older saves are put in as first entries; earlier runs weren't saved, so the rest starts empty.
- **After a run that makes the top 5** the board shows with your run highlighted ("2nd place!"), before the results. Also when you quit a run that counts.
- **"New high score!"** pops up the moment a run passes the old best: Jingle Flap, Star Climb, Ice Fishing, and Endless in Sled Dash, Show Jumping (Cross-country) and Snowball Fight. Not on a first score. Star Climb's Best box then follows your height, with your name.
- **Quitting Ice Fishing** saves the score so far, like the other games.
- Code: `sb_scores.h`; the boards are in `sb_save.h` (`top_score()`). Call `show_top5_place()` after submitting a run. Test with `SBT_CORE_BEST=<score>`.
