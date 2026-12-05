# 0010: Ice Fishing: every cast uses bait, obstacles are never fish

- **Date:** 2026-12-04
- **Decided by:** Adam (checkpoint playtest of PR #68)
- **Replaces:** the "Bait" and "Zones" bullets of the Ice Fishing section in [0008](0008-game-redesigns.md). The rest of 0008's Ice Fishing section stays.

## Decision

- **Bait:** a run has **6 bait** and **every cast uses one**, whatever it brings up: a fish, junk, a snag, a fish that gets away, or nothing (B reels an empty hook in). Bait is no longer "lives". The run ends when the 6th cast is over. Landing Old Frostjaw doesn't end the run early and gives no bonus.
- **What a cast scores:** the fish it lands. A snag or an escape scores 0. Junk (a tin can, an old boot) comes up for 0 points.
- **Obstacles are never alive.** Anything that swims is a fish, and fish are only ever caught. The obstacles are clearly things: drifting ice, reeds, rocks, sunken branches, old nets, tangles of lost line.
- **The risk is on the way down.** Obstacles come in rows across the pond. Deeper rows have narrower gaps and more of them drift or sway. Reeling is a little easier than at the checkpoint to balance it.
- Each zone still holds only a few fish that don't come back, so you're pushed deeper.
- A run should last 1-3 minutes (checked with the weak / average / strong autopilots, `FISHING_AUTOPILOT=1..3`).
- Medals still go by score at any level (`goal_kind::SCORE`); the integrator sets the numbers in `sb_progress.cpp`.
