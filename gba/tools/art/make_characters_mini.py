"""Generates the 16x16 "mini" versions of the 10 family characters, plus the player marker
(an arrow over the head and a ring under the feet), in gba/graphics/characters/.

The minis are for games that show the whole family on one screen at once (Snowball Fight's arena).
They're drawn from the same table as the 16x32 sprites (CHARACTERS in make_characters.py: skin,
hair colour and style, coat, pants, scarf, hats, glasses), so a change to someone's look there
carries over to their mini when you re-run this script.

Each mini sheet is 16 px wide and 26 frames of 16x16 stacked vertically (16x416), 16 colours.
Frame order (keep it if you redraw a sheet by hand; the C++ names are in include/sb_characters_mini.h):
   0 down stand    1 down walk A    2 down walk B
   3 up stand      4 up walk A      5 up walk B
   6 side stand    7 side walk A    8 side walk B       (side frames face RIGHT; flip for left)
   9 down wind-up 10 up wind-up    11 side wind-up      (arm back, snowball in the hand)
  12 down throw   13 up throw      14 side throw        (arm forward, the ball has just left)
  15 hit (a snowball splat on the face, eyes squeezed shut)
  16 down (lying on the snow, knocked out; feet at the right)
  17 cheer (arms up: the winner)
  18-21 a roll to the right: curled up, a quarter turn further each frame (flip for left)
  22 curled up, from the front   23 from behind   24 from behind, upside down   25 the seat and boots, going over
     (a roll down the screen is 22 24 25 22, up it 23 25 24 23)

Every mini uses the SAME palette layout, so a game can recolour parts at run time:
   0 transparent  1 outline   2 white      3 blush
   4 skin         5 skin shade
   6 hair         7 hair shade 8 hair light
   9 coat        10 coat shade
  11 pants       12 boots
  13 extra (hat, bow, earmuffs, hair ties, Adam's badge, Charly's t-shirt, Cherry's and Ella's glasses)
  14 scarf       15 scarf shade   <- swap these two for team colours (Snowball Team 3v3)
Adam (windbreaker) and Charly (open jacket) have no scarf: their 14-15 is a collar in their coat
colour, which turns into a team-coloured collar when a game swaps 14-15.

The player marker (one shared palette layout, see MARKER_ROLES):
  chr_mini_arrow.bmp, 16x16 frames: 0 arrow   1 arrow a pixel lower (alternate them for a bob)
  chr_mini_ring.bmp,  32x16 frames: 0 player (yellow)   1 flash (white)   2 red team   3 blue team   4 green team
  The ring is wider than a mini so it shows on both sides of the feet; draw it at the mini's (x, y + 2), behind
  it, and the arrow at (x, y - 14).

Run:
    python3 tools/art/make_characters_mini.py [contact_sheet.png]
The optional PNG shows every frame of every character at 4x, next to the 16x32 sprite.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from canvas import rgb, write_json, save_png, Canvas  # noqa: E402
import make_characters as big  # noqa: E402

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "characters")

# ----------------------------------------------------------------------------- palette roles
ROLES = ["outline", "white", "blush", "skin", "skin_s", "hair", "hair_s", "hair_l", "coat", "coat_s",
         "pants", "boots", "extra", "scarf", "scarf_s"]
CODE = {  # one letter per role, for the ASCII art below
    "o": "outline", "w": "white", "k": "blush", "s": "skin", "S": "skin_s", "h": "hair", "H": "hair_s",
    "L": "hair_l", "c": "coat", "C": "coat_s", "p": "pants", "b": "boots", "x": "extra", "a": "scarf",
    "A": "scarf_s",
}
INDEX = {role: i + 1 for i, role in enumerate(ROLES)}

FRAMES = ["down", "down_a", "down_b", "up", "up_a", "up_b", "side", "side_a", "side_b",
          "down_windup", "up_windup", "side_windup", "down_throw", "up_throw", "side_throw",
          "hit", "knocked", "cheer",
          "roll_0", "roll_1", "roll_2", "roll_3", "tuck_down", "tuck_up", "tuck_over", "tuck_seat"]


def colours(entry):
    name, skin, hair, style, coat, pants, accent, extras = entry
    p = big.Pal(skin, hair, coat, pants, accent, extras)
    pal = {
        "outline": big.OUTLINE, "white": big.WHITE, "blush": big.BLUSH,
        "skin": p.skin, "skin_s": p.skin_s,
        "hair": p.hair, "hair_s": p.hair_s, "hair_l": p.hair_l,
        "coat": p.coat, "coat_s": p.coat_s,
        "pants": p.pants, "boots": p.boots,
        "extra": p.accent, "scarf": p.accent, "scarf_s": p.accent_s,
    }
    opt = {e.split(":")[0]: e.split(":")[1] for e in extras if ":" in e}
    if "windbreaker" in extras:          # a stand-up collar (Adam: in the coat's shade, and his gold badge)
        pal["extra"] = big.GOLD if "patch" in extras else p.accent
        if "collar" in opt:
            pal["scarf"], pal["scarf_s"] = p.collar, big.shade(opt["collar"])
        else:
            pal["scarf"], pal["scarf_s"] = p.coat_s, big.shade(coat, 0.55)
    if "open_jacket" in extras:          # the t-shirt shows; the collar is the jacket's hood (Charly, Billy)
        pal["extra"] = p.accent
        pal["scarf"], pal["scarf_s"] = big.shade(coat, 0.8), big.shade(coat, 0.6)
    if "vest" in extras:                 # Billy: the shirt shows; the collar is the vest's shoulders
        pal["extra"] = p.accent
        pal["scarf"], pal["scarf_s"] = p.coat_s, big.shade(coat, 0.55)
    if p.pattern is not None:            # a Christmas jumper: the neckline is the collar (team colour)
        pal["scarf"], pal["scarf_s"] = p.coat_s, big.shade(coat, 0.55)
    if "santa" in extras:                # Cherry's hat is red (decision 0058; her accent is her green scarf)
        pal["extra"] = p.hat
    if p.frames is not None and frame_role(extras) == "x":   # metal glasses in their own colour (Ella)
        pal["extra"] = p.frames
    if p.frames is not None and "santa" in extras:   # Cherry: the hat takes the extra colour, so her glasses use
        pal["hair_l"] = p.frames                     # the hair light, which only her hair's shine used (that is
                                                     # all under the hat now)
    return pal


# ----------------------------------------------------------------------------- a role canvas
class Mini:
    """16x16 grid of role letters ('.' = transparent)."""

    def __init__(self, w=16, h=16):
        self.w, self.h = w, h
        self.px = [["."] * w for _ in range(h)]

    def get(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.px[y][x]
        return "."

    def set(self, x, y, ch):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = ch

    def paint(self, rows, dx=0, dy=0, y0=0):
        """Paints ASCII rows; '.' leaves what's underneath, '_' clears to transparent."""
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if ch == "_":
                    self.set(x + dx, y0 + y + dy, ".")
                elif ch != ".":
                    self.set(x + dx, y0 + y + dy, ch)

    def outline(self):
        marks = []
        for y in range(self.h):
            for x in range(self.w):
                if self.px[y][x] != ".":
                    continue
                for ddx, ddy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    v = self.get(x + ddx, y + ddy)
                    if v not in (".", "o"):
                        marks.append((x, y))
                        break
        for x, y in marks:
            self.px[y][x] = "o"

    def flip(self):
        m = Mini(self.w, self.h)
        m.px = [list(reversed(r)) for r in self.px]
        return m


