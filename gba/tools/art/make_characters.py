"""Generates the 10 family character sprite sheets in gba/graphics/characters/.

Each sheet is 16 px wide and 12 frames of 16x32 stacked vertically (16x384), 16 colours.
Frame order (keep it if you redraw a sheet by hand; see include/sb_characters.h):
   0 down stand   1 down walk A   2 down walk B
   3 up stand     4 up walk A     5 up walk B
   6 side stand   7 side walk A   8 side walk B      (side frames face RIGHT; flip for left)
   9 sit (facing down, for the sled)
  10 side sit (facing right, for riding and fishing)
  11 cheer (arms up)

To change how someone looks, edit their line in CHARACTERS below and re-run:
    python3 tools/art/make_characters.py
Or redraw graphics/characters/<name>.bmp by hand (it then stops being generated:
remove that person from CHARACTERS so your drawing isn't overwritten).

The Santa hats (decisions 0058 and 0091): every sheet also gets a copy with the Santa hat Cherry knitted for
them, chr_<name>_hat.bmp (the same frames, the same palette layout). sb::character_sprite() gives that sheet while
their hat is on. Cherry has none: she wears hers anyway. The hat copy has to use the plain sheet's palette
(no new sprite palette anywhere): the hat's colours go into the plain sheet's free slots, or, when it has none,
replace the colours the hat hides (hair shine) at the same palette index.
"""
import os
import sys
from canvas import Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "characters")

SKIN = {  # (base, shade)
    "light": ("#f8d8b8", "#e0a888"),
    "fair": ("#f0c8a0", "#d8a078"),
    "medium": ("#d8a878", "#b88058"),
    "warm": ("#e8b890", "#c89068"),
    "tan": ("#c08860", "#986040"),
    "brown": ("#986040", "#784828"),
    "deep": ("#704830", "#583420"),
}
HAIR = {  # (base, shade, light)
    "black": ("#383040", "#201828", "#686078"),
    "jet": ("#24202c", "#18141c", "#484458"),
    "darkbrown": ("#583828", "#382018", "#806048"),
    "brown": ("#885830", "#603818", "#b08050"),
    "auburn": ("#b84828", "#802818", "#e07850"),
    "blonde": ("#f0c850", "#c89828", "#f8e8a0"),
    "grey": ("#a8a8b0", "#787880", "#e0e0e8"),
    "espresso": ("#4c3028", "#301c18", "#704838"),
    "nearblack": ("#382828", "#201418", "#5c4440"),   # very dark brown, nearly black (Cherry)
}

# name, skin, hair colour, hair style, coat, pants, accent (scarf/hat), extras
# Extras: glasses (or thin_glasses: thinner from the side, or browline: a red-brown bar on top and gold rims),
# "white_sneakers", "windbreaker" (a zipped jacket with a stand-up collar, no scarf), "patch" (a yellow badge on the chest), a hat (beanie, santa, cap, earmuffs, bow), "open_jacket" (an open hooded jacket over a
# t-shirt in the accent colour, no scarf) and "sneakers" (grey sneakers instead of brown boots).
# Added for the stage 4 redraw (decision 0028, looks from family photos):
#   "frames:#rrggbb"  thin metal glasses in that colour (the eyes show through the lenses)
#   "wide_frames"     with frames: bigger, squarer lenses, flat on top and joined at the bridge (Cherry, decision 0044)
#   "grin"            a big open smile, facing the viewer (Cherry, decision 0044)
#   "boots:#rrggbb"   shoes/boots in that colour        "tall_boots"  riding boots up to the knee
#   "collar:#rrggbb"  a windbreaker's stand-up collar in that colour (default: the coat's shade)
#   "puffer"          with "windbreaker": a quilted puffer jacket, the shoulders in the accent colour
#   "kid"             a child: head and coat sit a pixel lower, so they stand a pixel shorter
# Added for the round 5 tweaks (still decision 0028):
#   "vest"            a sleeveless fishing vest (the coat colour) with pocket flaps, over a check flannel shirt
#                     in the accent colour (the sleeves show the shirt too)
#   "sweater:#rrggbb" a knitted Christmas jumper (the coat colour) with a zigzag band, snowflake dots and a
#                     ribbed hem and cuffs in that colour
# Added for the living town (decision 0039):
#   "knit_scarf"      Cherry's handmade scarf: chunky, in the accent colour with white knitted stripes, both ends
#                     hanging down the front (one down the back from behind), with fringe
#   "runners:#rrggbb" bright running shoes in that colour with white soles (Cheng)
# Added for round 9 (decision 0058):
#   "hat:#rrggbb"     the hat in that colour instead of the accent colour (Cherry: a red Santa hat, a green scarf)
# Extra frames after the 12 everyone has (only for these two; the map uses them, nothing else does):
#   Cherry: 12-15 knitting (standing, needles and a ball of yarn; KNIT_KINDS)
#   Cheng:  12-17 jogging (down, up and side, two strides each; RUN_KINDS)
#   Aiden:  12-13 kneeling by his snowman, patting it (BUILD_KINDS, decision 0051)
#   Ella:   12-13 brushing the pony, arm out (GROOM_KINDS, decision 0051)
#   Adam:   12-17 taking photos at the big tree (PHOTO_KINDS, decision 0074)
#   Charly: 12-15 playing on his handheld at the big tree (GAME_KINDS, decision 0074)
#   Lillian: 12-14 crouching, petting a cat and holding out a treat (CAT_KINDS, decision 0074)
# Adam and Charly keep their looks (Adam only got new hair). Charly is NOT to be changed (decision 0074's frames are
# drawn in the colours he already has).
CHARACTERS = [
    ("Adam",    "fair",   "black",     "parted",   "#5078c8", "#4c4038", "#e0b440", ["photographer", "windbreaker", "patch",
                                                                                     "white_sneakers"]),
    ("Charly",  "fair",   "jet",       "undercut", "#404050", "#302c38", "#e8e4d4", ["gamer", "thin_glasses", "open_jacket",
                                                                                     "sneakers"]),
    # A fisherman: thick shaggy black hair to the chin (no hat), thin silver glasses, a khaki fishing vest with
    # pocket flaps over a red check flannel shirt, olive waders and tall green rubber boots.
    ("Billy",   "fair",   "black",     "shaggy",   "#a09858", "#607050", "#d03838", ["vest",
                                                                                     "frames:#707888", "tall_boots",
                                                                                     "boots:#3c4834"]),
    # Tall; neat short black hair swept to the side; a rust-red puffer with charcoal shoulders, black trousers.
    ("Bo",      "light",  "black",     "neat",     "#c05030", "#303038", "#505460", ["windbreaker", "puffer",
                                                                                     "boots:#808898"]),
    # Very dark brown, nearly black hair a little past the shoulders, layered and a bit messy, with wispy see-through
    # curtain bangs parted in the middle (kept off the face); big, thin, squarish light grey glasses; a red Santa hat
    # (she knits them, decision 0058); a black wool coat, her handmade scarf (festive green with white knitted
    # stripes, the ends hanging down; it was red until decision 0058), grey trousers.
    ("Cherry",  "fair",   "nearblack", "curtain",  "#383848", "#787c88", "#30b050", ["frames:#c8c8d0", "wide_frames",
                                                                                     "boots:#484850",
                                                                                     "knit_scarf", "santa",
                                                                                     "hat:#d83838"]),
    # Very long straight black hair with a middle part, a cream fleece zipped up, taupe trousers.
    ("Lillian", "warm",   "black",     "longpart", "#f0e8d8", "#806860", "#c8b8a0", ["cat_lady", "windbreaker"]),
    # Tall; thick short black hair like his brother Bo's, the fringe softly split near the middle (v0.6.1; no hat:
    # his Santa hat went to Cherry in decision 0058), a
    # black-and-white Christmas jumper (white zigzag band and snowflakes on black), light grey joggers, bright orange
    # running shoes with white soles.
    ("Cheng",   "fair",   "black",     "fringe",   "#303038", "#a8a8b0", "#d83838", ["sweater:#f8f8f8",
                                                                                     "runners:#f87818"]),
    # Straight black hair worn down past the shoulders (middle part, no fringe), thin rose-gold glasses, a green
    # Christmas jumper with a white zigzag band and snowflakes, taupe riding breeches and tall black riding boots.
    ("Ella",    "warm",   "black",     "straight", "#309048", "#a89488", "#e03848", ["groomer", "frames:#a86858", "tall_boots",
                                                                                     "boots:#303038",
                                                                                     "sweater:#f8f8f8"]),
    # A boy; black hair buzzed short, a dark navy jacket with a lighter navy collar, grey joggers.
    ("Aiden",   "warm",   "black",     "buzz",     "#28407c", "#9898a0", "#4868b0", ["snow_builder", "windbreaker", "collar:#4868b0",
                                                                                     "kid", "sneakers"]),
    # A girl; long black hair, a black jacket with a pink scarf, cream trousers, pink sneakers.
    # (coat_s: the usual shade of this black is exactly OUTLINE, so outline() left out her shaded arm's edge and the
    # arm looked a pixel thinner than the other one.)
    ("Alyssa",  "fair",   "black",     "long",     "#383440", "#e0d4c0", "#f088b0", ["kid", "boots:#e8a0b0", "coat_s:#302838"]),
]

OUTLINE = rgb("#282028")
WHITE = rgb("#f8f8f8")
BLUSH = rgb("#f09898")


def shade(hexcol, f=0.72):
    c = rgb(hexcol)
    return tuple(int(v * f) & 0xF8 for v in c)


