"""Generates the skiing sprite sheets in gba/graphics/ski/ (Snow Dash's ski Endless, decision 0065).

    python3 tools/art/make_ski.py [preview.png]

Every family member gets a skier sheet, made from their character art in make_characters.py (the same head, hair,
glasses, coat and colours: nothing is redrawn by hand), plus a copy wearing the player's Santa hat (decision 0058;
the hair is tucked under it the same way as on the walking sheets). Cherry has only one sheet: she always wears her
hat. Cherry the ski teacher uses her own sheet.

Files (Butano asset names are global, so they all start with ski_):
  ski_<name>.bmp       32x32 sprite, FRAMES frames stacked vertically (32 x 32*len(FRAMES)), 16 colours
  ski_<name>_hat.bmp   the same frames with the Santa hat (not for Cherry)

Frame order (keep it if you redraw a sheet by hand; the code uses these numbers):
   0 straight      skiing straight down the hill, facing the viewer, poles out at the sides
   1 straight_b    the same a pixel lower, poles pushed back (alternate with 0 for a little bob)
   2 turn_left     carving towards screen LEFT: skis point down-left, the tails stick out on the right
   3 turn_right    carving towards screen RIGHT (drawn, not a flip of 2: the face and hair stay the right way round)
   4 jump          in the air: knees tucked up, skis together, poles out behind
   5 trick         in the air: skis crossed in an X, both arms (and poles) up
   6 crash         losing it: arms flung up, one ski kicked out, the other flying off (rotate it while tumbling)
   7 sprawl        lying on their back in the snow, head to the LEFT (already lying down: don't rotate it), arms
                   and legs out, skis and a pole every which way; flip horizontally for head-to-the-right
   8 wave_a        skiing straight, waving (the screen-right arm up, its pole held up too)
   9 wave_b        the same, the hand further over (alternate 8 and 9)
  10 stop          snowplough stop: ski tips together, tails apart, upright, poles out (the teacher arriving)
  11 sit           sitting up in the snow after a wipeout, legs and skis out in front, one hand on the snow, the
                   screen-RIGHT hand up to be pulled up (flip for a helper on the left; decision 0067)
  12 reach         snowplough stop, the screen-RIGHT hand held out low to help someone up, the other pole planted
                   (flip to reach left; decision 0067)
  13 five          in the air like jump, the screen-RIGHT arm stretched up and out for a high five, its pole hanging
                   from the wrist (not drawn; flip for a friend on the left; decision 0069)

The figure's feet (where the skis are under the boots) are at row 27; the sheet is drawn for the sled game's 80%
ZOOM like the sled rider (the character's 16x32 art in the middle 16 columns, x 8-23). Skis are red (the same red
as the Santa hat, so the hat copy costs no extra colour); Cherry's are green like her scarf. Poles are dark
(the outline colour). Each sheet has its own 15-colour palette (one sprite palette per skier on screen).
"""
import os
import sys

from canvas import Canvas, rgb, write_json, save_png
import make_characters as mc
from make_characters import OUTLINE, WHITE, Pal

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "ski")

FRAMES = ["straight", "straight_b", "turn_left", "turn_right", "jump", "trick", "crash", "sprawl",
          "wave_a", "wave_b", "stop", "sit", "reach", "five"]

SKI_RED = rgb("#d83838")       # = make_characters.PLAYER_HAT: the skis Cherry gives you match the hat she knitted
SKI_GREEN = rgb("#30b050")     # Cherry's own skis: her scarf's green
SNOW = rgb("#e8f0f8")          # (previews only)


class Shift:
    """Draw on a bigger canvas with make_characters' 16x32 coordinates, moved by (ox, oy)."""
    def __init__(self, c, ox, oy=0):
        self.c, self.ox, self.oy = c, ox, oy
        self.w, self.h = c.w, c.h

    def set(self, x, y, col):
        self.c.set(x + self.ox, y + self.oy, col)

    def get(self, x, y):
        return self.c.get(x + self.ox, y + self.oy)

    def rect(self, x, y, w, h, col):
        self.c.rect(x + self.ox, y + self.oy, w, h, col)

    def ascii(self, x0, y0, rows, legend):
        self.c.ascii(x0 + self.ox, y0 + self.oy, rows, legend)


def line(c, x0, y0, x1, y1, col, width=1):
    """A pixel line; width 2 adds a second pixel to the right of each one."""
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    for i in range(n + 1):
        x = round(x0 + (x1 - x0) * i / n)
        y = round(y0 + (y1 - y0) * i / n)
        for k in range(width):
            c.set(x + k, y, col)


