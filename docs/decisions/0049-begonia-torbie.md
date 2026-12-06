# 0049: Begonia is a tortoiseshell tabby who sits as a "loaf"

Date: 2026-12-05 · Status: accepted (Adam, from a new photo of her) · **Replaces** the Begonia part of [0045](0045-town-map-round-7.md) ("grey striped tabby"). Pepper is unchanged.

## Why
Adam: Begonia still didn't look like her. A new photo (kept private, never in the repo) shows her clearly.

## What she looks like now (`CAT_ART["begonia"]`, `CAT_LEGENDS["begonia"]` in `make_world_sprites.py`)
- **Coat:** short-haired tortoiseshell tabby. Light tan base (`BODY_L`), dark brown broken stripes on the flanks, head and cheeks, bands on the legs and tail (`MANE`), and warm caramel patches blended in (`GOLD_D`), with a `BODY` shade underneath. The old slate `GREY` is gone from her.
- **White:** only a small chin patch and the front toes (before: chest, muzzle and all four feet).
- **Face:** half-lidded green eyes (an `OUTL` lid over a `GREEN` eye), small ears with pink insides, pink nose.
- **Resting pose:** frame 0 (and the purr frame) is a low "loaf", paws tucked under, head turned to the right and tipped down. It replaces the tall upright sit.
- Walking, grooming and sleeping keep the same frame order and footprint, redrawn in her new coat.

All colours were already in the shared world palette, so no palette changed. Only `world_cats.bmp` changed.
