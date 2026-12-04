# How we build Game Boy games for the Chromatic

Notes from our first two prototypes, Flappy Friend (Flappy-style) and Ping Pong Pals (table tennis seen from behind the player, Mario Tennis style). They cover the toolchain, the workflow, and the lessons we learned the hard way, so a new game can start from scratch without repeating the mistakes.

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

## 9. Ideas for next time

- **A menu ROM** that holds several mini games in one file (Pico Park style collection). It needs an MBC (e.g. MBC5) once it passes 32 KB.
- **Battery save** for high scores (MBC + SRAM).
- **Real portraits:** PNG faces drawn in Aseprite or Piskel, converted with `png2asset`.
- **Two-player games:** the Game Boy link cable, or pass-and-play turns.

---

## 10. GBA (Snowberry / Butano) gotchas

Learned the hard way while building the GBA game in `gba/`:

| Problem | What to do |
|---|---|
| `bn::fixed * bn::fixed` returns 0 for small factors | Butano multiplies two fixed values at half precision (6 bits after the point each), so a constant below about 0.016 (1/64) becomes 0. Pony Gallop's rubber band was silently 0. Use an int: `value * 6 / 1000` or `value / 150`. `bn::fixed / bn::fixed` cuts the divisor the same way. |
| `bn::fixed` overflows above ~500 000 | The raw value is an int with 12 bits after the point. `distance * 100` overflowed once distances passed ~5000 px. Compare `.integer()` values instead. |
| A game crashes with "division by zero" when the music starts | The sound bank is corrupt. Two Butano builds running at the same time in one folder broke the maxmod step (a 4 GB `build/bn_audio_soundbank.bin`). Build one at a time. |
| Weird crashes right after switching branches or rebasing | The build folder can mix objects compiled against old headers (`game_info` and the save struct changed). Run `./build.sh clean` (Windows: delete `gba/build`) and rebuild. |
| "No more sprite sort layers available" | At most 16 different (bg priority, z order) pairs among sprites, hidden ones included. Use a few shared z values per scene, never one per object or row. Ping Pong uses up to 13. |
| "No more available colors" | 16 sprite palettes. **The town map uses 15-16** (10 family members each have their own palette, plus the world sprites, snow and up to 4 text colours). Anything new on the map must reuse a palette. Small sprites can share one palette: save them with the same palette list in the art script. |
| A `bn::vector` silently stops adding when full | Sled Dash's Hard course lost its finish line this way. Use `BN_ASSERT(! v.full(), ...)` where dropping things would break the game. |
| Text drawn over menus | HUD labels and HUD sprites at BG priority 0 draw over the UI boxes. Hide them while a box is open (pause, results) and before the intro. |
| Greyed-out text changes blending | `sb::faded_label` (locked levels in `sb::level_menu` and Ping Pong's menu) uses sprite blending and sets the `bn::blending` transparency alpha to 0.35. `level_menu` and Ping Pong's menu put the old alpha back when they close. Anything else that uses `faded_label` in a scene that also blends (Sled's ghost, Jingle Flap's city fade, the map reflection) must do the same. |
| The town map's BG memory is nearly full | The map's two layers (ground + top) use about **1280 of the 2048** BG tiles, and the top layer needs 10 blocks in one piece. New map BG art must reuse tiles (keep it on the 16 px grid, repeat patterns) or it won't fit. Anything that needs the screen to itself (games, ornament screen, ending) runs after the map has closed (`run_exit_action()` in `world_map.cpp`). |
| The map owns the blend alpha | The ice reflection fades by changing the global `bn::blending` transparency alpha every frame. Other map sprites must not use blending (it would fade with the reflection). New map effects (snowballs, presents, the reindeer's nose) use plain sprites. |
| Map sprites and CPU | The map is at 14/16 sprite palettes (16 while text shows) and ~0.6 CPU walking (each falling snowflake costs about 2%; text boxes reach ~0.95). New map sprites use the world sprite palette (`make_world_sprites.py`) and reuse the existing (bg priority, z) pairs. |

**Test switches** (all off in normal builds; pass them as `make USERFLAGS=...`):
- `SB_TEST_GAME=<id>` boots straight into one game.
- `SB_TEST_ORNAMENTS=<7 digits>` / `SB_TEST_AWARDED=<7 digits>` set the earned / handed-over ornament tier (0-3) of each game at boot, one digit per game in `sb::game_id` order (e.g. `1200000`). `SB_TEST_PRESENTS=<0-5>` marks that many hidden presents found. The tiers are set exactly at every boot (lower ones too). `SB_PROGRESS_SELFTEST` logs PASS/FAIL lines for `sb_progress` (needs a new save).
- `SB_TEST_ENDING_SEEN` marks the ending as seen (saved; use a new save to undo it), to see the star on the map tree (the golden one with `SB_TEST_PRESENTS=5`).
- `SB_TEST_LONG_RECORDS` writes the widest possible record for every game (for checking the map's Start > High scores layout). Records only go up, so use a new save.
- `SB_TEST_ENDING=0` plays the ending at boot (`=1`: with the golden star), then carries on to the title screen.
- `SB_TEST_ORNAMENT_SCREEN` opens the ornament screen at boot, again every time it's closed (with `SB_RESOURCE_LOG`, to check it frees everything).
- To test the full ending flow: `SB_TEST_ORNAMENTS=3333333 SB_TEST_AWARDED=3333330` and a new save, then talk to Adam or Charly: the last Gold is handed over, then the ending plays and the map comes back with the star on the tree.
- `make USERFLAGS=...` builds run one after another can quietly reuse old objects. Before each one: wait a second, delete `snowberry.gba`/`snowberry.elf` and touch the files that read the flags (`main.cpp`, `world_map.cpp`, `sb_progress.cpp`, and `sb_core.cpp` for `SB_RESOURCE_LOG`).
- `SB_RESOURCE_LOG` logs the peak sprites, palettes, tiles and CPU, with one `SCENE` line per scene.
- Autopilots: `SLED_AUTOPILOT`, `HORSE_AUTOPILOT=1..3`, `FISHING_AUTOPILOT`, `CATCH_AUTOPILOT=N`, `SNOWBALL_AUTOPILOT`, `FLAPPY_AUTOPILOT` (flies only while R is held, so a script decides when to crash).
  `FISHING_AUTOPILOT` in the played `fishing.cpp` casts at full power, waits for the "!" and presses A in the middle of the green zone (850 points on Easy in a test run; the ornament goals are 150 / 200 / 250); the "steer the hook" autopilot of the same name is only in `fishing_steer.cpp` (`SB_FISHING_STEER` builds).

With the headless harness (`gba/tools/harness/`), `mash N SEED` fuzzes with random buttons.