# ----------------------------------------------------------------------------- hair and hats
# Masks: (first_y, rows). 'h' hair, 'H' hair shade, 'L' hair light. 'a' accent, 'A' accent shade,
# 'w' white, 'o' outline, '.' leaves what's underneath.
HAIR_MASKS = {
    "short": {
        "down": (7, [".....hhhhhh.....",
                     "...hhhLLhhhhh...",
                     "..hhhLhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhHhhhHhhhh..",
                     "..hH.H...H..Hh..",
                     "..h..........h.."]),
        "up": (7, [".....hhhhhh.....",
                   "...hhhLLhhhhh...",
                   "..hhhLhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..HhhhhhhhhhhH..",
                   "...HHHHHHHHHH..."]),
        "side": (7, ["....hhhhhh......",
                     "...hhLLhhhhh....",
                     "..hhLhhhhhhhh...",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhhhHhHh..",
                     "..hhhhhhH.......",
                     "..hhhhhH........",
                     "..hhhhhH........",
                     "...hhhH.........",
                     "....HH.........."]),
    },
    "bowl": {
        "down": (6, [".....hhhhhh.....",
                     "...hhhhhhhhhh...",
                     "..hhhLLhhhhhhh..",
                     "..hhLhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..HHHHHHHHHHHH..",
                     "..hh........hh..",
                     "..HH........HH.."]),
        "up": (6, [".....hhhhhh.....",
                   "...hhhhhhhhhh...",
                   "..hhhLLhhhhhhh..",
                   "..hhLhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..hhhhhhhhhhhh..",
                   "..HHHHHHHHHHHH.."]),
        "side": (6, [".....hhhhhh.....",
                     "...hhhhhhhhhh...",
                     "..hhhLLhhhhhhh..",
                     "..hhLhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhhhhhhh..",
                     "..hhhhhhHHHHHH..",
                     "..hhhhhhh.......",
                     "..hhhhhhH.......",
                     "..HHHHHH........"]),
    },
    "curly": {
        "down": (5, [".....h.hh.h.....",
                     "...hhhhhhhhhh...",
                     "..hhhhhhhhhhhh..",
                     ".hhhLhhhLhhhhhh.",
                     ".hhLhhhLhhhhhhh.",
                     ".hhhhhhhhhhhhhh.",
                     ".hhhhhhhhhhhhhh.",
                     ".hhHhhHhhHhhHhh.",
                     ".hH.H..H..H..Hh.",
                     ".hh..........hh.",
                     ".Hh..........hH."]),
        "up": (5, [".....h.hh.h.....",
                   "...hhhhhhhhhh...",
                   "..hhhhhhhhhhhh..",
                   ".hhhLhhhLhhhhhh.",
                   ".hhLhhhLhhhhhhh.",
                   ".hhhhhhhhhhhhhh.",
                   ".hhhhhhhhhhhhhh.",
                   ".hhhhhhhhhhhhhh.",
                   ".hhhhhhhhhhhhhh.",
                   ".hhhhhhhhhhhhhh.",
                   ".HhhhhhhhhhhhhH.",
                   "..HHhHHhHHhHHH.."]),
        "side": (5, ["....h.hh.h......",
                     "..hhhhhhhhhh....",
                     ".hhhhhhhhhhhh...",
                     ".hhLhhhLhhhhhh..",
                     ".hLhhhLhhhhhhhh.",
                     ".hhhhhhhhhhhhhh.",
                     ".hhhhhhhhhhhhHh.",
                     ".hhhhhhhhHhH.H..",
                     ".hhhhhhhH.......",
                     ".hhhhhhH........",
                     ".HhhhhhH........",
                     "..HHhHH........."]),
    },
}

# Long hair, ponytail, pigtails and spiky are variations of "short".
def _extend(base, view, extra_rows_at, rows):
    y0, base_rows = HAIR_MASKS[base][view]
    out = list(base_rows)
    while len(out) < extra_rows_at - y0 + len(rows):
        out.append("." * 16)
    for i, r in enumerate(rows):
        merged = list(out[extra_rows_at - y0 + i])
        for x, ch in enumerate(r):
            if ch != ".":
                merged[x] = ch
        out[extra_rows_at - y0 + i] = "".join(merged)
    return (y0, out)


def _prepend(mask, rows):
    y0, base_rows = mask
    return (y0 - len(rows), rows + base_rows)