def ski(c, x0, y0, x1, y1, col, tip):
    """A ski from its tail (x0, y0) to its tip (x1, y1), 2 px wide; the last pixel row is the turned-up tip."""
    line(c, x0, y0, x1, y1, col, 2)
    if x0 == x1:                                  # straight down: a white stripe down the middle of the visible part
        c.set(x1 + 1, y1 - 2, WHITE)
        c.set(x1 + 1, y1 - 3, WHITE)
    c.set(x1, y1, tip)
    c.set(x1 + 1, y1, tip)


def pole(c, hx, hy, bx, by):
    """A pole from the hand (hx, hy) to its tip (bx, by), with the basket a pixel above the tip."""
    line(c, hx, hy, bx, by, OUTLINE)
    sx = 1 if bx >= hx else -1
    by2 = by - 1 if by > hy else by + 1
    c.set(bx - 1, by2, OUTLINE)
    c.set(bx + 1, by2, OUTLINE)


def knees(c, p, xs, y=25, rows=2):
    """Bent legs seen from the front: just the knees and shins, over the coat's hem."""
    for i, x in enumerate(xs):
        c.rect(x, y, 3, rows, p.pants)
        c.set(x + 2 if i else x, y, p.pants_s)


def boots(c, p, xs, y=27):
    for x in xs:
        c.rect(x, y, 3, 2, p.boots)


def arms_out(c, p, dy=0, left=(2, 24), right=(13, 24)):
    """Arms bent forward a little, hands out at the sides (where the poles are held)."""
    c.rect(3, 20 + dy, 1, 3, p.arm)
    c.rect(12, 20 + dy, 1, 3, p.arm_s)
    line(c, 3, 22 + dy, left[0], left[1] - 1, p.arm)
    line(c, 12, 22 + dy, right[0], right[1] - 1, p.arm_s)
    c.set(left[0], left[1], p.skin)
    c.set(right[0], right[1], p.skin)


def body(c, p, style, extras, dy=0, arms=False, mouth=False):
    k = p.kid
    mc.torso_front(c, p, dy + k, arms=arms)
    mc.draw_head(c, p, "down", style, extras, dy + k, mouth=mouth)


