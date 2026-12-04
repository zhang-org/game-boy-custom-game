# 0008: The big run: five game redesigns, the post-game, and who owns which file

Date: 2026-12-04 · Status: accepted (agreed with Adam on 2026-12-04)

## Why
Snowberry (the GBA game in `gba/`) has seven mini games. Jingle Flap and Ping Pong Pals stay as they are. The other five are being rebuilt in parallel, each by its own team of Claude agents, together with a post-game (after the ending), new menus and 16x16 character art. This file is the agreed design, written for an agent who wasn't in the conversation, and the rules that keep the teams from editing the same lines.

Related decisions: [0005](0005-ornament-progress.md) (ornament rules), [0007](0007-dev-sram-area.md) (SRAM map, unchanged), [0009](0009-record-slots.md) (record slots for these designs).

## Rules for every team
- **Never edit:** Jingle Flap (`gba/src/games/flappy.cpp`) and Ping Pong Pals (`pingpong.cpp`), their art and their goals; the townsfolk lines (`NPC_SPOTS` in `world_map.cpp`); Charly's Game Boy Color `src/pingpong` (PR #11).
- Follow CLAUDE.md: an `adam/` branch per team, in its own worktree (`../gb-<team>`), never the main checkout. A draft PR after the first commit. Nobody merges without Adam.
- Build with `cd gba && ./build.sh all` (the gift ROM and the dev ROM). Every PR passes the dev ROM tour (`./build.sh dev -s tour`, harness script `waitlog dev tour done 60000`) with no `CHECK FAIL`.
- New ideas that need playtesting go in as **prototype variants** (`gba/include/sb_variants.h`) in the dev ROM. The gift ROM keeps today's behaviour, or the agreed default, until Adam picks.
- Content: first names only, and all art and music our own (art comes from the Python scripts in `gba/tools/art/`).
- Make the dev ROM reach your work quickly (a scenario, a test switch, or at least exact steps in the PR), because Adam playtests on a real emulator and you can't see it.

## Who owns which file

| Team | Owns | Shared hooks prepared for it (edit only your own line) |
|---|---|---|
| **S** Snowball Fight | `gba/src/games/snowball.cpp` (rewritten), `gba/graphics/snowball/`, `gba/tools/art/make_snowball.py` | `snowball_best_text`, `snowball_mode_record` (in `snowball.cpp`); variant `SPARE_SNOWBALL`; slots 15-17, 25, 26 |
| **F** Ice Fishing | `games/fishing.cpp` (rewritten), `games/fishing_steer.cpp` (delete it if nothing uses it), `graphics/fishing/`, `tools/art/make_fishing.py` | `fishing_best_text` (in `fishing.cpp`); variant `SPARE_FISHING`; slot 9 |
| **G** Gift Tower | `games/catch.cpp`, `graphics/catch/`, `tools/art/make_catch.py` | `catch_best_text` (in `catch.cpp`); variant `SPARE_GIFT`; slots 12-14 |
| **H** Show Jumping | `games/horse.cpp` (may split into `horse_*.cpp`), `graphics/horse/`, `tools/art/make_horse.py` | `horse_best_text`, `horse_mode_record` (in `horse.cpp`); variants `HORSE_FORMAT` and `SPARE_HORSE`; slots 18-20, 27 |
| **D** Sled Dash | `games/sled.cpp`, `graphics/sled/`, `tools/art/make_sled.py` | `sled_best_text`, `sled_mode_record` (in `sled.cpp`); variant `SPARE_SLED`; slots 3-5, 24 |
| **P** After the ending, menus | `world_map.cpp` (only the guide talk, the Start menu, the High scores screen and new screens: never `NPC_SPOTS`), `scenes.cpp` (title), `sb_ending.cpp`, the calls to `sb::save_reset_all()` | variant `SPARE_POSTGAME`; `sb::most_played_game()` |
| **A** Art | new `gba/graphics/characters/chr_<name>_mini.bmp` files, the script that draws them, and a new header for their frame order | (none) |
| Integrator | the numbers in `GOALS` (`gba/src/sb_progress.cpp`) | |

Everything else is shared: `sb_ui.*`, `sb_save.*`, `sb_games.*`, `sb_progress.*`, `sb_variants.*`, `sb_devlog.*`, `sb_dev.*`, `sb_core.*`, `main.cpp`, the Makefile and the build scripts. If a team truly needs a shared change, keep it minimal and list it in the PR under **"Shared changes"**.

- **Goals:** teams do **not** edit `sb_progress.cpp`. The `GOALS` rows there are placeholders with the right *kind* of goal (below). Each team proposes its numbers in its PR, with autopilot data (win rates, scores per bot skill), and the integrator writes them in at the end.
- **High scores text:** each game's record text lives in its own file (`<game>_best_text`, and `<game>_mode_record` for the other modes, already registered in `sb_games.cpp`), so nobody edits the game table. The High scores screen shows a second page, "Other modes", as soon as a game's `mode_record` returns lines. Until then it looks exactly as before.
- **Variants:** each team has a hidden `SPARE_<team>` entry in `sb_variants.h`. Rename your own entry and its row to use it (id, key, title, options). Need another one? Add it right after your own row, never at the end.
- **Record slots:** [0009](0009-record-slots.md). Use the `sb::record_slot` names.

