# 0049: Begonia is a tortoiseshell tabby who sits as a "loaf"

Date: 2026-12-05 · Status: accepted (Adam, from a new photo of her) · **Replaces** the Begonia part of [0045](0045-town-map-round-7.md) ("grey striped tabby"). Pepper is unchanged.

## Why
Adam: Begonia still didn't look like her. A new photo (kept private, never in the repo) shows her clearly.

## What she looks like now (`CAT_ART["begonia"]`, `CAT_LEGENDS["begonia"]` in `make_world_sprites.py`)
- **Coat:** short-haired tortoiseshell tabby with a **grey-brown** base (`GREY`), dark brown broken stripes on the flanks, head and cheeks, bands on the legs and tail (`MANE`), soft tan patches blended in (`BODY`), and a `BODY_D` shade underneath. (A first try used the tan/caramel browns and came out far too light and orange; Adam: she's the grey of the photo.)
- **White:** only a small chin patch and the front toes (before: chest, muzzle and all four feet).
- **Face:** small dark eyes (`OUTL`), tan inner ears and nose (`BODY`). No pink or green: Adam asked for them to go after the first grey version.
- **Resting pose:** frame 0 (and the purr frame) is a low "loaf", paws tucked under, head turned to the right and tipped down. It replaces the tall upright sit.
- Walking, grooming and sleeping keep the same frame order and footprint, redrawn in her new coat.

## The shared grey changed
The shared world sprite palette had no warm grey: its only grey was a cold blue slate (`#7080a0`), which is why she looked wrong before. Every colour in that palette is in use, so instead of swapping one out, `GREY` itself became a warm taupe grey, `#8a8276`. Besides Begonia, it is drawn in only two other sheets: the silver ornaments' shading and the snowman's hat shine and earmuffs (`world_ornaments`, `world_fx`). Those now have a slightly warmer grey shadow. Pepper's grey patches are in the same sheet as Begonia and are warmer too. The other world sheets only change in their palette entry, with no pixel using it.
