# 0109: Settings order, snowball splats, hidden presents' draw order, Alyssa's fringe (v0.7)

Adam's playtest notes, 2026-12-06. Replaces the order in [0064](0064-settings-credits-save-reset-story.md) and the saddle rack in [0052](0052-riding-things-and-prints.md).

- **Settings:** Save & Exit, Title Screen, Credits, Reset story, Back. Back or B goes back to the Start menu, on Settings. "No" or B in the reset questions goes back to Settings. B in the Start menu closes it.
- **Snowballs on the map have a place in the draw order**, like everyone else (they were drawn over everything):
  - A ball or splat stands on a ground line. It's in front of everyone and everything on that line or higher, and behind everyone and everything lower. `sort_people()` does it every frame (`thrown`, `fit_between()`).
  - A splat on a person, the pony or a reindeer goes where they go, right in front of them.
  - A splat on the map itself lands where `depth_audit.py` `splat_spots()` found a good spot (`world_splats`, made by `make_world.py`): on the thing it hit, and never over a tree in front of it.
  - Thrown down at something that hides you (the big tree or the Rec Hall, from behind), it splats on the back, out of sight.
  - On the ground it's under everyone, like footprints.
  - Check: `-s depth -u -DSBT_MAP_SPLAT_SWEEP`.
- **Hidden presents sort with you:** whoever is lower on the screen is in front, and trees in front cover both. (Standing below one with a tree at your feet, the present was drawn over your face.) The audit and the depth sweep check every cell and step round each one. The present in the eastern clearing moved one cell up, to (30, 20): at (30, 21), between two trees, there was no right answer.
- **People walking past the pony** (the guides do, now that the rack is gone) sort right against it and its rider, in front or behind: they could tie with either. The dev ROM checks everyone against the pony now, not only you. Check: `SBT_MAP_SCENE_AUDIT=2`.
- **A present you pick up** appears over your head, never over your face.
- **The saddle rack is gone**, so you can walk down to Ella and throw snowballs at her from above. The hay and the carrots stay.
- **Alyssa's fringe** is one smooth row of hair. Dark strands right over her eyes looked like the tops of her eyes drawn on her hair.