HAIR_MASKS["long"] = {
    "down": _extend("short", "down", 14, ["..hh........hh..", "..hh........hh..", "..hh........hh..",
                                          "..hH........Hh..", "..hH........Hh..", "..HH........HH..",
                                          "..H..........H.."]),
    "up": _extend("short", "up", 16, ["..hhhhhhhhhhhh..", "..hhhhhhhhhhhh..", "..hhhhhhhhhhhh..",
                                      "..hhhhhhhhhhhh..", "...hhhhhhhhhh...", "...hhhhhhhhhh...",
                                      "...HhHhHHhHhH..."]),
    "side": _extend("short", "side", 15, ["..hhhhhH........", "..hhhhhH........", "..hhhhH.........",
                                          "..hhhhH.........", "..hhhhH.........", "..HhhH..........",
                                          "...HH..........."]),
}
# Alyssa's fringe is one smooth row of hair: the short style's dark strands sat right over her eyes and looked like
# the tops of her eyes drawn over her hair (v0.7, decision 0109).
HAIR_MASKS["long"]["down"][1][5:7] = ["..hhhhhhhhhhhh..", "..hH........Hh.."]
HAIR_MASKS["long"]["side"][1][5] = "..hhhhhhhhhhhh.."
HAIR_MASKS["ponytail"] = {
    "down": _extend("short", "down", 9, ["............hh..", ".............hh.", ".............hh.",
                                         ".............hH.", ".............Hh.", "............HH..",
                                         "............H..."]),
    "up": _extend("short", "up", 9, ["......aaaa......", "......hhhh......", ".......hh.......",
                                     ".......hh.......", ".......hh.......", ".......hH.......",
                                     ".......HH.......", ".......hh.......", ".......hh.......",
                                     ".......Hh.......", "........H......."]),
    "side": _extend("short", "side", 9, ["................", "................", ".hh.............",
                                         "hhh.............", "hhH.............", "hH..............",
                                         "hH..............", "H..............."]),
}
HAIR_MASKS["pigtails"] = {
    "down": _extend("short", "down", 11, ["aa..........aa..", "hhh........hhh..", "hhhh......hhhh..",
                                          "hhhH......Hhhh..", ".hH........Hh...", ".H..........H..."]),
    "up": _extend("short", "up", 11, ["aa..........aa..", "hhh........hhh..", "hhhh......hhhh..",
                                      "hhhH......Hhhh..", ".hH........Hh...", ".H..........H..."]),
    "side": _extend("short", "side", 11, [".aa.............", "hhh.............", "hhhh............",
                                          "hhhH............", ".hH.............", ".H.............."]),
}
HAIR_MASKS["spiky"] = {
    "down": _prepend(HAIR_MASKS["short"]["down"], ["....h..h..h.....", "....hh.hh.hh...."]),
    "up": _prepend(HAIR_MASKS["short"]["up"], ["....h..h..h.....", "....hh.hh.hh...."]),
    "side": _prepend(HAIR_MASKS["short"]["side"], ["..h..h..h.......", "..hh.hh.hh......"]),
}
# Short sides that go straight up from the sides of the head, flat on top (no poof).
HAIR_MASKS["undercut"] = {
    "down": (6, ["....hhhhhhhh....",
                 "...hhhLLhhhhh...",
                 "...hhLhhhhhhh...",
                 "...hhhhhhhhhh...",
                 "...HhhHhhhhhH...",
                 "...H........H..."]),
    "up": (6, ["....hhhhhhhh....",
               "...hhhLLhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...HHHHHHHHHH...",
               "...HHHHHHHHHH...",
               "...HHHHHHHHHH...",
               "....HHHHHHHH...."]),
    "side": (6, ["....hhhhhhh.....",
                 "...hhLLhhhhh....",
                 "..hhLLhhhhhhh...",
                 "..hhLhhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhHhHhh..",
                 "..hhhhHH........",
                 "..HHHH..........",
                 "..HHH...........",
                 "...HH..........."]),
}
# Cheng (v0.6.1, Adam: "more like Bo, a sort of middle part, not like Adam's"): thick black hair shaped like his
# brother Bo's (the same rounded crown and shine on the right), but the fringe falls forward over the forehead and
# splits softly just right of the middle, only in its last two rows: a narrow gap, the tips hanging to the eyebrows
# on both sides. (Adam's "parted" opens from the crown and sweeps the fringe right back, showing the forehead.)
HAIR_MASKS["fringe"] = {
    "down": (6, [".....hhhhhh.....",
                 "...hhhhhhLLhh...",
                 "..hhhLhhhhLhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhHhhhh..",
                 "..hhhhhhH.Hhhh..",
                 "..hhHHH....HHh..",
                 "..H..........H.."]),
    "up": (6, [".....hhhhhh.....",
               "...hhhhhhLLhh...",
               "..hhhhhhhhLhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..HhhhhhhhhhhH..",
               "...HHhHHhHHhH..."]),
    "side": (6, ["....hhhhhh......",
                 "...hhhhhLLhh....",
                 "..hhhhhhhhLhh...",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhHh..",
                 "..hhhhhhhhH.H...",
                 "..hhhhhH........",
                 "..hhhhH.........",
                 "..hhhH..........",
                 "...HH..........."]),
}
# Adam: thick black hair with volume on top, a clear middle part, the fringe swept back off the face to each side
# (the forehead shows), short sides over the tops of the ears. Kept inside x3..12 below row 10 so the cheer pose's
# raised arms (x2 and x13) stay clear.
HAIR_MASKS["parted"] = {
    "down": (5, ["....hhhh.hhhh...",
                 "...hhLhhHhLhh...",
                 "..hhLhhhHhhhLh..",
                 "..hhhhhhHhhhhh..",
                 "..hhhhhH.Hhhhh..",
                 "..hhhhH...Hhhh..",
                 "...hhH.....Hh...",
                 "...hh......hh...",
                 "...H........H..."]),
    "up": (5, ["....hhhhhhhh....",
               "...hhLhhHhLhh...",
               "..hhLhhhhhhhLh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...HhhhhhhhhH...",
               "....HHhHHhHH...."]),
    "side": (5, ["....hhhhhhh.....",
                 "...hhLhhhhhhh...",
                 "..hhLhhhhhhLhh..",
                 "..hhhhhhhhhhhhh.",
                 "..hhhhhhhhhhhhh.",
                 "..hhhhhhhhhhHH..",
                 "..hhhhhhH.......",
                 "..hhhhH.........",
                 "..hhhH..........",
                 "...HH..........."]),
}
# Billy: thick black hair to the chin with lots of volume, a fringe to the glasses (a little gap where it
# parts), wavy edges, the ends flicking out at the jaw. No hat.
HAIR_MASKS["shaggy"] = {
    "down": (6, ["....hhhhhhhh....",
                 "...hhhLLhhhhh...",
                 "..hhLhhhhhLLhh..",
                 ".hhhhhhhhhhhhhh.",
                 "hhhhhhhhhhhhhhhh",
                 ".hhhhhhhhhhhhhh.",
                 ".hhhhhhHHhhhhhh.",
                 ".hhhhhH..Hhhhhh.",
                 ".hhH........Hhh.",
                 "hhhH........Hhhh",
                 ".hhH........Hhh.",
                 "hhH..........Hhh",
                 "hH............Hh"]),
    "up": (6, ["....hhhhhhhh....",
               "...hhhLLhhhhh...",
               "..hhLhhhhhLLhh..",
               ".hhhhhhhhhhhhhh.",
               "hhhhhhhhhhhhhhhh",
               ".hhhhhhhhhhhhhh.",
               ".hhhhhhhhhhhhhh.",
               ".hhhhhhhhhhhhhh.",
               ".hhhhhhhhhhhhhh.",
               "hhhhhhhhhhhhhhhh",
               ".hhhhhhhhhhhhhh.",
               "hhhhhhhhhhhhhhhh",
               "HhH.HHhHHhHH.HhH"]),
    "side": (6, ["....hhhhhhh.....",
                 "...hhLLhhhhhh...",
                 "..hhLhhhhhLLhh..",
                 ".hhhhhhhhhhhhhh.",
                 "hhhhhhhhhhhhhhh.",
                 ".hhhhhhhhhhhhhh.",
                 ".hhhhhhhhhHhhH..",
                 ".hhhhhhhH.H.....",
                 ".hhhhhhH........",
                 "hhhhhhhH........",
                 ".hhhhhH.........",
                 "hhhhhH..........",
                 "hHhH............"]),
}
# Bo: short and neat, a little height on top swept over to one side, short sides (the ears show).
HAIR_MASKS["neat"] = {
    "down": (6, [".....hhhhhh.....",
                 "...hhhhhhLLhh...",
                 "..hhhhhhhhLhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhHhhh..",
                 "..hhhhhhH..Hhh..",
                 "..hhHHH.....Hh..",
                 "..H..........H.."]),
    "up": (6, [".....hhhhhh.....",
               "...hhhhhhLLhh...",
               "..hhhhhhhhLhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..HhhhhhhhhhhH..",
               "...HHHHHHHHHH..."]),
    "side": (6, ["....hhhhhh......",
                 "...hhhhhLLhh....",
                 "..hhhhhhhhLhh...",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhHh..",
                 "..hhhhhhhHH.....",
                 "..hhhhH.H.......",
                 "..hhhH..........",
                 "..HHH..........."]),
}
# Aiden: buzzed short all over, a straight little fringe line, the sides and back clipped shorter (shaded).
HAIR_MASKS["buzz"] = {
    "down": (7, [".....hhhhhh.....",
                 "...hhhLLhhhhh...",
                 "..hhhLhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..HhhhhhhhhhhH..",
                 "..H..........H..",
                 "..H..........H.."]),
    "up": (7, [".....hhhhhh.....",
               "...hhhLLhhhhh...",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..HhhhhhhhhhhH..",
               "..HHHHHHHHHHHH..",
               "...HHHHHHHHHH..."]),
    "side": (7, ["....hhhhhh......",
                 "...hhLLhhhhh....",
                 "..hhLhhhhhhhh...",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhHHHH...",
                 "..hhhhHH........",
                 "..HHHH.H........",
                 "..HHH...........",
                 "...H............"]),
}
# Cherry (decision 0044, from her close-up photo): very dark brown, nearly black hair a little past the shoulders,
# layered and a bit messy (fuller round the jaw, uneven tips), parted in the middle, with wispy see-through curtain
# bangs (strands with the forehead showing between them) that fall to the cheeks.
HAIR_MASKS["curtain"] = {
    "down": (6, ["....hhhhhhhh....",
                 "...hhhLhhLhhh...",
                 "..hhhLhHHhLhhh..",
                 "..hhhhH..Hhhhh..",
                 "..hhhH....Hhhh..",
                 "..hhH......Hhh..",
                 "..hhH......Hhh..",
                 "..hh........hh..",
                 "..hh........hh..",
                 ".hhh........hhh.",
                 ".hhh........hhh.",
                 ".hhH........Hhh.",
                 ".hhh........hhh.",
                 ".hHh........hHh.",
                 ".H.H........H.H."]),
    "up": (6, ["....hhhhhhhh....",
               "...hhhhhhhhhh...",
               "..hhhhhLLhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               ".hhhhhhhhhhhhhh.",
               ".hhhhhhhhhhhhhh.",
               ".hhhhhhhhhhhhhh.",
               ".hhhhhhhhhhhhhh.",
               ".hhhhhhhhhhhhhh.",
               ".hHhH.hHHh.HhHh."]),
    "side": (6, ["....hhhhhhh.....",
                 "...hhhhLLhhhh...",
                 "..hhhhhhhLhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhH.Hh..",
                 "..hhhhhhH....H..",
                 "..hhhhhH........",
                 ".hhhhhhH........",
                 ".hhhhhhh........",
                 ".hhhhhhH........",
                 ".hhhhhhH........",
                 ".hhhhhhh........",
                 ".hhhhhH.........",
                 ".hH.hH.........."]),
}
# Lillian: very long, straight hair with a middle part and no fringe, falling past the chest.
_LONG_SIDES = ["..hh........hh.."] * 9
HAIR_MASKS["longpart"] = {
    "down": (6, ["....hhhhhhhh....",
                 "...hhhhLLhhhh...",
                 "..hhhhhLLhhhhh..",
                 "..hhhhhH.hhhhh..",
                 "..hhhhH...hhhh..",
                 "..hhhH.....Hhh..",
                 "..hhH.......Hh.."] + _LONG_SIDES + ["..hH........Hh..",
                                                     "..HH........HH..",
                                                     "...H........H..."]),
    "up": (6, ["....hhhhhhhh....",
               "...hhhhhhhhhh...",
               "..hhhhhLLhhhhh.."] + ["..hhhhhhhhhhhh.."] * 15 + ["...HhHhHHhHhH..."]),
    "side": (6, ["....hhhhhhh.....",
                 "...hhhhLLhhhh...",
                 "..hhhhhhLhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhhhH...",
                 "..hhhhhhhhH.....",
                 "..hhhhhhH......."] + ["..hhhhhh........"] * 6 + ["..hhhhh........."] * 4 + [
                 "..HhhH..........",
                 "...HH..........."]),
}
# Ella: sleek and straight with a middle part and no fringe, worn down: past the shoulders, cut straight across
# (clearly shorter than Lillian's).
HAIR_MASKS["straight"] = {
    "down": (6, HAIR_MASKS["longpart"]["down"][1][:7] + ["..hh........hh.."] * 7 + ["..hH........Hh..",
                                                                                     "..HH........HH.."]),
    "up": (6, HAIR_MASKS["longpart"]["up"][1][:14] + ["..HhhhhhhhhhhH..", "..HHHHHHHHHHHH.."]),
    "side": (6, HAIR_MASKS["longpart"]["side"][1][:13] + ["..hhhhh.........", "..hhhhH.........",
                                                          "..HHHH.........."]),
}
# Pigtail/ponytail hair ties use the accent colour ('a' rows above).

HATS = {
    "beanie": {
        "down": (3, [".......ww.......",
                     "......wwww......",
                     ".......ww.......",
                     "....aaaaaaaa....",
                     "...aaaaaaaaaa...",
                     "..aaaaaaaaaaaa..",
                     "..aaaaaaaaaaaa..",
                     "..AAAAAAAAAAAA..",
                     "..AaAaAaAaAaAa.."]),
        "side": (3, [".....ww.........",
                     "....wwww........",
                     ".....ww.........",
                     "...aaaaaaaa.....",
                     "..aaaaaaaaaa....",
                     "..aaaaaaaaaaa...",
                     "..aaaaaaaaaaaa..",
                     "..AAAAAAAAAAAA..",
                     "..AaAaAaAaAaAa.."]),
    },
    "santa": {
        "down": (1, ["..............ww",
                     "............aaww",
                     "..........aaaa..",
                     "........aaaaa...",
                     "......aaaaaaa...",
                     ".....aaaaaaaa...",
                     "....aaaaaaaaaa..",
                     "...aaaaaaaaaaa..",
                     "..wwwwwwwwwwwwww"[:16],
                     "..wwwwwwwwwwww.."]),
        "side": (1, ["ww..............",
                     "wwaa............",
                     "..aaaa..........",
                     "...aaaaa........",
                     "...aaaaaaa......",
                     "...aaaaaaaa.....",
                     "..aaaaaaaaaa....",
                     "..aaaaaaaaaaa...",
                     "..wwwwwwwwwwww..",
                     "..wwwwwwwwwwww.."]),
    },
    "cap": {
        "down": (5, ["......aaaa......",
                     "....aaaaaaaa....",
                     "...aaaawwaaaa...",
                     "..aaaaaaaaaaaa..",
                     "..aaaaaaaaaaaa..",
                     ".AAAAAAAAAAAAAA.",
                     "..AAAAAAAAAAAA.."]),
        "side": (5, [".....aaaa.......",
                     "...aaaaaaaa.....",
                     "..aaaaaaaaaa....",
                     "..aaaaaaaaaaa...",
                     "..aaaaaaaaaaa...",
                     "..AAAAAAAAAAAAAA",
                     "...........AAAA."]),
    },
    "earmuffs": {
        "down": (6, ["....aaaaaaaa....",
                     "...a........a...",
                     "..a..........a..",
                     "................",
                     "................",
                     "wa..........aw..",
                     "waa........aaw..",
                     "waa........aaw..",
                     ".a..........a..."]),
        "side": (6, ["....aaaaaa......",
                     "...a......a.....",
                     "..a.......a.....",
                     "................",
                     "................",
                     "....waw.........",
                     "...waaaw........",
                     "...waaaw........",
                     "....waw........."]),
    },
    "bow": {
        "down": (5, ["..........aa.aa.",
                     "..........aAaAa.",
                     "...........aAa..",
                     "..........a...a."]),
        "side": (5, ["....aa.aa.......",
                     "....aAaAa.......",
                     ".....aAa........",
                     "....a...a......."]),
    },
}
HATS["beanie"]["up"] = HATS["beanie"]["down"]
HATS["santa"]["up"] = HATS["santa"]["down"]
HATS["cap"]["up"] = (5, ["......aaaa......", "....aaaaaaaa....", "...aaaaaaaaaa...", "..aaaaaaaaaaaa..",
                         "..aaaaaaaaaaaa..", "..AAAAAAAAAAAA..", "................"])
