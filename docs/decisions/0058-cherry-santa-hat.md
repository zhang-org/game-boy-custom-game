# 0058: Cherry wears the Santa hat, Cheng's hair is back, plain character boxes

Date: 2026-12-06 · Status: accepted (Adam, v0.6 playtest) · **Replaces:** Cheng's "red Santa hat" in [0028](0028-sprites-from-photos.md), Cherry's red scarf in [0039](0039-living-town.md) and her sky-blue knitting yarn in [0045](0045-town-map-round-7.md). Everything else about both of them (Cherry's hair and glasses from [0044](0044-cherry-hair-and-glasses.md), Cheng's jumper, joggers and orange runners, the knitting and jogging frames) still applies.

## Why
Adam: Cherry knits the Santa hats, so she should be the one wearing one. Cheng goes back to his black fringe.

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
