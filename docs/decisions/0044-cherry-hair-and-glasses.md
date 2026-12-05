# 0044: Cherry's hair is a shoulder-length bob and her glasses are big squarish gold frames

Date: 2026-12-05 · Status: accepted (Adam, round 7 sprite review) · **Replaces these parts of earlier decisions:** Cherry's hair ("straight dark brown hair just past the shoulders") and her "thin gold glasses" in [0028](0028-sprites-from-photos.md). Everything else about her (coat, trousers, boots, the knitted scarf from [0039](0039-living-town.md), the knitting frames) still applies.

## Why
Adam: Cherry's sprite still didn't look like her. The hair was too long and too wide (it fell to row 21 of the 16x32 frame and flared out to the sprite's edges), and the glasses didn't match the ones she wears. Redrawn from her family photos (kept private, never in the repo).

## Hair (`HAIR_MASKS["curtain"]` in `make_characters.py`, `HAIR["curtain"]` in `make_characters_mini.py`)
- **A long bob that ends at the shoulders**: the 16x32 frames stop at row 19 (one row under the chin, on the shoulders), two rows shorter than before; the minis stop at row 10 (the scarf row), one shorter.
- **Close to the face**: the sides are two pixels wide and cover the ears, no more puffing out to the sprite's edge; the ends flick out one pixel at the shoulders.
- **A clear middle part** with highlights either side, and light **curtain bangs** swept to both sides of the forehead.
- Same colour as before (`espresso`, a dark brown).

## Glasses (`"wide_frames"` with `"frames:#b88c48"`)
- **Big, thin metal frames in a lighter gold** (`#b88c48`, was `#a07838`, which read as heavy brown).
- **Squarer**: each lens is a soft square round the eye, flat on top with the outer corners rounded, and the two tops run straight into the bridge (her frames are wide at the top and slightly geometric). The eye and skin still show inside each lens.
- From the side the arm runs back along the top rim. The minis get the same shape.
- `wide_frames` is a new extra that only Cherry uses. Billy's and Ella's `frames:` glasses are unchanged.

## Side effect
The Ping Pong crowd shares one 15-colour palette between characters 1-5 (`make_crowd.py`). With Cherry's new gold, Billy's crowd copy maps 39 khaki-vest pixels to the new gold (`#b88c48`) instead of the old one (`#a07838`). Adam, Charly and Bo look the same, only their palette order changed. Every other `chr_*.bmp` is byte-identical.
