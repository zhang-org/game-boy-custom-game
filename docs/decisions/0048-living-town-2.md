# 0048: Living town 2: Aiden's snowman, Ella brushes the pony, Alyssa rides it, Bo's ball and Ma Long walk-up, Billy really fishes, new lines

Date: 2026-12-05 · Status: accepted (Adam, round 8) · **Replaces these parts of earlier decisions:** in [0039](0039-living-town.md), Lillian's SELECT line and Cheng's START line (the lines moved, see 6); the pony's paddock size and the Wang house spots for Aiden, Ella and Alyssa in [0026](0026-town-map-stage4.md) and [0031](0031-town-map-polish-5.md); the lamp at (13, 9); the Wang snowman's one outfit (`snowman_outfit(1)` is no longer shown, see 1). Everything else in those files still applies. Stacked on [0047](0047-town-map-round-8.md) (#121).

Whoever stands at a spot does that spot's thing (a stand-in too, decision 0018). Bo bounces his ball wherever he stands. None of it blocks a cell or changes a game.

## 1. Aiden builds a snowman, and you dress it
- Aiden's spot moved to **(7, 16)**, right beside the Wang house's snowman (`world_snowmen[1]`, (6, 16)). He faces it, and every few seconds he pats on more snow (a little snow puff, `world_fx` 61).
- **Talk to him** (or press A on the snowman): "Help me dress up my snowman! Pick a hat, a scarf and a nose." Then a menu:
  - **Hat:** none, top hat, Santa hat, green bobble beanie.
  - **Scarf:** none, red, green, blue (all striped).
  - **Nose:** carrot (the drawn one), coal button, red berry.
  - A on a row puts on the next one, and you see it on the snowman at once. "Done" (or B) keeps the design. Aiden then says "Looking sharp! Now let's go sledding on the Big Hill!" (the Sled Dash tip).
- Each part is its own sprite (`world_fx` 7/53/54 hats, 8/55/56 scarves, 57/58 noses). A nose frame paints white over the carrot and puts the new nose on.
- **Saved** in record slot **36** (`record_slot::AIDEN_SNOWMAN`; `FIRST_FREE` is now 37): hat in bits 0-1, scarf in bits 2-3, nose in bits 4-5. Use `progress::aiden_snowman()` and `set_aiden_snowman()`. Reset progress clears it, and so does the dev Clear. The progress self-test covers it.
- The other three snowmen still cycle their one outfit.

## 2. Ella brushes the pony, Alyssa rides it
- **The paddock is 2 cells wider** (`PADDOCK` = 8, 9, 13, 12; it was 8-11). It's still open on the right side (column 13, rows 10-11). The lamp at (13, 9) went to make room. Still 22/22 BG blocks.
- **Alyssa's spot is (11, 10), on the pony** (inside the paddock: the cell stays 'H', so nobody can walk in). She sits on it (`FRAME_SIDE_SIT`, always drawn in front of the pony) and rides it from one end to the other at half a pixel a frame. In the middle it **hops a little red-and-white rail** (`world_fx` 60, `world_paddock_rail`). After 4 runs it rests at the far end (the open side) for 5 seconds, then rides again.
- **Ella's spot is (13, 11), at the open side**, facing in. When the pony rests at her end she **brushes its neck** (a red brush with white bristles, `world_fx` 59), and now and then the pony hums a happy note (62).
- **Talk to the pony** (face a paddock cell) while someone rides it: the pony stops (landing a hop) and the rider says her line. With nobody riding, it's the old menu (feed an apple, pat the pony). Without a rider the pony rests at the open side, where you walk up to it.
- With Ella but no rider, she brushes all the time. With a rider but no Ella, the rests are short.

## 3. Bo bounces a ball, and brings the Ma Long news
- **Bo** holds a red paddle in his hand and bounces a ping pong ball on it (`world_fx` 51, 52). It stops when he walks off.
- **Ma Long walk-up, once:** the first time you're on the map with Ping Pong's Gold earned (right after its handover), Bo (or whoever stands at his spot) calls "Hey, <you>!", walks up and says "Ma Long has seen how good you are and wants to play you!" and "Go back in! The Rec Hall's waiting for you." Then he goes back. Saved with `set_malong_announced()` (slot 35, decision 0040).
- After that, his line is "Ma Long is waiting for you in the Rec Hall! Go get him!" until Ma Long is beaten, then "You beat Ma Long?! That golden paddle is so cool!".
- If Ma Long was already beaten before this (an older save), there's no walk-up: the flag is just set.

## 4. Billy really fishes
- Whoever fishes at the igloo: the **bobber bobs** (the rod frames 15 and 47 take turns). Every 3 to 8 seconds there's a **bite**: the rod bends, the line goes taut, the bobber goes under with a splash (48, 50).
- **Every other bite he lands a fish:** a little blue fish (49) flips out of the hole and into the fish cooler beside him. The other bites get away.
- It stops while the fisher walks over to you (the King bait, the trophy).

## 5. Spots
`NPC_SPOTS` is now: Cherry (15, 6), Cheng (29, 16), Lillian (12, 25), Bo (28, 15), Aiden (7, 16), Ella (13, 11), Alyssa (11, 10), Billy (5, 21). Cherry comes first because she has the SELECT tip now (the first `TIP_SPOTS` = 2 spots carry SELECT and START, see `line_spot()`).

## 6. New lines (each fits what they're doing)
| Who | Line |
|---|---|
| Cherry (knitting) | "Knitting goes faster with music! SELECT turns it on/off." |
| Cheng (jogging) | "Lap 41... 42! Want a turn? START: play as someone else." |
| Lillian | "Go say hi to my cats, Pepper and Begonia. They love you!" |
| Bo | "Boing, boing! There's ping pong in the Rec Hall. Beat the CPU!" |
| Aiden | "Help me dress up my snowman! Pick a hat, a scarf and a nose." (then the menu; the Sled Dash tip at the end) |
| Ella | "She loves being brushed! And the reindeer fly: Jingle Flap!" |
| Alyssa | (unchanged) the Show Jumping tip |
| Billy | (unchanged) the ice tip, only a fallback |

Every line was measured against the message box (at most 186 px wide).

## 7. The map no longer runs games inside its own stack frame
- Games are started by `run_exit_action()`, which used to run at the end of `world_map_scene()`, with the map's whole stack frame (every local in the scene) still there. This round's new locals tipped Sled Dash over: it ran at more than twice its frame budget, and the tour got stuck on 6 steps.
- Now the map is `world_map_run()`, never inlined, and `world_map_scene()` calls it, then `run_exit_action()`. Every game gets the stack the map was using. See DEVELOPMENT_NOTES section 10.

## Budgets
- **Sprites:** up to +9 on the map (the rail, the brush, a note, Aiden's 3 parts minus the old outfit, the puff, Bo's paddle and ball, the fish or splash). Same palette (`world_fx`), so no new palette.
- **BG:** 22/22 blocks. The paddock's extra fence and hay reuse tiles.
- **Save:** slot 36 claimed. `FIRST_FREE` = 37.

## Testing
- `make_world.py`: all checks pass (paths, jog route, pond, family doors, depth audit).
- `./build.sh all`.
- Dev tour: 15/15, 0 stuck, no `CHECK FAIL`. Depth sweep: clean (129 spots).
- `SB_PROGRESS_SELFTEST`: ALL PASS, with 4 new `aiden snowman: ...` checks and `reset: Aiden's snowman bare`.
- `SCENARIO=malong`: after the handover, Bo walks up with the news (`EV malong walk-up: Bo`, `SHOT malong_walkup`, `EV malong announced`).
- `SCENARIO=looks` has two new spots, `paddock` and `aiden_snowman`.
- Log lines: `EV living town 2: rider <name> groomer <name> builder <name> bouncer Bo`, `EV living town: talked to the rider <name>`, `EV living town: Aiden's snowman hat h scarf s nose n`, `EV living town: the fisher caught a fish, bite n`, `EV malong walk-up: <name>`.

## Changing it
- Positions: `PADDOCK`, `NPC_SPOTS` and `LAMPS` in `make_world.py` (run it: every check must pass).
- The ride: `RIDE_RUNS`, `REST_FRAMES` and `HOP_HEIGHT` in `world_map.cpp` ("living town 2").
- The art: `living_town_2()` in `make_world_sprites.py`.
- The snowman's choices: `AIDEN_SNOWMAN_HATS/SCARVES/NOSES` in `sb_progress.h`, plus the frame tables `aiden_*_frames` and the names in `design_snowman()`.
- To change a rule above, add a new decision file.