## Shared helpers (phase 0)
- **Mode picker:** `sb::mode_menu(game, modes, mode, level)` in `sb_ui.h`. It's the Easy/Medium/Hard level menu with a mode row on top (`< Battle Royale >`, Left/Right to switch). Each mode is `{ name, mode_levels, note }`:
  - `LOCKED`: Easy/Medium/Hard with the ornament locks, exactly like `level_menu()`, and the next ornament goal in the box below. This is the main mode.
  - `OPEN`: all three levels open, and no ornaments.
  - `NONE`: no levels, just "Start".
  - A mode that isn't `LOCKED` shows its name and note in the box below (default "Just for fun: no ornaments").
  - Each game declares its modes in its own file. `USERFLAGS=-DSB_TEST_MODE_MENU` shows the picker at boot with Snowball Fight's three modes.
- **Ornaments:** `sb::award_ornament(game, level, value)` / `progress::report_result()` are only called for the main mode. Endless and Team give no ornaments. `progress::goal_by_score(game)` is true for games whose goals are scores at any level (Jingle Flap, and now Ice Fishing).
- **Reset:** `sb::save_reset_all()` erases the main save and the Sled Dash ghosts (team P calls it from Settings).
- **Most played:** the map counts a play per door visit (`sb::count_play`); `sb::most_played_game()` reads it.

## Snowball Fight: Battle Royale arena (team S)
- One screen with snow walls. Walls break after a few hits. You hide by moving behind them (no ducking).
- Smooth movement in 4 directions, pixel by pixel (not tile steps).
- **Throwing:** snowballs fly the way you face. Tap A for a short throw, hold A to charge a long, fast one. There's a cooldown between throws (or a few snowballs that refill). A small wind-up animation is the only warning: no "!".
- Everyone has 3 lives. After a hit you blink for a moment and can't be hit again.
- The player is marked with an arrow and a ring. Characters are 16x16 mini versions (team A; use placeholders until that merges).
- **Modes:**
  - **Battle Royale** (main, gives ornaments): you plus 7 CPUs (the whole family). Last one standing wins. A win on Easy = Bronze, Medium = Silver, Hard = Gold. Reports `1` for a win. Records in slots 15-17.
  - **Team 3v3:** random teams with matching ring and scarf colours, 3 lives each. No ornaments. Wins are counted in slot 26.
  - **Endless:** you have 3 lives, CPUs respawn and walk back in, score = hits, and more CPUs join as the score rises. Best in slot 25.
- **CPU skill by level, with no cheating:** reaction time, whether they lead their shots, how often they dodge, how often they throw, how much they pick on the player. CPUs never see through walls and never throw faster than the player can. Hard must be beatable by a skilled human: aim for a win rate of about 60% / 40% / 25% for a decent bot player, checked with the autopilot and logged win rates.
- **Steps:** 1. arena, movement and throwing with placeholder sprites; 2. hits, lives and wins; 3. CPU behaviour per level; 4. Team and Endless; 5. swap in the mini sprites; 6. polish (sounds, how-to pages, results screen).

## Ice Fishing: depth and bait (team F)
- **No timer and no levels.** Medals come from score goals at any level, like Jingle Flap (`GOALS` kind `SCORE`; report the score with level 0). Best score in slot 9.
- **Bait:** you start with 5 bait, which work as lives. A landed fish costs nothing. Getting snagged by a hazard, or a fish escaping, costs 1 bait.
- **Way down:** the hook sinks on its own. Left/Right steers, Down sinks faster, A stops and waits for a bite.
- **Way up:** only the timing bar. Press A when the marker is in the green. The green shrinks and the marker speeds up with depth. A miss lets the fish slip down; too many misses and it gets away.
- **Zones:** about 5, each darker than the last: shallows, reeds, rocks, dark water, abyss. Each has its own natural obstacles, moving creatures and junk (a boot or a can: costs no bait, scores 0). Each zone holds only a few fish, so you're pushed deeper.
- **Run length:** a run ends when the bait is gone or you land the legendary fish at the bottom. A run must last **1-3 minutes**: check with autopilot runs (a weak, an average and a strong bot).
- **Extras:** a depth meter; the bucket fills with your catch; the smoke from the cabin chimney stays.
- **Steps:** the hook down, the reel up and bait first (the checkpoint), then zones, polish and goals.

## Gift Tower: earned time (team G)
- **Keeps** the stack and wobble core.
- **Sleigh:** you see it fly in and land at a **random** spot on the street. It waits a few seconds (a shrinking bar), then takes off and lands somewhere else.
- **Coal** knocks your **whole** stack over (the presents are lost).
- **Wobble:** leaning too far drops only the top 1-2 presents.
- **Time:** you start with about 40 s. Every delivery adds a **small** bonus (bigger for taller stacks). The bonuses must never make a round go on forever: cap the total, or make each bonus smaller than the last. Coal takes a little time away.
- **Levels:** Easy has slow drops, little coal and long sleigh stops; Hard has fast drops, lots of coal and short stops. Score goals per level (Bronze on Easy, Silver on Medium, Gold on Hard): `GOALS` kind `AT_LEAST`, report the score. Records in slots 12-14.
- **Santa:** build **coal storms** (now and then a burst of coal with only one or two presents; the coal falls faster and bounces) and **special presents** (a rare golden present worth a big bonus, and a clock present that gives a few seconds back, within the time cap). His flight path stays as today: Adam didn't pick the random flight path, so there's no `GIFT_SANTA` variant.

