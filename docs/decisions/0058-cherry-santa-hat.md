# 0058: Cherry wears the Santa hat and knits one for the player, Cheng's hair is back, plain character boxes

Date: 2026-12-06 · Status: accepted (Adam, v0.6 playtest) · **Replaces:** Cheng's "red Santa hat" in [0028](0028-sprites-from-photos.md), Cherry's red scarf in [0039](0039-living-town.md) and her sky-blue knitting yarn in [0045](0045-town-map-round-7.md). Everything else about both of them (Cherry's hair and glasses from [0044](0044-cherry-hair-and-glasses.md), Cheng's jumper, joggers and orange runners, the knitting and jogging frames) still applies.

## Why
Adam: Cherry knits the Santa hats, so she should be the one wearing one. Cheng goes back to his black fringe. And she knits one for you: talk to her and the player wears a Santa hat everywhere.

## The looks (`CHARACTERS` in `gba/tools/art/make_characters.py`; the minis and crowd copies follow)
- **Cheng:** no hat. His short black hair with the full fringe shows again (the `fringe` style, unchanged). Red stays his accent colour (unused on him now).
- **Cherry:** a **red Santa hat** (`#d83838`, the same hat shape Cheng wore, so it's the same height: Show Jumping's garland clearance from [0032](0032-show-jumping-rings-and-garlands.md) is unchanged). Her hair still shows from under the brim to past the shoulders, and the brim sits above her glasses.
- **Cherry's scarf is festive green** (`#30b050`, with the white knitted stripes). A new extra, `"hat:#rrggbb"`, gives a hat its own colour, so the hat can be red while her accent (the scarf) is green.
- **Her knitting is red now** (the yarn was sky blue so it stood out from the red scarf). It's a Santa hat in progress, and it still stands out from the green scarf.
- **Minis:** the Santa hat was redrawn to sit higher so her face, glasses and hair still read in 16x16. The hat takes the mini palette's "extra" slot, so on Cherry's mini her glasses use the "hair light" slot (her hair's shine is all under the hat).

## Character select
The boxes round each character no longer have the red holly berry in the top-left corner (`panel(..., holly = false)`). Every other box in the game keeps it.

## Ping Pong crowd (`make_crowd.py`)
The crowd's shared 15-colour palettes are now chosen by dropping whichever colour costs least to lose (each pixel moves to its closest remaining colour), not by merging the two closest colours. With the new colours, the old way dropped white (Cherry's scarf stripes, the eye whites), painted Cherry's coat outline-black and turned her glasses khaki. Charly's colours count 4x so his look doesn't change. Every crowd copy is a little different: some come out closer to the real sprite (Lillian's cream fleece, Alyssa's pink scarf), and Bo's puffer is a bit redder.

## The player's Santa hat
- **Getting it:** the first time you talk to Cherry on the town map she gives you a Santa hat she knitted ("I knitted you a Santa hat, just like mine. Try it on!"); it goes on straight away ("It suits you! Talk to me if you want to take it off."). After that, every talk to her takes it off ("Taking it off? I'll hold on to it for you. Just ask!") or puts it back on ("Here's your hat back. Ho ho ho! Now you look festive!"). Her usual line (knitting, SELECT for music) still follows each time.
- **Saved** in record slot **37** (`record_slot::SANTA_HAT`: bit 0 given, bit 1 worn; `FIRST_FREE` is 38 now). `progress::santa_hat_given()`, `santa_hat_on()`, `give_santa_hat()`, `set_santa_hat_on()`. Reset progress (and the dev ROM's presets, `dev_clear()`) clears it. `SB_PROGRESS_SELFTEST` checks it.
- **Everywhere:** while it's on, `sb::character_sprite(player)` gives `chr_<name>_hat` and `sb::character_mini_sprite(player)` gives `chr_<name>_hat_mini`: the same frames with Cherry's hat (`#d83838`, the same shape). Every game, the map, character select and the ending get the player's sprite from those two functions, so no game file changed. Nobody else wears it: NPCs, the Ping Pong crowd, Sled's pushers and fans are never the player.
- **Playing as Cherry:** she has no hat copy (her entry points at her own sheet): she wears her own hat whatever the flag says. She isn't on the map then (Aiden stands in at her house), so you can't be given another.
- **No new sprite palette.** Each hat copy uses its plain sheet's palette: the same palette for 7 people (the hat's colours fill free slots, Billy's hat uses his flannel red), and for Bo and Charly (no free slot) the same palette with one colour the hat hides (the hair shine) swapped for red at the same index. The player's plain sheet is never loaded while the hat copy is, so the count never goes up. Minis keep the shared mini layout (team scarves still work): the hat is in the hair-light slot (red on the copy), or in the extra slot where that's already red (Billy, Cheng).
- **On the map** the player's sprite already exists when the hat goes on or off, so Cherry's talk calls `refresh_player_sprite()`, changes the player's palette colours in place (`palette().set_colors()`: no new palette, the reflection on the ice follows) and sets the tiles again. `character_sprite()` returns one object for the player, so the map's kept reference sees the change.
- **Hitboxes:** every game's collision is a code constant (Jingle Flap's `HIT_TOP` already lets a hat poke into the clouds; Star Climb `FOOT_HALF`/`BODY_H`; Sled `sled_box`; Snowball `FOOT_*`/`BODY_*`; Show Jumping `GARLAND_REACH` and the duck; Ping Pong `PLAYER_REACH_*`; Ice Fishing the hook's `CATCH_*`; the map is cell based). The hat changes no game.
- Test builds: `make DEV=1 USERFLAGS=-DSB_TEST_SANTA_HAT` makes the player always wear it (e.g. with `SCENARIO=tour`).