HATS["earmuffs"]["up"] = HATS["earmuffs"]["down"]
HATS["bow"]["up"] = (5, ["..........aa.aa.", "..........aAaAa.", "...........aAa..", "..........a...a."])


def apply_mask(c, mask, legend, dx=0, dy=0):
    y0, rows = mask
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            if ch in legend:
                c.set(x + dx, y0 + y + dy, legend[ch])


# ----------------------------------------------------------------------------- bodies
class Pal:
    def __init__(self, skin, hair, coat, pants, accent, extras=()):
        self.skin, self.skin_s = rgb(SKIN[skin][0]), rgb(SKIN[skin][1])
        self.hair, self.hair_s, self.hair_l = (rgb(v) for v in HAIR[hair])
        self.coat, self.coat_s = rgb(coat), shade(coat)
        self.pants, self.pants_s = rgb(pants), shade(pants, 0.7)
        self.boots = rgb("#583828")
        self.accent, self.accent_s = rgb(accent), shade(accent)
        self.hat, self.hat_s = self.accent, self.accent_s     # a hat is in the accent colour unless "hat:" says
        if self.accent == WHITE:
            self.accent_s = rgb("#c8d0e0")
        self.open_jacket = False
        if "open_jacket" in extras:
            self.open_jacket = True
            self.accent_s = shade(accent, 0.82)
        self.windbreaker = "windbreaker" in extras
        self.patch = "patch" in extras
        if "white_sneakers" in extras:
            self.boots = rgb("#e0e0ec")
        elif "sneakers" in extras:
            self.boots = rgb("#a0a4b0")
        opt = {e.split(":")[0]: e.split(":")[1] for e in extras if ":" in e}
        if "coat_s" in opt:
            self.coat_s = rgb(opt["coat_s"])
        if "boots" in opt:
            self.boots = rgb(opt["boots"])
        self.frames = rgb(opt["frames"]) if "frames" in opt else None
        if "hat" in opt:
            self.hat, self.hat_s = rgb(opt["hat"]), shade(opt["hat"])
        self.collar = rgb(opt["collar"]) if "collar" in opt else self.coat_s
        self.puffer = "puffer" in extras
        self.tall_boots = "tall_boots" in extras
        self.kid = 1 if "kid" in extras else 0
        self.vest = "vest" in extras
        self.pattern = rgb(opt["sweater"]) if "sweater" in opt else None
        self.knit = "knit_scarf" in extras
        self.soles = None
        if "runners" in opt:
            self.boots, self.soles = rgb(opt["runners"]), WHITE
        self.arm, self.arm_s = self.coat, self.coat_s     # sleeves (a vest shows the shirt's sleeves)
        if self.vest:
            self.arm, self.arm_s = self.accent, self.accent_s


def head_front(c, p, dy=0):
    c.rect(4, 8 + dy, 8, 1, p.skin)
    c.rect(3, 9 + dy, 10, 9, p.skin)
    c.rect(4, 18 + dy, 8, 1, p.skin)
    c.rect(3, 16 + dy, 1, 2, p.skin_s)
    c.rect(12, 16 + dy, 1, 2, p.skin_s)


def face_front(c, p, dy=0, mouth=False):
    for x in (5, 10):
        c.set(x, 14 + dy, OUTLINE)
        c.set(x, 15 + dy, OUTLINE)
    c.set(4, 16 + dy, BLUSH)
    c.set(11, 16 + dy, BLUSH)
    if mouth:
        c.rect(7, 17 + dy, 2, 1, OUTLINE)


def head_side(c, p, dy=0):
    c.rect(5, 8 + dy, 7, 1, p.skin)
    c.rect(4, 9 + dy, 9, 9, p.skin)
    c.rect(5, 18 + dy, 7, 1, p.skin)
    c.set(13, 15 + dy, p.skin)  # nose
    c.set(10, 14 + dy, OUTLINE)
    c.set(10, 15 + dy, OUTLINE)
    c.set(11, 16 + dy, BLUSH)


def windbreaker_front(c, p, dy=0, arms=True, arm_swing=0):
    c.rect(4, 19 + dy, 8, 7, p.coat)
    c.rect(10, 20 + dy, 2, 6, p.coat_s)
    if p.puffer:                                  # quilting lines, charcoal shoulders
        c.rect(4, 22 + dy, 8, 1, p.coat_s)
        c.rect(4, 24 + dy, 8, 1, p.coat_s)
        c.rect(4, 19 + dy, 8, 2, p.accent)
        c.rect(10, 20 + dy, 2, 1, p.accent_s)
    c.rect(8, 20 + dy, 1, 6, p.coat_s)            # the zip
    c.rect(5, 19 + dy, 6, 1, p.collar)            # the stand-up collar ...
    c.rect(7, 19 + dy, 2, 1, p.hair_s)            # ... with its dark lining
    if p.patch:
        c.rect(9, 21 + dy, 2, 2, GOLD)
    if arms:
        for side, x in ((-1, 3), (1, 12)):
            off = arm_swing * side
            c.rect(x, 20 + dy + max(0, off), 1, 5, p.arm_s if x == 12 else p.arm)
            c.set(x, 25 + dy + max(0, off), p.skin)
            if p.puffer:
                c.set(x, 20 + dy + max(0, off), p.accent_s if x == 12 else p.accent)


def torso_front(c, p, dy=0, arms=True, arm_swing=0):
    if p.vest:
        vest_front(c, p, dy, arms, arm_swing)
        return
    if p.pattern is not None:
        sweater_front(c, p, dy, arms, arm_swing)
        return
    if p.windbreaker:
        windbreaker_front(c, p, dy, arms, arm_swing)
        return
    if p.open_jacket:
        jacket_front(c, p, dy, arms, arm_swing)
        return
    c.rect(4, 19 + dy, 8, 7, p.coat)
    c.rect(10, 20 + dy, 2, 6, p.coat_s)
    c.rect(4, 25 + dy, 8, 1, p.coat_s)
    # coat buttons
    c.set(8, 22 + dy, p.coat_s)
    c.set(8, 24 + dy, p.coat_s)
    # scarf
    if p.knit:
        knit_scarf_front(c, p, dy)
    else:
        c.rect(4, 19 + dy, 8, 2, p.accent)
        c.rect(4, 20 + dy, 8, 1, p.accent_s)
        c.rect(9, 21 + dy, 2, 2, p.accent)
        c.set(10, 22 + dy, p.accent_s)
    if arms:
        for side, x in ((-1, 3), (1, 12)):
            off = arm_swing * side
            c.rect(x, 20 + dy + max(0, off), 1, 5, p.arm_s if x == 12 else p.arm)
            c.set(x, 25 + dy + max(0, off), p.skin)


def knit_scarf_front(c, p, dy=0):
    """Cherry's handmade scarf from the front: a chunky wrap round the neck, both ends hanging down the coat (the
    left one longer), each with a white knitted stripe and fringe at the end."""
    c.rect(4, 19 + dy, 8, 2, p.accent)
    for x in range(4, 12, 2):
        c.set(x, 20 + dy, p.accent_s)            # the knit's ribs
    for x0, length in ((5, 5), (9, 4)):
        c.rect(x0, 21 + dy, 2, length - 1, p.accent)
        c.set(x0 + 1, 21 + dy, p.accent_s)
        c.rect(x0, 22 + dy, 2, 1, WHITE)         # the stripe
        c.set(x0, 20 + length + dy, p.accent_s)  # the fringe
        c.set(x0 + 1, 20 + length + dy, p.accent)


def knit_scarf_side(c, p, dy=0):
    """... from the side: the wrap, one end hanging down the front and the other blowing out behind."""
    c.rect(5, 19 + dy, 6, 2, p.accent)
    for x in range(5, 11, 2):
        c.set(x, 20 + dy, p.accent_s)
    c.rect(10, 21 + dy, 2, 3, p.accent)          # the front end
    c.rect(10, 22 + dy, 2, 1, WHITE)
    c.set(10, 24 + dy, p.accent_s)
    c.set(11, 24 + dy, p.accent)
    c.rect(3, 20 + dy, 2, 2, p.accent)           # the end behind
    c.set(3, 21 + dy, WHITE)
    c.set(2, 21 + dy, p.accent_s)


def knit_scarf_back(c, p, dy=0):
    """... from behind: the wrap and one end down the back."""
    c.rect(4, 19 + dy, 8, 2, p.accent)
    for x in range(5, 12, 2):
        c.set(x, 20 + dy, p.accent_s)
    c.rect(6, 21 + dy, 2, 3, p.accent)
    c.rect(6, 22 + dy, 2, 1, WHITE)
    c.set(6, 24 + dy, p.accent)
    c.set(7, 24 + dy, p.accent_s)


def jacket_front(c, p, dy=0, arms=True, arm_swing=0):
    c.rect(4, 19 + dy, 8, 7, p.coat)
    c.rect(10, 20 + dy, 2, 6, p.coat_s)
    c.rect(6, 20 + dy, 4, 6, p.accent)           # the t-shirt
    c.rect(9, 21 + dy, 1, 5, p.accent_s)
    c.rect(6, 21 + dy, 1, 2, p.accent_s)         # its pocket
    c.rect(5, 20 + dy, 1, 6, p.coat_s)           # the jacket's open edges
    c.rect(10, 20 + dy, 1, 6, p.coat)
    c.rect(4, 19 + dy, 8, 1, p.coat_s)           # the hood around the neck
    c.set(4, 20 + dy, p.coat_s)
    c.set(11, 20 + dy, p.coat_s)
    if arms:
        for side, x in ((-1, 3), (1, 12)):
            off = arm_swing * side
            c.rect(x, 20 + dy + max(0, off), 1, 5, p.arm_s if x == 12 else p.arm)
            c.set(x, 25 + dy + max(0, off), p.skin)


