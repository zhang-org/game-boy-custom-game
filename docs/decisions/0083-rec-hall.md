# 0083: A taller Rec Hall that looks like a rec center

Date: 2026-12-06 · Status: accepted (Adam) · **Replaces:** the Rec Hall's look and height in [0057](0057-town-map-round9-decorations-driveways.md), and the north side of Cheng's lap in [0039](0039-living-town.md).

Adam: "make the ping pong building taller like the star climb (not longer), make it look more like a rec center too than just a house. Keep the paddles and ball."

- **Same ground, taller building** (`paint_rec_hall()` in `gba/tools/art/make_world.py`). The cells (20-22, rows 12-14), door, lamps and doormat (21,15) are where they were. It's now 94 px tall (`REC_HALL_H`; it was 58), like the Star Tower.
- **What it looks like:** a low curved gym roof with snow and Christmas lights, a band of tall gym windows, the crossed paddles and ball on a blue sign band, "REC HALL" over the entrance, and wide glass double doors, in tan brick. This is the one building with its name on it (0026 took the signs away; Adam asked for a sign band here).
- **Cheng's lap goes one row higher at the back:** along the northern lane's lower row (row 8, it was the snow in row 9). On row 9 only his head would show over the roof. Now you see all of him all the way round (28 cells, it was 26).
- **You can still walk behind it** (cells 20-22, rows 9-11). In row 9 your head shows over the roof, in rows 10 and 11 you're fully hidden; every side but the hall's is open, so you walk straight out. Nothing to find or talk to is back there.
- **Tiles:** ground 316 of 319 (it was 318), top layer 382 of 383 (as before). The hall's upper part is left-right symmetric, its window rows repeat, and eight top layer tiles that were one pixel away from another tile now share it (`TWIN_TILES`).