def draw_frame(p, style, extras, kind, skc):
    """One 32x32 frame. `skc` = (ski colour, tip colour)."""
    big = Canvas(32, 32)
    c = Shift(big, 8)
    col, tip = skc
    L, R = (4, 9)                                    # the left and right leg's x (3 px each)
    if kind in ("straight", "straight_b", "wave_a", "wave_b"):
        b = 1 if kind == "straight_b" else 0
        ski(c, 4, 26, 4, 31, col, tip)
        ski(c, 10, 26, 10, 31, col, tip)
        body(c, p, style, extras, b)
        knees(c, p, (L, R), 25, 1)
        boots(c, p, (L, R), 26)
        if kind in ("wave_a", "wave_b"):
            arms_out(c, p, b, right=(13, 24))
            for y in range(20, 25):                  # (the waving arm goes up instead)
                for x in range(12, 15):
                    if big.get(x + 8, y) in (p.arm_s, p.skin):
                        c.set(x, y, p.coat_s if x == 12 else None)
            if kind == "wave_a":                     # the arm up, the hand open, waving (its pole hangs from the wrist)
                c.rect(13, 15, 2, 5, p.arm_s)
                c.rect(13, 13, 2, 2, p.skin)
            else:
                c.rect(13, 16, 2, 4, p.arm_s)
                line(c, 15, 15, 16, 14, p.arm_s)
                c.rect(16, 12, 2, 2, p.skin)
            pole(c, 2, 25, 0, 31)
        else:
            if b:
                arms_out(c, p, b, left=(2, 25), right=(13, 25))
                pole(c, 2, 26, 1, 31)
                pole(c, 13, 26, 14, 31)
            else:
                arms_out(c, p, b)
                pole(c, 2, 25, 0, 31)
                pole(c, 13, 25, 15, 31)
    elif kind in ("turn_left", "turn_right"):
        s = -1 if kind == "turn_left" else 1         # the way the tips point
        # skis on a diagonal: tails up behind the body on the outside, tips down on the inside
        for x in (4, 10):
            ski(c, x - 3 * s, 24, x + 3 * s, 31, col, tip)
        lean = s                                      # the upper body leans into the turn
        c2 = Shift(big, 8 + lean)
        body(c2, p, style, extras, 0)
        knees(c, p, (L, R))
        boots(c, p, (L + s, R + s), 27)
        inside, outside = ((2, 24), (13, 23)) if s < 0 else ((2, 23), (13, 24))
        arms_out(c2, p, 0, left=inside, right=outside)
        if s < 0:                                     # the inside pole planted forward, the outside one trailing
            pole(c, 2 + lean, 25, -2 + lean, 30)
            pole(c, 13 + lean, 24, 16 + lean, 28)
        else:
            pole(c, 2 + lean, 24, -1 + lean, 28)
            pole(c, 13 + lean, 25, 17 + lean, 30)
    elif kind == "jump":
        ski(c, 4, 26, 4, 30, col, tip)
        ski(c, 10, 26, 10, 30, col, tip)
        body(c, p, style, extras, 0)
        knees(c, p, (L, R), 24, 2)                  # knees tucked up
        boots(c, p, (L, R), 26)
        arms_out(c, p, 0, left=(1, 23), right=(14, 23))
        line(c, 0, 23, -5, 21, OUTLINE)              # poles out behind, nearly level
        line(c, 15, 23, 20, 21, OUTLINE)
    elif kind == "trick":
        ski(c, 1, 25, 10, 31, col, tip)              # crossed in an X
        ski(c, 13, 25, 4, 31, col, tip)
        body(c, p, style, extras, 0, mouth=True)
        knees(c, p, (L, R), 24, 2)
        boots(c, p, (L, R), 26)
        # both arms up (like the cheer frame), poles up and out
        c.rect(2, 13 + p.kid, 1, 7, p.arm)
        c.rect(13, 13 + p.kid, 1, 7, p.arm_s)
        c.rect(2, 11 + p.kid, 1, 2, p.skin)
        c.rect(13, 11 + p.kid, 1, 2, p.skin)
        line(c, 1, 11 + p.kid, -4, 2, OUTLINE)
        line(c, 14, 11 + p.kid, 19, 2, OUTLINE)
    elif kind == "crash":
        ski(c, 0, 26, -6, 30, col, tip)              # the left ski kicked out
        ski(c, 16, 14, 21, 9, col, tip)              # the right one flying off
        body(c, p, style, extras, 1, mouth=True)
        knees(c, p, (3, 10), 26, 2)                  # legs apart
        boots(c, p, (2, 11), 28)
        c.rect(2, 14, 1, 7, p.arm)                   # arms flung up, one higher
        c.rect(2, 12, 1, 2, p.skin)
        c.rect(13, 17, 1, 4, p.arm_s)
        line(c, 14, 17, 15, 16, p.arm_s)
        c.set(16, 15, p.skin)
        line(c, 1, 12, -5, 9, OUTLINE)               # a pole still in one hand
    elif kind == "sprawl":
        # drawn standing (a snow angel: arms and legs out), then turned so they lie with the head to the left
        ski(c, -1, 22, -7, 31, col, tip)
        ski(c, 15, 31, 19, 25, col, tip)
        body(c, p, style, extras, 0)
        knees(c, p, (3, 10), 25, 3)
        boots(c, p, (2, 11), 28)
        line(c, 3, 20, 0, 17, p.arm)
        line(c, 12, 20, 15, 17, p.arm_s)
        c.set(-1, 16, p.skin)
        c.set(16, 16, p.skin)
        line(c, 16, 14, 21, 19, OUTLINE)             # a pole lying beside them
        for (x, y) in ((-2, 30), (-1, 31), (17, 30), (18, 31), (16, 31)):
            c.set(x, y, WHITE)                       # snow kicked up
    elif kind == "stop":
        ski(c, 1, 26, 5, 31, col, tip)               # snowplough: tips together, tails apart
        ski(c, 13, 26, 8, 31, col, tip)
        body(c, p, style, extras, 0)
        knees(c, p, (L, R), 25, 2)
        boots(c, p, (L - 1, R + 1), 27)
        arms_out(c, p, 0, left=(1, 24), right=(14, 24))
        pole(c, 1, 25, -3, 30)
        pole(c, 14, 25, 18, 30)
    elif kind == "sit":
        # sitting in the snow, facing you: the body lower, the legs foreshortened towards you, skis pointing down
        ski(c, 3, 30, 3, 31, col, tip)
        ski(c, 10, 30, 10, 31, col, tip)
        body(c, p, style, extras, 3, mouth=True)
        c.rect(4, 28, 3, 1, p.pants)                 # thighs towards you
        c.rect(9, 28, 3, 1, p.pants)
        c.set(6, 28, p.pants_s)
        boots(c, p, (3, 10), 29)
        c.rect(3, 23, 1, 3, p.arm)                   # the left hand down on the snow
        line(c, 3, 26, 1, 28, p.arm)
        c.set(0, 29, p.skin)
        c.rect(12, 23, 1, 2, p.arm_s)                # the right hand up to take theirs
        line(c, 13, 22, 15, 19, p.arm_s)
        c.rect(16, 17, 2, 2, p.skin)
        line(c, -6, 31, -1, 27, OUTLINE)             # a pole lying in the snow
        for (x, y) in ((-2, 31), (-1, 30), (14, 31), (15, 30), (13, 31)):
            c.set(x, y, WHITE)                       # snow kicked up
    elif kind == "reach":
        ski(c, 1, 26, 5, 31, col, tip)               # the snowplough of "stop"
        ski(c, 13, 26, 8, 31, col, tip)
        body(c, p, style, extras, 0, mouth=True)
        knees(c, p, (L, R), 25, 2)
        boots(c, p, (L - 1, R + 1), 27)
        arms_out(c, p, 0, left=(1, 24), right=(13, 23))
        line(c, 13, 23, 17, 25, p.arm_s)             # the right arm held out low, hand open
        c.rect(18, 25, 2, 2, p.skin)
        pole(c, 1, 25, -3, 30)                       # (the right pole hangs from the wrist: not drawn)
    elif kind == "five":
        ski(c, 4, 26, 4, 30, col, tip)
        ski(c, 10, 26, 10, 30, col, tip)
        body(c, p, style, extras, 0, mouth=True)
        knees(c, p, (L, R), 24, 2)                  # knees tucked up, as in "jump"
        boots(c, p, (L, R), 26)
        arms_out(c, p, 0, left=(1, 23), right=(13, 24))
        for y in range(20, 25):                      # (the right arm goes up and out instead)
            for x in range(12, 15):
                if big.get(x + 8, y) in (p.arm_s, p.skin):
                    c.set(x, y, p.coat_s if x == 12 else None)
        line(c, 13, 20, 17, 16, p.arm_s, 2)
        line(c, 13, 21, 17, 17, p.arm_s, 2)
        c.rect(18, 13, 3, 3, p.skin)                 # an open hand
        line(c, 0, 23, -5, 21, OUTLINE)
    mc.outline(big)
    if kind == "sprawl":
        big = rotate_left(big)
    return big


