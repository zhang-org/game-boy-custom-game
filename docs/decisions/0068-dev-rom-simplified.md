# 0068: The dev ROM, simplified: one grouped dev menu, one naming pattern for test switches

Date: 2026-12-06 · Status: accepted (Adam picked "Both, tidied") · Changes the dev menu layout and test switch names described in [0007](0007-dev-sram-area.md) and DEVELOPMENT_NOTES §10-§11. Gift ROM unchanged (byte-identical).

## Why
The dev ROM had grown messy. The dev menu had 8 top rows (Progress, Presets, Scenarios, Snapshots, ...) and a flat list of 31 scenarios with cryptic labels ("Flap B+S+G", "Then ending", "Draw order"), and no way to just start a game. About 65 compile-time test switches used five different naming styles (`SB_TEST_*`, `<GAME>_TEST_*`, `*_AUTOPILOT`, `*_BOT_*`, `*_AUDIT`), with no single list. Adam wants the dev ROM to be (a) mainly for agents to test with, and (b) a quick way for Adam and Charly to skip to one part of the game.

## For people: one dev menu, grouped by area
L+R+Start on the title, or Start > Dev on the map (Dev is the first item there). Five pages; the build stamp stays at the bottom of every page:

| Page | What's on it |
|---|---|
| Story | New game (intro), Bronze: Flap .. Snowball (the 7 handovers), Three in one go, Last Gold + ending, After ending, Golden star, Play as Adam, Play as Charly |
| Games | The 7 games. Each opens its own page: **Play now**, Medium open, and that game's scenarios (Ping Pong: Ma Long's news, Ma Long beaten; Sled Dash: Cherry's skis; Ice Fishing: Billy's bait, Bait as Billy, Hunting the King, King just caught, King caught) |
| Map spots | Ice present, 9 of 10 found, All 10 found, Igloo fisher, Family doors, Town photo tour, Depth sweep |
| Saves | Progress, Presets, Snapshots, Checklist (unchanged pages) |
| Tools | Tour (17 checks), Debug, Variants, Mini art |

- Every scenario row shows a readable label on the left and its `-s` name on the right, so what you see in the menu is what you type for `./build.sh dev -s <name>`.
- Every scenario is on a page (Medium open moved into each game's page, so its "pick a game" step is gone).
- **New: Play now** = 7 new scenarios `flappy`, `pingpong`, `sled`, `climb`, `fishing`, `horse`, `snowball`. They play that game straight away with the progress as it is (no "Replace the progress?" question); leaving the game opens the map on its doormat. `-s sled` works too. `SBT_CORE_GAME=<id>` stays for bots (it replays the game forever with no map).
- The old scenario names all still work with `-s`, so scripts and older decisions' test steps don't change.

## For agents: one pattern, one list
- Pattern `SBT_<AREA>_<WHAT>`. AREA: `CORE`, `MAP`, `FLAP`, `PONG`, `SLED`, `CLIMB`, `FISH`, `HORSE`, `SNOW`. A bot is `SBT_<AREA>_BOT`; its options are `SBT_<AREA>_BOT_<X>`.
- Every switch, with a one-line purpose, is in `gba/include/sb_test_flags.h` (included by `sb_core.h` and `sb_devlog.h`) and in the table in DEVELOPMENT_NOTES §11. A new switch goes in both.
- **The old names still work:** the header turns each old name into the new one (`#if defined(OLD) && ! defined(NEW)`), so older decisions' test steps run as written. These are preprocessor lines only; nothing reaches the ROM.
- Renamed: all 65 (old -> new is the table's middle column). Examples: `SB_TEST_GAME` -> `SBT_CORE_GAME`, `SB_TEST_ORNAMENTS` -> `SBT_CORE_EARNED`, `SB_TEST_PRESENTS` -> `SBT_MAP_PRESENTS`, `SLED_AUTOPILOT` -> `SBT_SLED_BOT`, `SLED_TEST_CALM` -> `SBT_SLED_CALM`, `FISHING_TEST_KING_SCENE` -> `SBT_FISH_KING_SCENE`, `SNOWBALL_BOT` -> `SBT_SNOW_BOT_STYLE`, `SB_RESOURCE_LOG` -> `SBT_CORE_RESOURCE_LOG`.
- Removed: `SB_DEV_OVERLAY` (Tools > Debug > Map overlay does the same; no doc, CI or script used it).
- Kept, maybe unused (no doc or CI step names them, but they're cheap and could help again): `SBT_PONG_BOT_NOCHARGE`, `SBT_PONG_BOT_POINTS`, `SBT_PONG_MALONG_WIN`, `SBT_SNOW_BOT_MODE`, `SBT_SNOW_BOT_STYLE`, `SBT_SNOW_HITLOG`, `SBT_SNOW_TRACK`, `SBT_SLED_REBASE`, `SBT_FISH_SEABED`, `SBT_MAP_SANTA_HAT`, `SBT_MAP_START_X/_Y/_DIR`, `SBT_MAP_LOOKS_TREE`.
- Not renamed (dev ROM plumbing, used by the Makefile, build scripts or documented self-tests): `SB_DEV`, `SB_DEV_SCENARIO`, `SB_DEV_PLAYER`, `SB_BUILD_COMMIT`, `SB_BUILD_DATE`, `SB_PROGRESS_SELFTEST`, `SB_DEVLOG_SELFTEST`, `SB_DEVLOG_VERBOSE`.
- `sb_save.cpp` still reads `SB_TEST_LONG_RECORDS` (PR #141 owns that file): the header defines it both ways, so `-DSBT_CORE_LONG_RECORDS` works there too. A later change can rename it inside `sb_save.cpp`.

## How it was checked
- Gift ROM `snowberry.gba` built before and after: byte-identical (`cmp`). Renames kept every line in place in the files whose `BN_ASSERT` line numbers end up in the ROM (`climb.cpp`, `horse_arena.cpp`, `sled.cpp`), and the header is included through `sb_core.h` instead of a new line in each file.
- Tour 17/17; progress self-test 0 PROGRESS FAIL; devlog self-test as documented; all 38 scenarios boot (each logs `EV scenario <name>` with no CHECK FAIL; the 7 Play now ones also start their game); every bot and audit switch builds and starts; an old-name build (`-DSB_TEST_GAME=6 -DSNOWBALL_AUTOPILOT=1`) still runs the Snowball bot.
