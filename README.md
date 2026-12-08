# Christmas Park (GBA Christmas game)

A Game Boy Advance Christmas game: seven winter mini games around a snowy park, starring friends and family, played on a Miyoo Mini Plus (or any GBA emulator). Everything lives in [gba/](gba/). It's built with [Butano](https://github.com/GValiente/butano) (C++, zlib license), which is included as a git submodule in `gba/butano`.

## GBA game setup

**Mac**
1. Install devkitPro: download `devkitpro-pacman-installer.pkg` from https://github.com/devkitPro/pacman/releases/latest, then install it from Terminal (Finder blocks it because it isn't notarized):
   ```
   sudo installer -pkg ~/Downloads/devkitpro-pacman-installer.pkg -target /
   sudo dkp-pacman -Sy
   sudo dkp-pacman -S gba-dev        # press Enter to install all
   ```
2. Add to `~/.zshrc`:
   ```
   export DEVKITPRO=/opt/devkitpro
   export DEVKITARM=$DEVKITPRO/devkitARM
   export PATH=$DEVKITPRO/tools/bin:$PATH
   ```
3. Python 3 (already on most Macs) and mGBA (`brew install --cask mgba`).

**Windows**
1. Install devkitPro with the graphical installer from https://github.com/devkitPro/installer/releases (tick **GBA Development**). Keep the default folder `C:\devkitPro`.
2. Install Python 3 from python.org and tick "Add python.exe to PATH".
3. mGBA: `winget install --id JeffreyPfau.mGBA -e`
4. The project folder's path must not contain a space (the build tools break on it). If yours does (e.g. `Documents\GB Game`), give the folder a drive letter first and build from there: `subst G: "C:\Users\you\Documents\GB Game"` then `G:\gba\build.ps1`.

**Both:** after cloning, fetch Butano once: `git submodule update --init` (the build scripts also do this for you).

## Building and playing
```
cd gba
./build.sh -r          # Mac: build gba/christmas_park.gba and open it in mGBA
.\build.ps1 -Run       # Windows
```
The first build compiles Butano and takes a minute or two; after that it takes a few seconds.

**On the Miyoo Mini Plus (Onion OS):** copy `gba/christmas_park.gba` to `Roms/GBA/` on the SD card. **Before gifting a Miyoo, or to put a new version on a card, use [docs/miyoo-setup.md](docs/miyoo-setup.md)** (scripts for Mac and Windows in `tools/miyoo/`): `make-card` makes a ready-to-gift card and `setup-card` updates one in use. They turn on RetroArch's autosave and a save guard, so a dead battery doesn't lose progress, and set an old version's save states aside, because they freeze the new game. The game itself saves every bit of story progress and every high score the moment it happens (a small disk blinks in the top right corner), but only into the emulator's memory ([decision 0113](docs/decisions/0113-saving-crashes-jingle-bells.md)). If anything looks or sounds off with the gpSP core (newer Onion versions use it), switch the game to the mGBA core (in Onion's game options).

**Keep playing an old save:** up to v0.6.5 the game was called Snowberry. Emulators find a save by the ROM's file name, so rename the old save file to match the new ROM: `snowberry.sav` becomes `christmas_park.sav` (or, for a release, for example `snowberry-v0.6.5.sav` becomes `christmas_park-v0.7.sav`). On the Miyoo the save ends in `.srm` and is in `Saves/CurrentProfile/saves/<core>/`: rename it the same way (save states can't be carried over: they hold the old game). Keep a copy of the old file. The save itself hasn't changed.

**Controls:** D-pad walk/move, A action, B back (hold B to run on the map; you walk as fast as Cheng jogs), Start menu/pause, Select music on/off. mGBA keys: X = A, Z = B, Enter = Start, Backspace = Select.

