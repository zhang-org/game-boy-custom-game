# 0059: Ma Long's arena, one medal, the tidier Ping Pong menu and a names board that fits every pair

Date: 2026-12-06 · Status: accepted (Adam, v0.6 playtest, round 9) · **Replaces** the "Unlocking him" part of [0040](0040-ping-pong-ma-long.md) (his place in the menu and what opens it) and his "two gold medals". Everything else in 0040, 0050 and 0053-0055 (how he plays, the golden paddle, slot 35) stays exactly as it is: no gameplay or AI number changed.

## What Adam asked for

1. One gold medal in the centre of Ma Long's chest, not two, in every sprite of him.
2. Ma Long under the **Level** row (Easy / Medium / Hard / Ma Long), not his own choice on the Play row; and a cleaner level and type menu.
3. Ma Long only appears after Bo has walked up with the news outside the Rec Hall, not straight after the Gold.
4. The names board glitched on long pairs ("Charly vs Ma Long" showed as "Charl v Ma Lo").
5. A professional, Olympic-style TV arena for the Ma Long match only.

## 1. One medal

`make_pingpong_malong.py` `medal_front()`: navy ribbons from both sides of the collar meet in a V at one round gold medal in the middle of his chest (shine top left, shade bottom right). It's the only Ma Long sheet (`pingpong_malong`): the match, the menu (he steps up to the table) and the celebration all use it. The side frames already showed one medal. Ma Long doesn't appear on the town map: there Bo brings his news.

## 2. The menu (`choose_settings()` in `pingpong.cpp`)