def vest_front(c, p, dy=0, arms=True, arm_swing=0):
    """A fishing vest (coat colour) open over a check flannel shirt (accent colour)."""
    c.rect(4, 19 + dy, 8, 7, p.coat)
    c.rect(6, 19 + dy, 4, 7, p.accent)           # the shirt, checked
    for y in range(19, 26):
        for x in range(6, 10):
            if y % 2 == 0 or x == 7:
                c.set(x, y + dy, p.accent_s)
    c.set(5, 19 + dy, p.accent)                  # its collar points
    c.set(10, 19 + dy, p.accent)
    c.rect(5, 20 + dy, 1, 6, p.coat_s)           # the vest's open edges
    c.rect(11, 20 + dy, 1, 6, p.coat_s)
    for y in (21, 23):                           # pocket flaps, two each side
        c.set(4, y + dy, p.coat_s)
        c.set(10, y + dy, p.coat_s)
    if arms:
        for side, x in ((-1, 3), (1, 12)):
            off = arm_swing * side
            c.rect(x, 20 + dy + max(0, off), 1, 5, p.arm_s if x == 12 else p.arm)
            c.set(x, 25 + dy + max(0, off), p.skin)


def sweater_band(c, p, x0, x1, dy=0):
    """The jumper's zigzag band (rows 21-22) and snowflake dots (row 24)."""
    for x in range(x0, x1):
        c.set(x, 21 + dy + (x % 2), p.pattern)
    for x in range(x0 + 1, x1 - 1, 3):
        c.set(x, 24 + dy, p.pattern)


def sweater_front(c, p, dy=0, arms=True, arm_swing=0):
    c.rect(4, 19 + dy, 8, 7, p.coat)
    c.rect(10, 20 + dy, 2, 6, p.coat_s)
    c.rect(6, 19 + dy, 4, 1, p.coat_s)           # the crew neck
    c.rect(4, 25 + dy, 8, 1, p.pattern)          # the ribbed hem
    for x in range(5, 12, 2):
        c.set(x, 25 + dy, p.coat_s)
    sweater_band(c, p, 4, 12, dy)
    if arms:
        for side, x in ((-1, 3), (1, 12)):
            off = arm_swing * side
            c.rect(x, 20 + dy + max(0, off), 1, 5, p.coat_s if x == 12 else p.coat)
            c.set(x, 24 + dy + max(0, off), p.pattern)      # the cuff
            c.set(x, 25 + dy + max(0, off), p.skin)


def legs_front(c, p, dy=0, step=0):
    """step: 0 both down, -1 left leg lifted, 1 right leg lifted."""
    for i, x in enumerate((5, 8)):
        lift = 1 if (step == -1 and i == 0) or (step == 1 and i == 1) else 0
        c.rect(x, 26 + dy, 3, 3 - lift, p.pants)
        c.set(x + 2 if i == 1 else x, 26 + dy, p.pants_s)
        c.rect(x, 29 + dy - lift, 3, 2, p.boots)
        if p.soles is not None:
            c.rect(x, 30 + dy - lift, 3, 1, p.soles)


def torso_back(c, p, dy=0, arm_swing=0):
    c.rect(4, 19 + dy, 8, 7, p.coat)
    c.rect(4, 20 + dy, 2, 6, p.coat_s)
    c.rect(4, 25 + dy, 8, 1, p.coat_s)
    if p.windbreaker:                            # the collar
        if p.puffer:
            c.rect(4, 19 + dy, 8, 2, p.accent)
            c.rect(4, 22 + dy, 8, 1, p.coat_s)
            c.rect(4, 24 + dy, 8, 1, p.coat_s)
        c.rect(5, 19 + dy, 6, 1, p.collar)
    elif p.vest:                                 # the big game pocket across the back
        c.rect(4, 19 + dy, 1, 1, p.accent)
        c.rect(11, 19 + dy, 1, 1, p.accent)
        c.rect(5, 19 + dy, 6, 1, p.accent_s)     # the shirt collar
        c.rect(5, 22 + dy, 6, 1, p.coat_s)
    elif p.pattern is not None:
        c.rect(6, 19 + dy, 4, 1, p.coat_s)
        sweater_band(c, p, 4, 12, dy)
        c.rect(4, 25 + dy, 8, 1, p.pattern)
        for x in range(4, 12, 2):
            c.set(x, 25 + dy, p.coat_s)
    elif p.open_jacket:                          # the hood hangs down the back
        c.rect(5, 19 + dy, 6, 3, p.coat_s)
        c.rect(6, 22 + dy, 4, 1, p.coat_s)
    elif p.knit:
        knit_scarf_back(c, p, dy)
    else:
        c.rect(4, 19 + dy, 8, 1, p.accent)
    for side, x in ((-1, 3), (1, 12)):
        off = arm_swing * side
        c.rect(x, 20 + dy + max(0, off), 1, 5, p.arm_s if x == 3 else p.arm)
        c.set(x, 25 + dy + max(0, off), p.skin)


def head_back(c, p, dy=0):
    head_front(c, p, dy)


def torso_side(c, p, dy=0, arm=0):
    c.rect(5, 19 + dy, 6, 7, p.coat)
    c.rect(5, 25 + dy, 6, 1, p.coat_s)
    if p.windbreaker:
        if p.puffer:
            c.rect(5, 19 + dy, 6, 2, p.accent)
            c.rect(5, 22 + dy, 6, 1, p.coat_s)
            c.rect(5, 24 + dy, 6, 1, p.coat_s)
        c.rect(8, 19 + dy, 3, 1, p.collar)       # the collar
        if p.patch:
            c.set(9, 21 + dy, GOLD)
    elif p.vest:
        c.rect(10, 19 + dy, 1, 6, p.accent)      # the shirt shows at the open front
        c.set(10, 20 + dy, p.accent_s)
        c.set(10, 22 + dy, p.accent_s)
        c.set(9, 22 + dy, p.coat_s)              # a pocket flap
        c.rect(8, 19 + dy, 2, 1, p.accent_s)     # the shirt collar
    elif p.pattern is not None:
        c.rect(8, 19 + dy, 3, 1, p.coat_s)       # the crew neck
        sweater_band(c, p, 5, 11, dy)
        c.rect(5, 25 + dy, 6, 1, p.pattern)
        for x in range(6, 11, 2):
            c.set(x, 25 + dy, p.coat_s)
    elif p.open_jacket:
        c.rect(10, 20 + dy, 1, 5, p.accent)      # the t-shirt shows at the open front
        c.rect(4, 19 + dy, 3, 3, p.coat_s)       # the hood behind the neck
    elif p.knit:
        knit_scarf_side(c, p, dy)
    else:
        c.rect(5, 19 + dy, 6, 2, p.accent)
        c.rect(5, 20 + dy, 6, 1, p.accent_s)
        c.rect(4, 21 + dy, 2, 2, p.accent)  # scarf tail behind
    # arm: 0 down, 1 forward, -1 back
    if arm == 0:
        c.rect(7, 21 + dy, 2, 4, p.arm_s)
        c.rect(7, 25 + dy, 2, 1, p.skin)
    elif arm == 1:
        c.rect(8, 21 + dy, 2, 3, p.arm_s)
        c.rect(10, 23 + dy, 1, 1, p.arm_s)
        c.rect(11, 23 + dy, 1, 1, p.skin)
    else:
        c.rect(6, 21 + dy, 2, 3, p.arm_s)
        c.rect(4, 23 + dy, 2, 1, p.arm_s)
        c.rect(3, 23 + dy, 1, 1, p.skin)


def legs_side(c, p, dy=0, step=0):
    _legs_side(c, p, dy, step)
    if p.soles is not None:                      # running shoes: the bottom row of each shoe is the white sole
        for y in range(27, 32):
            for x in range(16):
                if c.get(x, y) == p.boots and c.get(x, y + 1) != p.boots:
                    c.set(x, y, p.soles)


def _legs_side(c, p, dy=0, step=0):
    if step == 0:
        c.rect(6, 26 + dy, 4, 3, p.pants)
        c.rect(6, 26 + dy, 1, 3, p.pants_s)
        c.rect(6, 29 + dy, 5, 2, p.boots)
    elif step == 1:
        c.rect(8, 26 + dy, 3, 3, p.pants)
        c.rect(9, 29 + dy, 4, 2, p.boots)
        c.rect(5, 26 + dy, 2, 3, p.pants_s)
        c.rect(3, 28 + dy, 3, 2, p.boots)
    else:
        c.rect(5, 26 + dy, 3, 3, p.pants_s)
        c.rect(4, 29 + dy, 4, 2, p.boots)
        c.rect(8, 26 + dy, 2, 2, p.pants)
        c.rect(9, 28 + dy, 3, 2, p.boots)


def outline(c):
    marks = []
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                v = c.get(x + dx, y + dy)
                if v is not None and v != OUTLINE:
                    marks.append((x, y))
                    break
    for x, y in marks:
        c.set(x, y, OUTLINE)


def legends(p):
    hair = {"h": p.hair, "H": p.hair_s, "L": p.hair_l, "a": p.accent, "A": p.accent_s, "w": WHITE, "o": OUTLINE}
    hat = {"a": p.hat, "A": p.hat_s, "w": WHITE, "o": OUTLINE}
    return hair, hat


def glasses_front(c, dy=0):
    for x0 in (4, 9):
        c.rect(x0, 13 + dy, 3, 1, OUTLINE)
        c.set(x0, 14 + dy, OUTLINE)
        c.set(x0 + 2, 14 + dy, OUTLINE)
        c.set(x0 + 1, 14 + dy, WHITE)
        c.rect(x0, 15 + dy, 3, 1, OUTLINE)
        c.set(x0 + 1, 15 + dy, OUTLINE)
    c.rect(7, 14 + dy, 2, 1, OUTLINE)