**On the map, A does whatever is in front of you:** enter a game (on its doormat), talk to someone, open the ornament screen (at the big tree), sit on a bench, pet the reindeer, dress a snowman, pick up a hidden present, or, with nothing in front of you, throw a snowball. You can tell when A will do something: people and animals look at you and do a little hop, and things give one gold glint ([decision 0072](docs/decisions/0072-town-reacts.md)). Three cats live in the park: Pepper and Begonia (Lillian's) and Easton, who eats his grass by the Wang house, or follows you when you play as Aiden. He treats everyone differently ([decision 0073](docs/decisions/0073-easton.md)), only likes Billy for his fish, and bites whoever touches his belly ([decision 0079](docs/decisions/0079-cats-round-2.md)). When nothing's going on, Adam takes photos and Charly plays on his handheld at the big tree, and Lillian pets her cats and gives Pepper treats ([decision 0074](docs/decisions/0074-family-idles.md)).

## How the game works
- **The big tree needs decorating.** On a new save, Adam and Charly walk over and explain. After that they stand on either side of the tree. A "!" over them means they have something new to say.
- **One ornament per game, upgraded Bronze → Silver → Gold.** In games with levels, beating Easy gives Bronze, Medium gives Silver and Hard gives Gold. Medium opens after Bronze, Hard after Silver. Jingle Flap, Ice Fishing and Gingerbread Jump go by score (Jingle Flap: 25 / 50 / 75; Ice Fishing: 200 / 400 / 600 points in 3 casts; Gingerbread Jump: 200 / 400 / 600 m). Winter Derby counts the knocks (a fence pole down, a missed ring or a garland not ducked under): Easy 2 or fewer, Medium 1 or fewer, none on Hard. Snow Dash: reach the finish line with a heart left, through the red and blue gates (a missed gate costs a heart) and round the trees, rocks and snowmen (its levels have no score). Snow Dash's Endless (with points) is hidden until Cherry walks up on the map after your Snow Dash Gold and gives you a pair of skis; from then on Endless is skied, with Cherry leading you off at the start, coming by now and then (do a trick together for +100, and every gate is worth more from then on) and helping you up at a wipeout ([decisions 0065](docs/decisions/0065-skiing-gateless-levels-hidden-endless.md), [0067](docs/decisions/0067-skiing-round-2.md) and [0069](docs/decisions/0069-big-hill-round-3.md)). Winter Derby's Cross-country is hidden the same way until Ella (playing as Ella: Alyssa) walks up after your Winter Derby Gold and gives you a harness with jingle bells; the pony wears it from then on, in the game and in the park ([decision 0113](docs/decisions/0113-saving-crashes-jingle-bells.md)). Snowball Fight's Endless opens with its Gold ([decision 0104](docs/decisions/0104-simpler-high-scores.md)); there everyone has their own way of coming at you, like Pac-Man's ghosts ([decision 0114](docs/decisions/0114-snow-fort-endless-types.md)). Endless modes are for high scores only. Each game's level menu and how-to page show the next goal.
- **Adam and Charly hand over each new ornament** when you come back from a game, and it appears on the map tree. **Start > Ornaments** (or A at the tree) shows every game's ornament and its exact next goal.
- **Gold on all 7 and all 10 hidden presents**, in any order → the golden star goes on the tree, a group photo and the end credits ([decision 0105](docs/decisions/0105-christmas-park.md)). You can keep playing afterwards.
- **Extras:** the frozen pond is slippery (you slide until something stops you), and 10 presents (one for each of the family, each its own wrapping and size) are hidden around the park. Each one you find says who it's for and goes under the big tree. Adam, Charly and the tree say how many are left, never where.
- **Billy fishes by his igloo at the pond.** He hints at the King of the Pond. After your Ice Fishing Gold he gives you his King bait, which makes the King possible in Ice Fishing, where it shows as a golden hook and golden worms (decisions 0022 and 0029). Landing him is worth +1000, and from then on his trophy hangs over the igloo door (decision 0026).
- **Gingerbread Jump has six places, 200 m each:** Gingerbread house, Rooftops, Clouds, Aurora, Moon, and from 1000 m the North Star, which goes on for ever and gets a little harder every 200 m up to 2600 m. The first time anyone reaches 1000 m there's a big surprise up there: Crumb, a little gingerbread man who joins you. In every climb from then on, whoever plays, he catches you once when you fall ([decision 0082](docs/decisions/0082-star-climb-1000-m.md)). He's also in the result box, where he cheers your records and offers you a crumb after a short climb. Now and then a gingerbread rocket waits on a platform: grab it for a free ride up.
- Play as anyone from the character list. If you pick Adam or Charly, the other one does the explaining. Everyone else stays home and your own spot is empty. As Billy, Lillian minds the igloo and her cats wait for a fish; as Bo, Cheng brings the Ma Long news and the golden paddle stays with you ([decision 0075](docs/decisions/0075-everyone-stays-home.md)). As Lillian you can give Pepper treats, and as Ella you can brush the pony while it rests.
- **After the ending**, Adam and Charly offer "How am I doing?" (presents found, your most played game, the records) and "Watch the ending again". The title screen also gets a little "All gold!" note.
- **Three save files**, after the title: each has its own story, high scores and music setting. A plays one, L erases one (it asks twice). A save from before v0.6.2 is File 1 ([decision 0089](docs/decisions/0089-save-files-and-top-5.md)).
- **Start menu:** Ornaments, High scores (each game's best and who got it; A on a game: its top 5, with its levels and modes in a row: Left/Right move along it), Change character, Settings, Close. **Settings:** Save & Exit (writes the save and goes to the save files, with "Saved! You can switch off now."; on the Miyoo press MENU or hold POWER so the emulator writes the `.sav`), Title Screen, Credits (watch the end credits again, any time), Reset story (asks twice; the story starts over, high scores stay: [decision 0064](docs/decisions/0064-settings-credits-save-reset-story.md)), Back (or B: to the Start menu).

## Changing the art and music
- All art is in `gba/graphics/` as indexed BMP files (16 colours for sprites, first palette colour = transparent). Redraw any of them in Aseprite or Usenti, keeping the same size.
- The starting art was drawn by the Python scripts in `gba/tools/art/` (characters, park map, font and text boxes, one script per mini game). Re-running a script overwrites its BMPs, so once you hand-draw a file, stop regenerating it.
- Characters: `gba/graphics/characters/chr_<name>.bmp`, 12 frames of 16x32 (frame order in `gba/include/sb_characters.h`). To change someone's hair, clothes or hat, edit their line in `gba/tools/art/make_characters.py` and run it.
- Music: songs are written as note text in `gba/tools/music/songs.py`; sound effects are recipes in `gba/tools/music/make_audio.py`. Run `python3 gba/tools/music/make_audio.py` to regenerate `gba/audio/`.
- The park layout (where things are, what you can walk on) is in `gba/tools/art/make_world.py`. It draws two pictures (the ground and a "top" layer with trees, houses and lamps, so people can walk behind them) and writes `gba/include/sb_world_layout.h`. It also runs the depth audit (`gba/tools/art/depth_audit.py`): it works out, pixel by pixel for every character, whether a person is drawn in front of or behind the top layer everywhere they can walk, and refuses a layout where neither is right (a pine right above and right below the same walkable cell, a snowman just below a house's doorstep...). `python3 gba/tools/art/depth_audit.py --shots DIR` draws close-ups of the problem spots.
- The family houses are `FAMILY_HOUSES` in `make_world.py`. There are no signs on the map ([decision 0026](docs/decisions/0026-town-map-stage4.md)): a glint twinkles on each game's doormat now and then (`world_door_glint`, [decision 0031](docs/decisions/0031-town-map-polish-5.md)), and the game's name shows when you step on it.
- The horse, reindeer, snow footprints, ornaments, stars, speech bubbles, hidden presents, the King bait and snowman outfits on the map are sprites: `gba/tools/art/make_world_sprites.py`. All of them share **one** 15-colour palette (the map has no free sprite palettes), and the script refuses a new colour. The opening scene (family photo by the tree) is `gba/tools/art/make_title.py` and `gba/src/scenes.cpp`.
- **The game's name** (title screen): edit the one line in `gba/tools/art/game_title.txt`, then run `python3 gba/tools/art/make_ui.py` and rebuild. The name inside the ROM file is `ROMTITLE` in `gba/Makefile` (12 capital letters at most).
- Every mini game keeps its difficulty numbers as named constants at the top of `gba/src/games/<game>.cpp`.
- **Ornament goals** (what earns Bronze/Silver/Gold in each game) are all in the `GOALS` table in `gba/src/sb_progress.cpp`. Change them there only. The rules and save layout are in [docs/decisions/0005](docs/decisions/0005-ornament-progress.md); which game keeps which record is in [0017](docs/decisions/0017-record-slots.md). The save is version 8 (`SNOWBRY8`); an older v7 save (v0.1 to v0.6.1) is converted on the first boot with nothing lost. Never change the save layout without a converter step ([0066](docs/decisions/0066-save-converter.md)).
- **What Adam and Charly say** (intro, handovers, hints) and everyone else's lines are in `gba/src/world_map.cpp`.
- **The end credits** are one table, `credits[]`, at the top of `gba/src/sb_ending.cpp`. The ending art is drawn by `gba/tools/art/make_ending.py`, and the ornament screen's tree by `gba/tools/art/make_ornament_screen.py`.

## Testing without watching the screen (optional, Mac)
`gba/tools/harness/` has a headless mGBA test runner that presses buttons from a script and saves screenshots. See the comments in `harness.c` and `build_harness.sh`. `save_test.sh <rom.gba>` runs the save tests (old save states, power cuts, damaged saves, no SRAM). `route.py` prints the button presses to walk to any doormat or cell on the park map. Test switches (jump straight into a game, pre-fill ornaments, play the ending, autopilots, resource logging) are listed in [DEVELOPMENT_NOTES.md](DEVELOPMENT_NOTES.md) §10.

## Testing with the dev ROM
Run these commands in `gba/` (the repo root's `build.sh` / `build.ps1` are the old GBC scripts). `./build.sh dev -r` (Windows: `.\build.ps1 -Dev -Run`) builds and opens `gba/christmas_park_dev.gba`. It's the same game plus a **dev menu** (L+R+Start on the title, or Start > Dev on the map), one page per area:
- **Story**: a new game, a handover at any door, the last Gold or the last present and the ending, after the ending, play as Adam or Charly;
- **Games**: play any game straight away, or start one of its scenarios (Ma Long, Cherry's skis, Ella's bells, the King of the Pond...);
- **Map spots**: the ice puzzle, the last present, the igloo, the family doors...;
- **Saves**: set any progress, apply a preset, save snapshots, the test checklist;
- **Tools**: the auto tour, debug switches, prototype **variants** to compare (for example Jingle Flap gravity A/B/C: play both and tell Claude which one to keep).

It has its own save file, so your real save is safe. `./build.sh dev -s <scenario>` (Windows: `.\build.ps1 -Dev -Scenario <name>`) boots straight into a scenario (each menu row shows its name, e.g. `sled` plays Snow Dash at once), played as Billy unless you add `-p <name>` (`-Player <name>`). Extra test flags for one build: `./build.sh dev -u "-DSBT_MAP_PRESENTS=3"` (`-UserFlags "..."`); every switch is listed in `gba/include/sb_test_flags.h`. Details: [DEVELOPMENT_NOTES.md](DEVELOPMENT_NOTES.md) §11. The gift ROM (`christmas_park.gba`) contains none of the dev code. After an error, or 10 seconds stuck, the gift ROM starts again by itself with the save kept; the dev ROM shows the error screen.

**Keeping both ROMs in step:** both come from the same code, but each build only remakes its own ROM. `./build.sh all` (Windows: `.\build.ps1 -All`) builds the gift ROM and the dev ROM together; use it before asking for a playtest or merging. GitHub also builds both on every PR that touches `gba/` (the **GBA build** check) and attaches the two ROMs to the run, so a PR can be played without building it.

---

# Chromatic mini games (Game Boy Color prototypes)

Homebrew Game Boy Color games for the ModRetro Chromatic, built with GBDK-2020 (C).

## Layout
- `src/common/`: shared between games
  - `characters.h`: the family faces, names and colours
  - `font.h`, `gfx.h`: the font and art helpers
- `src/flappy/`: Flappy Friend
- `src/pingpong/`: Ping Pong Pals
- Each folder under `src/` (except `common`) builds into its own ROM: `build\<folder>.gbc`

## Working together
Two of us work in this repo with separate Claude Code agents. The rules are in [CLAUDE.md](CLAUDE.md), and every agent loads them automatically. Short version: every change goes on a personal branch (`adam/...` or `charly/...`), then a PR into `main`. Open PRs mark work as taken, and messages go in PR notes or `Heads-up:` issues.

## Tools
**Windows:**
- GBDK-2020 4.5.0 in `C:\gbdk` (this path has no spaces on purpose, because the compiler breaks on paths with spaces)
- mGBA emulator in `C:\Program Files\mGBA`

**Mac (Apple Silicon):**
```
gh release download 4.5.0 -R gbdk-2020/gbdk-2020 -p gbdk-macos-arm64.tar.gz -D /tmp
tar -xzf /tmp/gbdk-macos-arm64.tar.gz -C ~        # creates ~/gbdk
xattr -dr com.apple.quarantine ~/gbdk              # lets macOS run the unsigned compiler
brew install --cask mgba
```

## Dev loop
1. Edit the code or art.
2. Build everything and play one game:

   ```
   .\build.ps1 -Run pingpong      # Windows
   ./build.sh -r pingpong         # Mac
   ```
   Use `flappy` for Flappy Friend.
3. To test on the real device, put the microSD in the PC and run:

   ```
   .\deploy.ps1 -Drive E
   ```
   This copies all ROMs to `E:\HOMEBREW`. Then put the card in the Everdrive.

## mGBA keys (default)
X = A, Z = B, Enter = Start, Backspace = Select, arrow keys = D-pad.

## Games
- **Flappy Friend**
  - A / B / Up flaps.
  - Left/Right on the title screen picks a character.
- **Ping Pong Pals** (seen from behind your end of the table)
  - Title screen: Up/Down chooses you or your opponent, and Left/Right changes the character.
  - Serve: A tosses, then A or B hits. Hitting at the top of the toss gives a NICE SERVE.
  - Shots: A = topspin (fast), B = slice (low bounce), A+B = lob.
  - Aiming: hold Left/Right while hitting to aim. Up = deep, Down = short.
  - Power shots: press the button early, before the ball arrives, to charge.
  - First to 7 wins. Select turns the music on or off.
  - The music player is shared in `src/common/music.h`. The ping pong song is in `src/pingpong/song.h`.
