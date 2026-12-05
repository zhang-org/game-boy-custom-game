# 0044: Cherry's hair and glasses, from her close-up photo

Date: 2026-12-05 · Status: accepted (Adam, round 7 sprite review) · **Replaces these parts of earlier decisions:** Cherry's hair ("straight dark brown hair just past the shoulders") and her "thin gold glasses" (now light grey) in [0028](0028-sprites-from-photos.md). Everything else about her (coat, trousers, boots, the knitted scarf from [0039](0039-living-town.md), the knitting frames) still applies.

## Why
Adam: Cherry's sprite still didn't look like her. Her hair and glasses were wrong. Redrawn from a close-up face photo Adam provided (it takes priority over the older family photos). All the photos stay private and are never added to the repo.

## Hair (`HAIR_MASKS["curtain"]` in `make_characters.py`, `HAIR["curtain"]` in `make_characters_mini.py`)
- **Very dark brown, nearly black**: a new hair colour `nearblack` (`#382828`, shade `#201418`, light `#5c4440`), used only by Cherry. It replaces `espresso`, which stays in the table unused.
- **A little past the shoulders**: the 16x32 frames end at row 20 (main: 21, and it flared out to the sprite's edges), the minis at row 11.
- **Layered and a bit messy**: a pixel fuller round the jaw (rows 15-19), with uneven, split tips.
- **Middle part with curtain bangs**: the part shows and the bangs sweep to both sides. **No strands over the face** (Adam: a try with single strands falling over the cheeks looked bad).

## Glasses (`"wide_frames"` with `"frames:#c8c8d0"`)
- **Thin, light grey metal** (`#c8c8d0`, was `#a07838` gold). Adam picked light grey over a rose-gold try.
- **Big and squarish**: a soft square round each eye, the tops running straight across and joined at the bridge, the outer bottom corners rounded. The eye and skin still show inside. From the side: the lens and the arm back to the ear along the top rim. The minis get the same shape.
- `wide_frames` is a new extra, used only by Cherry. Billy's and Ella's `frames:` glasses are unchanged.

## No smile change
A big toothy smile (`"grin"`, `grin_front()`) was tried and dropped (Adam: the teeth were unnerving). Cherry keeps the normal face. `grin_front()` stays in `make_characters.py`, unused.

## Side effect
The Ping Pong crowd shares one 15-colour palette between characters 1-5 (`make_crowd.py`). Billy's crowd copy already drew his khaki vest in Cherry's old glasses gold. Now that her glasses are grey, it gets its own olive khaki (`#a09858`, 39 px). Adam, Charly and Bo look the same; only their palette order changed. Every other `chr_*.bmp` and `chr_*_mini.bmp` is byte-identical.