def glasses_side(c, dy=0):
    c.rect(9, 13 + dy, 3, 1, OUTLINE)
    c.set(9, 14 + dy, OUTLINE)
    c.set(11, 14 + dy, OUTLINE)
    c.rect(9, 15 + dy, 3, 1, OUTLINE)
    c.rect(5, 14 + dy, 4, 1, OUTLINE)


BROW = rgb("#843828")
GOLD = rgb("#e0b440")      # the patch
RIM = rgb("#c8a868")       # thin gold metal


def browline_front(c, dy=0):
    for x0 in (4, 9):
        c.rect(x0, 13 + dy, 3, 1, BROW)
        c.set(x0, 14 + dy, RIM)
        c.set(x0 + 2, 14 + dy, RIM)
        c.set(x0 + 1, 14 + dy, OUTLINE)            # the eye
        c.set(x0 + 1, 15 + dy, OUTLINE)
    c.rect(7, 14 + dy, 2, 1, RIM)                  # the bridge


def browline_side(c, dy=0):
    c.rect(7, 13 + dy, 4, 1, RIM)                  # the arm back to the ear
    c.rect(11, 13 + dy, 2, 1, BROW)                # the lens edge-on: brown on top, gold below
    c.set(12, 14 + dy, RIM)


def thin_glasses_side(c, dy=0):
    # The lens seen edge-on, a pixel in front of the eye (so the eye still shows), and the arm back to the ear.
    c.rect(12, 13 + dy, 1, 3, OUTLINE)
    c.rect(6, 13 + dy, 6, 1, OUTLINE)


def frames_front(c, col, dy=0):
    """Thin metal frames: a small round lens round each eye (skin and the eye show inside), the two lenses
    meeting at the bridge."""
    for x0 in (3, 8):
        c.rect(x0 + 1, 13 + dy, 3, 1, col)         # the top rim
        c.rect(x0 + 1, 16 + dy, 3, 1, col)         # the bottom rim
        c.rect(x0, 14 + dy, 1, 2, col)             # the outer and inner edges
        c.rect(x0 + 4, 14 + dy, 1, 2, col)


def frames_side(c, col, dy=0, skin=None):
    """The same round lens round the eye seen from the side, and the arm back to the ear (only over skin)."""
    c.rect(10, 13 + dy, 2, 1, col)
    c.rect(10, 16 + dy, 2, 1, col)
    c.rect(9, 14 + dy, 1, 2, col)
    c.rect(12, 14 + dy, 1, 2, col)
    for x in range(8, 4, -1):
        if c.get(x, 14 + dy) != skin:
            break
        c.set(x, 14 + dy, col)


def wide_frames_front(c, col, dy=0):
    """Cherry's glasses (decision 0044): big, thin light grey metal frames, a soft square round each eye, the outer
    corners rounded and the tops running straight in to the bridge. The eye and skin show inside."""
    for x0, top in ((3, 4), (8, 8)):
        c.rect(top, 13 + dy, 4, 1, col)            # the top rim (out to the outer corner)
        c.rect(x0, 14 + dy, 1, 2, col)             # the outer and inner edges, meeting at the bridge
        c.rect(x0 + 4, 14 + dy, 1, 2, col)
        c.rect(x0 + 1, 16 + dy, 3, 1, col)         # the bottom rim (the corners rounded off)


def wide_frames_side(c, col, dy=0, skin=None):
    """... from the side: the same lens round the eye, and the arm back to the ear (only over skin)."""
    c.rect(9, 13 + dy, 4, 1, col)
    c.rect(9, 14 + dy, 1, 2, col)
    c.rect(12, 14 + dy, 1, 2, col)
    c.rect(10, 16 + dy, 2, 1, col)
    for x in range(8, 4, -1):
        if c.get(x, 13 + dy) != skin:
            break
        c.set(x, 13 + dy, col)


def grin_front(c, dy=0):
    """Cherry's big smile (decision 0044): an open grin, white teeth with the corners turned up."""
    c.set(6, 17 + dy, OUTLINE)
    c.rect(7, 17 + dy, 2, 1, WHITE)
    c.set(9, 17 + dy, OUTLINE)
    c.rect(7, 18 + dy, 2, 1, OUTLINE)


def tuck_hair(c, before, hat, dy):
    """Hair under a Santa hat (v0.6.1, decision 0058): Adam's playtest found hair poking out above the hat and out
    past its sides. Hair may only show BELOW the brim (fringe, the sides at the ears, long hair down the back), and
    no wider than the brim's bottom row. Anything the hair mask painted outside that goes back to what was there
    before the hair (skin, which the hat then covers, or nothing). `before` is the canvas just before the hair."""
    y0, rows = hat
    brim_y = y0 + len(rows) - 1 + dy
    bottom = rows[-1]
    left, right = bottom.index("w"), bottom.rindex("w")
    covered = {(x, y0 + i + dy) for i, row in enumerate(rows) for x, ch in enumerate(row) if ch != "."}
    for (x, y), old in before.items():
        if c.get(x, y) == old:
            continue
        if (y <= brim_y and (x, y) not in covered) or (y > brim_y and not left <= x <= right):
            c.set(x, y, old)


def draw_head(c, p, view, style, extras, dy=0, mouth=False):
    hair_leg, hat_leg = legends(p)
    hats = [e for e in extras if e in HATS]
    if view == "down":
        head_front(c, p, dy)
        face_front(c, p, dy, mouth)
        if "grin" in extras:
            grin_front(c, dy)
    elif view == "up":
        head_back(c, p, dy)
    else:
        head_side(c, p, dy)
    mask = HAIR_MASKS[style][view]
    if hats and hats[0] in ("beanie", "santa", "cap") and style == "spiky":
        mask = HAIR_MASKS["short"][view]
    before = {(x, y): c.get(x, y) for y in range(c.h) for x in range(c.w)} if "santa" in hats else None
    apply_mask(c, mask, hair_leg, dy=dy)
    if before is not None:
        tuck_hair(c, before, HATS["santa"][view], dy)
    if p.frames is not None:
        wide = "wide_frames" in extras             # (Cherry)
        if view == "down":
            (wide_frames_front if wide else frames_front)(c, p.frames, dy)
        elif view == "side":
            (wide_frames_side if wide else frames_side)(c, p.frames, dy, p.skin)
    elif "browline" in extras:
        if view == "down":
            browline_front(c, dy)
        elif view == "side":
            browline_side(c, dy)
    elif "glasses" in extras or "thin_glasses" in extras:
        if view == "down":
            glasses_front(c, dy)
        elif view == "side":
            (thin_glasses_side if "thin_glasses" in extras else glasses_side)(c, dy)
    for h in hats:
        apply_mask(c, HATS[h][view], hat_leg, dy=dy)


def frame(p, style, extras, kind):
    c = _frame(p, style, extras, kind)
    if p.tall_boots and kind not in ("sit", "side_sit"):
        # Riding boots: the bottom two rows of trouser leg above the shoes turn into boot.
        for y in (27, 28):
            for x in range(16):
                if c.get(x, y) in (p.pants, p.pants_s) and c.get(x, y + 1) in (p.boots, p.pants, p.pants_s):
                    c.set(x, y, p.boots)
    outline(c)
    return c


