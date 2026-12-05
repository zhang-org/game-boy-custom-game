# 0036: "Change level" in the pause menu, and the title screen tree

Date: 2026-12-05 · Status: accepted (Adam, Preview 4 playtest notes)

(Numbered 0036 to stay clear of the 0031-0035 files other round 5 branches may be adding.)

## Decision
- **The pause menu (`sb::game_pause()`, `sb_ui.h`)** of a game with a level chooser reads:
  **Continue / Change level / How to play / Quit to map**. Games with no chooser keep
  **Continue / How to play / Quit to map**.
- **Which games:** the ones whose rounds start from `sb::mode_menu()` or `sb::level_menu()`: Sled Dash,
  Show Jumping (both the arena and Cross-country) and Snowball Fight. Ping Pong already had the same item in its own
  pause menu (`pingpong_pause()`), with the same name, in the same place. Jingle Flap, Star Climb and Ice Fishing have
  no chooser, so they don't show it.
- **Name: "Change level".** Adam asked for something better than "Game selection". "Change level" is short, says
  what happens in plain words, and is what Ping Pong already uses, so all four games read the same. The choosers of
  Sled, Show Jumping and Snowball also list modes (Endless, Cross-country, Team 3v3), but most of their entries are
  Easy / Medium / Hard, so "Change level" still reads right there; "Change mode" would read wrong for the levels,
  and "Level select" / "Choose mode" are longer without being clearer.
- **What it does:** it ends the round exactly like Quit to map (whatever Quit keeps, it keeps: Sled's and Snowball's
  Endless scores still count, an unfinished level or round awards nothing), then the game's chooser opens again
  with the cursor on the mode and level being played (the game's remembered choice). B in the chooser goes to the
  map, as it always did.
- **How it works:** `game_pause()` shows the item once this run of the game has started a round from
  `level_menu()` / `mode_menu()` (they set the flag when A starts a round). `game_intro()`, `game_intro_pages()` and
  `set_controls_pages({}, nullptr)` (a game starting or ending) clear it. Picking it makes `game_pause()` return true
  (leave the round) and `sb::change_level_chosen()` return true once. Each game with a chooser does its usual quit
  bookkeeping, then asks `change_level_chosen()` and goes back to its chooser loop instead of the map: a few lines in
  `horse.cpp`, `sled.cpp` and `snowball.cpp`.
- **How-to pages:** the Pause page of those three games lists it ("Start: Pause / Change level / How to play"),
  like Ping Pong's.

## Why
Adam's Preview 4 notes: switching difficulty meant quitting to the map and walking back in.

## Title screen tree (round 6)
Adam's notes: the tree on the title screen shouldn't show your progress; it should just be a cool-looking
Christmas tree with a bunch of presents under it, and the presents were drawn over the tree instead of under it.

- **Always the same picture.** The title tree no longer shows progress: no earned ornaments hung as sprites, no star
  after the ending, no lights that only come on after the ending. This replaces the "Title screen" line of decision
  0008 ("the big tree shows the ornaments you've really earned ... plus the star after the ending"). Progress still
  shows on the town's big tree (the map, unchanged), the ornament screen and Adam and Charly's "How am I doing?".
  The little "All gold!" note on the title after the ending stays: it isn't part of the tree.
- **The tree** (`tools/art/make_title.py`, `title_tree()`, all background, no extra sprites or VRAM): four flared
  tiers of branches with a dark line under each drooping skirt, lit from the upper left, snow on the tier tips,
  gold garland swags, 14 baubles with a shine, three groups of lights and a big gold star just under the game's name
  (anything higher hides behind the name). A soft dithered glow lightens the sky around it, and the lamp posts'
  string of lights now goes behind the tree instead of across it.
- **Lights:** palette entries 1-3 of `title_scene` are the three groups of lights (`TREE_LIGHTS` in the script,
  `TREE_LIGHT_ON` / `TREE_LIGHT_DIM` in `scenes.cpp`). One group is dim at a time and they take turns every 14
  frames, so the lights chase round the tree from the first frame of the title. The old sparkle sprite still visits
  the star and four baubles in turn after the name lands (`TITLE_SHINY` / `TITLE_SHINY_SPOTS`, kept in step).
- **Presents:** a pile of 12 wrapped presents in 7 colours, each with a lit top, a shaded side, a ribbon and most
  with a bow, in two rows plus two small ones at the ends. They sit at the foot of the tree, in front of the trunk
  and the bottom skirt and never higher than the bottom tier, and they end just above the back row's heads
  (y 100), so the family stands in front of them and nobody's head is covered.
- The ending's background (`make_ending.py`, which calls `scene()` with no arguments) is unchanged.

## Character select: no flash in the middle (round 6)
The red frame was created at (0, 0) and only moved to the chosen box in the loop, so the first frame of the fade
showed it in the middle of the screen. It is now created on the current player's box.
