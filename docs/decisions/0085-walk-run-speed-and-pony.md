# 0085: Walking at 1.5, running at 2.8, and the pony drawn behind you without a rider

Date: 2026-12-06 · Status: proposed (Adam's playtest) · **Replaces** the player's speeds in [0080](0080-walking-speed-handheld-no-friend-counter.md)

Adam: walking (1 px a frame) is too slow, and running with B (2 px) should be about 40 % faster.

- **Speeds:** walking 1.5 px a frame, running 2.8 (`WALK_SPEED`, `RUN_SPEED` in `world_map.cpp`, in tenths). Each cell takes a whole number of frames with the pixels spread evenly, and the rounding carries over to the next cell. Ice (3), scenes (2) and Cheng (1) are unchanged.
- **The pony:** as Alyssa nobody rides it, and then it was drawn over you just above the Stable's roof. The rule that keeps it behind people standing in front of it now runs with or without a rider, for everyone on the map.
- **Cats** (with [0079](0079-cats-round-2.md)): following you at 1.5 like you, 2 to keep up, 3 only when you run and are more than 6 cells ahead. Strolling and getting out of the way are as in 0079.
