# 0099: Fixes from the v0.6.3 audit

Date: 2026-12-06 · Status: proposed

- **How to play could crash Winter Derby:** turning a page drew the new page before the old one's tiles were free, which didn't fit in video memory during a ride. The pages now wait one frame in between (`sb_controls.cpp`).
- **"New high score!"** in Snow Dash is above you, not over the hill ahead. In Gingerbread Jump it waits until a place's name or an ornament message has gone.
- **The High Scores list** shows a game's Endless or Cross-country best when that's its only score.
- **Top 5 faces** show the whole Santa hat.
