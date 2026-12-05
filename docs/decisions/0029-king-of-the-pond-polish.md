# 0029: Ice Fishing, stage 4: King of the Pond polish, new reel controls, a fixed set of fish per cast

Date: 2026-12-05 · Status: accepted (Adam, stage 4 plan, section 6) · Replaces these parts of [0019](0019-ice-fishing-casts.md): "Reeling up", "The same fish mix at every depth", the depths in "Cast", "Records", the King's points and his cutscene. Retires record slot 32 of [0017](0017-record-slots.md) (`FISHING_BIGGEST`). The rest of 0019 (3 casts, the meter and its gold zone, the fish table's points and looks, the mild obstacles, the chain and the cooler) still applies. The King bait and the catch count stay in slot 33 as [0018](0018-howto-wording-king-bait-stand-ins.md) says.

Adam's playtest of Preview 3: he loved the hints on perfect casts 1 and 2, but the King's arrival was underwhelming, the biggest-fish record "so irrelevant", and waiting at one depth farmed fish.

## The King of the Pond

- **Much bigger:** 128x64 (two 64x64 sprites side by side, `fishing_king` frames left 0, right 0, left 1, right 1). Deep teal with golden-rimmed scales, a golden crown for a dorsal fin (five points, red and blue jewels), a flowing red-and-gold tail, a golden pectoral fin, a long white beard of whiskers and a shimmering glow ring. `fishing_king_shadow` (64x32) is his silhouette for the hints. All drawn by `tools/art/make_fishing.py`.
- **The cutscene** (no input, about 21 s the first time):
  1. **Arrive:** the music stops, the pond rumbles, a stream of bubbles, a huge shadow glides past behind, a second rumble shakes the screen, then he swims slowly up to the bait.
  2. **Bite:** a small white flash, "WHOA! It bites!", the rod bends. The player calls "Help!".
  3. **Help:** the helper runs in and shouts "Whoa! Hold on, \<player\>!", then "Pull!". They pull him up together.
  4. **Burst:** a white flash, three big splashes and flying drops, and he shoots up out of the hole.
  5. **Reveal (slow motion):** he hangs in the air, slowly wagging, with light rays turning behind him (blended), golden sparkles circling and the **KING OF THE POND** title card stamping down (our own pixel letters on a golden ribbon) with the record jingle.
  6. **Calm:** the rays, the card and the sparkles fade, he flops onto the ice, everyone cheers, then the normal celebration box (+1000, "Landed with \<helper\>!").
- **Skipping:** once the King has been caught before (`progress::king_caught_count() > 0` when the cutscene starts), holding A plays it 4x as fast (about 5 s).
- **The helper never explains the trick.** No "3 perfects in a row" in the cutscene: they react and help. The helper is `npc_role_filler(npc_role::IGLOO_FISHER, player)`, so **Lillian when you play as Billy**, and the shout uses the player's name ("Whoa! Hold on, Billy!"): she talks to Billy, never about him. (The map lines at the igloo are the dialogue team's.)
- **+1000 points** (`KING_POINTS`), clearly more than a strong run of normal fish. Landing him calls `progress::add_king_caught()` (slot 33), which the town map uses for the trophy. The bait is kept.
- Budgets: the cutscene adds the King (2 sprites), 4 ray sprites, 2 title sprites, 3 splashes, 8 drops and 8 sparkles, all on the King's or the tackle palette and the game's existing (priority, z) pairs. The rays use blending; the alpha goes back to 1 when they're gone. Bot runs peak at 65 of 128 sprites and 0.56 CPU.

## The King bait shows

With the bait (`progress::has_king_bait()`): a **golden hook and worm** on the line (`fishing_hook` frame 1), **golden worms** for the casts left in the HUD (`fishing_bait` frame 2), a trail of golden sparkles behind the cast, a ring of them when it splashes in and a twinkle at the hook now and then. The first run says "Golden King bait on!".

## Controls (replace 0019's "Reeling up")

- After the bait sinks, **the hook stays still**.
- **Hold A** reels up slowly (0.5 px a frame), **hold Up** reels fast (1.8 px a frame, no A needed). Nothing held: the hook stays where it is. Left/Right steer.
- "Hold B to wait" is gone. The how-to's Reel page: `Hold A  Reel` / `let go: stop`, `^  Fast`, `+  Steer`, tip "Just touch a fish to hook it."

