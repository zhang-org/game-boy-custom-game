# 0076: Jingle Flap's Gold is at 75

Date: 2026-12-06 · Status: accepted (Adam) · Replaces Jingle Flap's numbers in [0005](0005-ornament-progress.md)

Adam: *"Jingle flap ornaments should be easier, make it 25, 50, 75."*

Bronze stays at 25 and Silver at 50; Gold goes from 100 to **75**. The goal box, the how-to's ornament card and the mid-run pop-up all read the numbers from `GOALS` in `sb_progress.cpp`. Ornaments already earned stay earned. A best score of 75-99 from before doesn't turn into Gold by itself: the next run that reaches 75 earns it.
