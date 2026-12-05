# 0044: Cherry's hair, glasses and smile, from her close-up photo

Date: 2026-12-05 · Status: accepted (Adam, round 7 sprite review) · **Replaces these parts of earlier decisions:** Cherry's hair ("straight dark brown hair just past the shoulders") and her "thin gold glasses" in [0028](0028-sprites-from-photos.md). Everything else about her (coat, trousers, boots, the knitted scarf from [0039](0039-living-town.md), the knitting frames) still applies.

## Why
Adam: Cherry's sprite still didn't look like her. Her hair and glasses were wrong. Redrawn from a close-up face photo Adam provided (it takes priority over the older family photos). All the photos stay private and are never added to the repo.

## Hair (`HAIR_MASKS["curtain"]` in `make_characters.py`, `HAIR["curtain"]` in `make_characters_mini.py`)
- **Very dark brown, nearly black**: a new hair colour `nearblack` (`#382828`, shade `#201418`, light `#5c4440`), used only by Cherry. It replaces `espresso`, which stays in the table unused.
- **A little past the shoulders**: the 16x32 frames end at row 20 (main: 21, and it flared out to the sprite's edges), the minis at row 11.
- **Layered and a bit messy**: a pixel fuller round the jaw (rows 15-19), with uneven, split tips.
- **Middle part with wispy, see-through curtain bangs**: the part shows, the bangs sweep to both sides, and single strands fall to the cheeks with the forehead showing between them and the side hair.

## Glasses (`"wide_frames"` with `"frames:#b0786c"`)
- **Thin, light rose-gold metal** (`#b0786c`, was `#a07838` gold).
- **Big and round, a little wider at the top**: each lens has its top rim out to the outer corner, the sides meet at the bridge, and the bottom rim is rounded off. The eye and skin still show inside. From the side: the round lens and the arm back to the ear. The minis get the same shape.
- `wide_frames` is a new extra, used only by Cherry. Billy's and Ella's `frames:` glasses are unchanged.

## Smile (`"grin"`)
- A big open smile on every frame that faces the viewer, including the knitting frames, which reuse `draw_head`: white teeth with the corners turned up, `grin_front()`. On the minis it shows only when the eyes are open (the closed-eye and squeeze faces keep their own mouths).

## Side effect
The Ping Pong crowd shares one 15-colour palette between characters 1-5 (`make_crowd.py`). Billy's crowd copy already drew his khaki vest in Cherry's old glasses gold. Now it uses her rose gold (39 px, a slightly pinker tan). Adam, Charly and Bo look the same; only their palette order changed. Every other `chr_*.bmp` and `chr_*_mini.bmp` is byte-identical.
