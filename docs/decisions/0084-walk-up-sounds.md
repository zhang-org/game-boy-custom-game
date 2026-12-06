# 0084: Little sounds when something glints and when you reach a mini game

Date: 2026-12-06 · Status: proposed (Adam) · Adds to [0072](0072-town-reacts.md)

Adam: a small, short sound should play when you walk up to something and get the star glint, and when you walk up to a mini game.

- **Glint** (`sfx_glint`): two tiny high bell notes, with the glint on a thing you can press A on. People and animals who hop stay silent.
- **Mini game** (`sfx_doormat`): three quick rising bells as you step onto its doormat and its box opens. Once per visit: not again until you step off, and not when you come out of the game.
- Both are quiet (`GLINT_VOLUME`, `DOORMAT_VOLUME` in `world_map.cpp`): `sb::sfx()` takes an optional volume now. They're made in `gba/tools/music/sfx_town.py`.
