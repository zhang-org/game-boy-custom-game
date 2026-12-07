# 0101: A gingerbread rocket tows you up, and Crumb is on the results

Date: 2026-12-06 · Status: proposed (Adam picked both ideas) · Changes the look of [0041](0041-star-climb-round-7.md) and [0093](0093-gingerbread-climb.md)

- **The big reindeer in Gingerbread Jump is now a gingerbread rocket:** cookie body, icing fins, a gumdrop nose and a candy cane handle you hang on to. Its sugar flames pass either side of you and it leaves a trail of sprinkles. Where and how often it waits, the grab, the 2 second tow, the drop and the camera are the same. It slides into your hands instead of jumping there, and leaves straight up.
- **How to play** shows the rocket ride on the Platforms page ("Grab a cookie rocket for a free ride up!").
- **Crumb is in the result box** once he has joined: he cheers a new record, offers you a crumb after a climb under 200 m, and says something friendly after any other. Four lines each, never the same one twice in a row. Before he joins, the box is as it was.
- In code: `tow_rocket`, `climb_tow_rocket`, `climb_sprinkles`; the dev log says `climb rocket` (it was `climb reindeer`). The white rockets on the Moon are still platforms (`F_ROCKET`). `results_crumb` is in `climb_gift.cpp`; `sb::menu()` can now animate something beside it (`menu_animation`). Jingle Flap's and the town's reindeer are unchanged.
