# 0037: The King of the Pond story on the map, and the ice slide puzzle is back

Date: 2026-12-05 · Status: accepted (Adam, round 5 map follow-up) · **Replaces these parts of earlier decisions:** Billy's talk table in [0022](0022-town-map-stage3.md) ("Billy at the igloo and the King of the Pond"); the trophy bullet "once the King has been caught ... from then on" in [0026](0026-town-map-stage4.md) (the trophy now goes up in a scene); "the present on the ice takes 1 slide" in 0026 and [0031](0031-town-map-polish-5.md); slot 33's bits 9-31 "stay 0" in [0018](0018-howto-wording-king-bait-stand-ins.md) (bits 9-12 are now used). Everything else in those files still applies. Stacked on map polish 5 (#103).

Adam loves the King's cutscene, the golden bait and the igloo trophy, and wants the story around them to be clear on the map. He also missed the old ice-sliding rock puzzle from PR #46, which the newer pond let you skip.

## A. The King of the Pond on the map

The igloo's fisher (`npc_role::IGLOO_FISHER`) is Billy, or his stand-in (Lillian) when you play as Billy. The stand-in fills his role and talks **to** Billy ("Gold at Ice Fishing, Billy!"), as 0018 says.

### 1. Nobody on the map explains how to catch the King
- The swim-by hints in Ice Fishing ("Something big swam by...", "Was that... the King?!") teach it. **No map line gives a rule.** That means no "3 perfect casts", no "gold zone", no "hit it 3 times".
- What was removed: Billy's "Hit the gold zone 3 times in one go, and he might bite!", "If he does, shout! I'll come running to help you reel!", "Got my King bait? Hit the gold zone 3 times in one go!", the stand-in's "Hit the gold zone 3 times in one go! Go get him, Billy!", and "Seen a big shadow? Felt a rumble? That's the King!" (that one describes the in-game hints).
- Audit of `fishing.cpp`, read only (it belongs to the fishing team): no line there explains the rule. The how-to's `A  Cast` / `gold: Perfect!` is about casting, and the cutscene's helper only reacts ("Whoa! Hold on, \<player\>!", "Pull!"). There's nothing for them to change.

### 2. The fisher walks up with the golden bait right after the Gold
- When the map opens, after the guides' handovers, if you have the Ice Fishing Gold and no bait (`progress::has_king_bait()`), the fisher **calls you** ("Hey, Ella! Wait up!", with a "!" over their head) and **walks up beside you**. They prefer your left or right side, so you're side by side.
- Then the legend: something lives under the ice, the King of the Pond, the biggest fish in the world, and Billy has never once had a bite in his whole life. Then "So I want you to have this: my secret golden bait!". The bait rises over your head with the record jingle: "You got the golden King bait! Take it to Ice Fishing!". Then "Maybe YOU can catch him. Good luck out there!", and the fisher walks back to the igloo and fishes again.
- The stand-in tells it as Billy's own story: "Remember the KING OF THE POND, under this very ice? You always said he's the biggest fish in the world... and he's never once taken your hook! You left your secret golden bait in the igloo. Here!".
- Coming back from Ice Fishing you stand on its doormat, two cells from the igloo, so it all happens on screen. From further away (after power-on, say), the steps off the screen are skipped and the fisher walks into view. If the ending is due, the ending comes first and the walk-up happens on the next visit to the map.
- If they can't reach you, talking to them gives the same legend and bait. The guides' "Billy has something for you, at the igloo by the pond!" stays as a backup.

### 3. Talking to the fisher
| When | Lines (they rotate each time you talk) |
|---|---|
| Before the Gold | Unchanged: the King is a mystery ("Shh! Something HUGE swims under this ice."), "Win Gold at Ice Fishing and I'll tell you my secret!", and the ice tip. |
| Gold, no bait (the walk-up couldn't happen) | The full legend and the bait, as in 2. |
| With the bait, King not caught | Short lines, 3 of them. Billy: "Got my golden bait on your hook? The King's out there!", "Some nights I hear him bump the ice. THUMP! Big fella!", "He's sneaky, that King. But I bet you'll get him!". The stand-in: "Still after the King, Billy? Your golden bait's ready!", "I felt a big THUMP under the ice. Was that him?!", "When you catch him, I'll cheer the loudest. Promise!". |
| After the King | The brag lines from 0022/0026 (unchanged): "You caught the KING OF THE POND! I still can't believe it!" plus "See him over my door?", "We reeled him in together!", "Caught the King: n times!". |

### 4. Back on the map after catching the King: the fisher hangs the trophy
- The first time the map opens after a catch while the trophy isn't up yet (`king_caught_count() > 0` and `! progress::king_trophy_hung()`), the fisher calls "Ella!! You did it!!" and walks up. Then: "Oh my goodness, THANK YOU! You caught the KING!", "All my life I dreamed of seeing him. And you did it!", "I carved a King plaque for this day. Come and see!".
- They walk back to the igloo and turn to it. The trophy drops into place over the igloo door with a whoosh, a twinkle and the record jingle. Then "There! The King of the Pond, right over my door!" and "Thank you, Ella! Best day of my whole life!". If the igloo is off the screen, the camera goes to look and comes back.
- The stand-in says "Oh my goodness, Billy! You caught the KING OF THE POND!", "After all those years of trying! I'm so happy!", "There! Your King, Billy, right over your door!" and "The whole town will know who caught him!".
- It's a **carved plaque**, not a stuffed fish: the King swims on and can be caught again.
- Until it's hung, the trophy isn't on the igloo. An old save that already caught the King (no trophy flag yet) sees the scene once, the next time the map opens.

### 5. The trophy's plaque
- Face the trophy and press A: the igloo cells under it, from (5,20) facing left or from row 19 facing down. You get a 3-line plaque: "KING OF THE POND", "Caught by Ella and Billy!" (whoever brought him back first and their helper, `npc_role_filler(IGLOO_FISHER, catcher)`; as Billy, "Caught by Billy and Lillian!"), then "Biggest fish in the world!" or "Caught n times so far!".

### Save: slot 33 bits 9-12 (`FISHING_KING`)
| Bits | What |
|---|---|
| 0 | has the bait (0018) |
| 1-8 | times caught (0018) |
| 9-12 | **new:** the trophy: 0 = not hung yet, else the character who brought the King back + 1 |
| 13-31 | stay 0 |

- API in `sb_progress.h`: `king_trophy_hung()`, `king_trophy_catcher()` (-1 while not hung), `hang_king_trophy(catcher)` (once; needs a catch). Dev: `dev_set_king_trophy(catcher)`; `dev_set_king_caught(0)` also takes the trophy down.
- 0 means "not hung", so **the save version stays `SNOWBRY7`**. Reset progress clears it with the slot. The dev ROM's progress check now allows bits 0-12 (`KING_USED_BITS` 13). It flags a trophy with no catch and a catcher who isn't one of the 10. The progress self-test covers hanging it once, keeping the first catcher, and surviving a reload and the count's cap.

## B. The ice puzzle is back

- PR #46 had a slide puzzle on the pond (3 slides round the boulders to reach the present). Since then the pond moved and the house came closer, and the present on the ice could be reached with **one** slide from the shore.
- New boulders: **(4,23), (3,24), (8,25), (4,26)** (`ICE_ROCKS`; (4,26) is new). The present on the ice moved from (8,24) to **(2,24)**, in the pond's west bay (`PRESENT_SPOTS[1]`, Charly's present). Saves keep it by index, found or not.
- The quickest way takes **4 slides**: from the east shore at (9,24), left to the rock at (3,24), down to the rock at (4,26), left to the west bank, then up over the present (it's picked up on the way). Every other way is longer. The two shore cells next to the present, (2,22) and (2,26), can only be reached over the ice.
- It still fits the current pond: one 3-cell fishing hole, Billy at (5,21), the igloo, the doormat ending the walkway. Every ice cell can still get back to the shore.
- **`check_ice()` in `make_world.py` now enforces it.** It models the game's rule that a present is picked up on any cell you slide over, not only where you stop. It stops the script if:
  - the present can be walked to;
  - a single slide from the shore passes over it;
  - the fewest slides is outside `ICE_MIN_SLIDES`-`ICE_MAX_SLIDES` (3-5);
  - any ice cell is a trap.
  It prints the solution and writes it to `sb_world_layout.h` (`world_ice_start`, `world_ice_moves` = "LDLU").
- The dev ROM's tour plays that solution (it used to step down from the shore above the present), and its ice step now also needs the present found. `SCENARIO=ice` starts you at (9,24), facing left.
- One more ground tile (309, 10 blocks); still 22 of 22 blocks.

## Testing
`SCENARIO=kingbait` / `asbilly` (handover, then the walk-up and bait), `kinghunt` (the short lines), `kingfresh` (the thanks and the trophy going up; `-p ella` for Billy, default Billy for the stand-in), `kingcaught` (brag lines; face left and A for the plaque), `ice` (Left, Down, Left, Up), and `tour` (15/15). New log lines:
- `EV igloo fisher walks up with the bait: <name>`
- `EV igloo fisher walked up to you at x,y`
- `EV igloo fisher thanks you for the King: <name>`
- `EV king trophy hung <catcher>`
- `EV igloo trophy plaque, catcher <c>, caught <n>`

New shots: `SHOT igloo_walkup_bait`, `igloo_walkup_king`, `igloo_trophy_hung`.

## Changing it
Billy's lines live in `world_map.cpp` (`fisher_gives_bait`, `fisher_thanks_for_king`, `fisher_hangs_trophy`, `talk_to_igloo`, `read_plaque`). Keep the rule: no line explains how to catch the King. To change the puzzle, edit `ICE_ROCKS` / `PRESENT_SPOTS[1]` in `make_world.py` and run it: `check_ice()` must still pass. To change a rule above, add a new decision file.