def rotate_left(c):
    """Turn a square canvas a quarter turn counter-clockwise (its top ends up on the left)."""
    r = Canvas(c.h, c.w)
    for y in range(c.h):
        for x in range(c.w):
            r.set(y, c.w - 1 - x, c.get(x, y))
    # lying down: drop them to the bottom of the frame (they lie on the snow, the frame's foot is row 27)
    rows = [y for y in range(r.h) if any(r.get(x, y) is not None for x in range(r.w))]
    shift = min(max(30 - rows[-1], -rows[0]), 31 - rows[-1])
    out = Canvas(r.w, r.h)
    for y in rows:
        for x in range(r.w):
            if 0 <= y + shift < r.h:
                out.set(x, y + shift, r.get(x, y))
    return out


def ski_colours(name):
    return (SKI_GREEN, mc.shade("#30b050")) if name == "Cherry" else (SKI_RED, mc.shade("#d83838"))


def ski_sheet(entry):
    name, skin, hair, style, coat, pants, accent, extras = entry
    p = Pal(skin, hair, coat, pants, accent, extras)
    s = Canvas(32, 32 * len(FRAMES))
    for i, kind in enumerate(FRAMES):
        s.blit(draw_frame(p, style, extras, kind, ski_colours(name)), 0, 32 * i)
    return s


def fit_palette(s, label):
    """Max 15 colours: merge the closest pairs if there are more (and say so)."""
    cols = s.colors()
    tips = [mc.shade("#d83838"), mc.shade("#30b050")]
    for t in tips:
        if len(cols) > 15 and t in cols:          # first, the ski tips' shade becomes the nearest other colour
            near = min((v for v in cols if v != t and v not in (SKI_RED, SKI_GREEN)),
                       key=lambda v: sum((x - y) ** 2 for x, y in zip(v, t)))
            print(f"  {label}: {len(cols)} colours, ski tips {t} -> {near}")
            s.px = [near if v == t else v for v in s.px]
            cols = s.colors()
    while len(cols) > 15:
        best = None
        for i, a in enumerate(cols):
            for b in cols[i + 1:]:
                if OUTLINE in (a, b) or WHITE in (a, b):
                    continue
                d = sum((x - y) ** 2 for x, y in zip(a, b))
                if best is None or d < best[0]:
                    best = (d, a, b)
        _, a, b = best
        print(f"  {label}: {len(cols)} colours, merging {a} into {b}")
        s.px = [b if v == a else v for v in s.px]
        cols = s.colors()
    return cols


