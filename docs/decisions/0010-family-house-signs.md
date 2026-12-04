# 0010: Family houses on the town map, and last names on their signs

Date: 2026-12-04 · Status: accepted

## Decision
- **Five families have a house in Snowberry**, each with a small wooden sign that reads "<Last name> family":

  | Sign | Who | Where on the map |
  |---|---|---|
  | Chen family | Lillian and Billy | the blue one-storey house by the pond (bottom left) |
  | Zhang family | Adam and Charly | the red brick house next door (they're neighbours) |
  | Peng family | Cheng and Bo | a new house right of the Rec Hall, at the end of the Ping Pong path |
  | Qiu family | Cherry | the Toy Workshop is her family's house too (the last name is still to be confirmed) |
  | Wong family | Ella, Aiden and Alyssa | the Stable is their house too |

- **Exception to the first-names rule (CLAUDE.md section 6), for these house signs only.** Adam allowed it on 2026-12-04. Everywhere else (dialogue, menus, credits, records, the repo's text) people are still first names or nicknames only. Charly's agreement wasn't needed for this one.
- **Street addresses never go in the repo, a commit, a PR, an issue or the game.** They're only in Adam's private notes, to find pictures of the houses.
- The houses are drawn in the map's pixel style after the real houses (a ranch with a covered porch and a garage, a two-storey with a brick front and a garage, a big two-storey with a two-car garage). Photos Adam adds to the shared "Snowberry town: family houses" doc take priority over what the web search found.

## How it's built
- `gba/tools/art/make_world.py`: `FAMILY_HOUSES` (footprints and painters), `FAMILY_SIGNS` (where each sign stands) and `SIGN_FONT` (a tiny font for the signs). Every sign has the same board, lined up the same way with the 8x8 tile grid, so the "family" line costs its tiles once.
- The signs are part of the map picture (no sprites, no new palette). They're blocked cells, like a bench.

## Changing it
To change a name or move a house, edit those lists and run `python3 tools/art/make_world.py`: it redraws the map and re-runs the depth audit (`tools/art/depth_audit.py`), which refuses any spot where a person can't be drawn right. To change the exception itself, add a new decision file.
