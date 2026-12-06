# 0056: Star Climb's moving trains and sleds are slower

Date: 2026-12-05 · Status: accepted (Adam) · **Replaces:** the mover speed in [0027](0027-star-climb-camera-and-feel.md) ("0.5 to 1.7 px/frame (1.7 from 840 m)"). Everything else about movers (how often they come, where) still applies.

Adam: Star Climb is too hard, mainly because the things that move side to side are too fast. At 1.7 px/frame they were close to your top steering speed (2.1 px/frame on the Normal feel), so you could barely keep under one.

## The rule
- Movers slide at **0.35 px/frame** at first, rising steadily to **0.95 px/frame** from 840 m (`mover_speed()` in `gba/src/games/climb.cpp`). That's under half your top steering speed, even at the top.
- How often movers come (`mover_pct()`), the gaps and everything else are unchanged.