def _frame(p, style, extras, kind):
    c = Canvas(16, 32)
    k = p.kid                                     # a child stands a pixel shorter
    if kind in ("down", "down_a", "down_b"):
        step = {"down": 0, "down_a": -1, "down_b": 1}[kind]
        bob = 0 if step == 0 else 1
        legs_front(c, p, 0, step)
        torso_front(c, p, bob + k, arm_swing=step)
        draw_head(c, p, "down", style, extras, bob + k)
    elif kind in ("up", "up_a", "up_b"):
        step = {"up": 0, "up_a": -1, "up_b": 1}[kind]
        bob = 0 if step == 0 else 1
        legs_front(c, p, 0, step)
        torso_back(c, p, bob + k, arm_swing=step)
        draw_head(c, p, "up", style, extras, bob + k)
    elif kind in ("side", "side_a", "side_b"):
        step = {"side": 0, "side_a": 1, "side_b": -1}[kind]
        bob = 0 if step == 0 else 1
        legs_side(c, p, 0, step)
        torso_side(c, p, bob + k, arm=-step)
        draw_head(c, p, "side", style, extras, bob + k)
    elif kind == "sit":
        # Sitting on a sled, facing the viewer: legs stick out towards us.
        dy = 3
        c.rect(4, 26 + dy - 1, 8, 2, p.pants)
        c.rect(4, 27 + dy - 1, 8, 1, p.pants_s)
        c.rect(3, 28 + dy - 1, 3, 2, p.boots)
        c.rect(10, 28 + dy - 1, 3, 2, p.boots)
        torso_front(c, p, dy + k, arms=False)
        c.rect(2, 22 + dy, 2, 3, p.arm)
        c.rect(12, 22 + dy, 2, 3, p.arm_s)
        c.set(2, 25 + dy, p.skin)
        c.set(13, 25 + dy, p.skin)
        draw_head(c, p, "down", style, extras, dy + k)
    elif kind == "side_sit":
        dy = 2
        torso_side(c, p, dy + k, arm=1)
        c.rect(6, 25 + dy, 6, 2, p.pants)
        c.rect(6, 26 + dy, 6, 1, p.pants_s)
        c.rect(10, 27 + dy, 2, 1, p.pants)
        c.rect(10, 28 + dy, 3, 2, p.boots)
        draw_head(c, p, "side", style, extras, dy + k)
    elif kind.startswith("groom"):
        # Ella brushing the pony (decision 0051): standing, facing right, her arm straight out at shoulder height (the
        # brush, a sprite, sits in her hand). groom0: hand up, groom1: a pixel lower and further (the stroke).
        f = int(kind[5:])
        legs_side(c, p, 0, 0)
        torso_side(c, p, k, arm=0)
        for y in range(21 + k, 26 + k):           # (wipe the hanging arm)
            for x in (7, 8):
                if c.get(x, y) in (p.arm_s, p.skin):
                    c.set(x, y, p.coat)
        hy = 21 + k + f
        c.rect(9, hy, 4 + f, 2, p.arm_s)          # the arm, out in front
        c.rect(13 + f, hy, 2, 2, p.skin)          # the hand
        draw_head(c, p, "side", style, extras, k)
    elif kind.startswith("pat"):
        # Patting Begonia's butt (decision 0087): standing still, facing right, only the arm moves. pat0: the hand up,
        # pat1: down on her.
        f = int(kind[3:])
        legs_side(c, p, 0, 0)
        torso_side(c, p, k, arm=0)
        for y in range(21 + k, 26 + k):           # (wipe the hanging arm)
            for x in (7, 8):
                if c.get(x, y) in (p.arm_s, p.skin):
                    c.set(x, y, p.coat)
        c.rect(8, 21 + k, 3, 2, p.arm_s)
        c.rect(10, 21 + f, 4, 2, p.arm_s)
        c.rect(14, 20 + 3 * f, 2, 2, p.skin)
        draw_head(c, p, "side", style, extras, k)
    elif kind.startswith("build"):
        # Aiden building his snowman (decision 0051): kneeling in the snow, facing right, both arms reaching out to pat
        # it. build0: hands up on the snowman's body, build1: hands lower (a pat). The legs fold under him.
        f = int(kind[5:])
        dy = 5
        c.rect(3, 27, 7, 2, p.pants)              # the shins on the ground, behind him
        c.rect(3, 28, 7, 1, p.pants_s)
        c.rect(2, 27, 2, 2, p.boots)              # (the boot soles, toes down)
        c.rect(7, 25 + 0, 4, 2, p.pants)          # the knee in front
        torso_side(c, p, dy - 2 + k, arm=0)
        for y in range(21 + dy - 2 + k, 25 + dy - 2 + k):   # (wipe the hanging arm: both arms reach forward)
            for x in (7, 8):
                if c.get(x, y) in (p.arm_s, p.skin):
                    c.set(x, y, p.coat)
        hy = 21 + dy - 2 + k + (0 if f == 0 else 2)
        c.rect(9, hy, 4, 2, p.arm_s)              # the arm, straight out
        c.rect(13, hy, 2, 2, p.skin)              # the mitten-less hands on the snow
        draw_head(c, p, "side", style, extras, dy - 2 + k)
    elif kind.startswith("run_"):
        # Jogging: like walking, but a longer stride, the arms pumping and the body bouncing up a pixel.
        view, stride = kind[4:].rsplit("_", 1)
        step = -1 if stride == "a" else 1
        if view == "side":
            legs_side(c, p, 0, step)
            if step == 1:                        # (the stride reaches a pixel further each way)
                c.rect(2, 28, 1, 2, p.boots)
                c.set(2, 29, p.soles or p.boots)
            torso_side(c, p, k - 1, arm=-step)
            draw_head(c, p, "side", style, extras, k - 1)
        else:
            legs_front(c, p, 0, step)
            for i, x in enumerate((5, 8)):       # the lifted foot comes up higher
                if (step == -1 and i == 0) or (step == 1 and i == 1):
                    for y in range(26, 31):
                        for xx in range(x, x + 3):
                            c.set(xx, y, None)
                    c.rect(x, 26, 3, 1, p.pants)
                    c.rect(x, 27, 3, 2, p.boots)
                    if p.soles is not None:
                        c.rect(x, 28, 3, 1, p.soles)
            (torso_front if view == "down" else torso_back)(c, p, k - 1, arm_swing=step * 2)
            draw_head(c, p, view, style, extras, k - 1)
    elif kind.startswith("knit"):
        knitting(c, p, style, extras, int(kind[4:]))
    elif kind.startswith("photo_"):
        photographer(c, p, style, extras, kind[6:])
    elif kind.startswith("game_"):
        gamer(c, p, style, extras, kind[5:])
    elif kind.startswith("cat_"):
        cat_crouch(c, p, style, extras, kind[4:])
    elif kind == "cheer":
        legs_front(c, p, 0, 0)
        torso_front(c, p, k, arms=False)
        c.rect(2, 13 + k, 1, 7, p.arm)
        c.rect(13, 13 + k, 1, 7, p.arm_s)
        c.rect(2, 11 + k, 1, 2, p.skin)
        c.rect(13, 11 + k, 1, 2, p.skin)
        draw_head(c, p, "down", style, extras, k, mouth=True)
    return c


YARN = rgb("#d83838")      # Cherry's knitting: her Santa hat's red (decision 0058: she knits the Santa hats). It was a
#                            bright sky blue (decision 0045) so it stood out from her red scarf; the scarf is green now,
#                            so red stands out from it, her black coat and grey trousers, and costs no extra colour.


