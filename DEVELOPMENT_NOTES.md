# How we build Game Boy games for the Chromatic

Notes from our first two prototypes, Flappy Friend (Flappy-style) and Ping Pong Pals (table tennis seen from behind the player, Mario Tennis style). They cover the toolchain, the workflow, and the lessons we learned the hard way, so a new game can start from scratch without repeating the mistakes.

> Sections 1-9 are about the old Game Boy Color prototypes (`src/`, GBDK). The GBA game Christmas Park (`gba/`, Butano), which is the gift, is sections 10-12; its build steps are in [README.md](README.md).

---

## 1. Target hardware

- **ModRetro Chromatic.** It's Game Boy Color compatible, so we build normal GBC ROMs.
- **Everdrive-style flash cart** that loads ROMs from a microSD card.
- We build "GBC-enhanced" ROMs (header flag `0x80`), which still run on an original Game Boy, just without colour.
- Plain 32 KB ROMs (no memory bank controller, or MBC) have been enough so far. We'll need an MBC once a game outgrows 32 KB, and also for battery saves (see section 7).

## 2. Toolchain

| Tool | What it's for | Where it's installed |
|---|---|---|
| [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020) 4.5.0 | C compiler + Game Boy libraries (`lcc`) | `C:\gbdk` |
| [mGBA](https://mgba.io) 0.10.5 | Emulator for testing, plus tile / sprite / palette viewers | `C:\Program Files\mGBA` |

We picked GBDK because it's C, which is easier to iterate on than assembly. It also has good GBC colour support and ships `png2asset` for turning PNG art into tiles.

Setup on a new Windows PC:

```powershell
# GBDK: download gbdk-win64.zip from the GitHub releases page and unzip it to C:\gbdk
# mGBA (the winget id is the author's name, not "mGBA.mGBA"):
winget install --id JeffreyPfau.mGBA -e
```

## 3. Project layout

```
build.ps1          build every game; optionally launch one in mGBA
deploy.ps1         copy all ROMs to the microSD card
src/
  common/          code shared by every game
    characters.h   family characters: 16x16 faces + names + palettes
    font.h         5x7 font (0-9, A-Z, < >)
    gfx.h          helpers: text-art -> tiles, load font, glyph lookup
    music.h        tiny music player
  <game>/          one folder per game -> build/<game>.gbc
    main.c
    art.h
    song.h
build/             output ROMs (don't commit)
```

Every folder in `src/` except `common` becomes its own ROM. Shared code goes in header-only files (`static` functions), because each game is compiled as a single `main.c`.

## 4. The dev loop

1. Edit the code or art.
2. Build everything and open one game in mGBA (takes about 2 seconds):
   ```powershell
   .\build.ps1 -Run pingpong
   ```
3. Play and tweak. All the tuning values are `#define`s at the top of `main.c`, such as gravity, ball speed and CPU difficulty, so changing them is quick.
4. Every few sessions, test on the real Chromatic. Emulators can hide timing and video-memory bugs.
   ```powershell
   .\deploy.ps1 -Drive E      # copies build\*.gbc to E:\HOMEBREW
   ```

mGBA's default keys: X = A, Z = B, Enter = Start, Backspace = Select. Tools → Game state views shows the tiles, sprites and palettes, which helps when graphics look wrong.

## 5. Gotchas we hit (and how we fixed them)

| Problem | Fix |
|---|---|
| `lcc` breaks on paths with spaces | Install GBDK at `C:\gbdk`. The build script `cd`s into the project and uses relative paths only. |
| The build fails with "can't create build\x.gbc" | mGBA locks the open ROM. `build.ps1` closes mGBA before compiling. |
| The build fails because a variable name clashes with a GBDK function (e.g. `cpu_slow`) | GBDK has many global names (`cpu_slow`, `cpu_fast`, `rand` ...). Pick more specific names. |
| Background and sprite tiles overwrite each other | By default, background (BG) tiles and sprite tiles share video memory. Give them separate index ranges (e.g. BG 0–150, sprites 160+, font 200+). |
| 8x16 sprites show garbled tiles | In 8x16 mode, tile pairs are top/bottom: a 16x16 image is TL, BL, TR, BR. `load_sprite16()` in `gfx.h` handles this. |
| Colours wrong on GBC | Each BG tile's palette is set in VRAM bank 1 (`VBK_REG = 1`, write the attributes, `VBK_REG = 0`). Sprite palette = low 3 bits of `set_sprite_prop()`. |
| `warning 158: overflow in implicit constant conversion` | Harmless: tile numbers above 127 in arithmetic. Ignore it. |
| `winget install mGBA.mGBA` not found | The package id is `JeffreyPfau.mGBA`. |

## 6. Techniques that worked well

### Art as text
Sprites and tiles are written as text grids right in the C files (`'.'` = transparent, `1–3` = palette colours) and converted to tiles at boot. This makes it easy to hand-edit faces in a text editor or have Claude draw them. For real portraits later, use PNG + GBDK's `png2asset`.

### Family characters
- Each person is a 16x16 face with two frames (idle, plus a mouth-open "action" frame), plus their own 4-colour palette: skin, hair, outline. Every game shares this through `characters.h`.
- In 16x16, people are recognisable by **hair shape and colour, glasses, a beard, or a signature accessory**, not facial detail.
- A "back of the head" view can be generated automatically by recolouring the skin and inner details to hair colour.

### Text
A tiny 5x7 font is loaded into background tiles, and `put_text()` writes strings onto the tile map. A HUD can go on the **window layer** (a second, non-scrolling background) so it stays put while the background scrolls.

### Scrolling worlds (Flappy)
- The background map is 32 tiles wide and wraps around. Scroll it with `SCX_REG` and draw each new column just before it scrolls into view.
- Collisions are worked out mathematically from world coordinates, not by reading the tiles back.

### Pseudo-3D (Ping Pong)
- **Physics:** the ball has 3D coordinates (x, depth z, height h) in fixed-point (1/16 units).
- **Drawing:** a simple projection maps depth to screen y and width scale, and a shadow sprite on the table sells the height.
- **The table:** it's drawn pixel by pixel at boot, then identical 8x8 tiles are merged.
- **Shots:** instead of free physics, each shot picks a landing spot and a flight time, then solves for the velocity. It nudges the arc up if the ball would clip the net. This makes shots controllable and fun.

### Sound
Raw sound-chip register writes are enough. Our channel split:
- **Ch2:** sound effects
- **Ch1:** bass
- **Ch3 (wave):** melody
- **Ch4 (noise):** drums (and the occasional sound effect)

`music.h` plays songs written as note-name arrays (one entry per eighth note, with hold and rest markers). Select toggles the music.

## 7. Game design lessons from playtesting

- **Start too easy.** Our first version of Ping Pong was impossible. What helped:
  - **Auto-swing** when the ball is in reach, so the buttons only choose shot type and power.
  - Slower ball and a slower CPU.
- **Random CPU mistakes feel unfair. Earned mistakes feel great.** The final CPU scores each incoming shot:
  - **Inputs:** power, plus how far it must run compared with the time it has.
  - **Medium score:** it sends a slow, safe return, which gives you a chance to attack.
  - **High score:** it might also miss.
- **Reward skill visibly.** For example, a "NICE SERVE" for hitting at the top of the toss is faster and rattles the CPU.
- Tune from the `#define`s at the top of the file, one change at a time, then replay.

## 8. Working with Claude Code

- Describe the game in plain words. Claude writes the C, builds it, and opens it in mGBA. Then you playtest and say what feels wrong ("too hard", "make it slower", "the CPU is too perfect").
- Ask for changes in terms of *feel*. Specific numbers are optional, since all the tuning knobs are named `#define`s.
- Claude can't see the emulator window, so the human playtest is the real test.

## 9. Ideas for next time (GBC)

Written for the GBC prototypes. The GBA game already has a menu (the world map) and battery saves.

- **A menu ROM** that holds several mini games in one file (Pico Park style collection). It needs an MBC (e.g. MBC5) once it passes 32 KB.
- **Battery save** for high scores (MBC + SRAM).
- **Real portraits:** PNG faces drawn in Aseprite or Piskel, converted with `png2asset`.
- **Two-player games:** the Game Boy link cable, or pass-and-play turns.

---

## 10. GBA (Christmas Park / Butano) gotchas

Learned the hard way while building the GBA game in `gba/`:

| Problem | What to do |
|---|---|
| `bn::fixed * bn::fixed` returns 0 for small factors | Butano multiplies two fixed values at half precision (6 bits after the point each), so a constant below about 0.016 (1/64) becomes 0. Pony Gallop's rubber band was silently 0. Use an int: `value * 6 / 1000` or `value / 150`. `bn::fixed / bn::fixed` cuts the divisor the same way. |
| `bn::fixed` overflows above ~500 000 | The raw value is an int with 12 bits after the point. `distance * 100` overflowed once distances passed ~5000 px. Compare `.integer()` values instead. |
| A game crashes with "division by zero" when the music starts | The sound bank is corrupt. Two Butano builds running at the same time in one folder broke the maxmod step (a 4 GB `build/bn_audio_soundbank.bin`). Build one at a time. |
| Weird crashes right after switching branches or rebasing | The build folder can mix objects compiled against old headers (`game_info` and the save struct changed). Run `./build.sh clean` (Windows: delete `gba/build`) and rebuild. |
| "No more sprite sort layers available" | At most 16 different (bg priority, z order) pairs among sprites, hidden ones included. Use a few shared z values per scene, never one per object or row. Ping Pong uses up to 13. |
| "No more available colors" | 16 sprite palettes. **The park map uses 15-16** (10 family members each have their own palette, plus the world sprites, snow and up to 4 text colours). Anything new on the map must reuse a palette. Small sprites can share one palette: save them with the same palette list in the art script. |
| A `bn::vector` silently stops adding when full | Snow Dash's Hard course lost its finish line this way. Use `BN_ASSERT(! v.full(), ...)` where dropping things would break the game. |
| Text drawn over menus | HUD labels and HUD sprites at BG priority 0 draw over the UI boxes. Hide them while a box is open (pause, results) and before the intro. |
| Greyed-out text changes blending | `sb::faded_label` (locked levels in `sb::level_menu` and Ping Pong's menu) uses sprite blending and sets the `bn::blending` transparency alpha to 0.35. `level_menu` and Ping Pong's menu put the old alpha back when they close. Anything else that uses `faded_label` in a scene that also blends (Jingle Flap's city fade, the map reflection) must do the same. |
| The park map's BG memory is nearly full | The map's two layers (ground + top) use **1472 of the 2048** BG tiles since the family houses were redrawn from photos (8 + 14 blocks of 32 8bpp tiles; the two 64x64 maps take another 512), so only **1 block** is left while the map is open (dialogue boxes still fit: checked with the tour, intro, handover and post-game scenarios). Tiles go in **blocks of 32** 8bpp tiles, and the two layers together may use **22 blocks** (the dev ROM's `SBT_CORE_RESOURCE_LOG` tour shows `bg_tiles 1472/2048` at the peak). `make_world.py` prints both counts and the blocks, and stops if they need more than 22. Stage 4 ([decision 0026](docs/decisions/0026-town-map-stage4.md)): part A took the top layer down to ~413 tiles (13 blocks: removing the signs freed ~25), and part B's stone paths took the ground to ~275 (9 blocks; each extra edge shape costs ~25 tiles). So the ground has ~13 tiles to spare and the top layer only **3**: a 417th top tile takes the last block. `paint()` already turns ground tiles that the top layer covers completely into plain snow, and puts the snow texture on last (only on plain snow cells), so hidden or mixed tiles cost nothing. Ways to save tiles: put windows and doors on the 8 px grid (`house_window()`), make shapes mirror images about a tile edge (Cascade Mountain, the Christmas tree, the pond and the plaza, both centred on a tile edge: moving the pond 2 px to x = 88 saved 12 tiles), use patterns that repeat every 8 px (siding, brick, the paddock's hay, the Snow Fort's blocks, the igloo's courses), and draw a building's lower part on the ground layer when no one can overlap it (`to_ground` in `paint()`: `LayerCanvas.set()` puts those pixels straight on the ground, whole, even where a lamp in front covers them later, so they keep repeating the same tiles). New map BG art must reuse tiles (keep it on the 16 px grid, repeat patterns) or it won't fit. Anything that needs the screen to itself (games, ornament screen, ending) runs after the map has closed (`run_exit_action()` in `world_map.cpp`). Today (decision 0073): the ground counts 318 of 319 tiles and the top layer 382 of 383 (the converter adds one to each), so anything new on the map has to save tiles first. |
| The map owns the blend alpha | The ice reflection fades by changing the global `bn::blending` transparency alpha every frame. Other map sprites must not use blending (it would fade with the reflection). New map effects (snowballs, presents, the reindeer's nose) use plain sprites. |
| Draw order on the map | A person is drawn either in front of the **whole** top layer or behind all of it. `tools/art/depth_audit.py` (run by `make_world.py`) works out the right choice pixel by pixel for every character at every cell and every pixel of every step, writes it to `sb_world_layout.h` (`world_depth`, used by `is_behind_something()`), and stops the script if a spot has no right answer. Typical causes: a pine right above **and** right below a walkable cell (you'd be in front of one trunk and behind the other crown), something sticking up from the ground layer (it's always under people: tall things go on the top layer), a snowman, lamp or tree one or two rows below a house's front row (put it right below the house, beside it, or three rows in front of it). Fix by moving things; the script names the cells. |
| A game hangs on its first screen (no error screen, no more log lines) | The stack ran out. It lives in IWRAM (32 KB) with every global that isn't marked `BN_DATA_EWRAM_BSS`, and a game's object (Snowball Fight's is about 5 KB) sits on the stack above the map's scene. In stage 2, Snowball Fight put 3.5 KB of path-search buffers in IWRAM, and a dev-only `long long` division pulled 3 KB of library code into IWRAM (`_stdgba_ldiv`). Jingle Flap and Snowball Fight then hung in the dev tour. Keep big arrays in EWRAM (`BN_DATA_EWRAM_BSS`) and never divide 64-bit numbers. After a change, compare `__bss_end__` in `build_dev/christmas_park_dev.map` with the one from `main`. Living town 2 ([decision 0048](docs/decisions/0048-living-town-2.md)) hit this again: the map's own locals grew, and Snow Dash (run from inside `world_map_scene()`) slowed to a crawl and broke the tour. The map now lives in its own never-inlined function (`world_map_run()`), so its whole stack frame is gone before `run_exit_action()` starts a game. Keep games out of that function. |
| The stack in the park | `world_map_run()` alone takes 8.6 KB of the 18 KB stack, and a talk, `idle()`, the living town's ticks and a path search sit on top of it. The path search had its 3 KB of buffers on the stack: the dev ROM ran over the end while someone fed the pony (silently: it wrote over other variables). They're in EWRAM now (v0.8, [decision 0113](docs/decisions/0113-saving-crashes-jingle-bells.md)): don't put an array of map cells on the stack. The park also peaks at 112 of the 128 sprites (after the ending, with a 3-line text box open). |
| Text with no room | In the gift ROM `sb::label` leaves the text out when there's no sprite, palette or tile left (v0.8); the dev ROM still stops with the error screen, so test text there. |
| Paths on the map | Adam's rule (stage 3): every path is at least 2 cells wide, so nothing pinches it to one. `ROADS` in `make_world.py` are rectangles of cells, all painted `PATH_WIDTH` (36 px) wide; a 1-cell-thick one (a path up to a door, the roads lined up with the tree) needs free cells on both sides. `check_paths()` stops the script if a lamp, snowman, tree, bench or someone's spot pinches a path. |
| Map sprites and CPU | The map is at 14/16 sprite palettes (16 while text shows) and ~0.6 CPU walking (each falling snowflake costs about 2%; text boxes reach ~0.95). New map sprites use the world sprite palette (`make_world_sprites.py`) and reuse the existing (bg priority, z) pairs. One-off effects share the `effect` sprite (`take_effect()`; between them it's the sparkle on the tree). The chimney smoke (4 soft puffs per chimney, like the Ice Fishing cabin's, `world_fx` 12-14), the igloo fisher's rod (`world_fx` 15) and the King of the Pond trophy over the igloo (`world_trophy`, 32x16, once `progress::king_caught_count() > 0`) use BG priority 1, z -1, like the "!" bubbles. The 10 hidden presents (one for each of the family: present i is for character i) are `world_fx` 16-25 (glinting 26-35), each its own wrapping and size; found, they sit under the tree between the two map layers (BG priority 3, z 2, the footprints' pair: in front of the trunk, which `make_world.py` puts on the ground layer, and behind the branches; decision 0031) and `put_above()` keeps the front row in front. The King bait is `world_fx` 36. The world sprite palette has no black any more (stage 4: BLACK became BLUE for the presents; dark details use OUTL). The 7 game doormats twinkle now and then (decision 0031, it replaced the stage 4 badges): `world_door_glint` (8x8, 3 frames), one sprite per doormat (`world_doormats` in `sb_world_layout.h`) on the footprints' pair (BG priority 3, z 2), hidden between glints. The found presents now show smaller pile frames (`world_fx` 37-46) entirely below the branches and between the guides; `depth_audit.py` stops `make_world.py` if a box touches the top layer or a guide (decision 0039). **The living town** (decision 0039): people and animals who move on their own step cell to cell on whole pixels (so the depth table sorts them), start new steps only in the walk loop (`living_tick(true)`; in scenes they finish the step and wait), and people who move stay in `npcs` (their cell is taken from the start of a step). You walk at 1 px a frame like Cheng and run (B) at 2; scenes walk people at `SCENE_SPEED` 2 ([decision 0080](docs/decisions/0080-walking-speed-handheld-no-friend-counter.md)). Cheng jogs `world_jog_route` (`check_jog_route()` makes sure he can never cut anyone off), Cherry knits (`chr_cherry` frames 12-15), Lillian's cats (`world_cats`, world palette, 2 sprites, never in anyone's way) wander round her or follow you as Lillian. At the tree Adam takes photos (`chr_adam` 12-17) and Charly plays on his handheld (`chr_charly` 12-15), and Lillian pets and feeds her cats (`chr_lillian` 12-14): [decision 0074](docs/decisions/0074-family-idles.md). Scenes, text boxes, menus and reactions put all that away (`family_stop()`). `sort_people()` compares feet (the cats are 16 px tall) and works the boxes out once a frame. |
| Something new to press A on in the park | Add it to `target_at()` in `world_map.cpp` (the A button and the reactions share it, [decision 0072](docs/decisions/0072-town-reacts.md)), then run the `SBT_MAP_REACT_SWEEP` check (§11). |

**Test switches** (all off in normal builds; pass them as `make USERFLAGS=...`, or `-u` / `-UserFlags` for the dev ROM). Every switch is named `SBT_<AREA>_<WHAT>` and listed, one line each, in `gba/include/sb_test_flags.h` and in the table in §11 ([decision 0068](docs/decisions/0068-dev-rom-simplified.md)); the old names (`SB_TEST_GAME`, `SLED_AUTOPILOT`, ...) still work. How to use them:
- `SBT_CORE_GAME=<id>` boots straight into one game.
- `SBT_CORE_EARNED=<7 digits>` / `SBT_CORE_AWARDED=<7 digits>` set the earned / handed-over ornament tier (0-3) of each game at boot, one digit per game in `sb::game_id` order (e.g. `1200000`). `SBT_MAP_PRESENTS=<0-10>` marks that many hidden presents found. The tiers are set exactly at every boot (lower ones too). `SB_PROGRESS_SELFTEST` logs PASS/FAIL lines for `sb_progress` (needs a new save).
- `SBT_CORE_ENDING_SEEN` marks the ending as seen (saved; use a new save to undo it), to see the star on the map tree.
- `SBT_CORE_LONG_RECORDS` writes the widest realistic record for every game: Ping Pong "255 wins", Gingerbread Jump "99999 m", 5-digit scores, held by Alyssa or Cherry. It fills every level up to the given one.
  - The bare switch (= Medium) is the doormat box's worst case.
  - `=0` (Easy) is the High scores worst case.
  - `=2` fills every level, for a game's top 5 (Start > High scores, A on a game).
  - Records only go up, so use a new save.
- `SBT_CORE_ENDING` marks all 10 presents found (saved) and plays the ending at boot, then carries on to the title screen.
- `SBT_CORE_MODE_MENU` shows the mode picker (`sb::mode_menu`, Snowball Fight's planned modes) at boot, again after every choice, and logs it. The picker is one list with a header per mode ([decision 0016](docs/decisions/0016-mode-menu-one-list.md)); in the dev ROM each move logs `EV menu <game> <mode> <level, -1 for Play> [locked]`.
- `SBT_CORE_ORNAMENT_SCREEN` opens the ornament screen at boot, again every time it's closed (with `SBT_CORE_RESOURCE_LOG`, to check it frees everything).
- To test the full ending flow: `SBT_CORE_EARNED=3333333 SBT_CORE_AWARDED=3333330 SBT_MAP_PRESENTS=10` and a new save, then talk to Adam or Charly: the last Gold is handed over, then the ending plays and the map comes back with the star on the tree.
- `make USERFLAGS=...` builds run one after another can quietly reuse old objects. Before each one: wait a second, delete `christmas_park.gba`/`christmas_park.elf` and touch the files that read the flags (`main.cpp`, `world_map.cpp`, `sb_progress.cpp`, and `sb_core.cpp` for `SBT_CORE_RESOURCE_LOG`).
- `SBT_SNOW_WALL_AUDIT` (with `SBT_CORE_GAME=6`, dev ROM): before the game starts, throws ~58 000 snowballs (your quick throw, the CPUs' and a charged one) at a wall block from every distance, row and direction and checks that every one drawn touching it knocks it ([decision 0024](docs/decisions/0024-snowball-ab-throws-wall-hits.md)). Harness: `waitlog snowball wall audit done 40000`; a `WALLAUDIT` line per throw type x direction x distance, `CHECK FAIL snowball wall_audit ...` for a miss. Rerun it after changing the snowball or wall art. Snowball Fight's player throws log `EV snowball throw quick|charged windup <frames> power <0-256>`, rolls `EV snowball roll <dir> from <x> <y> charge <frames>` and `EV snowball roll end <x> <y>`.
- `SBT_SNOW_ROLL_AUDIT` (with `SBT_CORE_GAME=6`, dev ROM; [decision 0110](docs/decisions/0110-snow-fort-roll-maps-heart.md)): rolls from all over every arena (`CHECK FAIL snowball roll_audit` if one goes into or through a wall or a person), then acts out each move (tap, charge, roll into a wall / a person / the edge, hit in mid-roll...) with a `MOVE` line a frame, `SHOT snow_<move>_<frame>` and a `CHECK FAIL snowball move ...` if one goes wrong. Harness: `waitlog snowball roll audit done 90000` with `--shot-on-log`. Rerun it after changing an arena.
- `SBT_CORE_RESOURCE_LOG` logs the peak sprites, palettes, tiles and CPU, with one `SCENE` line per scene.
- Gingerbread Jump ([decision 0021](docs/decisions/0021-star-climb.md), zoomed out with no toys since [0027](docs/decisions/0027-star-climb-camera-and-feel.md)): `SBT_CLIMB_START=<metres>` starts the climb that high (to see the rooftops, the clouds or the Aurora at once); in the dev ROM, Up / Down on "Get ready" picks the place you start at, with "1000 m gift" as the last stop, and L switches the gingerbread man on or off (see §11, decisions [0077](docs/decisions/0077-star-climb-clouds.md) and [0082](docs/decisions/0082-star-climb-1000-m.md)), and R during a climb calls the gingerbread rocket (decision 0101). `SBT_CLIMB_BABY=0|1` starts with the gingerbread man off / on. `SBT_CLIMB_FALLS=<n>` (with `SBT_CLIMB_BOT=3 SBT_CLIMB_BABY=1`) forces about n catches spread over every place, half the places from just below the change and a quarter of the falls right after a tow, and logs `FALLTEST ...` lines (`BAD` = not set down on a solid platform well on screen, or a second fall within 300 frames); it ends with `FALLTEST DONE <n> catches, bad <b>`. Each place (its name, backdrop, platforms, one-jump block, sizes and gaps) is one row of `PLACES` in `climb.cpp`: move, add or take out a row to change the climb ([decision 0081](docs/decisions/0081-star-climb-blocks-and-sizes.md)).
- Winter Derby switches:
  - `SBT_HORSE_XC_ONLY=<kind>` makes every cross-country obstacle one kind (`obstacle_kind` in `horse_jumps.h`: 0-1 small fence, 2-3 tall fence, 4 wall, 5 garland, 6 low ring, 7 high ring). Both modes use the same obstacles since [decision 0032](docs/decisions/0032-show-jumping-rings-and-garlands.md).
  - `SBT_HORSE_BOT=1|2|3` (strong / average / weak; decisions 0025 and 0032) rides by itself: each obstacle gets a random takeoff error (up to 2 / 4 / 6 frames), hold error (2 / 4 / 5 frames; the weak one also lets go 3 frames early) and duck error (it holds B from ~8 frames before a garland to ~8 after, give or take the same 2 / 4 / 6), and the average / weak one reads 10 / 30 % of the obstacles wrong (does another kind's move: another hold, or a duck). Add `SBT_HORSE_BOT_HOLD=<frames>` (arena only) and it holds A that long at every obstacle (it never ducks), with the same takeoff error: `=20` is "always hold A" (it misses every low ring and garland since decision 0032), `=3` "always tap" (knocks every tall fence and high ring). Add `SBT_HORSE_BOT_DASH=<frames>` and it also holds B (the duck dash, decision 0043) everywhere except from that many frames (give or take its timing, at least 1) before each takeoff; the round / run lines then end `ground_min <frames>` (the shortest landing-to-takeoff time). Add `SBT_HORSE_BOT_LOOP` and it rides round after round with no results card and no records: the arena goes Easy, Medium, Hard, Easy ... (`Show jumping round: <level> knocked <n> of <fences> ...`), cross-country ride after ride (`Show jumping endless: score ...`). Use it with `SBT_CORE_GAME=5`. A harness script for cross-country: tap A 6 times (the 5 pages and the card), Down 3 times (to Cross-country's Play), A, then A 5 times (its 4 pages and card).
  - The dev ROM logs `EV horse knock|pass <n>-<small|tall|wall|garland|lowring|highring> ...` for every judging event in the arena (a knock says `low`, `high` or `noduck`), `EV horse xc knock <kind> ...` in cross-country, and `SHOT horse_knock` at every knock.
  - `SBT_HORSE_DUCK_SHEET` (with `SBT_CORE_GAME=5`; [decision 0060](docs/decisions/0060-show-jumping-garland-depth-crouch-smoke-score.md)): the duck audit before the game. Every rider ducks under a garland (`SHOT horse_duck_<name>_<n>`), again with only the sprites on magenta (`horse_duckm_...`) and sitting up (`horse_upm_...`); shot 5 of each ride knocks (the head-down pose). Then each rider alone, crouched and sitting, at full size and 3/4 (`horse_rider_<name>`). Harness: `waitlog horse duck sheet done 30000` with `--shot-on-log`, then `python3 gba/tools/art/horse_duck_audit.py <outdir>` lists any see-through pixel shut in by the rider or horse (0 today). Rerun it after redrawing a character. Every crouch logs `EV horse crouch <name> holes_filled <n>`.
  - `SBT_HORSE_FENCE_SHEET` (with `SBT_CORE_GAME=5`; v0.6.1, see decision 0060): the draw order audit before the game. The horse rides past every obstacle kind cleared, run straight through (knocked) and with a jump too small, a shot every 2 frames near it (`SHOT horse_fence_<kind>_<clear|run|low>_<nn>`). Harness: `waitlog horse fence sheet done 40000` with `--shot-on-log`. Every obstacle is two sprites: the whole thing behind the horse and its near half (`FRONT_FRAME` in `horse_jumps.h`) in front.
- Autopilots: `SBT_SLED_BOT=1..3` (see the Snow Dash switches below), `SBT_HORSE_BOT=1..3`, `SBT_FISH_BOT`, `SBT_CLIMB_BOT=1..3` (Gingerbread Jump: weak / average / strong, climb after climb, logs `climb: run N end height H frames F springs S rocket R`; it goes for a rocket it can reach; with `SBT_CORE_GAME=3`), `SBT_SNOW_BOT`, `SBT_FLAP_BOT` (flies only while R is held, so a script decides when to crash).
  `SBT_FISH_BOT=1..3` (weak / average / strong) plays Ice Fishing run after run with no results screen and logs `fishing: run N end score ... fish ... perfect ... knocked ... king ... frames ...` per run (a bare `-DSBT_FISH_BOT` is the weak one). Use it with `SBT_CORE_GAME=4` and tap A through the first-time how-to pages. The bots reel with A (the only reel since v0.6.1, decision 0061; Up does nothing) and wait (let go) for fish they can reach (the average one only for fish worth 25 or more, the weak one never). Each cast logs `fishing: cast water <lanes> lanes, worth <points>`: the fixed set of fish it starts with (decision 0029; nothing respawns). Other Ice Fishing switches (decisions [0019](docs/decisions/0019-ice-fishing-casts.md), [0029](docs/decisions/0029-king-of-the-pond-polish.md) and [0033](docs/decisions/0033-ice-fishing-shark.md)): `SBT_FISH_METER_SWEEP=<j>` (the perfect-zone test: casts over and over, logs `fishing: sweep jitter j casts N perfect K` every 100 casts; j = 0 presses at a random moment, j > 0 aims off by up to j frames), `SBT_FISH_PERFECT` (every cast perfect; with `SBT_FISH_KING_BAIT` it plays both King hints, then the King on cast 3), `SBT_FISH_KING_SCENE` (gives the bait, so it's golden; the first cast of every run goes straight to the King cutscene), `SBT_FISH_KING_SCENE_NO_BAIT` (the same without giving the bait: the plain bait shows) `SBT_FISH_PLAYER=<id>` (play as that character, e.g. 2 = Billy, to see his stand-in Lillian help and call him by name), `SBT_FISH_SHARK` (the Ice Shark's shadow comes half a second after the first fish is hooked, then again every 4 s of reeling; logs `SHOT fishing_shark_shadow` / `_warn` / `_dash` / `_pass` / `_bite` / `_ate` and `EV fishing shark shadow|warn|lock|ate|dodged ...`) and `SBT_FISH_NO_SHARK` (no shark, to compare bot scores; [decision 0033](docs/decisions/0033-ice-fishing-shark.md)). The run line ends `sharks <n> bites <n> eaten <n>`. In the dev ROM, while the meter swings: L+A = a perfect cast, R+A = the King cutscene (with the bait as it is), L+B = King bait on/off. Once the King has been caught (`progress::king_caught_count() > 0`), holding A plays the cutscene 4x as fast. The cutscene logs `SHOT fishing_king_arrive` / `_bite` / `_help` / `_burst` / `_reveal` / `_landed` / `_celebrate`, and `EV fishing king scene helper <name> stood_in <0|1> bait <0|1> skippable <0|1>`.
  `SBT_FISH_STRIP=<n>` (with `SBT_CORE_GAME=4`) starts every cast's reel with n fish already on the line, every kind in turn, to check the catch strip ([decision 0042](docs/decisions/0042-ice-fishing-catch-strip-new-fish.md)); its dev-log shots are `fishing_strip_1` / `_5` / `_10`, `fishing_strip_bump` and `fishing_strip_lost_bump` / `_shark`.
- Ping Pong ([decision 0040](docs/decisions/0040-ping-pong-ma-long.md)): `SBT_PONG_BOT=1|2|3` (weak / average / strong; with `SBT_CORE_GAME=1`) plays your side with your own buttons (it presses them through `keys::` in `pingpong.cpp`, so every rule applies) and skips the pages, menus, results, records and ornaments: `SBT_PONG_BOT_MATCHES` matches (default 30) at `SBT_PONG_BOT_LEVEL` (0-2 Easy-Hard, 3 Ma Long, the default), logging `PPBOT match <n> ... won|lost a-b ...` and `PPBOT done ... won W of N` (harness: `waitlog PPBOT done 3000000`; a Ma Long match is about 4500 frames). `-DSBT_PONG_BOT_POINTS` adds a `PPPOINT` line per point and a `PPSHOT` line per shot of yours (its power and difficulty, and the CPU's plan). `-DSBT_PONG_BOT_NOCHARGE` is the no-input check: the bot walks to every ball but never presses A/B in a rally, and stops after 3000 automatic swings (`PPBOT done nocharge ... whiffs W close_whiffs C`; rallies of plain pushes against Easy-Hard never end otherwise). Every `PPBOT done` line also counts `auto_hits`, `whiffs` and `close_whiffs` (a miss within 22 px to the side: should be 0 with no input). Dev scenarios `malong` (Ping Pong Gold just earned, on its doormat: the handover and Bo's walk-up, then Ma Long is on the menu's Level row: [decision 0059](docs/decisions/0059-ma-long-arena-and-menu.md)) and `malongbeat` (the same with him beaten: Bo walks up and you give him the golden paddle, then he bounces his ball with it on the map, [decision 0108](docs/decisions/0108-golden-paddle-and-camera.md); `-p bo`: Cheng walks up). `SBT_PONG_OPPONENT=<sb::chr id>` always picks that family opponent (the names board's longest pairs); the menu logs `EV pingpong menu <play> <drill> <level> row <n>[ malong open]` and the dev ROM checks every names-board pair at start (`EV pingpong names widest ...`, `CHECK FAIL names_board`).

- Snow Dash switches (with `-DSBT_CORE_GAME=2`; decisions [0023](docs/decisions/0023-sled-hearts-levels.md) and [0030](docs/decisions/0030-sled-level-scoring-removed.md): no score in the levels, Endless keeps the only record, obstacle looks, the wipeout scene):
  - `SBT_SLED_BOT=1|2|3`: a bot steers, weak / average / strong. It dodges what it sees `80 / 120 / 160` px ahead, aims for ramps and gates (in a level every bot does, since a miss costs a heart; in Endless the strong one chases every gate and the weak one ignores them), and each reacts late like a person (`14 / 9 / 5` frames; `SBT_SLED_BOT_LAG=<frames>` overrides). The levels have their gates again since [decision 0067](docs/decisions/0067-skiing-round-2.md) (0065 had taken them out).
  - `SBT_SLED_BOT_LOOP=0|1|2|3` (with `SBT_SLED_BOT`): rides Easy / Medium / Hard (3 = Endless) `SBT_SLED_BOT_RUNS` times in a row (default 30) with no menus, results or records, logs `EV sled bot level <n> cleared|wipeout score ... gates p/t together ... jumps ... crashes ...` per run (a level's "score" is just its metres: levels score nothing), then `EV sled bot done`. Use `waitlog sled bot done 300000`. The bots skip the wipeout scene.
  - `SBT_SLED_FINISH=0|1|2`: skips the pages and menu and starts that level a few seconds above its finish line: the banner, the celebration (`SHOT sled_finish`), the ornament and the results.
  - `SBT_SLED_TRICK=0..3` (spin, flip, hands, roll) or `9` (each in turn): starts Easy with a ramp straight ahead in every section, that trick on every jump, `SHOT sled_trick_<name>` mid-air.
  - `SBT_SLED_WIPEOUT=0..3`: skips the pages and menu and starts that level (3 = Endless) with one heart left and a boulder straight ahead: the wipeout scene (`SHOT sled_wipeout_slowmo`, `_tumble`, `_landed`, `_stamp`; the dev ROM logs these in every wipeout), then the results box. Harness: `waitlog sled_wipeout_stamp 3000`.
  - `SBT_SLED_OBSTACLES`: starts Easy with every obstacle look in rows either side of the sled's way down, `SHOT sled_obstacles`.
  - `SBT_SLED_MISS=0..3` ([decision 0034](docs/decisions/0034-sled-missed-gates-and-family.md)): starts that level (3 = Endless) with three gates far off the sled's straight way down: a level loses a heart at each (`SHOT sled_missed`) and the third is the wipeout; Endless loses none. `SBT_SLED_PLAYER=<sb::chr id>` rides as that character (who pushes at the top, who cheers at the finish). Every run logs `EV sled push <names>` / `SHOT sled_push`, a level's finish `EV sled finish crowd 9` / `SHOT sled_cheer_run` (twice, mid run-in) / `SHOT sled_cheer`, a level's results box `SHOT sled_results`. The finish crowd takes 10 of the 16 sprite palettes (15/16 in all): nothing new may appear on screen during it. The family at the sides (they come and go on paths in the forest banks: decision 0069) log `EV sled side <name> walks|sleds at <d> left|right` and `SHOT sled_side_walk` / `sled_side_sled`; `SIDE_FAMILY` turns them off. A Together! jump in Endless logs `SHOT sled_gates_now` and `EV sled gates now <value>` ([decision 0069](docs/decisions/0069-big-hill-round-3.md)).
  - `SBT_SLED_FINISH_LOSE=<digits>` (with `SBT_SLED_FINISH`; decision 0034 round 3): one thing per digit on the run-in to the finish, 80 px apart from 140 px below the start: `1` a boulder straight ahead (a crash), `2` a gate far to the side (a miss), anything else nothing (`99992` = a miss just above the line). Checks that the HUD hearts at the finish match the hearts left (`CHECK FAIL sled finish_hearts` / `cheer_hearts`); the results log `EV sled results hearts <n> lost <n>`. Harness: `waitlog sled level over 3000`, `wait 90`, `tap A` (the ornament banner), `waitlog sled results hearts 600`.
  - `SBT_SLED_NO_LAUNCH` brings back the old jumps that landed on the log. The dev log always shows `EV sled jump <n> trick <name>`, `EV sled hit <thing> look <look> ... crash <n>`, `EV sled wipeout at <m> m`, `EV sled wiped out stamp` and `EV sled level over ...` / `EV sled endless over ...`.
  - The forest banks ([decision 0069](docs/decisions/0069-big-hill-round-3.md)): no trees are painted into the hill. `sled_hill.bmp` holds the snow and the bank pieces (40x64 px; `make_sled.py` checks that they join), and `src/games/sled_bank.h` copies random pieces into a RAM map just below the screen. A path is a piece with no trees in the way: ask `bank::earliest()` where one can still go, then `add_path()`. Pieces are 80 px of hill long, so anything that moves the hill back (`ENDLESS_REBASE`) must do it by a multiple of 320. Nothing from the play area may be laid on the banks. `sled_fx`, `sled_puff` and `sled_track` share `sled_course`'s palette: keep their colours in its list.
  - Skiing ([decision 0065](docs/decisions/0065-skiing-gateless-levels-hidden-endless.md)): Endless is skied. `-DSBT_SLED_SKIS` unlocks it (with `SBT_SLED_WIPEOUT=3` or `SBT_SLED_MISS=3` it starts straight on skis). Every Endless run logs `EV sled rider skis as <name>[ hat]`, `EV sled ski teacher Cherry` (or `EV sled ski teachers Charly Billy Bo` as Cherry), `SHOT sled_ski_teacher` (mid-lead), `EV sled ski teacher peels off left|right`, `SHOT sled_ski_wave`, `EV sled ski teacher gone`; a ski wipeout `EV sled ski <name> skis in to help you up` and `SHOT sled_ski_helper_coming` / `sled_ski_helper` / `sled_ski_helper_pull` / `sled_ski_helper_up`. Round 3 ([decision 0069](docs/decisions/0069-big-hill-round-3.md)): 10 gates bring a friend's visit (the player is never told the number, [decision 0080](docs/decisions/0080-walking-speed-handheld-no-friend-counter.md)). `-DSBT_SLED_CALM` starts ski Endless with no teacher and one visit after another straight down the middle; `SBT_SLED_TOGETHER=0..3` picks the trick, `SBT_SLED_SETUP=0..3` the ramps, `SBT_SLED_SEED=<n>` the hill. A visit logs `EV sled visit earned`, `... laid <setup> <trick>`, `... <name> skis in ... frame <f>`, `EV sled together <n>`, `... gone ... together|missed` and `SHOT sled_visit`; the side family's paths `SHOT sled_side_path_in` / `sled_side_path_out` / `sled_side_walk_in`. `SBT_SLED_WIPE_SEED=<runs>` has that many ski wipeouts in a row (with `SBT_SLED_CALM` in the middle of a visit) and logs whether the helper found a clear way (`helper ok over 0`), then `EV sled wipe done`. `CHECK FAIL sled buddy over something` in any dev log means a skier was drawn over something. Things on the hill sort against you and a buddy further up or down the hill (`depth_z()`, up to 10 sort layers at priority 2): keep new skiing sprites on those layers. The skier is two sprites: the 32x32 ski sheet (`graphics/ski/ski_<name>[_hat]`, `tools/art/make_ski.py`, notes in `tools/art/ski_sheets.md`) and `ski_skis` (16x16, the long skis on the snow, behind the skier). Don't put a README or anything but sprite BMP/JSON pairs in a `graphics/` folder: Butano's graphics tool stops the build on it.
  - The wipeout greys the scene with per-palette grayscale (`sprite_palette_ptr::set_grayscale_intensity()` on the hill's, sled's, course's, obstacles', tracks', puffs' and effects' palettes, not the rider's or the stamp's), so the results box and its text keep their colours. `end_wipe()` sets them back to 0 before the next run and before the map.

With the headless harness (`gba/tools/harness/`), `mash N SEED` fuzzes with random buttons.

**Music and sound (GBA).** Everything in `gba/audio/` is generated: edit `gba/tools/music/songs.py` (tunes), `modfile.py` (instruments, all synthesised by us) or `make_audio.py` / `sfx_<game>.py` (sound effects), then run `python3 gba/tools/music/make_audio.py` and commit the scripts and the audio together. The output is byte-for-byte repeatable, and only the files whose recipe changed come out different. The stage 4 songs are 32 bars (A A2 B A2) with plucky "chip", "celesta", "mallet" and "pbass" instruments, an optional swing (`"swing": (7, 5)` alternates the row lengths, so the tempo stays the same) and a per-song `"gain"` that evens out loudness. Keep each song's loudness about the same: measure a render (sum of channels, one full channel at volume 64 = 1.0). In stage 4 the songs sit at about 0.25 to 0.30 RMS with peaks under about 2.2. maxmod clamps the final 8-bit mix, and one full-volume channel at our music volume (0.45) uses only about a quarter of it, so there's headroom for sound effects on top. The harness's `--wav out.wav` records the real output; that option needs a harness built from the current `harness.c`. Gingerbread Jump and Snowball Fight share `catch_song`.

## 11. Dev ROM (christmas_park_dev.gba)

A second build of the same code with `-DSB_DEV`, for testing any part of the game without playing up to it, and for reliable AI audits. The gift ROM (`christmas_park.gba`) contains none of it: every dev line sits behind `#ifdef SB_DEV` (or the `SB_EV` / `SB_CHECK` / `SB_SCENE` / `SB_DEV_ONLY` macros, which compile to nothing). The dev ROM has its own build folder (`gba/build_dev/`) and its own save (`christmas_park_dev.sav`).

**Build**
- Mac: `./build.sh dev [-s <scenario>] [-p <name>] [-u "<flags>"] [-r]`. Windows: `.\build.ps1 -Dev [-Scenario <name>] [-Player <name>] [-UserFlags "<flags>"] [-Run]`. Or `make DEV=1 [SCENARIO=<name>] [PLAYER=<name>] [USERFLAGS=...]` in `gba/`.
- `-u` / `-UserFlags` pass extra compiler flags (the §10 test switches) to this one build. The `USERFLAGS` environment variable still works, but in PowerShell `$env:USERFLAGS` stays set for every later build in that window. So a normal build (`christmas_park.gba`) with extra flags from either one prints a `WARNING: ... not the gift ROM` line.
- The title (bottom left) and the dev menu footer show the build stamp: commit (`+` = uncommitted changes) and build date.
- Changing `SCENARIO` / `USERFLAGS` rebuilds all dev objects by itself (the Makefile remembers the last flags in `build_dev/sb_dev_flags.txt`), so the stale-object trap from §10 doesn't apply to dev builds.

**Dev menu:** L+R+Start on the title screen, or Start > Dev (the first item) on the map. Five pages, one per area ([decision 0068](docs/decisions/0068-dev-rom-simplified.md)); the bottom line always shows the build stamp. Every scenario is on one page: its row shows what it is on the left and its `-s` name on the right. Starting one sets the state *and* puts you in place on the map; it asks "Replace the progress?" first, like Presets (not `adam` / `charly`, which only skip the intro and change the player, and not Play now, which keeps the progress). It keeps the current player.
| Page | What |
|---|---|
| Story | `intro`, `handover0`..`handover6` (Bronze: Flap .. Snowball), `multi`, `lastgold`, `goldsfirst`, `lastpresent`, `postending`, `oldending`, `adam`, `charly`. |
| Games | The 7 games (with each one's earned tier). A opens that game's page: **Play now** (`flappy`, `pingpong`, `sled`, `climb`, `fishing`, `horse`, `snowball`), **Medium open** (`medium`, for this game), and the game's own scenarios: Ping Pong `malong`, `malongbeat`; Snow Dash `skis`; Winter Derby `bells`; Ice Fishing `kingbait`, `asbilly`, `kinghunt`, `kingfresh`, `kingcaught`. |
| Map spots | `ice`, `present10`, `presents`, `igloo`, `doors`, `easton`, `looks`, `depth`. |
| Saves | Progress, Presets, Snapshots, Checklist (below). The row shows the progress summary. |
| Tools | Tour (`tour`, the 17-step smoke test), Debug, Variants, Mini art (below). |
| Saves > Progress | Each game's earned and handed-over tier, presents 1-10 (with who each is for), snowman outfits, intro / ending seen, King bait and King caught (0-3), skis, bells, Easton knows (Nobody / Everyone, with Billy's fish), player. Saved at once. No edit can leave a state the progress check flags: turning "Ending seen" on asks "Hand over all Gold too?" (Yes sets every Gold earned and handed over), and taking a Gold away while the ending is seen asks "Clear Ending seen too?". |
| Saves > Presets | New save, All Bronze, All Silver, One Gold left, All Gold (7 handovers waiting), All Gold + presents, After the ending. |
| Saves > Snapshots | 4 slots: Store / Restore / Wipe the played file's save (not the dev settings or variants). Restoring starts its top 5 again from the records in it. |
| Saves > Checklist | 30 test items, ticked with A, saved. "n/30 done". Only a person ticks them (the auto tour doesn't). |
| Tools > Variants | Prototype variants (below). |
| Tools > Debug | Map overlay, verbose event log, **Ornament card**: Left/Right pick a game (and on "Card mode" a mode: Main / Endless), A shows that game's next-ornament card as it is now (§12). |
| Tools > Mini art | The 16x16 minis of all 10 characters on the snow (`sb_characters_mini.h`): Left/Right cycles walk / throw / hit / knocked down / cheer, Up/Down moves the player arrow and ring, A puts on team scarves and rings. |

**Scenarios** (`-s <name>` boots straight into one, skipping the title, the save files and character select):
`flappy`, `pingpong`, `sled`, `climb`, `fishing`, `horse`, `snowball` (decision 0068: play that game at once, the progress as it is; leaving it opens the map on its doormat. For people. Bots and audits use `SBT_CORE_GAME=<id>`, which replays the game forever with no map), `intro`, `handover0`..`handover6` (Bronze earned in game N, standing on its doormat; the handover plays), `multi` (Gold earned at once: only Gold is handed over), `lastgold` (last Gold handover with all 10 presents found → ending → star), `goldsfirst` (the same with 3 presents still lost: no ending, the guides say how many are left), `lastpresent` (every Gold handed over, next to the last present: A collects it, then the ending starts by itself), `ice` (on the shore where the pond puzzle starts, facing its first slide: the slides in `world_ice_moves`, today Left, Up, Right, Down, Left, Up, Right (decision 0045), pick up the present on the ice), `present10` (9/10 found, next to the 10th, Alyssa's: A collects it, "A present for Alyssa!", then "ALL TEN?!" and how many Golds are left), `medium` (Bronze earned and handed over in one game, so its Medium is open: any game from the dev menu, Snow Dash with `SCENARIO=medium`), `postending` (standing right below Charly, facing them: A starts the post-game talk, with "Watch the ending again"; below Adam if you play as Charly. The camera first looks up at the star for a screenshot: A or B during that look ends it, and that A starts the talk), `oldending` (the same in a save from before v0.7 that saw the ending with 7 of the 10 presents: it stays finished), `adam`, `charly`, `tour`, `igloo` (right above the igloo's fisher by the pond, facing them: A talks; use `-p ella` or anyone but Billy to see Billy there), `presents` (all 10 presents found mid-game, a step in front of the tree: the pile under it, `SHOT scenario_presents`), `kingbait` (back from Ice Fishing with its Gold, on its doormat: tap A through the handover, then Billy walks up with the legend and the King bait, `EV igloo fisher walks up with the bait`, `SHOT igloo_walkup_bait`, `EV king bait`, `SHOT igloo_king_bait`; a Billy player becomes Ella so Billy is there), `asbilly` (the same played as Billy: his stand-in Lillian walks up and gives him the bait), `kinghunt` (bait, King not caught, right above the igloo: A for the fisher's short rotating lines), `kingfresh` (back from Ice Fishing with the King just caught, on its doormat: the fisher walks up, thanks you and hangs the trophy over the igloo's door, `SHOT igloo_walkup_king`, `EV king trophy hung <catcher>`, `SHOT igloo_trophy_hung`), `bells` (the same for Winter Derby: Ella walks up with the pony's jingle bells, or Alyssa with `-p ella`, `EV bells walk-up: <name>`, `SHOT bells_walkup`, `EV bells unlocked`, `SHOT bells_given`, `EV bells walk-up done`), `skis` (back from Snow Dash with its Gold, on its doormat: tap A through the handover, then Cherry walks up with the skis, `EV skis walk-up: Cherry`, `SHOT skis_walkup`, `EV skis unlocked`, `SHOT skis_given`; `-p cherry` for her own line, `EV skis walk-up: Cherry gets her own out`; decision 0065), `doors` (right below the Wang family's front door, facing it: A says "The Wang family's house.", `EV family door Wang at 4,12`; decision 0047), `easton` (on the left of Easton the cat's patch of snow, facing him: A talks to him; `-p <name>`, everyone gets on with him differently; keeps who he's met and Billy's fish, so run it twice with one `.sav` to check his memory; `EV easton: ...` for everything he does; [decision 0073](docs/decisions/0073-easton.md)), `kingcaught` (bait, the King caught once and his trophy up, right above the igloo: A and the fisher brags and shows it off; face left and A reads the plaque; `-p billy` for the stand-in's lines), `looks` (a camera tour for screenshots: the player jumps to each of `world_look_spots`, `SHOT look_<name>` of every house, the tree and the guides, the igloo and every path, then `EV dev looks done`, about 610 frames), `depth` (the draw order sweep: the player jumps to every cell where a person overlaps a tree, roof, lamp or snowman, `SHOT depth_<x>_<y>` at each, then `EV dev depth sweep done`; run it with `-p <name>` for each character; skips the present spots and anyone's spot).
Medium opens when Bronze is **earned**, not when it's handed over (`progress::level_unlocked()` uses the earned tier); Hard opens with Silver earned.
`-u "-DSBT_MAP_START_X=<cell> -DSBT_MAP_START_Y=<cell> [-DSBT_MAP_START_DIR=0..3]"` (0 down, 1 up, 2 left, 3 right) starts a boot scenario on that cell instead, with the scenario's state: e.g. `-s doors` at (11, 10) to watch the pony ride past, or `-s kingcaught` at (2, 22) facing up for the plaque from below. Then drive it with harness `hold` / `tap` / `shot` lines.
A boot scenario (`-s`) plays as **Billy**, so both guides (Adam and Charly) talk; a new save would otherwise play as Adam, and then only the "Charly explains alone" path ever gets tested. `-p <name>` / `-Player <name>` / `PLAYER=<name>` picks someone else (a first name, any case; an unknown name logs `CHECK FAIL player unknown <name>` and uses Billy). `adam` and `charly` ignore it. A scenario picked in the dev menu keeps the current player.
In a dev-ROM handover scenario the ornament's flight can't be skipped with A/B (so a screenshot always shows it landing). The rest plays as in the gift ROM, so the dialogue needs A presses: `waitlog ... done` alone times out on `intro`, the handovers and `lastgold`. Use `tap A` / `wait 30` lines (about 12 for `lastgold` reach the ending), then for example `waitlog EV scene map 6000` for the map after the ending.

**Test switches** ([decision 0068](docs/decisions/0068-dev-rom-simplified.md)): every compile-time switch, also listed in `gba/include/sb_test_flags.h` (keep the two in step when you add one). Pattern `SBT_<AREA>_<WHAT>`; a `_BOT` switch is a bot that plays by itself and `_BOT_<X>` tunes it. Pass them with `-u "..."` / `-UserFlags "..."` / `USERFLAGS=...`. "(any)" = also works in a normal build (which then warns that it isn't the gift ROM). The old names in the middle column still work (aliases in the header), so older decisions' test steps run as written. Removed: `SB_DEV_OVERLAY` (Tools > Debug > Map overlay does the same). Not switches of this kind: `SB_DEV`, `SB_DEV_SCENARIO` (`-s`), `SB_DEV_PLAYER` (`-p`), the build stamp, and the self-tests `SB_PROGRESS_SELFTEST`, `SB_DEVLOG_SELFTEST`, `SB_DEVLOG_VERBOSE` (described below).

| Switch | Old name (still works) | What |
|---|---|---|
| `SBT_CORE_GAME=<id>` | `SB_TEST_GAME` | boot straight into one game, again after it exits (sb::game_id: 0 Flap, 1 Pong, 2 Sled, 3 Climb, 4 Fish, 5 Horse, 6 Snow). For bots and audits; people use the dev menu's Games page (or -s flappy .. -s snowball) instead. |
| `SBT_CORE_EARNED=<7 digits>` | `SB_TEST_ORNAMENTS` | earned ornament tier (0-3) of each game at boot, in sb::game_id order (any) |
| `SBT_CORE_AWARDED=<7 digits>` | `SB_TEST_AWARDED` | handed-over tier of each game at boot (any) |
| `SBT_CORE_BEST=<score>` | new | "New high score!" comes when a run passes this, whatever the record is (decision 0090) |
| `SBT_CORE_LONG_RECORDS[=0\|1\|2] the widest realistic records (text-fit checks); 0 Easy, bare = Medium, 2 all (any)` | `SB_TEST_LONG_RECORDS` |  |
| `SBT_CORE_ENDING` | `SB_TEST_ENDING` | all presents found (saved), play the ending at boot, then the title (any) |
| `SBT_CORE_ENDING_SEEN` | `SB_TEST_ENDING_SEEN` | mark the ending as seen at boot (saved; a new save undoes it) (any) |
| `SBT_CORE_ORNAMENT_SCREEN` | `SB_TEST_ORNAMENT_SCREEN` | open the ornament screen at boot, again each time it closes (leak check) (any) |
| `SBT_CORE_MODE_MENU` | `SB_TEST_MODE_MENU` | show the mode picker at boot, again after each choice, and log it (any) |
| `SBT_CORE_CRASH=1\|<frame>` | | the crash restart ([decision 0113](docs/decisions/0113-saving-crashes-jingle-bells.md); a normal build, the dev ROM keeps its error screen): L+R+A an error, L+R+B stuck in a loop, L+R+Up the stack runs out. From 10 up: an error that many frames after every start (any) |
| `SBT_CORE_SAVE_ICON` | | the save icon is always on (decision 0113): does it keep off every HUD and text? (any) |
| `SBT_CORE_RESOURCE_LOG` | `SB_RESOURCE_LOG` | log peak sprites / palettes / tiles / CPU, one SCENE line per scene (any) |
| `SBT_MAP_PRESENTS=<0-10>` | `SB_TEST_PRESENTS` | that many hidden presents found at boot (any) |
| `SBT_MAP_SANTA_HAT` | `SB_TEST_SANTA_HAT` | everyone always wears Cherry's Santa hat (decision 0058) |
| `SBT_MAP_START_X=<cell>, SBT_MAP_START_Y=<cell> [, SBT_MAP_START_DIR=0..3]` | `SB_TEST_START_X`, `SB_TEST_START_Y`, `SB_TEST_START_DIR` | a boot scenario (-s) starts on this cell (0 down, 1 up, 2 left, 3 right) |
| `SBT_MAP_LOOKS_TREE` | `SB_LOOKS_TREE` | -s looks: the camera tour goes round the tree instead (with SBT_MAP_PRESENTS) |
| `SBT_MAP_REACT_SWEEP` | | the reactions' check ([decision 0072](docs/decisions/0072-town-reacts.md)): on every free cell, facing every way, something reacts exactly when A does something (A is really pressed; a mismatch is `CHECK FAIL react sweep`). With `-s kingcaught` and a script that taps B all the time; ends with `EV react sweep done` |
| `SBT_MAP_SPLAT_SWEEP` | | with `-s depth`: a snowball from every free cell, each way ([decision 0109](docs/decisions/0109-settings-splats-presents.md)). `EV splat <cell> dir <d> <what> ...` for each, one `SHOT splat_...` (the name ends with the splat's place on the screen) for every place a splat can be; ends with `EV splat sweep done` (about 40 000 frames) |
| `SBT_MAP_EASTON_POSE=<frame>` | | Easton only does this pose at home and with you (`0` sits still: good for his talks; `6` on his back: his bite, [decision 0079](docs/decisions/0079-cats-round-2.md)) |
| `SBT_MAP_EASTON_SWEEP` | | Easton on every cell of his home and you on each side of him: Billy's fish, then the bite (`SHOT easton_fish`, `SHOT easton_bite`, `EV easton sweep <cell> side <n>`). With `-s easton -p billy` and a script that taps B all the time; ends with `EV easton sweep done` |
| `SBT_MAP_SCENE_AUDIT=1\|2` | | the overlap check ([decision 0075](docs/decisions/0075-everyone-stays-home.md)): `CHECK FAIL overlap <a> <b> <cell> <scene>` (and `SHOT overlap`) when two of you, the people, the cats and the pony share a cell, a cat is under someone's feet, or one is half hidden behind someone in a walk scene. 2: also plays the 13 walk scenes as all 10 characters by itself; use `-s igloo` and a script that taps B all the time; ends with `EV scene audit done` |
| `SBT_FLAP_BOT` | `FLAPPY_AUTOPILOT` | hold R and the game flies itself (harness: hold R 900) |
| `SBT_FLAP_CITY=<0-6>` |  | every round starts in this city: 0 St. Louis, 1 Gainesville, 2 Seattle, 3 Bay Area, 4 Moorestown, 5 Madison, 6 West Lafayette; then the tour goes on (decision 0070) |
| `SBT_PONG_BOT=1\|2\|3` | `PINGPONG_AUTOPILOT` | a bot plays your side (weak / average / strong), match after match, and logs |
| `SBT_PONG_BOT_LEVEL=<0-3>` | `PINGPONG_BOT_LEVEL` | ... at this level (0 Easy .. 2 Hard, 3 Ma Long; default 3) |
| `SBT_PONG_BOT_MATCHES=<n>` | `PINGPONG_BOT_MATCHES` | ... this many matches (default 30) |
| `SBT_PONG_BOT_NOCHARGE` | `PINGPONG_BOT_NOCHARGE` | with SBT_PONG_BOT: never press A/B in a rally, log each whiff / lost point (PPNC) |
| `SBT_PONG_BOT_POINTS` | `PINGPONG_BOT_POINTS` | with SBT_PONG_BOT: log every shot (PPSHOT) and point (PPPOINT) |
| `SBT_PONG_MALONG=1\|2\|3` | `PINGPONG_TEST_MALONG` | Ma Long open (2: also beaten once, 3: Gold only, Bo hasn't told you yet) |
| `SBT_PONG_MALONG_WIN` | `PINGPONG_TEST_MALONG_WIN` | with SBT_PONG_MALONG: a match against Ma Long ends at once, won 5-3 |
| `SBT_PONG_SUPER` | new | against Ma Long every return counts as mistimed: his Dragon Smash (decision 0088) |
| `SBT_PONG_OPPONENT=<id>` | `PINGPONG_TEST_OPPONENT` | the CPU opponent is this character (sb::chr) |
| `SBT_SLED_BOT=1\|2\|3` | `SLED_AUTOPILOT` | a bot steers (weak / average / strong) |
| `SBT_SLED_BOT_LAG=<frames>` | `SLED_BOT_LAG` | the bot's reaction lag, for any skill |
| `SBT_SLED_BOT_LOOP=0\|1\|2\|3` | `SLED_BOT_LOOP` | the bot rides Easy / Medium / Hard / Endless again and again, logs each run |
| `SBT_SLED_BOT_RUNS=<n>` | `SLED_BOT_RUNS` | ... this many runs (default 30) |
| `SBT_SLED_FINISH=0\|1\|2` | `SLED_TEST_FINISH` | start that level a few seconds above its finish line |
| `SBT_SLED_FINISH_LOSE=<digits> with SBT_SLED_FINISH: a boulder / far gate ... on the run-in (decision 0034)` | `SLED_TEST_FINISH_LOSE`, `SLED_TEST_FINISH` |  |
| `SBT_SLED_MISS=0..3` | `SLED_TEST_MISS` | three gates far off the way down (decision 0034) |
| `SBT_SLED_PLAYER=<id>` | `SLED_TEST_PLAYER` | ride as this character (sb::chr) |
| `SBT_SLED_TRICK=0..3\|9` | `SLED_TEST_TRICK` | a ramp in every section, that trick on every jump (9: each in turn) |
| `SBT_SLED_WIPEOUT=0..3` | `SLED_TEST_WIPEOUT` | one heart left and a boulder straight ahead: the wipeout scene |
| `SBT_SLED_OBSTACLES` | `SLED_TEST_OBSTACLES` | every obstacle look in rows beside the way down |
| `SBT_SLED_NO_LAUNCH` | `SLED_TEST_NO_LAUNCH` | the old jumps that landed on the log |
| `SBT_SLED_REBASE=<px>` | `SLED_TEST_REBASE` | Endless moves distances back this often (default 16320), to test the rebase |
| `SBT_SLED_SKIS` | `SB_TEST_SKIS` | the skis are always unlocked (decision 0067) |
| `SBT_SLED_CALM` | `SLED_TEST_CALM` | ski Endless with no teacher, one friend's visit after another (decision 0069) |
| `SBT_SLED_TOGETHER=0..3` | new | every Together! trick: match, high five, switch sides, mirror (decision 0069) |
| `SBT_SLED_SETUP=0..3` | new | every visit's ramps: side by side, one big, follow the leader, three small (decision 0069) |
| `SBT_SLED_SEED=<n>` | new | every run is hill n |
| `SBT_SLED_WIPE_SEED=<runs>` | new | that many ski wipeouts in a row, checks the helper's way (decision 0069) |
| `SBT_CLIMB_BOT=1\|2\|3\|4` | `CLIMB_AUTOPILOT` | a bot climbs (weak / average / strong), climb after climb, and logs each; 4 is the sweep: those bots and a clumsy one from the start of every place in turn, 200 m each, `climb sweep bot B from M passed/fell H` |
| `SBT_CLIMB_START=<metres>` | `CLIMB_TEST_START` | start the climb that high |
| `SBT_CLIMB_BABY=0\|1` | new | every climb without / with the gingerbread man, whatever the save says (decision 0082) |
| `SBT_CLIMB_FALLS=<n>` | new | with the bot: n forced falls over every place, checks each catch (decision 0082) |
| `SBT_FISH_BOT[=1\|2\|3]` | `FISHING_AUTOPILOT` | a bot fishes (weak / average / strong), run after run, and logs each |
| `SBT_FISH_METER_SWEEP=<j>` | `FISHING_METER_SWEEP` | the meter test: cast again and again, log how many were perfect (0 random, j aim) |
| `SBT_FISH_NO_SHARK` | `FISHING_NO_SHARK` | no Ice Shark (to compare bot scores) |
| `SBT_FISH_SHARK` | `FISHING_TEST_SHARK` | the shark's shadow soon after the first fish, then every 4 s |
| `SBT_FISH_PERFECT` | `FISHING_TEST_PERFECT` | every cast is perfect |
| `SBT_FISH_PLAYER=<id>` | `FISHING_TEST_PLAYER` | play as this character (sb::chr; 2 = Billy) |
| `SBT_FISH_STRIP=<n>` | `FISHING_TEST_STRIP` | every reel starts with n fish on the line (the catch strip, decision 0042) |
| `SBT_FISH_SEABED` | `FISHING_TEST_SEABED` | the camera stays at the bottom and both scuba divers start on the screen |
| `SBT_FISH_KING_SCENE` | `FISHING_TEST_KING_SCENE` | give the King bait; the first cast goes straight to the King's cutscene |
| `SBT_FISH_KING_SCENE_NO_BAIT` | `FISHING_TEST_KING_SCENE_NO_BAIT` | the same without giving the bait |
| `SBT_FISH_KING_BAIT` | `SB_TEST_KING_BAIT` | give the King of the Pond bait at boot (saved) (any) |
| `SBT_HORSE_BOT=1\|2\|3` | `HORSE_AUTOPILOT` | a bot rides (strong / average / weak) and logs each round |
| `SBT_HORSE_BOT_DASH=<frames>` | `HORSE_AUTOPILOT_DASH` | ... holds B (the duck dash) except this many frames before each takeoff |
| `SBT_HORSE_BOT_HOLD=<frames>` | `HORSE_AUTOPILOT_HOLD` | ... holds A this long at every fence |
| `SBT_HORSE_BOT_LOOP` | `HORSE_AUTOPILOT_LOOP` | ... rides round after round with no menus |
| `SBT_HORSE_BELLS` | new | the pony's jingle bells are always unlocked (decision 0113) |
| `SBT_HORSE_XC_ONLY=<kind>` | `HORSE_XC_ONLY` | every cross-country obstacle is this kind (horse_jumps.h obstacle_kind) |
| `SBT_HORSE_DUCK_SHEET` | `HORSE_TEST_DUCK_SHEET` | the duck audit before the game (SHOT horse_duck_*, decision 0060) |
| `SBT_HORSE_FENCE_SHEET` | `HORSE_TEST_FENCE_SHEET` | the draw order audit past every obstacle before the game |
| `SBT_SNOW_BOT=1..3\|4` | `SNOWBALL_AUTOPILOT` | a bot plays you at that level (4: all three), round after round, and logs |
| `SBT_SNOW_BOT_MODE=0\|1` | `SNOWBALL_AUTOPILOT_MODE` | ... in Battle Royale / Endless |
| `SBT_SNOW_BOT_STYLE=0..6` | `SNOWBALL_BOT` | ... as a decent player / camper / button masher / strong player / expert / walker that can't be hurt and never throws (to watch how the others move) / the same, staying in one place |
| `SBT_SNOW_HITS=<n>` | new | Endless starts as tough as after n hits ([decision 0114](docs/decisions/0114-snow-fort-endless-types.md)) |
| `SBT_SNOW_HEART=<hits>` | new | Endless starts with 2 hearts and the heart comes after that many hits, not 15 (0: at once, one after another; -1: 3 hearts and no heart at all); decision 0110. `EV snowball heart ...` lines |
| `SBT_SNOW_HITLOG` | `SNOWBALL_HITLOG` | log every hit on you |
| `SBT_SNOW_TRACK` | `SNOWBALL_TRACK` | log every CPU every frame (TRK lines: jitter and overlaps), and you (YOU lines) |
| `SBT_SNOW_WALL_AUDIT` | `SNOWBALL_WALL_AUDIT` | throw ~58 000 snowballs at a wall block first and check each knock (decision 0024) |
| `SBT_SNOW_ROLL_AUDIT` | | roll all over every arena first, then act out your moves with screenshots (decision 0110) |

**Gingerbread Jump's "Get ready" (dev ROM only):** Up / Down picks where the climb starts: 0, 200, 400, 600, 800, 1000, 1400, 1800, 2200, 2600 m, then **1000 m gift**, which starts at 985 m and always plays the 1000 m moment, even if this save has seen it. L switches the gingerbread man on or off at any height. Play again keeps both. A climb that starts above 0 m, or with the baby switched away from what the save says, is a test climb: it saves no record, no ornament and no baby. The Progress page has a "Crumb" row to change the save itself ([decision 0082](docs/decisions/0082-star-climb-1000-m.md)).

**Prototype variants** (`gba/include/sb_variants.h`): alternative versions of a setting to play side by side. Game code reads `sb::variant(sb::variant_id::X)` once per round; the gift ROM gets the default at compile time. Choices are stored by key in dev SRAM and logged (`EV variant flappy_gravity=B`). Today:
  - `flappy_gravity`: Normal / Snappy / Floaty.
  - `flappy_speedup`: Normal / Gentle / Steep.
  - `snowball_arena`: Random (a new arena each round, as the gift plays) / Fort / Lanes / Yard (always that arena).
  - `climb_feel`: how the Gingerbread Jump bounce feels: Normal / Snappy / Floaty ([decision 0021](docs/decisions/0021-star-climb.md)).
  - `sled_endless_pace`: how Snow Dash Endless starts and speeds up: Normal (2.1 px/frame, +0.15 every 150 m, top 4.0) / Gentle / Steep (`ENDLESS_PACES` in `sled.cpp`).
  - (`horse_format` was retired in stage 3, decision 0020: the Accumulator is gone. Its entry is hidden, so it's always A.)
  - Hidden `spare_<team>` entries (title `nullptr`): one reserved per big-run team ([decision 0008](docs/decisions/0008-game-redesigns.md)). They don't show on the page or in the log until a team renames and uses its own.
  - (`fishing_goals` was removed in the big run: Ice Fishing now goes by score at any level.)
 Workflow: add 2-3 options → Adam and Charly play them and say which wins → make it the only version and delete the entry. How to add one is at the top of `sb_variants.h`.

**Event log and checks** (`gba/include/sb_devlog.h` has the full grammar). The harness prints them as `LOG: ...`:
- `EV scene <name>`, `EV award/unlock/handover/save/present/snowman/variant/scenario/dev ...`
- `EV out of the way: <cat> <cell>`: a cat leaves that cell because Cheng or the pony is coming (normal play, `cat_flees()`, [decision 0075](docs/decisions/0075-everyone-stays-home.md)).
- `EV make way: <cat> <from> to <cell> [now]`: a cat got out of a scene's way (`no way out for <cat>` = it couldn't, worth a look). Scenes move people with `walk_npcs()` / `put_guide()`, which do this by themselves ([decision 0075](docs/decisions/0075-everyone-stays-home.md)).
- `EV igloo fisher <name> [(stand-in)]` each time the map builds (who runs Billy's igloo), `EV present under the tree <i>` after a found present lands under the tree (`SHOT present_tree_<i>` when the camera flew there).
- `EV king bait` / `EV king caught <n>`: the King of the Pond bait was given / the King was caught ([decision 0018](docs/decisions/0018-howto-wording-king-bait-stand-ins.md)). `EV npc_roles ok <n>` at every dev boot: the NPC role table passed its checks for every player (else `CHECK FAIL npc_roles <player> <role> <why>`).
- `EV save converted 7 -> 8 from slot<n> sequence <s> every field kept`: `save_init()` found an older save version and converted it ([decision 0066](docs/decisions/0066-save-converter.md)); the dev ROM then compares every field with the old copy (`CHECK FAIL save convert <field> <index> ...` if one differs). Until the next write the other copy is still the old version: the boot after a conversion logs `EV save slot<n> still version 7 (converted copy in slot<m>)` instead of the `save slot<n> invalid` warning. `EV reset older_save` now only means a save too old to convert (before v0.1).
- **Save versions** ([decision 0066](docs/decisions/0066-save-converter.md)): the save is `SNOWBRY8`, with 50 record slots (47-49 free; 46 is the jingle bells, decision 0113; 43-45 are wins against Ma Long, decision 0104; 40 is Snow Dash Endless since decision 0069, its old slot 24 is retired; 41 is Easton, decision 0073; 42 is Gingerbread Jump's gingerbread man, decision 0082). Never bump the version letter without a converter step in `sb_save.cpp` (freeze the old layout as `save_data_vN`, add `convert_vN_to_vN+1()`, chain it in `load_older_save()`, add it to the self-test). `save_data` must stay under 1024 bytes (`static_assert`): 50 slots is the most that fits. `-DSB_SAVE_SELFTEST` (dev ROM, scratch save) builds older save images in SRAM and checks the conversion, a power cut during it, a corrupt newer copy, a fresh cartridge and a too-old (v6) save: `SAVE PASS` / `SAVE FAIL` lines, then `SAVE selftest done: ALL PASS 0` (harness: `waitlog SAVE selftest done 2000`). It ends with a new save. Dev snapshots of an older version are converted too when restored.
- `EV record best <game> <value> <name>` / `EV record extra <slot> <value> <name>`: a record was beaten (slots: [decision 0017](docs/decisions/0017-record-slots.md)). `EV win <tally> <level> <name> <count>`: a win counted in a win tally (`sb::record_win`, decisions [0013](docs/decisions/0013-win-tallies.md) and 0017).
- `CHECK FAIL <check> ...` = a bug (clean play never prints one): save integrity, progress consistency (after every change and once at power-on), locked level started, resource leak after a scene, CPU sustained/stutter, draw order of overlapping people (`sort_people`), `draw_order_map` (someone drawn in front of / behind the map's top layer against the depth audit's table: a code path that moved a person and didn't sort them, or a stale table), tour stuck.
- `CHECK WARN ...` = close to a limit, or worth a look:
  - `palettes full` is normal on the map while text shows.
  - `save slot<n> invalid, using slot<m>`: one save copy was spoiled and the other one was loaded.
  - `draw_order_gap`: the gap from #52 (two overlapping people on different BG priorities). `sort_people()` now closes it wherever nothing on the top layer overlaps the person higher up (they go behind the top layer too), so the tour shows none; a gap line is a spot where it couldn't. Each pair is logged once per scene, up to 8 pairs, then `CHECK WARN draw_order_gap <scene> more pairs not shown`. The gap lines have their own budget. Real `CHECK FAIL draw_order` lines are limited to 4 per scene, then `CHECK WARN draw_order <scene> more failures not shown`.
- `SHOT <name>` = the harness takes a screenshot with `--shot-on-log`.
- `-DSB_DEVLOG_VERBOSE` adds `STAT` lines (per-scene peaks, leak checks that passed).
- `-DSB_DEVLOG_SELFTEST` (with a scratch save) fires checks on purpose at the first frame, each announced by a `SELFTEST expect ...` line. It fires: `leak` (a scene and a `leak_guard`), `draw_order` (wrong z, tie), `draw_order_gap` (one line for a pair repeated 6 times, and a FAIL after it still shows), `draw_order_map` (once for 3 checks in the same place), `locked`, `progress`, `save` (FAIL: a spoiled copy), `save` WARN (`save_init()` falling back to the other copy), `cpu ... stutter`, and the busy step's `cpu ... stutter` plus `cpu ... sustained`. It does **not** fire `palettes full`, `sprites`, `tour stuck` or `scenario unknown`.
- **Stage 3 foundation APIs** ([decision 0018](docs/decisions/0018-howto-wording-king-bait-stand-ins.md)):
  - The skis, record slot 39 ([decision 0065](docs/decisions/0065-skiing-gateless-levels-hidden-endless.md)): `progress::skis_unlocked()`, `unlock_skis()`, `skis_visit_done()`, `set_skis_visit_done()`. Until they're unlocked Snow Dash's Endless is hidden (mode menu, how-to page, High scores). Settings > Reset story clears it. `-DSBT_SLED_SKIS` makes them always unlocked; the dev Progress page has a "Skis (Endless)" row. `SB_PROGRESS_SELFTEST` checks it (`PROGRESS PASS skis: ...`).
  - The pony's jingle bells, record slot 46 ([decision 0113](docs/decisions/0113-saving-crashes-jingle-bells.md)): the same for Winter Derby's Cross-country, with `progress::bells_unlocked()`, `bells_visit_done()`, `give_bells()` (both bits in one save), `-DSBT_HORSE_BELLS` and the "Bells (Cross-c.)" row. They also put the harness on the pony: the second half of `horse_horse` and `world_horse`.
  - Easton the cat, record slot 41 ([decision 0073](docs/decisions/0073-easton.md)): `progress::easton_met()`, `set_easton_met()`, `easton_fish_given()`, `set_easton_fish_given()` (with `false` when Billy says No to another fish, [decision 0079](docs/decisions/0079-cats-round-2.md): met but no fish = they used to be friends). Settings > Reset story clears it.
  - Gingerbread Jump's gingerbread man, record slot 42 ([decision 0082](docs/decisions/0082-star-climb-1000-m.md)): `progress::climb_baby_joined()`, `set_climb_baby_joined()`. One for everyone, like Ma Long beaten and the King caught. Settings > Reset story clears it.
  - King of the Pond, record slot 33 (`sb_progress.h`): `progress::has_king_bait()`, `give_king_bait()`, `king_caught_count()`, `add_king_caught()`. Settings > Reset story clears it. `-DSBT_FISH_KING_BAIT` gives the bait at boot; the dev Progress page toggles it. `SB_PROGRESS_SELFTEST` checks it (`PROGRESS PASS king: ...`).
  - Who stands where (`sb_characters.h`, since [decision 0075](docs/decisions/0075-everyone-stays-home.md) only the igloo has a stand-in: Lillian, when you're Billy): `sb::npc_role::IGLOO_FISHER` etc., `npc_role_filler(role, player)` gives who stands there (-1 = nobody), `npc_role_stood_in()`, `npc_role_of()`, and `sb::chr::BILLY` etc. for character ids. The dev boot checks the table (`EV npc_roles ok`).
- `SB_PROGRESS_SELFTEST` in a dev build also prints `CHECK FAIL locked ...` and `CHECK FAIL progress ...` lines. That's expected: it sets those states on purpose.
- `SBT_CORE_ENDING` in a dev build hands over every Gold first, so the ending it plays doesn't leave "ending seen without all Gold" (which the progress check would flag). Presents missing with the ending seen is fine: saves from before v0.7 can have that.

**For AI audits**
- Boot into the state you need: `make DEV=1 SCENARIO=handover5`, then a short script. Don't walk there with button presses (save state changes the title and character-select steps, so walking scripts break).
- The full regression sweep is one command: `make DEV=1 SCENARIO=tour`, then `gbaharness christmas_park_dev.gba tour.txt out --shot-on-log` with `tour.txt` = `waitlog dev tour done 60000`. The tour walks (BFS) to all 7 doors and enters and leaves each game, opens every Start menu screen (both High scores pages and two games' details pages; Settings > Credits, left early with B; Settings > Title Screen, through the title, the save files and character select and back; Settings > Save & Exit, the save files with "Saved!", then character select; Settings > Reset story, answering "No, keep it", then Back and B) and the ornament screen, and slides onto the ice. It logs `EV dev tour step ...`, `SHOT tour_*`, a summary, then `EV dev tour done` (about 3000 frames). A stuck leg logs `CHECK FAIL tour stuck ...` and the tour moves on. A step only passes if it really got there: a game step must see `EV scene game:<id>`, the screens their own scene (`ornaments`, `charselect`, `devmenu`, `credits`, `title`, `files`), and High scores must have opened (and its details page). Clean result: `17/17 steps ok, 0 stuck`. The tour never ticks the checklist.
- `SBT_CORE_GAME=<id>` dev builds (`make DEV=1 USERFLAGS=-DSBT_CORE_GAME=0`) run the dev boot too (variant choices, the progress check at power-on; a `SCENARIO` is ignored with a `CHECK WARN`). Each run of the game is its own scene (`EV scene game:<id>`) with the leak check when it ends. Jingle Flap and Ping Pong name their scene in `game_intro_pages()`.
- Harness extras: `waitlog TEXT N` (run until a log line contains TEXT), `--shot-on-log`, `--frames-log` (`LOG f<frame>: ...`), `mash N SEED -B-START` (random buttons but never these keys; B alone leaves most games within ~200 frames; without the mask the presses are the same as before). Rebuild the harness after pulling (`gba/tools/harness/build_harness.sh`).
- **Saving and crashes** ([decision 0113](docs/decisions/0113-saving-crashes-jingle-bells.md)): `gba/tools/harness/save_test.sh <rom.gba> [harness]` checks old save states, power cuts, damaged .sav files and no SRAM (`PASS` / `FAIL` lines, then `ALL PASS`). It uses the harness commands `state`, `sram` and `power`, and `save_tool.py` (makes and reads .sav files). Code that writes the save's SRAM directly (dev snapshots, self-tests) must call `save_init()` after it, or the game takes it for an old save state and starts again (`SRAM changed: block <n>`, then `RESTARTED ...` at the next boot). An ornament won before the round is over: `bank_ornament()` saves it at once, and `award_ornament()` shows its banner later. With every release, change `ROMCODE` in the Makefile.
- grep the log for `CHECK FAIL` first.
- Draw order sweep: `make DEV=1 SCENARIO=depth PLAYER=<name>`, then `waitlog dev depth sweep done 6000` with `--shot-on-log` (about 1150 frames, ~270 shots). It ends with the hidden presents: you on every free cell and mid-step round each one (`SHOT depthp_...`, [decision 0109](docs/decisions/0109-settings-splats-presents.md)). Offline, `python3 tools/art/depth_audit.py --shots DIR` lists and draws every spot with no right answer (none today).
- Map overlay (Tools > Debug > Map overlay): markers for doormats, guide / townsfolk / present spots, solid cells near the player, and occlusion box base lines. Up to 32 sprites, world palette (no new palette).
- SRAM layout, with the dev ranges: [decision 0089](docs/decisions/0089-save-files-and-top-5.md). Everything that saves (presets, snapshots, scenarios, New save) works on the file being played.

## 12. Picture how-to pages and the ornament card

Adam's rule for every mini game (stage 2 feedback): the how-to is **picture pages you flip through** (`gba/include/sb_controls.h`, as in Jingle Flap and Ping Pong), never the scrolling text box. Every game's pages end with the shared **next-ornament card**.

**Wording ([decision 0018](docs/decisions/0018-howto-wording-king-bait-stand-ins.md)):** Jingle Flap and Ping Pong are the model and stay as they are (so does the card). Headers 1-2 words, control rows `A  Flap` (button + 1-2 words, an optional 2-3 word follow-on), a tip of about 8 words (12 at most), no goals. 0018 has before/after examples for Snow Dash, Snowball Fight, Ice Fishing and Winter Derby.

### Page layout (shared, automatic)

- **Top left of the title bar:** the game's short name, the same on every page of the game and on the card ("Snowball", "Ping Pong"). It comes from `game_info::short_title` in `sb_games.cpp`, found from the game id the pages were registered with (`game_intro_pages()` / `set_controls_pages(..., game)`). The middle says "A: Next  B: Map", the right the page number.
- **The panel's header:** each page's topic (`controls_page::title`, "Brake", "Endless") is centred on the band across the top of the panel on the right, in red, with a line under it. The card's header is "Ornaments", or the mode's name for a mode without ornaments. A topic must fit 126 px (about 15 characters); a wider one logs `CHECK FAIL howto header_wide` in the dev ROM.
- **Room under the header:** the labels and the tip share the rest of the panel. When a page has many lines they close up by themselves (closer tip lines, then closer label lines, then follow-on lines and tip at 10 px). Up to about 5 label lines and 4 tip lines fit; more logs `CHECK FAIL howto page_overflow <game> <topic>` in the dev ROM when the page shows. Shorten the tip or split the page.
- Nothing to do in a game's file for any of this (Jingle Flap and Ping Pong got it without edits).

### The next-ornament card (shared, automatic)

- `controls_pages()` adds it after the game's own pages. The game writes no code for it.
  - It shows at the start (the first time a game is played) and under Start > How to play.
  - The page before it now says "A: Next"; the card says "A: Play".
- The left side shows the Miyoo with the ornament hanging from a pine branch in its screen. The art is `controls_card`, made by `tools/art/make_controls.py`. The ornament sprites come from `world_ornaments`.
- What it says depends on the mode:

| Mode | Panel header | Panel |
|---|---|---|
| Main mode, not all Gold | Ornaments | Bronze / Silver / Gold in a row (the next one blinks). **"Next: Silver"**, then the goal from `progress::goal_text()` (the one table, `GOALS` in `sb_progress.cpp`, owned by the integrator), the best record, then "Then collect it at the big tree!" |
| Main mode, Gold earned | Ornaments | **"All done: Gold!"**, "You got the Gold here!", the best record |
| A mode without ornaments | the mode's name ("Endless") | **"Just for fun: high score only"**, then "Best: ..." from the game's `game_info::mode_record`, found **by the mode's name**, or "no record yet" |

- **Which mode it describes:**
  - `game_intro_pages()` sets it back to the main mode when a run starts.
  - `sb::mode_menu()` calls `set_card_mode(game, name, levels == LOCKED)` when A starts a mode.
  - So a game that uses `mode_menu` does nothing extra. A game with a mode choice of its own calls `set_card_mode()` itself.
  - **The mode's name in your `sb::game_mode` list and in your `mode_record` should be the same string** ("Endless"). If no record has that name, the card falls back to the game's only record when `mode_record` returns exactly one; with two or more differently named records it shows "no record yet". (Winter Derby names both "Cross-country" since decision 0025.)
  - Known gap: Ping Pong's Training (its own menu in `pingpong.cpp`) doesn't call `set_card_mode()`, so its pause > How to play still shows the main-mode card. Fix it in the next Ping Pong cleanup.
- **Text in sync:** never write the goal into your own pages. The card reads the goal table, so a new goal shows up by itself. Your last page's tip is free for a rule of the game.
- **See any game's card without playing:** use the dev ROM, Start > Dev > Tools > Debug > Ornament card. Set the tiers first on the Saves > Progress page. Log line: `EV howto card <game> next|done|fun <tier or mode>`.

### How to convert a game's scrolling how-to into picture controls pages

Worked example: **a sketch for Gift Tower** (the old `src/games/catch.cpp`, since replaced by Gingerbread Jump, whose `climb_controls` is a real one). The page data is real-looking, but the animation code below calls helpers that **don't exist** (`catch_controls`, `set_hud_visible`, `place_bg_for_page`, `act_catch`...): they stand for whatever your game has. It works the same way for every game. Jingle Flap (`flappy_controls` in `flappy.cpp`) is the simplest finished example, and Ping Pong (`pingpong_controls`) is the biggest. Read one of them first.

**1. Write the pages** (constexpr, near the top of your game file). Each page has:
- a title (one or two words): the topic, shown as the panel's header (the game's name goes at the top left by itself);
- up to about 5 label lines: the button's icon, an optional red name, and the text. A follow-on line has key 0;
- a tip: blue, wrapped at 126 px, at most about 4 short lines;
- the buttons to light up on the Miyoo.

A text line is about 16 characters wide after the icon. Only A (next, then play) and B (back, then out) turn the pages ([decision 0071](docs/decisions/0071-bo-news-and-howto-a-b.md)), so keep 2-5 pages.

```cpp
constexpr sb::controls_label WALK_LABELS[] = {
    { sb::KEY_DPAD, "", "Walk" }, { sb::KEY_B, "B", "Hold: walk" }, { 0, "", "gently" },
};
constexpr sb::controls_label DELIVER_LABELS[] = { { sb::KEY_A, "A", "Deliver" }, { 0, "", "at the sleigh" } };
constexpr sb::controls_label PAUSE_LABELS[] = { { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" } };
constexpr sb::controls_page CONTROLS_PAGES[] = {
    { "Catch", WALK_LABELS, "Catch presents in your arms. Coal knocks the stack!", sb::KEY_DPAD | sb::KEY_B },
    { "Deliver", DELIVER_LABELS, "Bring the tower to the sleigh before time runs out.", sb::KEY_A },
    { "Pause", PAUSE_LABELS, "A taller tower scores more, but it wobbles more.", sb::KEY_START },
};
enum { PAGE_CATCH, PAGE_DELIVER, PAGE_PAUSE };
```

**2. Write the animation:** a `sb::controls_animation` that acts each page out in the Miyoo's screen. The screen is `CONTROLS_SCREEN_X/Y/W/H`, 72x56 at screen (13, 28).
- `open()`:
  - Hide your HUD and the game's own sprites.
  - Create the sprites you need at **BG priority 2 or 3**.
  - Give them **(priority, z) pairs the game already uses**: Butano has 16 sort layers, and the game's sprites still count.
  - If your game uses all 3 free backgrounds, free one here.
- `frame(page, t)`:
  - Move your backgrounds so the right part of the game shows through the hole: `bg.set_position(8 + CONTROLS_SCREEN_X - crop_x, 48 + CONTROLS_SCREEN_Y - crop_y)` for a 256x256 bg normally at (8, 48).
  - Place your sprites with `x = CONTROLS_SCREEN_X + lx - 120`, `y = CONTROLS_SCREEN_Y + ly - 80` (lx/ly inside the 72x56 screen).
  - Return what is pressed: `{ sb::KEY_A, 0 }`, or `dpad = -1 / 1` for left / right. `t` restarts at 0 on every page.
- `close()`: delete your sprites, then put the game back exactly as it was (HUD, priorities, positions). **Also clear every text label your animation made** (`sb::label::clear()`).
- **Labels and the card.** Your sprites sit at BG priority 2/3, under the page, but text labels (`sb::label`, "Paused", "+1") are at priority 0 and draw on top of everything. `frame()` stops being called while the card shows, so a label your animation only clears inside `frame()` would stay on the card. To stop that, `controls_pages()` calls **`close()` then `open()`** (with no frame drawn in between) each time it goes from your pages to the card. So:
  - `close()` must leave nothing of the animation on screen, labels included;
  - `open()` / `close()` must work more than once in a row (open, close, open, close);
  - the page's background is already gone during that `close()` and is made again after `open()`, the same as at the start and end of the pages. That's why Jingle Flap can take its sky background back in `close()` and free it again in `open()` within the 4-background limit.

```cpp
class catch_controls : public sb::controls_animation
{
public:
    explicit catch_controls(catch_game& g) : _g(g) {}
    void open() override { _g.set_hud_visible(false); _g.set_scene_visible(false); /* create sprites */ }
    sb::controls_state frame(int page, int t) override
    {
        _g.place_bg_for_page(CROP[page][0], CROP[page][1]);   // the yard under the Miyoo's screen
        switch(page)
        {
        case PAGE_CATCH: return act_catch(t);    // walk under a falling present; dpad = -1 / 1 while walking
        case PAGE_DELIVER: return act_deliver(t);
        default: return act_pause(t);
        }
    }
    void close() override { /* delete sprites */ _g.set_scene_visible(true); _g.set_hud_visible(true); }
private:
    catch_game& _g;
};
```

**3. Swap the start screen.** In `catch_run()`, replace `game_intro(GAME_CATCH, howto)` with the pages, before the level / mode menu:

```cpp
catch_controls controls(g);
if(game_intro_pages(GAME_CATCH, CONTROLS_PAGES, controls))     // shows them the first time, then skips
{
    while(choose_level()) { ... }       // sb::level_menu / sb::mode_menu as before
}
...
set_controls_pages({}, nullptr);        // when the game ends: the pause menu forgets the pages (and the card's mode)
```
- Keep `game_pause()` as it is: its "How to play" shows the registered pages and the card.
- A game with a level / mode menu also gets "Change level" in `game_pause()` ([decision 0036](docs/decisions/0036-pause-change-level.md)). `game_pause()` returns true for it, as for Quit: do the quit bookkeeping, then `if(change_level_chosen()) continue;` (back to the menu) instead of leaving. Add `{ 0, "", "Change level" }` above "How to play" on the Pause page.
- Delete the old `howto[]` text array.
- Nothing else changes for the scrolling games: `game_intro()` and its text box keep working for any game not converted yet.

**4. Check the budgets.** Do it with the most sprites on screen, mid-round: Start > How to play, then flip to the card.
- **Sprite palettes:** the pages add the button palette and 3 text palettes. The card adds the world sprite palette. "No more available colors" means you have too many.
- **Sort layers:** "No more sprite sort layers available".
- **Backgrounds:** the UI text layer plus the page's background use 2 of the 4.
- **Stack:** don't put big arrays or many `bn::string`s on the stack in `frame()`. The pages run deep inside the pause menu. The card's text wrapping returns string views for that reason (a copy of 8 x 48-character strings crashed the dev menu).

**5. Text in sync.**
- Grep your game for the old how-to strings and keep the pages, mode notes, goal texts and post-game lines saying the same thing.
- Propose new goal numbers in your PR. The integrator writes them into `sb_progress.cpp`.

**6. Test it** (dev ROM, harness):
- **The first-time pages:** `./build.sh dev -u "-DSBT_CORE_GAME=<id> -DSBT_CORE_EARNED=<7 digits>"` with a new save. The pages show at once; `tap A` once per page goes to the card (the D-pad and Start do nothing), then `shot`.
- **Leftover labels:** reach the card with A through all the pages, both slowly (`tap A`, `wait 80`, ... then `shot`) and fast, then B back from the card and A to it again. Nothing of the animation may show on the card, especially text such as "Paused" or "+1".
- **The pause path:** `tap START`, `tap A` into the round, `tap START`, `tap DOWN`, `tap A` (How to play), then `tap A` once per page to the card.
- **Every tier:** Debug > Ornament card.
- **The tour:** it must still pass (`SCENARIO=tour`, `waitlog dev tour done`).