## A fixed set of fish per cast (replaces "the same fish mix at every depth")

- When a cast starts, the 21 lanes (28 px apart, from py 104 to 664) are filled **once** and **nothing respawns**. Waiting gains nothing; a deeper cast passes more fish.
- Three blocks of 7 lanes from the top, each with the same set every cast, shuffled inside the block:

| Block | Lanes (py) | Fish | Points |
|---|---|---|---|
| 1 | 104-272 | Minnow, Minnow, Perch, Perch, Trout | 75 |
| 2 | 300-468 | Minnow, Perch, Golden Carp | 85 |
| 3 | 496-664 | Minnow, Trout, Aurora Pike | 135 |

  A perfect cast passes all 295 points of fish; the strongest normal cast (to py 540) about 160-200. Tune the blocks in `CAST_MIX` (`fishing.cpp`) with new bot numbers.
- Lanes on the screen get their fish from the side, so nothing pops up in view.

## Depth and catching

- **Deeper:** the background is 256x768 (a Butano big map). A cast at the top of the bar (not perfect) sinks to py 540 (was 390), a perfect cast to py 684 (was 476): about 46-51 % more water under the hole.
- **More forgiving:** a fish's touch box grows 5 px at its nose and tail (was 2), 4 px above it and 8 px below it (was 2 each way). The hook comes up from below, so a fish it has only just passed still counts.
- **Obstacles:** unchanged, still 6 per run (spread over more lanes).

## Records

- Ice Fishing keeps **one record: the best score** (slot 9, `FISHING_BEST`).
- **Slot 32 (`FISHING_BIGGEST`) is retired: never reuse it.** The game no longer writes or reads it; the results screen, High scores (the "Other modes" row and the details page) and `game_info::mode_record` (Ice Fishing has none now) no longer show it. The name stays in `sb::record_slot` only for the dev ROM's long-records test in `world_map.cpp` (it can go when someone next edits that test). No save version change: nothing reads the old value.
- Catching the King is celebrated in the game and counted in slot 33, but not saved as a record.

## Goals (unchanged: 200 / 400 / 600)

`FISHING_AUTOPILOT` bots, two runs of 150 000 frames each (about 30 runs of the game per bot per run), share of runs reaching Bronze / Silver / Gold:

| Bot | Median score | 200 | 400 | 600 |
|---|---|---|---|---|
| weak (presses A at any moment, keeps reeling, never waits) | 225-235 | 58 % | 3-6 % | 0 % |
| average (aims, waits for fish worth 25+) | 528 | 100 % | 93-96 % | 20-26 % |
| strong (waits for every fish it can reach) | 565-582 | 100 % | 94-100 % | 39-50 % |

Stage 3 (#84) had 80 / 15 / 2 % (weak), 100 / 81 / 17 % (average) and 100 / 92 / 30 % (strong): Gold stays about as hard (a little easier for a very good player), Bronze a little harder for the weakest bot, which never stops to wait for a fish. Real players land between weak and average. A run takes 75-85 s. Every cast starts with the same 295 points of fish, so a run can never pass 885 without the King (the best bot run: 740).

**Waiting doesn't farm:** with the bait at the bottom and no button pressed for 3600 frames (a minute), nothing more was caught; the fish only swim back and forth in their own lanes (harness test `farm`, in PR #97).

## Testing

`FISHING_TEST_KING_SCENE` (with the bait), `FISHING_TEST_KING_SCENE_NO_BAIT` (without), `FISHING_TEST_PLAYER=2` (as Billy, Lillian helps), `FISHING_AUTOPILOT=1..3`, `FISHING_TEST_PERFECT`, `FISHING_METER_SWEEP`. Dev ROM: L+A a perfect cast, R+A the cutscene (bait as it is), L+B the bait on/off. DEVELOPMENT_NOTES section 10 has the details.

## Changing it
Add a new decision file. Tuning numbers (reel speeds, depths, the catch box, `CAST_MIX`) can change in `fishing.cpp` without one, as long as the PR gives new bot numbers and this file stays roughly true.
