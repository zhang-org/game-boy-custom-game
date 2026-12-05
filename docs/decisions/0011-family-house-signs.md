# 0011: Family houses on the town map, and last names on their signs

Date: 2026-12-04 · Status: accepted

## Decision
- **Five families have a house in Snowberry**, each with a small wooden sign that reads "<Last name> family":

  | Sign | Who | Where on the map | The house |
  |---|---|---|---|
  | Chen family | Lillian and Billy | bottom left, right by the pond: the pond is their backyard, with a deck at the back facing it | two storeys of pale siding over a yellow brick ground floor; a front gable over the garage on the left, a taller gable set back on the right, a porch and a bay window |
  | Zhang family | Adam and Charly | next door to the Chen house (they're neighbours) | red brick two-storey with a dark grey hip roof, shutters, an arched white door; the garage on the right under a lower roof |
  | Peng family | Cheng and Bo | right of the Rec Hall, at the end of the Ping Pong path | red brick two-storey with a tall white entry; the garage on the right under a front gable of pale siding |
  | Qiu family | Cherry | the Toy Workshop is her family's house too | beige ranch: the garage's front gable on the left, an arched stone entry (the Workshop's door), the long low part on the right |
  | Wang family | Ella, Aiden and Alyssa | their own house at the middle left; the Stable stands at its front right and is still the Show Jumping building | grey-green Cape Cod with two dormers, white trim, the door left of the middle |

- Each house is drawn in the map's pixel style after the photo Adam put in the shared "Snowberry town: family houses" doc: colours, materials, roof shape, garage, porch, windows, and which side the garage is on (every house faces the street, south, like in its photo).
- Everyone stands by their own home on the map (Adam and Charly keep their spots by the Christmas tree, where they hand over the ornaments).
- **Exception to the first-names rule (CLAUDE.md section 6), for these house signs only.** Adam allowed it on 2026-12-04. Everywhere else (dialogue, menus, credits, records, the repo's text) people are still first names or nicknames only. Charly's agreement wasn't needed for this one.
- **Street addresses, house numbers and photos never go in the repo, a commit, a PR, an issue or the game.** They're only in Adam's private notes and the shared doc, to see what the houses look like.

## How it's built
- `gba/tools/art/make_world.py`: `FAMILY_HOUSES` (footprints and painters), `FAMILY_SIGNS` (each sign stands on two cells), `SIGN_FONT` (a tiny font for the signs) and `NPC_SPOTS` (who stands where). Every sign has the same board, lined up the same way with the 8x8 tile grid, so the "family" line costs its tiles once. The houses' windows sit on the tile grid too, so they repeat the same tiles.
- The signs are part of the map picture (no sprites, no new palette). They're blocked cells, like a bench. A sign can't stand one or two rows below a building or a tree (someone between them would have to be in front of one and behind the other), so signs stand beside their house or three rows in front of it.

## Changing it
To change a name or move a house, edit those lists and run `python3 tools/art/make_world.py`: it redraws the map, prints the BG tile counts (the map's VRAM is nearly full: DEVELOPMENT_NOTES.md section 10) and re-runs the depth audit (`tools/art/depth_audit.py`), which refuses any spot where a person can't be drawn right. To change the exception itself, add a new decision file.