# ----------------------------------------------------------------------------- heads
# Face (down view): skin x4..11, rows 3..9. Eyes at x6 and x9, rows 6-7. Hair masks paint over it.
HEAD_DOWN = ["................",
             "................",
             "................",
             ".....ssssss.....",
             "....ssssssss....",
             "....ssssssss....",
             "....ssossoss....",
             "....ssossoss....",
             "....skssssks....",
             ".....SssssS....."]
HEAD_UP = ["................",
           "................",
           "................",
           ".....ssssss.....",
           "....ssssssss....",
           "....ssssssss....",
           "....ssssssss....",
           "....ssssssss....",
           "....ssssssss....",
           ".....SssssS....."]
# Side (facing right): one eye at x10, the nose at x12.
HEAD_SIDE = ["................",
             "................",
             "................",
             ".....ssssss.....",
             "....sssssssss...",
             "....sssssssss...",
             "....ssssssoss...",
             "....ssssssosss..",
             "....sssssssks...",
             ".....Sssssss...."]

# Hair: per style, per view, the rows from y=0 ('.' keeps the face, '_' clears it).
HAIR = {
    "parted": {   # Adam: volume on top, a clear middle part, the fringe swept back to the sides. Starts on
                  # row 1 and stays inside x3..12 so the knocked-out frame keeps a clean edge and sits like the rest
        "down": ["................",
                 ".....hhh.hhh....",
                 "....hLhhHhLhh...",
                 "...hhhhhHhhhh...",
                 "...hhhhH.Hhhh...",
                 "...hhhH...Hhh...",
                 "...hH......Hh...",
                 "...h........h..."],
        "up": ["................",
               ".....hhhhhh.....",
               "....hhLhhhLh....",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...HhhhhhhhhH...",
               "....HHhHHhHH...."],
        "side": ["................",
                 ".....hhhhhh.....",
                 "....hLhhhhLh....",
                 "...hhhhhhhhhhh..",
                 "...hhhhhhhhhHH..",
                 "...hhhhhH.......",
                 "...hhhhH........",
                 "...hhhH.........",
                 "....HH.........."],
    },
    "shaggy": {   # Billy: thick and wavy to the chin, a fringe to the glasses parted a little, the ends flick out
        "down": ["................",
                 ".....hhhhhh.....",
                 "....hhLLhhLh....",
                 "..hhhLhhhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhH..Hhhhh..",
                 "..hhh......hhh..",
                 ".hhhH......Hhhh.",
                 "..hhH......Hhh..",
                 ".hH..........Hh."],
        "up": ["................",
               ".....hhhhhh.....",
               "....hhLLhhLh....",
               "..hhhLhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               ".hhhhhhhhhhhhhh.",
               "..hhhhhhhhhhhh..",
               ".hHhHHhHHhHHhHh."],
        "side": ["................",
                 ".....hhhhhh.....",
                 "....hhLLhhLhh...",
                 "..hhhLhhhhhhhh..",
                 "..hhhhhhhhhhhhh.",
                 "..hhhhhhhhHhhH..",
                 "..hhhhhhH.......",
                 ".hhhhhhH........",
                 "..hhhhH.........",
                 ".hHhH..........."],
    },
    "neat": {     # Bo: short and neat, swept to one side, the ears show
        "down": ["................",
                 "......hhhhh.....",
                 "....hhhhhLLh....",
                 "...hhhhhhhLhh...",
                 "...hhhhhhhhhh...",
                 "...hhhhhhH.hh...",
                 "...hHHH....Hh...",
                 "...H........H..."],
        "up": ["................",
               "......hhhhh.....",
               "....hhhhhLLh....",
               "...hhhhhhhLhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "....HHHHHHHH...."],
        "side": ["................",
                 ".....hhhhh......",
                 "....hhhhhLLh....",
                 "...hhhhhhhhLh...",
                 "...hhhhhhhhhhh..",
                 "...hhhhhhhHH....",
                 "...hhhhH........",
                 "...hhH..........",
                 "...HH..........."],
    },
    "buzz": {     # Aiden: buzzed short
        "down": ["................",
                 "................",
                 ".....hhhhhh.....",
                 "....hhLLhhhh....",
                 "....hLhhhhhh....",
                 "....HhhhhhhH....",
                 "....H......H...."],
        "up": ["................",
               "................",
               ".....hhhhhh.....",
               "....hhLLhhhh....",
               "....hhhhhhhh....",
               "....hhhhhhhh....",
               "....hhhhhhhh....",
               "....HHHHHHHH....",
               ".....HHHHHH....."],
        "side": ["................",
                 "................",
                 ".....hhhhhh.....",
                 "....hhLLhhhh....",
                 "....hLhhhhhhh...",
                 "....hhhhhHHH....",
                 "....HHH.........",
                 "....HH.........."],
    },
    "fringe": {   # Cheng (v0.6.1): Bo's crown, the fringe split softly near the middle, tips to the eyebrows
        "down": ["................",
                 "......hhhhh.....",
                 "....hhhhhLLh....",
                 "...hhhhhhhLhh...",
                 "...hhhhhhhhhh...",
                 "...hhhhH.Hhhh...",
                 "...hHH....HHh...",
                 "...H........H..."],
        "up": ["................",
               "......hhhhh.....",
               "....hhhhhLLh....",
               "...hhhhhhhLhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "....HHhHHhHH...."],
        "side": ["................",
                 ".....hhhhh......",
                 "....hhhhhLLh....",
                 "...hhhhhhhhLh...",
                 "...hhhhhhhhhhh..",
                 "...hhhhhhhhHhH..",
                 "...hhhhhH.......",
                 "...hhhhH........",
                 "...hhhH.........",
                 "....HH.........."],
    },
    "curtain": {  # Cherry (decision 0044): past the shoulders, layered, middle part, wispy see-through curtain bangs
        "down": ["................",
                 ".....hhhhhh.....",
                 "....hhhLLhhh....",
                 "...hhhH..Hhhh...",
                 "...hhH....Hhh...",
                 "...hH......Hh...",
                 "...hh......hh...",
                 "..hhh......hhh..",
                 "..hhh......hhh..",
                 "..hhh......hhh..",
                 "..hhH......Hhh..",
                 "..H.H......H.H.."],
        "up": ["................",
               ".....hhhhhh.....",
               "....hhhhhhhh....",
               "...hhhhLLhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..HhH.hHHh.HhH.."],
        "side": ["................",
                 ".....hhhhhh.....",
                 "....hhhLLhhh....",
                 "...hhhhhhLhhhh..",
                 "...hhhhhhhhhhh..",
                 "...hhhhhhhH.H...",
                 "...hhhhhH.......",
                 "..hhhhhh........",
                 "..hhhhhh........",
                 "..hhhhhH........",
                 "..hhhhhH........",
                 "..hH.hH........."],
    },
    "longpart": {  # Lillian: very long and straight, a middle part, no fringe
        "down": ["................",
                 ".....hhhhhh.....",
                 "....hhhLhhhh....",
                 "...hhhhLhhhhh...",
                 "...hhhh.hhhhh...",
                 "...hhh....hhh...",
                 "...hh......hh...",
                 "..hhh......hhh..",
                 "..hhh......hhh..",
                 "..hhh......hhh..",
                 "..hhh......hhh..",
                 "..hhh......hhh..",
                 "..hH........Hh..",
                 "..H..........H.."],
        "up": ["................",
               ".....hhhhhh.....",
               "....hhhhhhhh....",
               "...hhhhLhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...HhHhHHhHhH..."],
        "side": ["................",
                 ".....hhhhhh.....",
                 "....hhhLLhhh....",
                 "...hhhhhLhhhh...",
                 "...hhhhhhhhhhh..",
                 "...hhhhhhhHH....",
                 "..hhhhhhH.......",
                 "..hhhhhh........",
                 "..hhhhhh........",
                 "..hhhhh.........",
                 "..hhhhh.........",
                 "..hhhhh.........",
                 "..HhhH..........",
                 "...HH..........."],
    },
    "undercut": {  # Charly: short sides, flat on top, narrower
        "down": ["................",
                 "................",
                 "....hhhhhhhh....",
                 "....hLLhhhhh....",
                 "....hhhhhhhh....",
                 "....HhhHhhhH....",
                 "....H......H...."],
        "up": ["................",
               "................",
               "....hhhhhhhh....",
               "....hLLhhhhh....",
               "....hhhhhhhh....",
               "....hhhhhhhh....",
               "....HHHHHHHH....",
               "....HHHHHHHH....",
               "....HHHHHHHH....",
               ".....HHHHHH....."],
        "side": ["................",
                 "................",
                 "....hLLhhhhhh...",
                 "...hhLhhhhhhh...",
                 "...hhhhhhhhhh...",
                 "...hhhhhhHhH....",
                 "...hhhHH........",
                 "...HHH..........",
                 "...HH..........."],
    },
    "short": {
        "down": ["................",
                 ".....hhhhhh.....",
                 "....hhLLhhhh....",
                 "...hhLhhhhhhh...",
                 "...hhhhhhhhhh...",
                 "...hhHhhhHhhh...",
                 "...hH......Hh...",
                 "...h........h..."],
        "up": ["................",
               ".....hhhhhh.....",
               "....hhLLhhhh....",
               "...hhLhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...HhhhhhhhhH...",
               "....HHHHHHHH...."],
        "side": ["................",
                 ".....hhhhhh.....",
                 "....hhLLhhhh....",
                 "...hhLhhhhhhh...",
                 "...hhhhhhhhhhh..",
                 "...hhhhhhhHhH...",
                 "...hhhhhH.......",
                 "...hhhhH........",
                 "...hhhH.........",
                 "....HH.........."],
    },
    "bowl": {      # Bo: a blonde helmet, cut straight across
        "down": ["................",
                 ".....hhhhhh.....",
                 "...hhhLLhhhhh...",
                 "...hhLhhhhhhh...",
                 "...hhhhhhhhhh...",
                 "...HHHHHHHHHH...",
                 "...hh......hh...",
                 "...hH......Hh...",
                 "...HH......HH..."],
        "up": ["................",
               ".....hhhhhh.....",
               "...hhhLLhhhhh...",
               "...hhLhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...hhhhhhhhhh...",
               "...HHHHHHHHHH..."],
        "side": ["................",
                 ".....hhhhhh.....",
                 "...hhhLLhhhhh...",
                 "...hhLhhhhhhhh..",
                 "...hhhhhhhhhhh..",
                 "...hhhhhhHHHHH..",
                 "...hhhhhh.......",
                 "...hhhhhH.......",
                 "...HHHHHH......."],
    },
    "curly": {     # Aiden: big, bumpy curls
        "down": [".....h.hh.h.....",
                 "...hhhhhhhhhh...",
                 "..hhhLhhhLhhhh..",
                 "..hhLhhhLhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhHhhHhhHhhh..",
                 "..hH.H....H.Hh..",
                 "..hh........hh..",
                 "..Hh........hH.."],
        "up": [".....h.hh.h.....",
               "...hhhhhhhhhh...",
               "..hhhLhhhLhhhh..",
               "..hhLhhhLhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..hhhhhhhhhhhh..",
               "..HhhhhhhhhhhH..",
               "...HHhHHhHHhH..."],
        "side": ["....h.hh.h......",
                 "...hhhhhhhhh....",
                 "..hhLhhhLhhhh...",
                 "..hLhhhLhhhhhh..",
                 "..hhhhhhhhhhhh..",
                 "..hhhhhhhhHhH...",
                 "..hhhhhhH.......",
                 "..hhhhhH........",
                 "..HhhhhH........",
                 "...HHhH........."],
    },
}


def _overlay(base, rows, at):
    out = [r for r in base]
    while len(out) < at + len(rows):
        out.append("." * 16)
    for i, r in enumerate(rows):
        merged = list(out[at + i])
        for x, ch in enumerate(r):
            if ch != ".":
                merged[x] = ch
        out[at + i] = "".join(merged)
    return out


HAIR["long"] = {   # Alyssa: down past the shoulders
    "down": _overlay(HAIR["short"]["down"], ["..hh........hh..", "..hh........hh..", "..hh........hh..",
                                             "..hH........Hh..", "..HH........HH..", "...H........H..."], 6),
    "up": _overlay(HAIR["short"]["up"], ["...hhhhhhhhhh...", "....hhhhhhhh....", ".....hhhhhh.....",
                                         ".....hhhhhh.....", ".....HhHHhH....."], 9),
    "side": _overlay(HAIR["short"]["side"], ["...hhhhH........", "..hhhhH.........", "..hhhhH.........",
                                             "..hhhH..........", "..HhH...........", "...H............"], 7),
}
# Alyssa's smooth fringe (as in make_characters.py): no dark strands over her eyes.
HAIR["long"]["down"][5] = "...hhhhhhhhhh..."
HAIR["long"]["side"][5] = "...hhhhhhhhhh..."
HAIR["ponytail"] = {   # Ella: a ponytail swinging out behind
    "down": _overlay(HAIR["short"]["down"], ["............hh..", ".............hh.", ".............hH.",
                                             "............HH..", "............H..."], 5),
    "up": _overlay(HAIR["short"]["up"], [".......xx.......", ".......hh.......", ".......hh.......",
                                         ".......hH.......", ".......HH.......", "........H......."], 5),
    "side": _overlay(HAIR["short"]["side"], ["..x.............", ".hhh............", "hhhH............",
                                             "hhH.............", "hH..............", "H..............."], 3),
}
HAIR["straight"] = {   # Ella: sleek and straight, a middle part, worn down past the shoulders (shorter than Lillian's)
    "down": HAIR["longpart"]["down"][:11] + ["..HHH......HHH.."],
    "up": HAIR["longpart"]["up"][:11] + ["...HHHHHHHHHH..."],
    "side": HAIR["longpart"]["side"][:11] + ["..HHHH.........."],
}
HAIR["pigtails"] = {   # Alyssa: two bunches with ties
    "down": _overlay(HAIR["short"]["down"], ["..x..........x..", ".hhh........hhh.", ".hhhH......Hhhh.",
                                             "..hH........Hh..", "..H..........H.."], 5),
    "up": _overlay(HAIR["short"]["up"], ["..x..........x..", ".hhh........hhh.", ".hhhH......Hhhh.",
                                         "..hH........Hh..", "..H..........H.."], 5),
    "side": _overlay(HAIR["short"]["side"], ["..x.............", ".hhh............", "hhhH............",
                                             ".hH.............", ".H.............."], 5),
}

# Hats and hair accessories: rows from y=0, in the extra colour 'x' (or white 'w').
HATS = {
    "cap": {     # Billy: red baseball cap with a white button on top
        "down": [".......ww.......",
                 ".....xxxxxx.....",
                 "....xxxxxxxx....",
                 "...xxxxxxxxxx...",
                 "..xxxxxxxxxxxx..",
                 "...hHhhhhhhHh..."],
        "up": [".......ww.......",
               ".....xxxxxx.....",
               "....xxxxxxxx....",
               "...xxxxxxxxxx...",
               "...xxxxxxxxxx...",
               "...x.xx.xx.x...."],
        "side": ["......ww........",
                 ".....xxxxxx.....",
                 "....xxxxxxxx....",
                 "...xxxxxxxxxx...",
                 "...xxxxxxxxxxxxx",
                 "...hhhhhhh......"],
    },
    "santa": {   # Cherry (decision 0058; it was Cheng's): a floppy Santa hat, sitting high so the brim (row 4)
                 # stays above her glasses and her hair shows below it
        "down": ["......xxxxxww...",
                 ".....xxxxxxww...",
                 "....xxxxxxxx....",
                 "...xxxxxxxxxx...",
                 "...wwwwwwwwww..."],
        "side": ["ww....xxxx......",
                 "wwxxxxxxxxx.....",
                 "...xxxxxxxxx....",
                 "...xxxxxxxxxx...",
                 "...wwwwwwwwww..."],
    },
    "earmuffs": {   # Ella: a band over the head and two fluffy muffs
        "down": ["................",
                 "................",
                 ".....xxxxxx.....",
                 "....x......x....",
                 "...x........x...",
                 "................",
                 "..xx........xx..",
                 "..xx........xx..",
                 "..wx........xw.."],
        "up": ["................",
               "................",
               ".....xxxxxx.....",
               "....x......x....",
               "...x........x...",
               "................",
               "..xx........xx..",
               "..xx........xx..",
               "..xw........wx.."],
        "side": ["................",
                 "................",
                 "......xxxxx.....",
                 ".....x....x.....",
                 ".....x....x.....",
                 "................",
                 ".....wx.........",
                 "....xxxx........",
                 ".....xx........."],
    },
    "bow": {   # Cherry: a big bow on one side
        "down": ["..........xx.xx.",
                 "..........xxwxx.",
                 "...........x.x..",
                 "................"],
        "up": [".xx.xx..........",
               ".xxwxx..........",
               "..x.x...........",
               "................"],
        "side": ["...xx.xx........",
                 "...xxwxx........",
                 "....x.x.........",
                 "................"],
    },
}
HATS["santa"]["up"] = HATS["santa"]["down"]


def frame_role(extras):
    """Which palette role draws metal frames: the extra colour (13) if nothing else uses it, otherwise the hair
    light (8), which suits grey frames (Billy: his extra colour is the flannel shirt)."""
    busy = {"vest", "windbreaker", "open_jacket"} | set(HATS)
    return "L" if busy & set(extras) else "x"


def tuck_hair(m, before, hat, dy):
    """Hair under a Santa hat (v0.6.1, decision 0058), as make_characters.tuck_hair: hair only shows BELOW the brim
    and no wider than the brim. Whatever the hair painted above the brim (outside the hat) or out past the brim's
    sides goes back to what was there before the hair. `before` is m.px just before the hair."""
    brim_y = len(hat) - 1 + dy
    left, right = hat[-1].index("w"), hat[-1].rindex("w")
    covered = {(x, y + dy) for y, row in enumerate(hat) for x, ch in enumerate(row) if ch != "."}
    for y in range(m.h):
        for x in range(m.w):
            if m.px[y][x] == before[y][x]:
                continue
            if (y <= brim_y and (x, y) not in covered) or (y > brim_y and not left <= x <= right):
                m.px[y][x] = before[y][x]


def draw_head(m, entry, view, dy=0, eyes="open"):
    name, skin, hair, style, coat, pants, accent, extras = entry
    base = {"down": HEAD_DOWN, "up": HEAD_UP, "side": HEAD_SIDE}[view]
    m.paint(base, dy=dy)
    if eyes != "open" and view == "down":
        for y in (6, 7):                       # wipe the open eyes
            m.set(6, y + dy, "s")
            m.set(9, y + dy, "s")
        if eyes == "squeeze":                  # > <
            for x, y in ((5, 5), (6, 6), (5, 7), (10, 5), (9, 6), (10, 7)):
                m.set(x, y + dy, "o")
        elif eyes == "closed":                 # happy arcs ^ ^
            for x, y in ((5, 7), (6, 6), (7, 7), (8, 7), (9, 6), (10, 7)):
                m.set(x, y + dy, "o")
            m.set(7, 8 + dy, "o")              # open mouth
            m.set(8, 8 + dy, "o")
    if "grin" in extras and eyes == "open" and view == "down":   # Cherry's big smile (decision 0044)
        m.set(7, 9 + dy, "w")
        m.set(8, 9 + dy, "w")
        m.set(6, 9 + dy, "o")
        m.set(9, 9 + dy, "o")
    hats = [e for e in extras if e in HATS]
    santa = "santa" in hats or PLAYER_HAT_TAG in extras
    before = [row[:] for row in m.px] if santa else None
    m.paint(HAIR[style][view], dy=dy)
    if santa:
        tuck_hair(m, before, HATS["santa"][view], dy)
    if any(e.startswith("frames:") for e in extras):
        # Thin metal frames: a little round lens round each eye (rim above, below and either side), the lenses
        # meeting at the bridge; the arm runs back to the ear over skin only.
        g = frame_role(extras)
        if "wide_frames" in extras:
            # Cherry's (decision 0044): squarer, the tops running straight in to the bridge, the arm at the top.
            if view == "down":
                for x, y in ((6, 5), (7, 5), (8, 5), (9, 5), (5, 6), (5, 7), (7, 6), (7, 7), (8, 6), (8, 7),
                             (10, 6), (10, 7), (6, 8), (9, 8)):
                    m.set(x, y + dy, g)
            elif view == "side":
                for x, y in ((10, 5), (11, 5), (9, 6), (9, 7), (11, 6), (11, 7), (10, 8)):
                    m.set(x, y + dy, g)
                for x in range(9, 4, -1):
                    if m.get(x, 5 + dy) != "s":
                        break
                    m.set(x, 5 + dy, g)
        elif view == "down":
            for x0 in (5, 8):
                m.set(x0, 6 + dy, g)
                m.set(x0, 7 + dy, g)
                m.set(x0 + 2, 6 + dy, g)
                m.set(x0 + 2, 7 + dy, g)
                m.set(x0 + 1, 5 + dy, g)
                m.set(x0 + 1, 8 + dy, g)
        elif view == "side":
            for x, y in ((9, 6), (9, 7), (11, 6), (11, 7), (10, 5), (10, 8)):
                m.set(x, y + dy, g)
            for x in range(8, 4, -1):
                if m.get(x, 6 + dy) != "s":
                    break
                m.set(x, 6 + dy, g)
    elif "glasses" in extras or "thin_glasses" in extras:
        thin = "thin_glasses" in extras
        if view == "down":
            # The frame runs across at eye level (arms, eyes, bridge), with a white glint on each lens.
            m.paint(["................"] * 6 + ["....owoooowo...."], dy=dy)
            if not thin:   # thicker frames: the lenses' outer edges too
                m.paint(["................"] * 7 + [".....o....o....."], dy=dy)
        elif view == "side":
            m.paint(["................"] * 6 + ["......ooooo.o..."], dy=dy)
            if not thin:
                m.set(11, 5 + dy, "o")
                m.set(11, 7 + dy, "o")
    for h in hats:
        m.paint(HATS[h][view], dy=dy)
    if PLAYER_HAT_TAG in extras:
        # The player's Santa hat (decision 0058): Cherry's hat, in the role hat_role() picks. In the hair light
        # role, what's left of the hair's shine turns plain hair first (that role is red now).
        role = hat_role(entry)
        if role == "L":
            for y in range(m.h):
                for x in range(m.w):
                    if m.get(x, y) == "L":
                        m.set(x, y, "h")
        m.paint([row.replace("x", role) for row in HATS["santa"][view]], dy=dy)


# The player's Santa hat (decision 0058). A mini's hat copy, chr_<name>_hat_mini.bmp, is drawn from the person's line
# plus this tag (not "santa": that would move their glasses and badge colours about, see colours()).
PLAYER_HAT_TAG = "player_hat"


def hat_role(entry):
    """Which palette role paints the player's Santa hat on this person's mini: the extra colour when it's already
    the hat's red (Billy's flannel, Cheng), otherwise the hair light, which the hat covers (the copy's palette then
    has the red there: the mini layout keeps every other role, so Snowball's team scarves still work)."""
    red = rgb(big.PLAYER_HAT)
    extra = colours(entry)["extra"]
    if max(abs(p - q) for p, q in zip(extra, red)) <= 16:
        return "x"
    if any(e.startswith("frames:") for e in entry[7]) and frame_role(entry[7]) == "L":
        sys.exit(f"{entry[0]}: the hair light draws the glasses, so it can't be the Santa hat's red")
    return "L"


def hat_mini_entry(entry):
    """The player's version of a CHARACTERS line for the minis (None for Cherry: she wears hers anyway)."""
    if big.hat_entry(entry) is None:
        return None
    return entry[:7] + (list(entry[7]) + [PLAYER_HAT_TAG],)


def hat_colours(entry):
    pal = dict(colours(entry))
    if hat_role(entry) == "L":
        pal["hair_l"] = rgb(big.PLAYER_HAT)
    return pal


# ----------------------------------------------------------------------------- bodies
# Rows 10-15. Front: scarf row 10, coat 11-12, hands + hem 13, legs/boots 13-14.
def body_down(m, dy=0, step=0, arms="down"):
    m.paint(["....aaaaaaaa....",
             "....ccccacCC....",
             "....ccccACCC....",
             ".....CCCCCC....."], y0=10, dy=dy)
    if arms == "down":
        m.paint(["...c........C...",
                 "...c........C...",
                 "...s........s..."], y0=11, dy=dy)
    legs_front(m, step)


def legs_front(m, step):
    rows = {0: ["....pp..pp......"[2:] + "..", "....bb..bb......"[2:] + ".."],
            -1: ["......pp.pp.....", "......bb........"],
            1: ["......pp.pp.....", ".........bb....."]}
    # legs at x5-6 and x9-10
    if step == 0:
        m.paint([".....pp..pp.....", ".....bb..bb....."], y0=13)
    elif step == -1:   # left foot down, right foot lifted
        m.paint([".....pp..bb.....", ".....bb........."], y0=13)
    else:
        m.paint([".....bb..pp.....", ".........bb....."], y0=13)
    del rows


def body_up(m, dy=0, step=0, arms="down"):
    m.paint(["....aaaaaaaa....",
             "....CCcccccc....",
             "....CCcccccc....",
             ".....CCCCCC....."], y0=10, dy=dy)
    if arms == "down":
        m.paint(["...C........c...",
                 "...C........c...",
                 "...s........s..."], y0=11, dy=dy)
    legs_front(m, step)


def body_side(m, dy=0, step=0, arm=0):
    m.paint([".....aaaaaa.....",
             "....aacccccc....",
             "....a.cccccc....",
             "......CCCCCC...."], y0=10, dy=dy)
    if arm == 0:
        m.paint(["........CC......",
                 "........CC......",
                 "........ss......"], y0=11, dy=dy)
    elif arm == 1:     # forward
        m.paint(["........CCC.....",
                 ".........CCs....",
                 "................"], y0=11, dy=dy)
    elif arm == -1:    # back
        m.paint([".......CC.......",
                 "......CC........",
                 ".....s.........."], y0=11, dy=dy)
    if step == 0:
        m.paint(["......pppp......", "......bbbbb....."], y0=13)
    elif step == 1:
        m.paint(["....pp...pp.....", "...bb.....bb...."], y0=13)
    else:
        m.paint([".....pp.pp......", ".....bb.bbb....."], y0=13)


def special_marks(m, entry, view, dy=0):
    """Adam's gold badge, Charly's t-shirt, collars instead of scarves."""
    name, skin, hair, style, coat, pants, accent, extras = entry
    if "windbreaker" in extras:
        badge = "x" if "patch" in extras else "c"
        if view == "down":
            m.paint(["....CaaaaaaC....", "....ccccCc" + badge + "C....", "....ccccCccC...."], y0=10, dy=dy)
        elif view == "up":
            m.paint(["....CaaaaaaC....", "....CCcccccc....", "....CCcccccc...."], y0=10, dy=dy)
        else:
            m.paint([".....aaaa.......", "....cccccccc....", "....cccccccc...."], y0=10, dy=dy)
            m.set(9, 11 + dy, badge)
        if "puffer" in extras:           # Bo: charcoal shoulders over the quilted coat
            m.paint(["....xxxxxxxx...."], y0=11, dy=dy)
            if view == "down":
                m.set(8, 12 + dy, "C")
    elif "vest" in extras:               # Billy: vest shoulders, the shirt down the middle, pocket flaps
        if view == "down":
            m.paint(["....aaxxxxaa....", "....CcxxxxcC....", "....cCxxxxCc...."], y0=10, dy=dy)
        elif view == "up":
            m.paint(["....aaxxxxaa....", "....CCcccccc....", "....CCcCCccc...."], y0=10, dy=dy)
        else:
            m.paint(["....aaax........", "....cccccccx....", ".....cccccCx...."], y0=10, dy=dy)
    elif opt_pattern(extras):            # a Christmas jumper: knitted check band in the pattern colour
        if view == "down":                # no scarf knot: plain knit body, the neckline as the collar
            m.paint(["....CaaaaaaC....", "....ccccccCC....", "....ccccccCC...."], y0=10, dy=dy)
        elif view == "up":
            m.paint(["....CaaaaaaC...."], y0=10, dy=dy)
        else:
            m.paint([".....aaaa......."], y0=10, dy=dy)
            for x, y in ((4, 11), (5, 11), (4, 12)):    # no scarf tail behind
                m.set(x, y + dy, ".")
        P = "w" if opt_pattern(extras).lower() == "#f8f8f8" else "x"
        for y in (11, 12):
            for x in range(4, 12):
                if m.get(x, y + dy) == "c" and (x + y) % 2 == 0:
                    m.set(x, y + dy, P)
    elif "knit_scarf" in extras:         # Cherry's handmade scarf: both ends hang down, white stripes at the ends
        if view == "down":
            m.paint(["....aAaAaAaA....", "....cacccacC....", "....cwccCwCC...."], y0=10, dy=dy)
        elif view == "up":
            m.paint(["....AaAaAaAa....", "....CCcaaccc....", "....CCcwwccc...."], y0=10, dy=dy)
        else:
            m.set(4, 12 + dy, "w")
    elif "open_jacket" in extras:
        if view == "down":
            m.paint(["....AaaaaaaA....", "....cCxxxxCC....", "....cCxxxxCC...."], y0=10, dy=dy)
        elif view == "up":
            m.paint(["....aaaaaaaa....", "....CCaaaacc....", "....CCccAccc...."], y0=10, dy=dy)
        else:
            m.paint(["....aaaa........", "....aacccccx....", ".....ccccccx...."], y0=10, dy=dy)


def opt_pattern(extras):
    for e in extras:
        if e.startswith("sweater:"):
            return e.split(":")[1]
    return None


def vest_sleeves(m, entry):
    """A vest has no sleeves: arm pixels outside the body (x<4 or x>11) show the shirt instead of the coat."""
    if "vest" not in entry[7]:
        return
    for y in range(16):
        for x in list(range(0, 4)) + list(range(12, 16)):
            if m.get(x, y) in ("c", "C"):
                m.set(x, y, "x")


# ----------------------------------------------------------------------------- frames
SNOWBALL = "w"


def frame(entry, kind):
    m = Mini()
    extras = entry[7]
    if kind.startswith(("roll_", "tuck_")):
        return roll_frame(entry, kind)
    if kind in ("down", "down_a", "down_b"):
        step = {"down": 0, "down_a": -1, "down_b": 1}[kind]
        bob = 0 if step == 0 else -1
        body_down(m, 0, step)
        if step:
            m.paint(["...c........C...", "...c........C...", "...s........s..."], y0=11)
            # arms swing: the arm on the side of the lifted foot goes forward (down a pixel)
        special_marks(m, entry, "down")
        draw_head(m, entry, "down", bob)
    elif kind in ("up", "up_a", "up_b"):
        step = {"up": 0, "up_a": -1, "up_b": 1}[kind]
        bob = 0 if step == 0 else -1
        body_up(m, 0, step)
        special_marks(m, entry, "up")
        draw_head(m, entry, "up", bob)
    elif kind in ("side", "side_a", "side_b"):
        step = {"side": 0, "side_a": 1, "side_b": -1}[kind]
        bob = 0 if step == 0 else -1
        body_side(m, 0, step, arm=-step)
        special_marks(m, entry, "side")
        draw_head(m, entry, "side", bob)
    elif kind == "down_windup":       # right arm (our left) up behind the head with a snowball
        body_down(m, 0, 0, arms="none")
        m.paint(["...c............"[:16], "...c............", "...s............"], y0=11)
        special_marks(m, entry, "down")
        draw_head(m, entry, "down", 0)
        m.paint(["............ww..", "...........wwwC.", "............CC..", "...........CC..."], y0=6)
    elif kind == "up_windup":
        body_up(m, 0, 0, arms="none")
        m.paint(["...C............", "...C............", "...s............"], y0=11)
        special_marks(m, entry, "up")
        draw_head(m, entry, "up", 0)
        m.paint(["............ww..", "...........wwwc.", "............cc..", "...........cc..."], y0=6)
    elif kind == "side_windup":      # leaning back, ball held behind
        body_side(m, 0, 2, arm=None)
        special_marks(m, entry, "side")
        draw_head(m, entry, "side", 0)
        m.paint([".ww.............", "wwwCC...........", ".ww.CCC.........", ".......C........"], y0=8)
    elif kind == "down_throw":       # arm forward at the viewer, a step in
        body_down(m, 0, 1, arms="none")
        m.paint(["...c............", "...c............", "...s............"], y0=11)
        special_marks(m, entry, "down")
        draw_head(m, entry, "down", 0)
        m.paint(["..........CCs...", "................"], y0=12)
    elif kind == "up_throw":
        body_up(m, 0, 1, arms="none")
        m.paint(["...C............", "...C............", "...s............"], y0=11)
        special_marks(m, entry, "up")
        draw_head(m, entry, "up", 0)
        m.paint([".............s..", "............cc..", "...........cc..."], y0=8)
    elif kind == "side_throw":       # lunging forward, arm out in front
        body_side(m, 0, 1, arm=None)
        special_marks(m, entry, "side")
        draw_head(m, entry, "side", 1)
        m.paint(["........CCCCss..", "........CC......"], y0=11)
    elif kind == "hit":
        body_down(m, 0, 0, arms="none")
        m.paint(["..c..........C..", "..s..........s.."], y0=9)    # arms flung out
        m.paint(["...c........C...", "...c........C..."], y0=10)
        special_marks(m, entry, "down")
        draw_head(m, entry, "down", 0, eyes="squeeze")
        m.paint(["................"] * 2 + [".......w........", "......www.w.....", ".....wwwww......",
                                            "......www.......", ".......w........"], y0=0, dy=1)
    elif kind == "knocked":
        stand = frame_raw(entry, "down", eyes="closed_flat")
        m = rotate_lying(stand)
        return m
    elif kind == "cheer":
        body_down(m, 0, 0, arms="none")
        special_marks(m, entry, "down")
        draw_head(m, entry, "down", 0, eyes="closed")
        m.paint(["..s..........s..", "..c..........C..", "..c..........C..", "...c........C..."], y0=7)
    if not kind.startswith("side"):
        vest_sleeves(m, entry)
    m.outline()
    return m


def frame_raw(entry, kind, eyes="open"):
    m = Mini()
    body_down(m, 0, 0)
    special_marks(m, entry, "down")
    draw_head(m, entry, "down", 0)
    vest_sleeves(m, entry)
    if eyes == "closed_flat":
        # Eyes shut: one dark pixel each, lower down (reads as a closed line once lying).
        for x in (6, 9):
            m.set(x, 6, "s" if m.get(x, 6) == "o" else m.get(x, 6))
    return m


def centred(m):
    """The same picture with its bounding box in the middle of the frame, so turning it round doesn't make it hop."""
    xs = [x for x in range(16) for y in range(16) if m.get(x, y) != "."]
    ys = [y for y in range(16) for x in range(16) if m.get(x, y) != "."]
    dx = (15 - min(xs) - max(xs)) // 2
    dy = (15 - min(ys) - max(ys)) // 2
    out = Mini()
    for y in range(16):
        for x in range(16):
            if m.get(x, y) != ".":
                out.set(x + dx, y + dy, m.get(x, y))
    return out


def roll_frame(entry, kind):
    """Snow Fort's roll (decision 0110): curled up into a ball, hugging the knees."""
    m = Mini()
    if kind == "tuck_seat":          # going over: boots on top, then the seat and the back
        m.paint([".....bb..bb.....", "....bbb..bbb....", "....pppppppp....", "...pppppppppp...", "...cccccccccc...",
                 "...CccccccccC...", "...CccccccccC...", "....CccccccC....", ".....aaaaaa....."], y0=3)
    elif kind == "tuck_down":
        m.paint(["...cc......cc...", "...CcppppppcC...", "....spppppps....", "....bbb..bbb...."], y0=10)
        draw_head(m, entry, "down", 1)
    elif kind in ("tuck_up", "tuck_over"):
        draw_head(m, entry, "up", 1)         # the curled back goes over long hair, or the ball is all hair
        m.paint(["....aaaaaaaa....", "...CccccccccC...", "...CccccccccC...", "....CCccccCC...."], y0=10)
    else:
        m.paint(["..Ccaaaaa.......", "..CccccccCCpp...", "..CCcccccCspp...", "...CCccppppbb...", ".....CCpppbbb..."], y0=9)
        draw_head(m, entry, "side", 1, eyes="closed")
    m.outline()
    m = centred(m)
    if kind == "tuck_over":
        m.px.reverse()
    elif kind.startswith("roll_"):
        for _ in range(int(kind[-1])):       # a quarter turn clockwise
            m.px = [list(row) for row in zip(*m.px[::-1])]
    return m


def rotate_lying(stand):
    """Lies the standing figure down on its back: head on the left, feet on the right."""
    m = Mini()
    # rotate 90 degrees counter-clockwise: (x, y) -> (y, 15 - x)
    for y in range(16):
        for x in range(16):
            ch = stand.get(x, y)
            if ch != ".":
                m.set(y, 15 - x, ch)
    # sit it on the ground: move down so the lowest pixel is on row 14
    rows = [y for y in range(16) if any(m.get(x, y) != "." for x in range(16))]
    shift = 14 - max(rows)
    out = Mini()
    for y in range(16):
        for x in range(16):
            ch = m.get(x, y)
            if ch != ".":
                out.set(x, y + shift, ch)
    # dizzy stars above the head
    out.set(3, 1 + max(0, min(rows) + shift - 4), "x")
    out.set(6, max(0, min(rows) + shift - 4), "w")
    out.outline()
    return out


# ----------------------------------------------------------------------------- markers
MARKER_ROLES = ["outline", "main", "light", "white", "red", "red_s", "blue", "blue_s", "green", "green_s"]
MARKER_COLOURS = {
    "outline": big.OUTLINE, "main": rgb("#f8d030"), "light": rgb("#c89018"), "white": big.WHITE,
    "red": rgb("#e83838"), "red_s": rgb("#a01818"), "blue": rgb("#3878f0"), "blue_s": rgb("#1840a0"),
    "green": rgb("#38c048"), "green_s": rgb("#187828"),
}
ARROW = ["................",
         "................",
         "................",
         "................",
         ".....oooooo.....",
         ".....ommmmo.....",
         ".....ommmmo.....",
         "...ooommmmooo...",
         "...ommmmmmmmo...",
         "....ommmmmmo....",
         ".....ommmmo.....",
         "......ommo......",
         ".......oo.......",
         "................",
         "................",
         "................"]
RING_W, RING_H = 32, 16


def arrow_sheet():
    frames = []
    for dy in (0, 1):
        f = [[None] * 16 for _ in range(16)]
        for y, r in enumerate(ARROW):
            for x, ch in enumerate(r):
                if ch != "." and 0 <= y + dy < 16:
                    f[y + dy][x] = "outline" if ch == "o" else "main"
        frames.append(f)
    return frames


def ring_frame(main, back):
    """The ring lies flat on the snow round the feet: 24 px wide, so it shows on both sides of a 16 px mini.
    The front half is the bright colour, the back half (partly behind the legs) the shade. Dark edged."""
    f = [[None] * RING_W for _ in range(RING_H)]
    cx, cy = 16.0, 11.5
    for y in range(RING_H):
        for x in range(RING_W):
            dx, dy = (x + 0.5 - cx), (y + 0.5 - cy)
            outer = (dx / 11.5) ** 2 + (dy / 3.6) ** 2 <= 1.0
            inner = (dx / 9.0) ** 2 + (dy / 2.0) ** 2 <= 1.0
            if outer and not inner:
                f[y][x] = main if y >= 11 else back
    marks = []
    for y in range(RING_H):
        for x in range(RING_W):
            if f[y][x] is None:
                for ddx, ddy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    xx, yy = x + ddx, y + ddy
                    if 0 <= xx < RING_W and 0 <= yy < RING_H and f[yy][xx] not in (None, "outline"):
                        marks.append((x, y))
                        break
    for x, y in marks:
        f[y][x] = "outline"
    return f


def ring_sheet():
    return [ring_frame("main", "light"), ring_frame("white", "white"), ring_frame("red", "red_s"),
            ring_frame("blue", "blue_s"), ring_frame("green", "green_s")]


# ----------------------------------------------------------------------------- output
def save_indexed(path, frames, roles, palette, w=16, h=16):
    """frames: list of h x w grids of role names (None = transparent). Writes a 4bpp BMP."""
    pal = [(255, 0, 255)] + [palette[r] for r in roles]
    if len(pal) > 16:
        raise ValueError(f"{path}: {len(pal) - 1} colours, max 15")
    pal += [(0, 0, 0)] * (16 - len(pal))
    idx = {r: i + 1 for i, r in enumerate(roles)}
    H = h * len(frames)
    grid = []
    for f in frames:
        grid.extend(f)
    stride = ((w * 4 + 7) // 8 + 3) & ~3
    pixels = bytearray()
    for y in range(H - 1, -1, -1):
        row = bytearray(stride)
        for x in range(w):
            r = grid[y][x]
            i = 0 if r is None else idx[r]
            row[x // 2] |= (i << 4) if x % 2 == 0 else i
        pixels += row
    pal_bytes = b"".join(struct.pack("<BBBB", c[2], c[1], c[0], 0) for c in pal)
    offset = 14 + 40 + len(pal_bytes)
    header = struct.pack("<2sIHHI", b"BM", offset + len(pixels), 0, 0, offset)
    info = struct.pack("<IiiHHIIiiII", 40, w, H, 1, 4, 0, len(pixels), 2835, 2835, 16, 0)
    with open(path, "wb") as fh:
        fh.write(header + info + pal_bytes + pixels)


def to_roles(m):
    return [[None if ch == "." else CODE[ch] for ch in row] for row in m.px]


def check_frame(name, kind, m):
    """Every non-transparent pixel must stay inside the 16x16 frame and use a known role."""
    for row in m.px:
        for ch in row:
            if ch != "." and ch not in CODE:
                sys.exit(f"{name} {kind}: unknown pixel code {ch!r}")


def main():
    os.makedirs(OUT, exist_ok=True)
    sheets = []
    for entry in big.CHARACTERS:
        frames = []
        for kind in FRAMES:
            m = frame(entry, kind)
            check_frame(entry[0], kind, m)
            frames.append(to_roles(m))
        pal = colours(entry)
        fname = f"chr_{entry[0].lower()}_mini"
        save_indexed(os.path.join(OUT, fname + ".bmp"), frames, ROLES, pal)
        write_json(os.path.join(OUT, fname + ".json"), '{\n    "type": "sprite",\n    "height": 16\n}')
        sheets.append((entry, frames, pal))
        he = hat_mini_entry(entry)
        if he is not None:
            hat_frames = []
            for kind in FRAMES:
                m = frame(he, kind)
                check_frame(entry[0], kind, m)
                hat_frames.append(to_roles(m))
            save_indexed(os.path.join(OUT, fname + "_hat.bmp").replace("_mini_hat", "_hat_mini"), hat_frames, ROLES,
                         hat_colours(entry))
            write_json(os.path.join(OUT, f"chr_{entry[0].lower()}_hat_mini.json"),
                       '{\n    "type": "sprite",\n    "height": 16\n}')
    arrows, rings = arrow_sheet(), ring_sheet()
    save_indexed(os.path.join(OUT, "chr_mini_arrow.bmp"), arrows, MARKER_ROLES, MARKER_COLOURS)
    write_json(os.path.join(OUT, "chr_mini_arrow.json"), '{\n    "type": "sprite",\n    "height": 16\n}')
    save_indexed(os.path.join(OUT, "chr_mini_ring.bmp"), rings, MARKER_ROLES, MARKER_COLOURS, w=RING_W, h=RING_H)
    write_json(os.path.join(OUT, "chr_mini_ring.json"), '{\n    "type": "sprite",\n    "height": 16\n}')
    if len(sys.argv) > 1:
        contact_sheet(sys.argv[1], sheets, arrows, rings)
    print(f"Wrote {len(sheets)} mini sheets, the arrow and the ring to {os.path.normpath(OUT)}")


def contact_sheet(path, sheets, arrows, rings):
    """One row per person: their 16x32 sprite (front, side) for comparison, then every mini frame and the side
    stand flipped (walking left). The last row: the arrow, the rings, and each person marked as in a game."""
    snow = rgb("#e8f0f8")
    cols = 2 + len(FRAMES) + 1
    cell = 18
    rows_h = len(sheets) * 34
    c = Canvas(cols * cell + 4, rows_h + 2 * 34 + 4, fill=snow)
    for row, (entry, frames, pal) in enumerate(sheets):
        y0 = row * 34 + 1
        s = big.sheet(entry)
        for i, k in enumerate((0, 6)):
            for yy in range(32):
                for xx in range(16):
                    v = s.get(xx, 32 * k + yy)
                    if v is not None:
                        c.set(i * cell + xx, y0 + yy, v)
        for i, f in enumerate(frames + [frames[6]]):
            flip = i == len(frames)
            for yy in range(16):
                for xx in range(16):
                    r = f[yy][15 - xx if flip else xx]
                    if r is not None:
                        c.set((2 + i) * cell + xx + 2, y0 + 16 + yy, pal[r])

    def put(grid, x0, y0, colours):
        for yy, line in enumerate(grid):
            for xx, r in enumerate(line):
                if r is not None:
                    c.set(x0 + xx, y0 + yy, colours[r])

    y0 = rows_h + 4
    for i, f in enumerate(arrows):
        put(f, 4 + i * cell, y0, MARKER_COLOURS)
    for i, f in enumerate(rings):
        put(f, 4 + 2 * cell + i * 34, y0, MARKER_COLOURS)
    # Everyone as a game shows them: ring behind the feet, the mini, the arrow over the player (the first).
    y0 = rows_h + 34 + 14
    for i, (entry, frames, pal) in enumerate(sheets):
        x0 = 4 + i * 30
        ring = rings[0] if i == 0 else rings[2 + i % 3]
        put(ring, x0 - 8, y0 + 2, MARKER_COLOURS)       # the ring goes at the mini's y + 2
        team = dict(pal)
        if i:
            key = ["red", "blue", "green"][i % 3]
            team["scarf"], team["scarf_s"] = MARKER_COLOURS[key], MARKER_COLOURS[key + "_s"]
        put(frames[0], x0, y0, team)
        if i == 0:
            put(arrows[0], x0, y0 - 14, MARKER_COLOURS)
    save_png(path, c, scale=4, background=snow)


if __name__ == "__main__":
    main()
