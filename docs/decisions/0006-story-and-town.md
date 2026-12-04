# 0006: Story structure and the town map

Date: 2026-12-04 · Status: accepted

The game is no longer a loose set of mini games: it has a goal (decorate the big tree) and an ending.
Ornament tiers, unlocks and their save layout are in [0005](0005-ornament-progress.md); this file records
the rest of the structure so later work keeps to it.

## Decision
- **The big Christmas tree in the middle of town is the progress tracker.** Earned ornaments hang on it
  on the map. The ornament screen (Start > Ornaments, or A at the tree) shows every game's tier and its
  exact next goal.
- **Adam and Charly are the guides.** They stand on either side of the tree (`world_guide_spots`), never on a
  path. They give the intro on a new save, hand over every new ornament when the player comes back from
  a game (only the best new tier), and give hints. A "!" over them means they have something new to say.
  If the player is playing as one of them, the other one does everything alone.
- **Games can be played in any order.** Inside a game, the levels unlock in order (0005).
- **The ending needs Gold on all 7 ornaments:** the star goes on the tree, the tree lights up, a group
  photo, then the end credits (`sb::play_ending`). It plays once and is saved as soon as the photo is taken.
  Free play continues afterwards, and the title shows an "All gold!" mark.
- **The 5 hidden golden presents are optional.** Finding all 5 turns the tree's star gold. They are never
  needed for the ending.
- **Map extras are just for fun** and never block progress: benches, the reindeer, snowman outfits
  (saved), snowballs (A with nothing in front of you).
- **No wayfinding aids** (no arrows, trails or town map screen): every road leads straight to a door,
  and the guides' hints name the place.
- **Town layout:** an open round plaza around the big tree, with straight roads to every door. The frozen
  pond is walkable and slippery: you slide until something stops you. The Ice Fishing doormat stays on
  the shore, so no one has to solve the ice to play.

## Changing it
Add a new decision file. Layout changes go through `gba/tools/art/make_world.py`, which checks that every
ice cell can reach the shore and every present can be reached.