def knitting(c, p, style, extras, f):
    """Cherry knitting on the map (living town, decision 0039; made clearer in decision 0045, Adam: "hard to
    understand"), facing the viewer. Her hands are up in front of her chest, a little apart, each holding a long white
    needle; the two cross in an X over the top of the work, the tips up past each other. Under them hangs the piece she's knitting,
    in red yarn (a Santa hat, like the one she wears; decision 0058), with rows of stitches. A strand of
    the red yarn runs from it down to a big ball of it on the snow by her right foot. Frames 0-3: one needle dips
    and the other rises (a stitch goes from one to the other), the stitches move along, the strand twitches and the
    ball turns."""
    legs_front(c, p, 0, 0)
    torso_front(c, p, 0, arms=False)
    draw_head(c, p, "down", style, extras, 0)
    lift = [(1, 0), (0, 0), (0, 1), (0, 0)][f]  # (which hand is up a pixel)
    ly, ry = 23 - lift[0], 23 - lift[1]          # the hands' rows
    c.rect(3, 19, 1, 5, p.arm)                   # the arms bent in to the front
    c.rect(12, 19, 1, 5, p.arm_s)
    c.rect(4, ly, 1, 2, p.arm)                   # (the forearms)
    c.rect(11, ry, 1, 2, p.arm_s)
    c.rect(5, 20, 6, 4, p.coat)                  # (her scarf's ends go behind her arms: the needles show on the coat)
    # the knitting between the hands: 6 px wide, hanging 4 rows from the needles, with a row of stitches moving along
    c.rect(5, 24, 6, 4, YARN)
    for x in range(5, 11):
        if (x + f) % 2:
            c.set(x, 26, p.coat)
    c.set(5 + (f * 2) % 6, 24, WHITE)            # the stitch being made, moving along
    # the needles: from each hand up and in, crossing over the top of the knitting in an X, the tips past each other
    for (hx, hy, tx, ty) in ((5, ly, 9, ly - 4), (10, ry, 6, ry - 4)):
        for i in range(5):
            c.set(round(hx + (tx - hx) * i / 4), round(hy + (ty - hy) * i / 4), WHITE)
    c.set(5, ly, p.skin)                         # the hands, over the needles' ends
    c.set(10, ry, p.skin)
    # the strand of yarn, from the knitting down to the ball
    for (x, y) in ((10, 27), (11, 28 - f % 2), (12, 28)):
        c.set(x, y, YARN)
    # the ball of yarn on the snow by her right foot (5 x 4), turning
    c.ascii(11, 27, ["..YYY", ".YYYY", "YYYYY", ".YYY."], {"Y": YARN})
    for (x, y) in ((12, 28), (13, 29), (14, 30))[f % 3:f % 3 + 1] + ((13 + f % 2, 28),):
        c.set(x, y, p.coat)                      # (wound strands, moving as it turns)
    c.set(12 + (f // 2), 28 + f % 2, WHITE)      # (a shine)


# ----- Adam, Charly and Lillian's idles on the map (decision 0074). Only colours each of them already has.
FLASH = ["...w...", "...w...", "..www..", "wwwwwww", "..www..", "...w...", "...w..."]


def camera_front(c, p, x, y, flash=False):
    """Adam's camera from the front, 8x6 with its top left at (x, y): black with a silver top and a big lens. `flash`:
    the flash goes off, a white star over the camera's corner."""
    leg = {"K": OUTLINE, "S": p.boots, "g": p.hair_l, "G": p.hair_s, "W": WHITE if flash else p.boots}
    c.ascii(x, y, ["..KKKK..", "SSSSSSSS", "KKKggKKK", "KKgGWgKK", "KKgGGgKK", "KKKggKKK"], leg)


def photographer(c, p, style, extras, what):
    """Adam taking photos (decision 0074): a black camera with a silver top and a big lens, in both hands. hold: at his
    chest. aim / flash: up at his eye, facing you. side / side_flash: the same, facing right. check: looking down at the
    photo on its little screen."""
    if what.startswith("side"):
        legs_side(c, p, 0, 0)
        torso_side(c, p, 0, arm=0)
        c.rect(7, 21, 2, 5, p.coat)
        c.rect(7, 25, 2, 1, p.coat_s)
        draw_head(c, p, "side", style, extras, 0)
        c.rect(8, 20, 3, 2, p.arm_s)              # the arm, up to the camera
        c.rect(10, 18, 2, 3, p.arm_s)
        c.rect(11, 17, 2, 1, p.skin)
        c.rect(10, 13, 4, 4, OUTLINE)             # the camera at his eye ...
        c.rect(10, 13, 4, 1, p.boots)             # ... its silver top ...
        c.rect(14, 14, 2, 3, p.hair_l)            # ... and the lens, pointing right
        c.set(15, 15, p.boots)
        c.set(12, 12, OUTLINE)
        if what == "side_flash":
            c.ascii(9, 5, FLASH, {"w": WHITE})
        return
    legs_front(c, p, 0, 0)
    torso_front(c, p, 0, arms=False)
    if what in ("aim", "flash"):
        draw_head(c, p, "down", style, extras, 0)
        for x, col in ((2, p.arm), (12, p.arm_s)):
            c.rect(x, 17, 2, 5, col)              # the arms, up to the camera
        camera_front(c, p, 4, 12, what == "flash")
        for x in (3, 12):
            c.rect(x, 15, 1, 2, p.skin)
        if what == "flash":
            c.ascii(9, 5, FLASH, {"w": WHITE})
        return
    down = 1 if what == "check" else 0
    draw_head(c, p, "down", style, extras, down)
    if down:                                      # looking down: the eyes nearly shut, a pixel lower
        for x in (5, 10):
            c.set(x, 15, p.skin)
            c.hline(x - 1, x, 16, OUTLINE) if x == 10 else c.hline(x, x + 1, 16, OUTLINE)
    c.rect(3, 20, 1, 4, p.arm)
    c.rect(12, 20, 1, 4, p.arm_s)
    camera_front(c, p, 4, 20)
    if down:                                      # (tipped back: its little screen, lit up)
        c.ascii(4, 20, ["SSSSSSSS", "KKKKKKKK", "KbbbbbKg", "KbgbbgKK", "KgggggKg", "KKKKKKKK"],
                {"S": p.boots, "K": OUTLINE, "b": WHITE, "g": GOLD})
    for x in (3, 12):
        c.rect(x, 23, 1, 2, p.skin)


def gamer(c, p, style, extras, what):
    """Charly playing on a small handheld (decision 0074; our own plain one, a light body), held in front of his
    chest and tilted to HIM (decision 0080): from our side the controls are on top, by his body and under his thumbs, and
    the screen is below them, upside down. a / b: his thumbs take turns and the picture moves. win: a fist in the air. wince:
    head down, eyes shut."""
    win, wince = what == "win", what == "wince"
    legs_front(c, p, 0, 0)
    torso_front(c, p, 0, arms=False)
    dy = 0 if win else 1
    draw_head(c, p, "down", style, extras, dy, mouth=win or wince)
    if wince:                                     # eyes squeezed shut
        for x in (5, 10):
            c.set(x, 14 + dy, p.skin)
    c.rect(3, 20, 1, 4, p.arm)
    if win:
        c.rect(13, 13, 1, 7, p.arm_s)             # the fist pump
        c.rect(12, 18, 1, 3, p.arm_s)
        c.rect(13, 10, 2, 3, p.skin)
    else:
        c.rect(12, 20, 1, 4, p.arm_s)
    y = 21
    c.ascii(4, y, [".GpGGKG.",                    # the end at his chest: pink buttons and a dark pad by his thumbs ...
                   ".GGpKKK.",
                   "KGGGGKGK",
                   "KG    GK",                    # ... and the lit screen at our end, a bit wider: it's nearer to us
                   "KG    GK",
                   "KG    GK",
                   "KGGGGGGK",
                   ".KKKKKK."], {"K": OUTLINE, "G": p.boots, "p": BLUSH})
    # (the picture, upside down from here: somebody jumping along the ground; a party when he wins; dark when he loses)
    c.ascii(6, y + 3, {"a": ["wwKK", "wwpw", "wwww"], "b": ["KKww", "wwww", "wpww"], "win": ["pwpw", "wpwp", "pwpw"],
                       "wince": ["KKKK", "KppK", "KKKK"]}[what], {"w": WHITE, "p": BLUSH, "K": p.coat})
    # his hands round the end with the controls, a thumb on the pad (a: his left, our right) or on the buttons (b)
    c.rect(3, y, 2, 3, p.skin)
    if what == "b":
        c.rect(5, y + 1, 2, 1, p.skin)
    if not win:
        c.rect(11, y, 2, 3, p.skin)
        if what == "a":
            c.rect(10, y + 1, 1, 1, p.skin)


TREAT = rgb("#d83838")     # (the Santa hat's red, which Lillian's palette has anyway)


def cat_crouch(c, p, style, extras, what):
    """Lillian crouching, facing right, with a cat in front of her (decision 0074). pet0 / pet1: her hand on its head,
    then a stroke back. treat: her hand held out flat with a treat on it."""
    dy = 4
    c.rect(4, 27, 7, 2, p.pants)                  # folded legs
    c.rect(4, 28, 6, 1, p.pants_s)
    c.rect(4, 29, 3, 2, p.boots)
    c.rect(8, 29, 4, 2, p.boots)
    torso_side(c, p, dy, arm=0)
    c.rect(7, 21 + dy, 2, 5, p.coat)
    draw_head(c, p, "side", style, extras, dy)
    hy = {"pet0": 22, "pet1": 24, "treat": 25}[what]
    c.rect(8, 23, 2, 3, p.arm_s)                  # the arm, out over the cat (or low, for the treat)
    c.rect(9, hy + (what == "pet0"), 4, 2, p.arm_s)
    c.rect(13, hy, 3 if what != "treat" else 1, 2, p.skin)
    if what == "treat":
        c.rect(14, hy - 1, 2, 2, TREAT)


KINDS = ["down", "down_a", "down_b", "up", "up_a", "up_b", "side", "side_a", "side_b", "sit", "side_sit", "cheer"]
KNIT_KINDS = ["knit0", "knit1", "knit2", "knit3"]                                    # Cherry: frames 12-15
RUN_KINDS = ["run_down_a", "run_down_b", "run_up_a", "run_up_b", "run_side_a", "run_side_b"]  # Cheng: 12-17
BUILD_KINDS = ["build0", "build1"]                                                   # Aiden: 12-13 (decision 0051)
GROOM_KINDS = ["groom0", "groom1"]                                                   # Ella: 12-13 (decision 0051)

PHOTO_KINDS = ["photo_hold", "photo_aim", "photo_flash", "photo_side", "photo_side_flash", "photo_check"]  # Adam: 12-17
GAME_KINDS = ["game_a", "game_b", "game_win", "game_wince"]                          # Charly: 12-15 (decision 0074)
CAT_KINDS = ["cat_pet0", "cat_pet1", "cat_treat"]                                    # Lillian: 12-14 (decision 0074)

PAT_KINDS = ["pat0", "pat1"]                                                         # everyone: the last 2 (decision 0087)


def kinds(extras):
    return KINDS + (KNIT_KINDS if "knit_scarf" in extras else []) + \
        (RUN_KINDS if any(e.startswith("runners:") for e in extras) else []) + \
        (BUILD_KINDS if "snow_builder" in extras else []) + \
        (GROOM_KINDS if "groomer" in extras else []) + \
        (PHOTO_KINDS if "photographer" in extras else []) + \
        (GAME_KINDS if "gamer" in extras else []) + \
        (CAT_KINDS if "cat_lady" in extras else []) + PAT_KINDS


def sheet(entry):
    name, skin, hair, style, coat, pants, accent, extras = entry
    p = Pal(skin, hair, coat, pants, accent, extras)
    ks = kinds(extras)
    s = Canvas(16, 32 * len(ks))
    for i, k in enumerate(ks):
        s.blit(frame(p, style, extras, k), 0, 32 * i)
    return s


PLAYER_HAT = "#d83838"     # the Santa hat Cherry knits for the player: the same red as hers (decision 0058)


def hat_entry(entry):
    """The player's version of a CHARACTERS line, wearing Cherry's Santa hat; None for whoever wears one anyway."""
    name, skin, hair, style, coat, pants, accent, extras = entry
    if "santa" in extras:
        return None
    return (name, skin, hair, style, coat, pants, accent,
            [e for e in extras if e not in HATS and not e.startswith("hat:")] + ["santa", "hat:" + PLAYER_HAT])


def hat_palettes(plain, hat):
    """Palettes for the plain sheet and its hat copy (lists of colours, index 1 up). A hat colour that is nearly one
    the person already has becomes that one. Then: both together fit in 15 -> the SAME palette for both (Butano
    shares it). Otherwise the hat copy takes the plain palette and puts its own new colours where the plain one has
    colours the hat copy doesn't use (hidden under the hat), at the same index."""
    base = plain.colors()
    new = [c for c in hat.colors() if c not in base]
    for c in new:
        near = min(base, key=lambda b: max(abs(p - q) for p, q in zip(b, c)))
        if max(abs(p - q) for p, q in zip(near, c)) <= 16:
            hat.px = [near if v == c else v for v in hat.px]
    new = [c for c in hat.colors() if c not in base]
    if len(base) + len(new) <= 15:
        return base + new, base + new
    used = set(hat.colors())
    room = 15 - len(base)                   # the plain palette's empty slots take the first new colours (in both)
    base = base + new[:room]
    hat_pal = list(base)
    free = [i for i, c in enumerate(base) if c not in used]
    if len(free) < len(new) - room:
        sys.exit(f"hat copy: {len(new) - room} new colours but only {len(free)} hidden ones to replace")
    for i, c in zip(free, new[room:]):
        hat_pal[i] = c
    return base, hat_pal


def main():
    os.makedirs(OUT, exist_ok=True)
    most = max(len(kinds(e[7])) for e in CHARACTERS)
    preview = Canvas(17 * most, 33 * len(CHARACTERS))
    for ci, entry in enumerate(CHARACTERS):
        s = sheet(entry)
        p = Pal(*entry[1:3], *entry[4:])
        if OUTLINE in (p.coat, p.coat_s, p.arm, p.arm_s):
            sys.exit(f"{entry[0]}: a coat colour is the outline's (that arm gets no outline and looks thin): set coat_s")
        n = len(s.colors())
        if n > 15:
            sys.exit(f"{entry[0]}: {n} colours, max 15")
        fname = f"chr_{entry[0].lower()}"
        json = '{\n    "type": "sprite",\n    "height": 32\n}'
        he = hat_entry(entry)
        if he is None:
            s.save_bmp(os.path.join(OUT, fname + ".bmp"), bpp=4)
        else:
            h = sheet(he)
            plain_pal, hat_pal = hat_palettes(s, h)
            s.save_bmp(os.path.join(OUT, fname + ".bmp"), bpp=4, palette=plain_pal)
            h.save_bmp(os.path.join(OUT, fname + "_hat.bmp"), bpp=4, palette=hat_pal)
            write_json(os.path.join(OUT, fname + "_hat.json"), json)
        write_json(os.path.join(OUT, fname + ".json"), json)
        for i in range(len(kinds(entry[7]))):
            preview.blit(s.crop(0, 32 * i, 16, 32) if hasattr(s, "crop") else _crop(s, i), i * 17, ci * 33)
    if len(sys.argv) > 1:
        save_png(sys.argv[1], preview, scale=4)
    print(f"Wrote {len(CHARACTERS)} character sheets (and the player's Santa hat copies) to {os.path.normpath(OUT)}")


def _crop(s, i):
    c = Canvas(16, 32)
    for y in range(32):
        for x in range(16):
            c.set(x, y, s.get(x, 32 * i + y))
    return c


if __name__ == "__main__":
    main()
