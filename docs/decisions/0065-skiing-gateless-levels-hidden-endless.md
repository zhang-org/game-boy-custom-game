# 0065: Skiing: gateless Sled Dash levels, the skis from Cherry, Endless hidden until then

Date: 2026-12-06 · Status: accepted (Adam's v0.6.1 skiing spec), parts 1 and 2 in the same PR · Replaces the "Missed gates" and "Fair gates" parts of [0034](0034-sled-missed-gates-and-family.md) for the levels (Endless keeps its gates exactly as 0034 says), and adds record slot 39 to [0017](0017-record-slots.md)'s table. Everything else in 0023, 0030, 0034 and 0063 still applies.

## Why
Adam: Sled Dash Easy / Medium / Hard stay sledding but lose the gates: you only dodge, with slightly harder obstacles to make up for it. When you get the Sled Gold, Cherry walks up, says sledding is too easy for you, teaches you to ski and gives you a pair of skis. That unlocks Endless, which is hidden until then and becomes a skiing game: the same game and scoring as today (gates, golden gates, jumps, the speed-up), on skis.

## Part 1: the levels, the save, Endless hidden

### The levels have no gates
- `gate_item()` lays out nothing in a level (`LEVEL_GATES = false` at the top of `sled.cpp`). The sections are generated with the same random numbers and the same safe line as before, so the hill's shape is unchanged; there are just no poles. The run-in to the finish line has no gates either.
- To make up for it, a level's obstacles are a little harder:
  - `LEVEL_SQUEEZE = 3`: 3 px less free snow either side of the safe line than Endless at the same tier (open sections, slaloms, forests, jumps and the run-in);
  - `LEVEL_EXTRA_OBSTACLES = 1`: one more obstacle in each open stretch (open sections, between slalom turns, the run-in) and one on the way into every jump (before, only from tier 1).
  - Chutes are unchanged (their walls are trees at fixed places).
- The missed-gate rule (`MISSED_GATE_COSTS_HEART`) is still in the code, but a level has no gates, so it never fires in play. Only `SLED_TEST_MISS` (and `SLED_TEST_FINISH_LOSE`'s `2`) still put test gates on a level, to check it.
- Results box (a level): "2 tricks" (no gate count). Endless's stays "480 m  12 gates  2 tricks".
- **Endless is unchanged:** gates, gate points (+10, raised by every golden gate), golden gates, jumps, the speed-up, the tiers. None of the `LEVEL_*` changes apply to it.

### Bot numbers
`SLED_BOT_LOOP`, **60 runs per cell**, cleared % and hearts lost per run (crashes + missed gates):

| Bot | Easy before → after | Medium before → after | Hard before → after |
|---|---|---|---|
| weak | 100 % (0.37) → 100 % (0.40) | 31 % (2.55) → 40 % (2.35) | 0 % (3.00) → 3 % (2.97) |
| average | 100 % (0.08) → 100 % (0.07) | 98 % (0.48) → 98 % (0.52) | 78 % (1.55) → 80 % (1.57) |
| strong | 100 % (0.02) → 100 % (0.00) | 100 % (0.32) → 96 % (0.77) | 86 % (0.94) → 83 % (1.28) |

"Before" is main at c79057b (with gates). With the gates simply removed and nothing else changed (30 runs), the weak bot cleared Medium 63 % and the others crashed less than before, so the squeeze and the extra obstacles bring the hearts lost back to about where the gates had them. Easy is still cleared by everyone; Medium and Hard still need skill. The weak bot lost the most to gates before (half its Medium hearts), which is why it gains a little.

### Save: record slot 39 `SKIS`
| Slot (`sb::record_slot`) | Holds |
|---|---|
| 39 `SKIS` | bit 0: the skis are unlocked (Endless shows); bit 1: Cherry's walk-up on the map is done. A bit field: use `sb::progress` |

- `progress::skis_unlocked()`, `unlock_skis()`, `skis_visit_done()`, `set_skis_visit_done()` (each saves once).
- `FIRST_FREE` is 40: **every extra record slot 0-39 is now used or retired.** A new one needs a bigger `extra_record_count`, which is a new save version (every old save would start fresh), so it needs its own decision. The `static_assert` is now `FIRST_FREE <= extra_record_count`.
- **Reset story** (0064) clears slot 39 too, and its slot-37 entry is now `record_slot::SANTA_HAT` by name (the old `story_extra_slot` constant is gone). The table in 0064 gains a row: 39 `SKIS`, the skis and Cherry's walk-up.
- The dev ROM's `dev_clear()` (presets) clears it; the Progress page has a "Skis (Endless)" row (Yes / No: both bits on or off); the progress check flags bits above bit 1 (`CHECK FAIL progress skis_record`).
- `SB_PROGRESS_SELFTEST`: new "skis:" checks (fresh save, the walk-up alone, unlocked twice, other slots untouched, survives reload); the "reset:" checks now give a real Santa hat and unlock the skis, and check both slots are cleared.
- `-DSB_TEST_SKIS` (test builds): `skis_unlocked()` is always true.

### Endless is hidden until the skis
- **Mode menu:** only "Downhill" with Easy / Medium / Hard (`choose_mode()` passes the first mode only). A remembered Endless choice goes back to Downhill. The dev ROM logs `EV sled modes 1 no_skis` / `2 skis`.
- **How to play:** two page sets (`controls_pages_now()`). Without the skis: Steer, Jump, Hearts, Pause (no Endless page; the Pause tip is "Change level or read these pages again."). With them: Steer, Jump, Hearts, **Endless**, Pause ("Quit Endless and your score still counts."). The Endless page moved before Pause in the second set only; `sled_controls::kind()` maps a page number to its demo.
- **Records:** `sled_best_text()` is empty and `sled_mode_record()` returns nothing until the skis. So the High scores first page shows "Sled Dash ---", its details page a plain "Best ---", the doormat box and "How am I doing?" no record, and the "Other modes" page has no Sled Dash row (`show_high_scores()` skips its planned "Endless" row while locked). The Endless record in slot 24 is kept and shows again, as before, once the skis are unlocked.

### How to play (text in sync)
- **Steer:** `+  Steer / dodge things`. Tip: "Steer round the trees, rocks and snowmen. There's no brake!" The demo swerves round a bush, then a boulder (no gates).
- **Hearts:** `+  Dodge / Crash -1 @` ("Miss gate" is gone). The demo dodges a bush, hits a boulder ("Crash!") and reaches the finish with two hearts.
- **Ski Endless** (only with the skis): `Gate +10 / Gold gates +10 / Jump +50`. Tip: "Ski through the gates! Every 10th is gold: each gate is then worth 10 more. Misses cost no @." (The gate explanation moved here from the Steer page.) Part 2 made it a skiing page (below).
- The ornament goals ("Reach the finish on Easy" ...) are unchanged and still true. No map dialogue or hint mentions gates or Endless.

## Part 2: the skis from Cherry, skiing in Endless

### Cherry's walk-up on the map (`world_map.cpp` `skis_news_on_arrival()`)
- When the map opens and Sled Dash's Gold **has been handed over** (`awarded_tier`, so it always comes after the handover; a save that already had the Gold gets it the next time it's on the map) and Cherry hasn't been yet (`skis_visit_done()`), Cherry walks up to you once, like Bo's Ma Long walk-up (0048), with the same "!" and walk (`fisher_walks_to_you()`). It runs after the igloo's and Ma Long's news.
- Her lines: "Billy! Wait up!" / "Gold at Sled Dash? Wow! Sledding's too easy for you." / "Time you learned to ski! I'll teach you. These are for you!" Then a pair of red skis rises over your head (new `world_fx` frame 64, drawn in `make_world_sprites.py` with the map's existing sprite palette: **no new map palette**), the record jingle, "You got a pair of skis! Sled Dash Endless is open: ski as far as you can!", and "I'll ski with you at the start. See you on the hill!". She walks back to her spot and goes on knitting (the knitting pauses while she walks: `knit_hold`).
- If she can't reach you, the lines still show (as with Ma Long). Both bits of slot 39 are set when the skis are given.
- **Playing as Cherry:** nobody walks up. She says "A Gold on my sled! Now it's time to get my skis out!", the skis rise over her head, "Your skis are out! Sled Dash Endless is open: ski as far as you can!".
- Nothing else on the map changed.
- Dev ROM: new scenario `skis` (Sled Gold just earned, Silver handed over, on Sled Dash's doormat: the handover, then Cherry's walk-up; `PLAYER=cherry` for her own line). `lastgold`, `postending` and `postgold` count the skis as given (like the King bait), so Cherry doesn't walk up in them.

### Skiing in Endless (`sled.cpp`)
- Endless is the same game: the same physics, hitbox, hearts, gates, golden gates, jumps, speed-up, scoring and record (slot 24). Only the look changes: the sled and the sitting rider give way to the player's **ski sheet** (`graphics/ski/ski_<name>.bmp`, the `_hat` copy while their Santa hat is on; Cherry's own sheet always has her hat), one 32x32 sprite at the game's 80% zoom, plus a second 16x16 sprite **`ski_skis`** behind it: the long skis on the snow. (Seen from the art team's 32x32 frames alone, only the boots' end of the skis showed at 80%, so they read as red boots. The skis sprite is drawn by `make_ski.py` too; none in the air, the crash or the sprawl, whose frames draw their own.)
- Frames: straight (bobbing between frames 0 and 1), turning left / right with the slide, poling off for the first half second after "GO!" (instead of the family push: the speed builds up exactly as with the push), the jump frame in the air (the arms-up trick frame for "No hands!") with the trick's matrix (spin, flip, roll), blinking after a crash. A wipeout tumbles with the crash frame and lands on the sprawl frame (head left, flipped when thrown left).
- **Cherry the teacher:** during the countdown she waits 34 px down the hill in a snowplough; on "GO!" she leads in two easy swings for 84 frames (1.4 s), drifting a little ahead, all in the open snow before the first section; then she turns off to the side away from you, slows to a stop at x 98 and waves as the hill carries her off the top. No collision: she's just for show.
- **At a wipeout** (after you land, frame 80 of the scene) she skis in from above the screen and stops in a snowplough beside you on the middle's side, a little down the hill so the "WIPED OUT" stamp doesn't hide her, at frame 128 (the results box comes at 176). She keeps her colours while the hill turns grey.
- **Playing as Cherry:** nobody leads at the start (she knows the way, and the family push is for the sled), and at a wipeout **Charly** skis in to meet her (he's the one in the middle of her sled push, 0063), on red skis. The family at the side of the hill never shows the person who skis with you (Cherry, or Charly for Cherry) at the same time.
- Budgets: in Endless the skier, the skis and Cherry (and her skis) are 4 sprites and 2 new palettes (Cherry's ski sheet and `ski_skis`; the player's ski sheet takes the place of their character sheet). The levels and the finish crowd are unchanged (they never ski).
- How to play: the Endless page is now **"Ski Endless"** and its demo skis through the gates (`sled_controls`: the player's ski sheet and the skis sprite). The other pages still show the sled (the levels are sledded).
- Dev log: `EV sled rider skis|sleds as <name>[ hat]`, `EV sled ski teacher Cherry` / `none: Cherry knows the way`, `SHOT sled_ski_teacher`, `EV sled ski teacher peels off left|right at <d>`, `SHOT sled_ski_wave`, `EV sled ski teacher gone at <d>`, `EV sled ski <name> skis in to meet you`, `SHOT sled_ski_helper`.

### Art
- `tools/art/make_ski.py` (art team) draws `ski_<name>[_hat]` (32x32, 11 frames each, 19 sheets) and now `ski_skis` (16x16: straight, turning left, turning right, snowplough, in red then green). Notes in `tools/art/ski_sheets.md` (it was `graphics/ski/README.md`, but Butano's graphics tool stops the build on any non-sprite file in a graphics folder).
- `make_world_sprites.py`: `world_fx` frame 64, the skis Cherry gives you.