# The long skis under a skier on the snow (ski_skis.bmp, 16x16 frames). Seen from above, skis pointing down the hill
# reach well below the boots, which the 32x32 skier frames have no room for (only the boots' last rows show), so the
# game draws them as a second sprite behind the skier while they're on the snow (straight, turning, waving,
# stopping; not in the air, the crash or the sprawl, whose frames have their own skis). Row 0 lines up with row 28 of
# the skier's frame (the top of the boots' skis), column 8 with the skier's middle (column 16).
SKIS_FRAMES = ["straight", "turn_left", "turn_right", "stop"]       # red (yours), then the same in green (Cherry's)


def skis_frame(kind, col, tip):
    c = Canvas(16, 16)
    length = 8 if kind != "stop" else 7     # (foreshortened: longer read as stilts under the legs)
    for side, base in ((0, 4), (1, 10)):
        for r in range(length + 2):
            if kind == "straight":
                off = 0
            elif kind == "turn_left":
                off = -1 - r // 2
            elif kind == "turn_right":
                off = 1 + r // 2
            else:                                   # snowplough: the tips come together
                off = r // 3 if side == 0 else -(r // 3)
            x = base + off
            if r < length:
                c.set(x - 1, r, OUTLINE)
                c.set(x, r, col)
                c.set(x + 1, r, WHITE if kind == "straight" else col)   # (a stripe only straight: on a slant
                c.set(x + 2, r, OUTLINE)                                 # it breaks up into dots)
            elif r == length:                       # the tip, a darker shade
                c.set(x - 1, r, OUTLINE)
                c.set(x, r, tip)
                c.set(x + 1, r, tip)
                c.set(x + 2, r, OUTLINE)
            else:
                c.set(x, r, OUTLINE)
                c.set(x + 1, r, OUTLINE)
    return c


def skis_sheet():
    sets = [(SKI_RED, mc.shade("#d83838")), (SKI_GREEN, mc.shade("#30b050"))]
    s = Canvas(16, 16 * len(SKIS_FRAMES) * len(sets))
    i = 0
    for col, tip in sets:
        for kind in SKIS_FRAMES:
            s.blit(skis_frame(kind, col, tip), 0, 16 * i)
            i += 1
    return s


def main():
    os.makedirs(OUT, exist_ok=True)
    json = '{\n    "type": "sprite",\n    "height": 32\n}'
    sheets = []
    for entry in mc.CHARACTERS:
        fname = f"ski_{entry[0].lower()}"
        plain = ski_sheet(entry)
        fit_palette(plain, fname)
        plain.save_bmp(os.path.join(OUT, fname + ".bmp"), bpp=4)
        write_json(os.path.join(OUT, fname + ".json"), json)
        he = mc.hat_entry(entry)
        hat = None
        if he is not None:
            hat = ski_sheet(he)
            fit_palette(hat, fname + "_hat")
            hat.save_bmp(os.path.join(OUT, fname + "_hat.bmp"), bpp=4)
            write_json(os.path.join(OUT, fname + "_hat.json"), json)
        sheets.append((entry[0], plain, hat))
        print(f"{fname}: {len(plain.colors())} colours" + (f", hat {len(hat.colors())}" if hat else ""))
    if len(sys.argv) > 1:
        # contact sheet: a row per character, plain frames then hat frames, on snow
        n = len(FRAMES)
        rows = sum(1 if h is None else 2 for _, _, h in sheets)
        prev = Canvas(34 * n + 2, 34 * rows + 2, SNOW)
        r = 0
        for name, plain, hat in sheets:
            for s in (plain, hat):
                if s is None:
                    continue
                for i in range(n):
                    for y in range(32):
                        for x in range(32):
                            v = s.get(x, 32 * i + y)
                            if v is not None:
                                prev.set(2 + 34 * i + x, 2 + 34 * r + y, v)
                r += 1
        save_png(sys.argv[1], prev, scale=4, background=SNOW)
    skis = skis_sheet()
    skis.save_bmp(os.path.join(OUT, "ski_skis.bmp"), bpp=4)
    write_json(os.path.join(OUT, "ski_skis.json"), '{\n    "type": "sprite",\n    "height": 16\n}')
    print(f"ski_skis: {len(skis.colors())} colours")
    print(f"Wrote {sum(1 + (h is not None) for _, _, h in sheets)} ski sheets and ski_skis to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