## Show Jumping: one new format, plus Endless (team H)
- **Main mode:** the dev variant `HORSE_FORMAT` (`sb_variants.h`) switches between two formats. Bronze, Silver and Gold come from Easy, Medium and Hard in both.

  | Option | Format | Reports to `report_result()` |
  |---|---|---|
  | A `Course`, **the default in both ROMs** | today's clear-round course | total faults (`GOALS` row, `AT_MOST`) |
  | B `Accumulator` | about 8 fences worth 1-8 points, then an optional, hard **joker** fence (a knockdown on it subtracts points), with a time allowed | the round's points (`HORSE_ACCUMULATOR_GOAL` in `sb_progress.cpp`, `AT_LEAST`, picked when the variant is B) |

  Adam plays B. If it isn't good, we keep A or try something else later ("we just need something working"). No CPU riders. Round + jump-off and Gambler's Choice were dropped.
- **Records while it's a variant:** slots 18-20 hold the default format's rounds. A round in the other format earns ornaments by its own goals, but doesn't write 18-20 (the two scales would mix in the dev save). When Adam picks, the winner becomes the only format and owns 18-20.
- **Accuracy** (Ella rides): use the real terms (knockdown, refusal, run-out, time allowed, joker) and real fence types (vertical, oxer, triple bar, water, wall).
- **Endless mode** (high score only, slot 27): a side-scrolling cross-country ride with logs, ditches, water and banks, getting harder. 3 strikes (a knockdown, refusal or fall) and you're out. Score = jumps cleared, plus a bonus for clean streaks.
- **Steps:** 1. Endless, which also builds the scrolling and jump code that Accumulator reuses (the checkpoint); 2. Accumulator.

## Sled Dash: Endless mode (team D)
- **Main mode stays as it is today:** one fixed course per level, with its best time (slots 3-5) and its ghost. A missed gate adds +2 s, and a crash costs speed. The team may polish how the courses feel (shortcuts, landings) but keeps one course and one ghost per level. The Sled ghosts' SRAM area doesn't change.
- **Endless mode** (high score only, slot 24): a **randomly generated** hill built from sections, so every run is different. It keeps speeding up, and 3 crashes put you out. Gates are optional bonus points, with a streak multiplier. Score = distance + gate bonus. **No ghost.**

## After the ending, menus and settings (team P)
- **After the ending, talking to Adam or Charly gives a menu:**
  - "Watch the ending again": replays the ending and the credits.
  - New post-game lines with stats: golden presents found; the most-played game (`sb::most_played_game()`); playful lines about your best scores.
  - "Thanks!"
- **Start menu items:** Ornaments, High scores, Change character, **Title screen**, **Settings**, Close (plus Dev in the dev ROM).
- **Settings:** for now only **Reset progress**. Two confirmations. It erases everything (ornaments, story flags, presents, outfits, high scores, Sled ghosts) with `sb::save_reset_all()`, then goes back to the intro.
- **Title screen:** the big tree shows the ornaments you've really earned, in their tiers, plus the star after the ending.
- **High scores screen:** the "Other modes" page exists (phase 0); team P may restyle the screen, but keeps reading the records through `best_record_text()` and `game_info::mode_record`.

## Art (team A)
- **16x16 mini versions of all 10 characters**, as new `gba/graphics/characters/chr_<name>_mini.bmp` files. Frames: walk in 4 directions, throw wind-up, hit, and down. They must still be recognisable from the 16x32 ones (hair, colours).
- **The player marker:** the arrow and the ring.
- Its own PR (shared art). Team S uses placeholders until it merges. If a game team asks, team A helps with the fishing zone backgrounds and the cross-country scenery; by default each game team makes its own art.

## Checkpoint (playtest 1)
Each team stops after its first playable version, and its reviewer validates it (it builds, the tour passes, screenshots, a short "what to try" list):
- Snowball: the arena, throwing and lives against simple CPUs.
- Fishing: the hook down, the reel up, and bait.
- Gift Tower: random sleigh stops, coal and the time bonus.
- Horse: Endless.
- Sled: Endless.
- After the ending: the menus, reset and the title tree.

Then everything is combined into one preview dev ROM, Adam plays it in one session and gives notes per game. Teams carry on only after that (polish, the remaining modes, Accumulator, the final art). At the end, each team lists 3-5 concrete things for Adam to try. The gift ROM must still look and play the same for Jingle Flap and Ping Pong.

**Merge order:** phase 0 (this decision and 0009); then Art and Post-game; then Fishing, Gift and Sled; then Snowball (it needs the art); then Horse. Each one is rebased on `main` first and merged only when Adam says so.