- Rows: **Play** (Match / Training), **Drill** (training only: Serve / Follow / Random), **Level** (Easy / Medium / Hard, plus **Ma Long** for a match once he's open). Training keeps 3 levels.
- Layout: one box, always 28 tiles wide from tile x 1, top at tile row 2 (it grows down for the Drill row). Each row is a section: its name in blue, centred, and its choices under it, centred as a group, 16 px apart. Nothing moves when you change a choice (the old menu wrapped the chosen one in `<` `>` text, which shifted everything after it).
- The chosen choice of each row is red. On the row you're changing, red arrows sit just outside it (Left/Right changes it). Locked match levels stay greyed out (A explains the lock, as before).
- Below, the shared goal box every other game's menu uses (`sb::goal_box`): the next ornament (or "All gold!"), "Training: Follow / The robot aims at you.", "Locked / Get Silver first", or "{ Ma Long, the legend { / Beat him for a prize!" ("You beat him N times!" once you have). The scoreboard's number sprites hide while the menu is open (the goal box covers the scoreboard).
- With Ma Long highlighted, he steps up to the table in his arena behind the menu; any other choice shows the hall (or the basement for training). Picking Ma Long sets your side to Hard's, as before. Switching to Training while Ma Long is chosen moves the level to the highest open one.

## 3. When he appears

`malong_in_menu()` in `pingpong.cpp`: `progress::malong_unlocked()` (Ping Pong Gold) **and** `progress::malong_announced()` (Bo's walk-up, `world_map.cpp` `malong_news_on_arrival()`, unchanged), or `malong_beaten()` (a save that beat him before the walk-up existed keeps him; the map marks those announced on arrival anyway). So: win Gold, then **Play again** shows no Ma Long; go back to the map, Bo walks up ("Ma Long has seen how good you are and wants to play you!"), go back in, and he's the fourth choice on the Level row. `sb_progress` is not changed.

## 4. The names board

- The bug: the board allowed 96 px, and every pair over that was cut to 5 letters a side ("Charl v Ma Lo"). With Ma Long many pairs were over.
- The fix: the board is wide enough for every pair. `NAME_BOARD_WIDTH` is 110 px; the widest pair today is 108 ("Cherry vs Ma Long", "Alyssa vs Ma Long"). The hall's plaque is now 116 px (x 62-177; the window moved 5 px left and the wreath 7 px right to make room; the snowflakes behind the glass moved with the window), and the arena's broadcast names bar is the same size.
- The dev ROM checks every player x opponent pair (all 10 x 10 and Ma Long) when Ping Pong starts: `EV pingpong names widest Cherry vs Ma Long 108 of 110`, and `CHECK FAIL names_board ...` if a pair ever doesn't fit (a new or renamed character).
- A safety net only (no pair needs it today): " v " instead of " vs ", then the longer name loses a letter at a time with a "." until it fits.

## 5. Ma Long's arena (`tools/art/make_pingpong_arena.py`)

`pingpong_arena` (BG, 188 unique tiles, 40 colours; the hall has 176 / 42) with the hall's table on top (same geometry and physics). Only for the Ma Long match; family matches keep the hall, training keeps the basement.

- A dark arena with a lighting truss and floodlights, packed far stands (a 16 px pattern, cheap in tiles), a **SNOWBERRY GAMES** banner with our own emblem (five snowflakes in blue, gold, white, green and red; no real logo or rings), blue barrier boards and a red court.
- TV broadcast graphics: the names bar at the top (dark with gold edges, like a TV score bar), a **LIVE** bug top left with a blinking red dot, the score panel bottom left (the score cards sit exactly where the hall's are, so the digit sprites don't move), and a TV camera on a tripod bottom right with its red tally light on.
- The family watches from two side stands with blue seats: the same 8 spectators as in the hall (same sprites and palettes), two per step, the lower row in front. They cheer after points as in the hall.
- Camera flashes go off in the far stands now and then (the golden paddle's twinkle frames, 4 sprites).
- Cost: 4 flash sprites and 2 red-light sprites (`pingpong_tally`, 8x8, 2 frames), only while the arena is on screen; both use the small ping pong sprites' shared palette (no new palette). Peak with the celebration: 107/128 sprites, 13/16 sprite palettes, 448 BG tiles (dev ROM `SB_RESOURCE_LOG`). Pause, "How to play" (its pages show the hall) and back put the crowd where the room needs them.

## Testing

- `PINGPONG_TEST_MALONG`: 1 = open (Gold + Bo told you), 2 = beaten, **3 = Gold only (Bo hasn't told you yet: not in the menu)**. `PINGPONG_TEST_OPPONENT=<sb::chr id>` always picks that family opponent. The menu logs `EV pingpong menu <play> <drill> <level> row <n>[ malong open]` and `SHOT pingpong_menu` on every redraw.
- The `malong` scenario shows the whole flow: the handover, Bo's walk-up, then Ma Long on the Level row.
- No bot or difficulty runs (Adam playtests Ma Long himself).

## Changing it

Menu spacing: `MENU_*` constants above `choose_settings()`. Arena art: `make_pingpong_arena.py` (keep `FLASH_AREA`, `TALLY_POS` and the stands' `STEP_TOPS` in sync with `ARENA_*` in `pingpong.cpp`). A longer name: widen the plaque and bar together with `NAME_BOARD_WIDTH` (the dev check says by how much).

## v0.6.1 fixes

Adam, after playtesting round 9: "Ma Long's paddle should be golden too, and search up what he looks like to refine his character model."

- **His paddle is golden.** In every match against him, his paddle is `pingpong_gpaddle` with the same shine sweep as yours (`cpu->set_golden(malong)` in `make_people()`). It uses the shared small-sprite palette like the normal paddle: no new sprite or palette. In the celebration he holds it up while cheering, and when he says "Take my GOLDEN PADDLE!" his own paddle disappears from his hand (`cpu_paddle_given`) as the prize leaves it, so there's only ever one golden paddle on screen. No gameplay or AI change.
- **He looks more like the real Ma Long** (`make_pingpong_malong.py`, all 12 frames). Replaces 0040's look: a short black crop with the top brushed up into a small quiff (one row taller than the family's hair), the forehead showing, short sides with the ears visible; a round, full face with straight dark brows and narrow, calm eyes and a small nose; the red national-team-style shirt now has a **yellow collar and yellow sleeve trim** (our own design: no flag, emblem or sponsor). Black shorts and white shoes as before. Still the **one gold medal** in the centre of his chest. The yellow trim takes the blush's palette entry, so he's still 15 colours.
- Web searches only gave his height (175 cm) and weight (72 kg), a solid, stocky build that the broad-shouldered sheet already has. The hair, face and kit details come from general knowledge of his look.
