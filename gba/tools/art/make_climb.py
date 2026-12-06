"""Generates the Star Climb art (the Toy Workshop's endless jumper) in gba/graphics/climb/.

    python3 tools/art/make_climb.py [PREVIEW_DIR]   (PREVIEW_DIR: also write scaled PNG previews there)

All of it is our own, drawn here with code (decision 0021). Files (names start with climb_: Butano asset names
are global):

  climb_platforms  32x16 sprites, the things you bounce on. The top surface is row SURFACE_ROW (4) of every frame,
                   24 px wide (columns 4-27; stage 4 zoomed the game out, decision 0027):
                   0 toy shelf, 1 snowy shelf (above the workshop), 2 cookie (gingerbread) with its bold crack,
                   3 cookie cracking, 4 cookie broken in two (falling), 5 cookie bursting (crumbs spray out),
                   6 cookie crumbs (v0.6.1, decision 0062: 5-6 were the cloud puff, gone), 7-8 toy train
                   (wheels turn), 9-10 flying sled (sparkle), 11 the workshop floor (5 of them side by side),
                   12 icy shelf (the aurora), 13 moon rock, 14-15 star (the North Star zone: it floats up and
                   down; twinkles), 16-17 toy rocket (the moon's mover; the flame flickers),
                   round 9 (decision 0062), each place its own platforms: 18 snowy roof (the rooftops),
                   19 rainbow between two cloudlets (the clouds), 20 starry plank (the stars), 21-22 paper plane
                   (the clouds' mover; its trail flickers). Frame 1 (the plain snowy shelf) is no longer used.
                   Decision 0081, other sizes for the places above the clouds (small: 16 px, columns 8-23; wide: 48 px,
                   a left and a right frame side by side, columns 8-55 of the 64): 23 small starry plank,
                   24 ice shard, 25-26 long ice sheet, 27 little moon rock, 28-29 big moon rock, 30-31 small star
                   (twinkles), 32-33 and 34-35 big star (its two twinkles)
  climb_breaks     32x16, the one-jump blocks of the places above the clouds (decision 0081; the cookie's are in
                   climb_platforms), 24 px wide like the cookie, 5 frames each in the cookie's order (whole and
                   cracked, cracking, broken, bursting, the last bits): 0-4 comet (stars), 5-9 thin ice (aurora),
                   10-14 moon cheese (moon), 15-19 glass star (North Star)
  climb_spring     16x32 jack-in-the-box: 0 shut, 1 popped (the spring and the jester up). The box's bottom is the
                   frame's bottom row; its lid is rows 23-24.
  climb_reindeer   32x32 the reindeer that tows you up (seen from below and the side): 0-1 flying, 2-3 standing
                   on a shelf, hooves on row 24 (round 9; 3 nods)
  (climb_wind, the aurora's gusts of snow, went with the wind in round 9: decision 0062.)
  (Stage 4 removed the toys, the snowball and the marks: climb_soldier, climb_imp, climb_cloud, climb_snowball and
  climb_marks are gone with them, decision 0027.)
  climb_frame      256x256 background: the side panels (screen columns 0-39 and 200-239) around the 160 px middle (a 144 px playfield inside candy-cane stripes)
                   (round 7's see-through windows for the family are gone again: decision 0046)
  climb_bg_shop    256x256 backdrops, each tiling top to bottom, scrolled slowly behind the playfield:
  climb_bg_roofs     the workshop's toy shelves, the town's rooftops at night, the clouds, the stars
  climb_bg_clouds
  climb_bg_stars
  climb_bg_aurora    round 7's new zones above the stars: the northern lights, the moon, the North Star
  climb_bg_moon
  climb_bg_north

The sprites share three palettes (PLAT, FX and BREAKS below), so the game uses few of the GBA's 16 sprite palettes.
"""
import math
import os
import random
import sys
from canvas import TRANSPARENT, Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "climb")

SURFACE_ROW = 4

# ---------------------------------------------------------------------------------------------- palettes
OUTLINE = rgb("#28182a")
WHITE = rgb("#f8f8f8")
SNOW_S = rgb("#b0c8e8")
STEEL = rgb("#6880b0")
GOLD = rgb("#f0c040")
RED = rgb("#d83838")
RED_D = rgb("#8c2030")

WOOD_D = rgb("#5e3420")
WOOD = rgb("#965a30")
WOOD_L = rgb("#d09050")
GREEN = rgb("#30a050")
GREEN_D = rgb("#1c6034")
IRON = rgb("#383850")
PINK = rgb("#f088a8")
SKIN = rgb("#f8c8a0")
PLAT = [OUTLINE, WOOD_D, WOOD, WOOD_L, WHITE, SNOW_S, STEEL, RED, RED_D, GREEN, GREEN_D, GOLD, IRON, PINK, SKIN]

FUR_D = rgb("#5a3418")
FUR = rgb("#8c5a30")
FUR_L = rgb("#c89060")
CREAM = rgb("#f0d8b0")
ANTLER = rgb("#d8b880")
NOSE = rgb("#f02828")
FX = [OUTLINE, FUR_D, FUR, FUR_L, CREAM, ANTLER, NOSE, GOLD, WHITE, SNOW_S, STEEL, GREEN, RED, rgb("#fff080")]

# The one-jump blocks above the clouds (decision 0081): colours no solid platform has, so they stand out.
VIOLET_D = rgb("#583088")
VIOLET = rgb("#9058d0")
VIOLET_L = rgb("#d0a0f8")
CYAN_D = rgb("#2890a8")
CYAN = rgb("#68d8e0")
CYAN_L = rgb("#c8f8f8")
CHEESE_D = rgb("#b87820")
CHEESE = rgb("#f0b830")
CHEESE_L = rgb("#f8e070")
ROSE_D = rgb("#b03878")
ROSE = rgb("#f070a8")
ROSE_L = rgb("#f8c0d8")
BREAKS = [OUTLINE, WHITE, VIOLET_D, VIOLET, VIOLET_L, CYAN_D, CYAN, CYAN_L, CHEESE_D, CHEESE, CHEESE_L, ROSE_D, ROSE,
          ROSE_L]


def outline(c, col=OUTLINE, diagonal=False):
    """1px outline around everything that isn't transparent."""
    marks = []
    dirs = ((1, 0), (-1, 0), (0, 1), (0, -1))
    if diagonal:
        dirs += ((1, 1), (-1, 1), (1, -1), (-1, -1))
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            for dx, dy in dirs:
                v = c.get(x + dx, y + dy)
                if v is not None and v != col:
                    marks.append((x, y))
                    break
    for x, y in marks:
        c.set(x, y, col)


def disc(c, cx, cy, r, col):
    for y in range(int(cy - r) - 1, int(cy + r) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                c.set(x, y, col)


def sheet(frames, w, h):
    c = Canvas(w, h * len(frames))
    for i, f in enumerate(frames):
        c.blit(f, 0, i * h)
    c.frame_h = h
    return c


def save_sprite(canvas, name, palette, previews):
    for col in canvas.colors():
        if col not in palette:
            sys.exit(f"{name}: colour {col} is not in its palette")
    canvas.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=palette)
    write_json(os.path.join(OUT, name + ".json"), '{\n    "type": "sprite",\n    "height": %d\n}' % canvas.frame_h)
    previews.append((name, canvas))


# ---------------------------------------------------------------------------------------------- platforms
# Stage 4 zoomed the game out (decision 0027): every platform's surface is 24 px wide (columns 4-27 of the 32x16
# frame; the game's PLATFORM_HALF is 12), and the jack-in-the-box is smaller. The workshop floor stays 32 px.
LEFT, RIGHT = 4, 27                    # the surface's first and last column

# The other sizes (decision 0081): the canvas's width and the surface's first and last column. A wide one is drawn
# 64 px wide and cut into two frames (halves()). The game's SIZE_HALF must match: 8, 12 and 24.
SMALL, NORMAL, WIDE = (32, 8, 23), (32, LEFT, RIGHT), (64, 8, 55)


def halves(c):
    """A wide platform's two 32x16 frames."""
    out = []
    for x0 in (0, 32):
        h = Canvas(32, c.h)
        for y in range(c.h):
            for x in range(32):
                v = c.get(x0 + x, y)
                if v is not None:
                    h.set(x, y, v)
        out.append(h)
    return out


def shelf(snowy):
    """A toy shelf: a light wooden plank (the surface is row 4) on two dark brackets."""
    c = Canvas(32, 16)
    c.rect(LEFT, 4, 24, 4, WOOD_L)
    c.hline(LEFT, RIGHT, 6, WOOD)
    c.hline(LEFT, RIGHT, 7, WOOD)
    for x in (8, 15, 22):              # wood grain
        c.set(x, 5, WOOD)
    # Brackets under the plank.
    for bx in (7, 23):
        c.rect(bx, 8, 2, 3, WOOD_D)
        c.set(bx + 1, 11, WOOD_D)
    if snowy:
        c.hline(LEFT, RIGHT, 3, WHITE)
        c.hline(LEFT + 1, RIGHT - 1, 2, WHITE)
        for x in (7, 12, 17, 24):
            c.set(x, 1, WHITE)
        for x in (6, 13, 19, 25):      # icicles under the plank
            c.set(x, 8, SNOW_S)
            c.set(x, 9, SNOW_S)
    else:
        # Little toys on the shelf's front edge would stick up into the feet: a red trim instead.
        c.hline(LEFT, RIGHT, 7, RED)
        for x in range(6, RIGHT, 5):
            c.set(x, 7, GOLD)
    outline(c)
    return c


def _cookie_base():
    """The whole cookie, 24x8: thick, dark and round-cornered with a scalloped (bitten) underside, a white icing
    squiggle and red and green gumdrops (follow-up to round 7, decision 0041: it must never read as a shelf)."""
    W, H = 24, 8
    base = Canvas(W, H)
    for y in range(H - 1):
        inset = 1 if y in (0, H - 2) else 0      # rounded corners
        base.hline(inset, W - 1 - inset, y, WOOD)
    for x in range(W):                         # the scalloped underside: three bumps per 8 px
        if x % 4 in (1, 2):
            base.set(x, H - 1, WOOD_D)
    base.hline(1, W - 2, H - 2, WOOD_D)
    base.hline(0, W - 1, H - 3, WOOD_D)
    for x in range(1, W - 1):                  # the icing squiggle, two rows high
        base.set(x, 2 if (x // 2) % 2 else 1, WHITE)
    for x, col in ((4, RED), (11, GREEN), (18, RED)):    # gumdrops under the squiggle
        base.set(x, 3, col)
        base.set(x + 1, 3, col)
    base.set(8, 4, GREEN)
    base.set(15, 4, RED)
    base.set(21, 4, GREEN)
    return base


# The big crack (row, column) right down the middle of the cookie, and its two side branches. v0.6.1 (decision
# 0062): every cookie is now jump-once-then-it-breaks, and the crack is drawn bold so you can tell before you land.
COOKIE_CRACK = ((0, 12), (1, 11), (2, 11), (3, 12), (4, 13), (5, 12), (6, 11), (7, 12))
COOKIE_BRANCHES = ((2, 10), (3, 9), (4, 8), (1, 13), (4, 14), (5, 15), (5, 16), (6, 13))


def _halves(base, cut_of_row):
    """The cookie split along the crack: (left, right) canvases as wide as the cookie, the other side empty."""
    left, right = Canvas(base.w, base.h), Canvas(base.w, base.h)
    for y in range(base.h):
        cut = cut_of_row.get(y, 12)
        for x in range(base.w):
            v = base.get(x, y)
            if v is not None and x != cut:
                (left if x < cut else right).set(x, y, v)
    return left, right


def gingerbread(stage):
    """A cookie you can jump off ONCE, then it breaks (v0.6.1, decision 0062; before, it broke under you with no
    bounce). The surface is row 4, columns 4-27 (the same hitbox as a shelf).

    stage 0  whole, with a bold dark crack zig-zagging down the middle (two side branches) and crumbs dropping:
             it's plainly about to go
    stage 1  cracking: the halves part along the crack, a pixel or two each way, more crumbs
    stage 2  broken in two, the halves tipping away from each other (falling)
    stage 3  the burst: the halves flung apart and up, crumbs spraying out all round
    stage 4  just crumbs, scattered (the last of it, falling away)"""
    base = _cookie_base()
    cuts = dict(COOKIE_CRACK)
    c = Canvas(32, 16)
    if stage == 0:
        for y, x in COOKIE_CRACK:              # a light broken edge beside the crack makes it stand out
            if base.get(x + 1, y) in (WOOD, WOOD_D):
                base.set(x + 1, y, WOOD_L)
        for y, x in COOKIE_CRACK + COOKIE_BRANCHES:
            base.set(x, y, OUTLINE)
        base.set(11, 3, OUTLINE)               # the crack is two pixels wide where it zig-zags
        base.set(12, 5, OUTLINE)
        for x, y in ((11, 0), (12, 0), (13, 0), (12, 1), (12, 7), (11, 7), (13, 7)):
            base.set(x, y, TRANSPARENT)        # a V-shaped chip out of the top and the bottom of the crack
        c.blit(base, LEFT, 4)
    elif stage in (1, 3):
        left, right = _halves(base, cuts)
        spread, lift = (1, 0) if stage == 1 else (3, 0)
        for y in range(base.h):
            for x in range(base.w):
                v = left.get(x, y)
                if v is not None:
                    # The burst: each half tips up at its outer end.
                    dy = 0 if stage == 1 else -((12 - x) // 5)
                    c.set(LEFT + x - spread, 4 + y + dy, v)
                v = right.get(x, y)
                if v is not None:
                    dy = 0 if stage == 1 else -((x - 11) // 5)
                    c.set(LEFT + x + spread, 4 + y + dy, v)
    elif stage == 2:
        left, right = _halves(base, cuts)
        for y in range(base.h):
            for x in range(base.w):
                v = left.get(x, y)
                if v is not None:
                    c.set(LEFT - 1 + x, 5 + y + (11 - x) // 4, v)
                v = right.get(x, y)
                if v is not None:
                    c.set(LEFT + 1 + x, 5 + y + (x - 12) // 4, v)
    if stage != 4:
        outline(c)
    # Crumbs (not outlined: tiny bits). The more broken, the more of them.
    if stage == 0:
        crumbs = ((9, 13), (16, 14), (22, 13))
    elif stage == 1:
        crumbs = ((8, 13), (12, 15), (15, 13), (17, 15), (20, 14), (24, 13))
    elif stage == 2:
        crumbs = ((14, 13), (16, 15), (18, 12), (13, 15), (10, 15), (21, 14))
    elif stage == 3:
        # Spraying out all round, above the halves too.
        crumbs = ((2, 2), (6, 0), (15, 1), (16, 0), (25, 0), (29, 2), (0, 7), (31, 8), (1, 12), (30, 13),
                  (8, 14), (15, 13), (16, 15), (23, 14), (11, 2), (20, 2))
    else:
        crumbs = ()
        # Bigger 2x2 chunks, a few with icing on, drifting apart.
        for x, y, col in ((4, 5, WOOD), (10, 2, WOOD_D), (15, 7, WOOD), (21, 3, WOOD_D), (26, 6, WOOD),
                          (7, 10, WOOD_D), (18, 11, WOOD), (24, 12, WOOD_D)):
            c.rect(x, y, 2, 2, col)
        for x, y in ((4, 5), (21, 3), (18, 11)):
            c.set(x, y, WHITE)
        for x, y in ((12, 6), (1, 9), (29, 10), (14, 13), (9, 0), (27, 1)):
            c.set(x, y, WOOD_L)
    for x, y in crumbs:
        if c.get(x, y) is None:
            c.set(x, y, WOOD_L)
    return c


def toy_train(phase):
    """A toy train: engine (front, right) and one carriage. The roofs are the surface (row 4)."""
    c = Canvas(32, 16)
    # Carriage (left): green with gold windows.
    c.rect(4, 5, 9, 6, GREEN)
    c.hline(4, 12, 10, GREEN_D)
    c.rect(4, 4, 9, 1, RED)
    for wx in (5, 9):
        c.rect(wx, 6, 2, 2, GOLD)
    # Engine (right): red cab with a gold window, a red boiler with a black front.
    c.rect(14, 4, 5, 7, RED)
    c.rect(15, 6, 2, 2, GOLD)
    c.rect(19, 6, 8, 5, RED)
    c.hline(19, 26, 6, RED_D)
    c.rect(26, 7, 2, 4, IRON)
    c.rect(22, 3, 2, 3, IRON)          # chimney
    c.rect(14, 4, 5, 1, IRON)          # cab roof
    c.set(13, 8, IRON)                 # coupling
    # Wheels.
    for wx in (5, 9, 15, 22):
        c.rect(wx, 11, 3, 3, IRON)
        spoke = (wx + phase) % 2
        c.set(wx + 1, 12, GOLD if spoke else STEEL)
    outline(c)
    # Puff of steam over the chimney (not outlined).
    if phase == 0:
        c.set(22, 1, WHITE)
        c.set(23, 0, WHITE)
    else:
        c.set(24, 0, WHITE)
        c.set(25, 1, WHITE)
    return c


def flying_sled(phase):
    """Santa's spare sled: red with gold runners, a sparkle trail. The seat top is the surface (row 4)."""
    c = Canvas(32, 16)
    c.rect(5, 4, 19, 5, RED)
    c.hline(5, 23, 4, RED_D)
    c.hline(6, 22, 8, RED_D)
    c.rect(23, 2, 3, 6, RED)           # curled front
    c.set(25, 1, RED)
    c.hline(7, 21, 6, GOLD)            # gold trim
    # Runners.
    c.hline(5, 26, 11, GOLD)
    c.set(27, 10, GOLD)
    for x in (9, 20):
        c.vline(x, 9, 10, GOLD)
    outline(c)
    for i, (x, y) in enumerate(((1, 12), (2, 8), (1, 5))):
        if (i + phase) % 2 == 0:
            c.set(x, y, GOLD)
    return c


def floor_board():
    """The workshop floor: dark boards with a red rug edge, 32 px wide, repeats side by side."""
    c = Canvas(32, 16)
    c.rect(0, 4, 32, 12, WOOD)
    c.hline(0, 31, 4, WOOD_L)
    c.hline(0, 31, 5, RED)
    c.hline(0, 31, 6, GOLD)
    c.hline(0, 31, 7, RED)
    for y in (10, 14):
        c.hline(0, 31, y, WOOD_D)
    for x, y in ((7, 8), (23, 8), (15, 11), (31, 11), (4, 12), (20, 12)):
        c.vline(x, y, y + 1, WOOD_D)
    c.hline(0, 31, 3, OUTLINE)
    return c


def ice_shelf(size=NORMAL):
    """The aurora's shelf: a slab of blue ice (the surface is row 4) with icicles hanging under it. Small: a stubby
    shard that tapers to a point. Wide: a long sheet."""
    w, left, right = size
    c = Canvas(w, 16)
    n = right - left + 1
    c.rect(left, 4, n, 4, SNOW_S)
    c.hline(left, right, 4, WHITE)
    if size is SMALL:
        for y in range(8, 13):
            inset = 1 + (y - 8) * 3 // 2
            c.hline(left + inset, right - inset, y, SNOW_S if y < 11 else STEEL)
        for i in range(4):             # the shard's facets
            c.set(left + 3 + i, 5 + i, WHITE)
            c.set(right - 3 - i, 6 + i, STEEL)
            c.set(right - 2 - i, 6 + i, STEEL)
    else:
        c.hline(left, right, 7, STEEL)
        for x in (8, 14, 21) if size is NORMAL else (11, 19, 20, 29, 38, 39, 48):     # glints in the ice
            c.set(x, 5, WHITE)
            c.set(x + 1, 6, WHITE)
        icicles = ((6, 3), (10, 2), (15, 4), (19, 2), (24, 3))
        if size is WIDE:
            icicles = ((10, 3), (14, 2), (18, 4), (24, 2), (29, 3), (34, 5), (39, 2), (44, 4), (49, 2), (53, 3))
        for x, k in icicles:
            c.vline(x, 8, 8 + k - 1, SNOW_S)
            c.set(x, 8 + k - 1, WHITE)
    outline(c)
    return c


def moon_rock(size=NORMAL):
    """The moon's platform: a flat grey-blue rock with craters (the top is row 4). Wide: a big deep one."""
    w, left, right = size
    c = Canvas(w, 16)
    bottom = 14 if size is WIDE else 10
    for y in range(4, bottom + 1):
        inset = max(0, y - 7) * (2 if size is WIDE else 1)
        c.hline(left + inset, right - inset, y, SNOW_S)
    c.hline(left, right, 4, WHITE)
    shade = bottom - 1
    inset = max(0, shade - 7) * (2 if size is WIDE else 1)
    for x in range(left + inset - 1, right - inset + 1, 2):
        c.set(x, shade, STEEL)
    c.hline(left + inset + 1, right - inset - 1, bottom, STEEL)
    if size is WIDE:
        for cx, cy, r in ((17, 8, 2), (30, 10, 3), (43, 8, 2)):       # big craters: a dark hollow with a lit lower rim
            c.hline(cx - r, cx + r, cy - 1, STEEL)
            c.hline(cx - r - 1, cx + r + 1, cy, STEEL)
            c.hline(cx - r, cx + r, cy + 1, WHITE)
        craters = ((11, 6), (23, 6), (36, 6), (50, 6))
    else:
        craters = ((9, 6), (17, 7), (23, 6)) if size is NORMAL else ((11, 6), (17, 7))
    for cx, cy in craters:
        c.set(cx, cy, STEEL)
        c.set(cx + 1, cy, STEEL)
        c.set(cx, cy + 1, WHITE)
    outline(c)
    return c


def star_platform(twinkle, size=NORMAL):
    """The North Star zone's platform: a fat gold star lying on its side, its flat top the surface (row 4)."""
    w, left, right = size
    c = Canvas(w, 16)
    mid = (left + right) / 2
    edge = 1 if size is SMALL else 2
    deep = 14 if size is WIDE else 11          # how far the middle point hangs down
    c.hline(left + edge, right - edge, 4, GOLD)
    c.rect(left + edge, 5, right - left + 1 - edge * 2, 3, GOLD)
    for x in (left, left + 1, right, right - 1):
        c.set(x, 5, GOLD)
    if size is WIDE:
        for x in (left + 1, right - 1):        # pointed arms
            c.set(x, 4, GOLD)
            c.set(x, 6, GOLD)
    for x in range(left + edge, right - edge + 1):          # the points below
        d = abs(x - mid)
        if size is WIDE:
            if d < 6:
                c.vline(x, 8, deep - int(d), GOLD)
            elif 12 < d < 20:
                c.vline(x, 8, 11 - int(abs(d - 16)), GOLD)
        elif size is SMALL:
            if d < 2:
                c.vline(x, 8, 10 - int(d), GOLD)
            elif 4 < d < 7:
                c.set(x, 8, GOLD)
        elif d < 3:
            c.vline(x, 8, 11 - int(d), GOLD)
        elif 6 < d < 10:
            c.vline(x, 8, 9, GOLD)
    if twinkle:
        c.hline(left + edge, right - edge, 4, WHITE)
    c.hline(left + edge, right - edge, 7, WOOD_L)
    m = int(mid)
    if size is WIDE:                           # the points' shaded right sides, and a bright star in the middle
        for x, y in ((m + 6, 8), (m + 5, 9), (m + 4, 10), (m + 3, 11), (m + 2, 12), (m + 19, 8), (m + 18, 9),
                     (m + 17, 10), (m - 13, 8), (m - 14, 9), (m - 15, 10)):
            if c.get(x, y) is not None:
                c.set(x, y, WOOD_L)
        _twinkle(c, m, 8, WHITE, WHITE, 2)
        for x in (m - 16, m + 17):
            _twinkle(c, x, 7, WHITE, WHITE)
    else:
        for x in (m - 1, m + 2):
            c.set(x, 5, WOOD_L)
    outline(c)
    sparkles = ((2, 2), (29, 1), (1, 9)) if twinkle else ((3, 0), (28, 4), (30, 10))
    if size is SMALL:
        sparkles = ((5, 2), (26, 1), (5, 10)) if twinkle else ((6, 0), (26, 5), (25, 11))
    elif size is WIDE:
        sparkles = ((4, 2), (60, 1), (5, 11), (44, 14)) if twinkle else ((5, 0), (59, 4), (58, 12), (18, 14))
    for x, y in sparkles:
        c.set(x, y, WHITE)
    return c


def toy_rocket(phase):
    """The moon's mover: a toy rocket flying sideways (nose right); its body top is the surface (row 4)."""
    c = Canvas(32, 16)
    c.rect(7, 4, 16, 6, WHITE)
    c.hline(7, 22, 9, SNOW_S)
    for y, (x0, x1) in zip(range(4, 10), ((23, 24), (23, 25), (23, 26), (23, 26), (23, 25), (23, 24))):
        c.hline(x0, x1, y, RED)
    c.rect(13, 5, 3, 3, STEEL)         # window
    c.set(14, 6, WHITE)
    c.rect(7, 2, 3, 2, RED)            # fins
    c.rect(7, 10, 3, 2, RED)
    c.vline(18, 4, 9, RED)
    outline(c)
    flame = ((5, 6), (4, 7), (5, 7), (3, 6), (5, 8)) if phase == 0 else ((5, 6), (4, 6), (5, 7), (4, 8), (2, 7))
    for x, y in flame:
        c.set(x, y, GOLD)
    c.set(6 - phase, 7, RED)
    return c


def roof_ledge():
    """The rooftops' platform (round 9): a ledge of red roof tiles under a cap of snow, a gutter and icicles."""
    c = Canvas(32, 16)
    for y in range(4, 10):
        c.hline(LEFT + (1 if y > 7 else 0), RIGHT - (1 if y > 7 else 0), y, RED)
    for y in (6, 8):                   # the rows of tiles: dark scallops, staggered
        for x in range(LEFT, RIGHT + 1):
            if (x + (y // 2) * 2) % 4 == 0:
                c.set(x, y, RED_D)
        c.hline(LEFT + 1, RIGHT - 1, y + 1, RED_D) if y == 8 else None
    c.hline(LEFT, RIGHT, 4, WHITE)     # the snow on top (the surface)
    for x in range(LEFT, RIGHT + 1):
        if x % 5 in (1, 2, 3):
            c.set(x, 3, WHITE)         # lumps of snow
        if x % 6 == 2:
            c.set(x, 5, WHITE)         # snow trickling down the tiles
    c.hline(LEFT, RIGHT, 10, IRON)     # the gutter
    for x, n in ((7, 2), (12, 3), (18, 2), (23, 3)):
        c.vline(x, 11, 10 + n, SNOW_S)
        c.set(x, 10 + n, WHITE)
    outline(c)
    return c


def rainbow():
    """The clouds' platform (round 9): a short flat rainbow between two little clouds. It stays, so it's bright and
    striped."""
    c = Canvas(32, 16)
    for y, col in zip(range(4, 9), (RED, GOLD, GREEN, STEEL, PINK)):
        c.hline(LEFT, RIGHT, y, col)
    for cx in (5.5, 26.5):             # the cloudlets hold up its ends, below the stripes
        for dx, dy, r in ((0, 10, 2.6), (-2, 11.5, 2.0), (2, 11.5, 2.0)):
            disc(c, cx + dx, dy, r, WHITE)
        c.set(int(cx), 13, SNOW_S)
        c.set(int(cx) - 1, 13, SNOW_S)
    outline(c)
    return c


def starry_plank(size=NORMAL):
    """The stars' platform (round 9): a night-blue plank with a frosty top and little gold stars in it. Small
    (decision 0081): one star."""
    w, left, right = size
    c = Canvas(w, 16)
    c.rect(left, 4, right - left + 1, 5, STEEL)
    c.hline(left, right, 4, SNOW_S)
    c.hline(left, right, 8, IRON)
    for x in (8, 16, 23) if size is NORMAL else (15,):
        for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1)):
            c.set(x + dx, 6 + dy, GOLD)
        c.set(x, 6, WHITE)
    for x, y in ((12, 5), (20, 7)) if size is NORMAL else ((10, 7), (20, 5)):
        c.set(x, y, WHITE)
    outline(c)
    for x, y in ((9, 12), (19, 11), (25, 13), (14, 14)) if size is NORMAL else ((11, 12), (20, 11)):
        c.set(x, y, GOLD if x % 2 else WHITE)      # twinkles under it
    return c


def paper_plane(phase):
    """The clouds' mover (round 9): a big paper plane gliding sideways (nose right); its wing top is the surface."""
    c = Canvas(32, 16)
    c.hline(LEFT, RIGHT, 4, WHITE)     # the wing, seen edge on
    c.hline(LEFT + 1, RIGHT - 1, 5, WHITE)
    for y in range(6, 11):             # the body folds down under it, to the nose
        c.hline(LEFT + 3 + (y - 6) * 3, RIGHT - 2 - (y - 6), y, WHITE if y < 8 else SNOW_S)
    for i in range(6):                 # the fold
        c.set(LEFT + 4 + i * 3, 6 + i // 2 * 1, SNOW_S)
    c.hline(LEFT, RIGHT - 2, 6, SNOW_S)
    c.set(RIGHT - 1, 5, RED)           # a red stripe on the wing tip
    c.set(RIGHT - 2, 5, RED)
    outline(c, STEEL)
    for i, (x, y) in enumerate(((1, 5), (0, 8), (2, 10), (1, 12))):    # the swish behind it
        if (i + phase) % 2 == 0:
            c.set(x, y, WHITE)
    return c


# ------------------------------------------------------------------------------------- one-jump blocks (0081)
# The cookie's job in the places above the clouds: one jump, then it breaks. Same size (24 px, columns 4-27, the
# surface on row 4) and the same five stages as gingerbread(). Each one is drawn cracked right through.
CRACK = ((4, 16), (5, 15), (6, 14), (7, 15), (8, 16), (9, 17), (10, 16), (11, 15), (12, 14), (13, 15))


def _split(whole, spread, tip):
    """`whole` in two along CRACK, each half `spread` px out; its outer end `tip` rows up (-) or down (+)."""
    c = Canvas(32, 16)
    cuts = dict(CRACK)
    for y in range(16):
        for x in range(32):
            v = whole.get(x, y)
            if v is None or x == cuts.get(y, 15):
                continue
            side = -1 if x < cuts.get(y, 15) else 1
            c.set(x + side * spread, y + int(abs(x - 15.5) / 12 * tip), v)
    return c


def _crack(c, dark, light, branches):
    """The bold crack down the middle (with a lit edge) and its side branches; a notch out of the top."""
    for y, x in CRACK:
        if c.get(x, y) is not None:
            c.set(x, y, dark)
            if c.get(x + 1, y) is not None:
                c.set(x + 1, y, light)
    for x, y in branches:
        if c.get(x, y) is not None:
            c.set(x, y, dark)
    for x in (15, 16, 17):
        c.set(x, 4, TRANSPARENT)
    c.set(16, 5, TRANSPARENT)


def _twinkle(c, x, y, arm, mid, size=1):
    """A little four-pointed star."""
    for d in range(1, size + 1):
        for dx, dy in ((d, 0), (-d, 0), (0, d), (0, -d)):
            c.set(x + dx, y + dy, arm)
    c.set(x, y, mid)


def comet(stage):
    """The stars: a violet comet (head right, its tail streaming left), cracked through. It bursts into stardust."""
    if stage == 4:
        c = Canvas(32, 16)
        for x, y, big in ((4, 9, 1), (11, 3, 1), (17, 11, 1), (24, 4, 1), (28, 11, 1)):
            _twinkle(c, x, y, VIOLET_L, WHITE, big)
        for x, y in ((1, 3), (7, 13), (14, 7), (20, 1), (21, 14), (30, 6), (8, 6)):
            c.set(x, y, CHEESE_L if x % 2 else VIOLET_L)
        return c
    c = Canvas(32, 16)
    for y in range(4, 13):                     # the head: a lump with a flat top
        inset = (0, 0, 0, 0, 0, 1, 1, 3, 5)[y - 4]
        c.hline(14 + inset, 27 - inset, y, VIOLET)
    c.hline(LEFT, 27, 4, VIOLET_L)
    for y, x0 in ((5, 4), (6, 6), (7, 5), (8, 9), (9, 11)):     # the tail: streaks, the top one the longest
        c.hline(x0, 14, y, VIOLET_L if y % 2 else VIOLET)
    for x, y in ((19, 6), (24, 8), (20, 10)):  # pits in the head
        c.rect(x, y, 2, 2, VIOLET_D)
    c.hline(19, 22, 12, VIOLET_D)
    c.vline(27, 5, 8, VIOLET_L)
    if stage == 0:
        _crack(c, OUTLINE, WHITE, ((13, 6), (12, 7), (11, 7), (18, 8), (19, 8), (20, 9), (21, 9), (22, 8), (13, 5)))
    else:
        c = _split(c, *((1, 0), (2, 2), (3, -3))[stage - 1])
    outline(c)
    dust = {0: ((7, 11), (3, 9), (11, 13)), 1: ((6, 12), (2, 9), (11, 14), (16, 2), (25, 14)),
            2: ((15, 4), (16, 8), (14, 12), (4, 12), (28, 13)),
            3: ((15, 2), (16, 13), (2, 13), (29, 13), (9, 1), (22, 1), (14, 8))}[stage]
    for i, (x, y) in enumerate(dust):
        if stage < 2:
            c.set(x, y, VIOLET_L if i % 2 else CHEESE_L)
        else:
            _twinkle(c, x, y, VIOLET_L if i % 2 else CHEESE_L, WHITE)
    return c


def thin_ice(stage):
    """The aurora: a pane of thin, bright ice, cracked all over like a window. It shatters into splinters."""
    if stage == 4:
        c = Canvas(32, 16)
        for x, y in ((3, 6), (9, 11), (14, 4), (19, 12), (24, 7), (29, 12), (6, 2), (22, 1)):
            c.set(x, y, WHITE)
            c.set(x + 1, y + 1, CYAN)
            c.set(x, y + 1, CYAN_L)
        for x, y in ((1, 12), (12, 14), (17, 8), (27, 3)):
            c.set(x, y, CYAN)
        return c
    if stage == 3:                             # the burst: splinters fly every way
        c = Canvas(32, 16)
        for x, y, dx, dy in ((3, 6, -1, -1), (8, 3, -1, -1), (13, 8, -1, 1), (17, 3, 1, -1), (22, 8, 1, 1),
                             (27, 5, 1, -1), (5, 11, -1, 1), (27, 11, 1, 1)):
            for i in range(3):
                c.set(x + dx * i, y + dy * i, (CYAN, CYAN_L, WHITE)[i])
                c.set(x + dx * i + 1, y + dy * i, CYAN)
        outline(c)
        for x, y in ((15, 0), (11, 13), (20, 13), (0, 2), (31, 1)):
            c.set(x, y, WHITE)
        return c
    c = Canvas(32, 16)
    for x in range(LEFT, RIGHT + 1):           # a thin pane with a ragged lower edge
        depth = (7, 7, 8, 8, 7, 6, 7, 8, 9, 8, 7, 7)[(x - LEFT) % 12]
        c.vline(x, 4, depth, CYAN)
        c.set(x, 4, WHITE)
        if x % 5 == 0:
            c.set(x, 5, CYAN_L)
            c.set(x + 1, 6, CYAN_L) if x < RIGHT else None
    if stage == 0:
        _crack(c, OUTLINE, WHITE, ((14, 5), (13, 5), (12, 6), (11, 7), (17, 7), (18, 6), (19, 5), (20, 5), (21, 6),
                                   (22, 7), (8, 4), (8, 5), (9, 6), (9, 7), (25, 4), (24, 5), (24, 6), (25, 7)))
    elif stage == 1:
        c = _split(c, 1, 0)
        for x, y in ((8, 4), (8, 5), (9, 6), (9, 7), (9, 8), (24, 4), (23, 5), (23, 6), (24, 7), (24, 8)):
            c.set(x, y, TRANSPARENT)
    else:                                      # four pieces tumbling, the middle ones lowest
        src, c = c, Canvas(32, 16)
        for x in range(LEFT, RIGHT + 1):
            piece = (x - LEFT) // 6
            for y in range(4, 10):
                v = src.get(x, y)
                if v is not None and (x - LEFT) % 6 != 5:
                    slope = (x - LEFT) % 6 * (-1, 1, -1, 1)[piece] // 2
                    c.set(x + (-2, -1, 1, 2)[piece], y + (2, 3, 5, 1)[piece] + slope, v)
    outline(c)
    for x, y in {0: ((10, 11), (19, 12)), 1: ((9, 12), (16, 11), (23, 13)), 2: ((12, 2), (18, 1), (25, 13))}[stage]:
        c.set(x, y, CYAN_L)
    return c


def moon_cheese(stage):
    """The moon: a crumbly slab of moon cheese, full of holes. It crumbles and drifts down as dust."""
    if stage == 4:
        c = Canvas(32, 16)
        for i in range(28):                    # fine dust, scattered evenly
            c.set(2 + i % 7 * 4 + (i * i * 3 + i) % 4, 1 + i // 7 * 4 + (i * 5 + i // 3) % 4,
                  (CHEESE, CHEESE_L, CHEESE_D)[i % 3])
        return c
    if stage == 3:                             # crumbling: it comes apart in lumps where it is
        c = Canvas(32, 16)
        for x, y, r in ((3, 4, 3), (9, 6, 4), (15, 3, 3), (20, 7, 4), (26, 4, 3), (6, 10, 3), (14, 10, 4), (24, 11, 3)):
            c.rect(x, y, r, r - 1, CHEESE)
            c.hline(x, x + r - 1, y, CHEESE_L)
            c.set(x + r - 1, y + r - 2, CHEESE_D)
        outline(c)
        for x, y in ((1, 1), (12, 1), (19, 1), (30, 2), (1, 14), (11, 15), (21, 14), (30, 14)):
            c.set(x, y, CHEESE_L)
        return c
    if stage == 2:                             # smaller lumps, sinking apart
        c = Canvas(32, 16)
        for x, y in ((3, 6), (8, 3), (13, 8), (18, 4), (24, 7), (28, 3), (6, 11), (16, 12), (22, 12), (28, 11)):
            c.rect(x, y, 2, 2, CHEESE)
            c.set(x, y, CHEESE_L)
            c.set(x + 1, y + 1, CHEESE_D)
        for x, y in ((1, 2), (5, 14), (11, 6), (11, 13), (15, 2), (21, 9), (26, 14), (30, 8), (21, 1)):
            c.set(x, y, CHEESE_L if x % 2 else CHEESE_D)
        return c
    c = Canvas(32, 16)
    for x in range(LEFT, RIGHT + 1):           # a slab with a crumbling lower edge
        depth = (9, 10, 11, 11, 10, 12, 11, 10)[(x - LEFT) % 8]
        if x in (LEFT, RIGHT):
            depth = 8
        c.vline(x, 4, depth, CHEESE)
        c.set(x, depth, CHEESE_D)
    c.hline(LEFT, RIGHT, 4, CHEESE_L)
    for x, y, w, h in ((7, 6, 3, 3), (20, 6, 2, 2), (23, 7, 3, 3), (12, 8, 2, 2)):     # holes
        c.rect(x, y, w, h, CHEESE_D)
        c.hline(x, x + w - 1, y + h - 1, CHEESE_L)
    if stage == 0:
        _crack(c, OUTLINE, CHEESE_L, ((14, 7), (13, 6), (12, 6), (11, 5), (18, 8), (19, 9), (20, 9), (21, 10)))
        for x, y in ((5, 4), (4, 4), (4, 5), (27, 4), (26, 4)):     # corners already crumbled off
            c.set(x, y, TRANSPARENT)
    else:
        c = _split(c, 1, 0)
    outline(c)
    for x, y in ((8, 13), (15, 14), (21, 13)) if stage == 0 else ((7, 14), (12, 14), (16, 13), (20, 15), (25, 13)):
        c.set(x, y, CHEESE_L)
    return c


def glass_star(stage):
    """The North Star: a star ornament of thin pink glass (the solid stars are gold). It pops into sparkles."""
    if stage == 4:
        c = Canvas(32, 16)
        for x, y in ((3, 5), (28, 9), (15, 13)):
            _twinkle(c, x, y, ROSE_L, WHITE)
        for x, y in ((9, 2), (21, 3), (8, 12), (23, 13), (15, 6), (1, 12), (30, 2), (12, 9)):
            c.set(x, y, WHITE if x % 2 else CHEESE_L)
        return c
    if stage in (2, 3):                        # a ring of sparkles, spreading; no halves: it just pops
        c = Canvas(32, 16)
        ring = ((4, 4), (10, 2), (16, 2), (22, 2), (28, 5), (25, 12), (16, 13), (7, 12)) if stage == 2 else \
               ((7, 5), (12, 3), (19, 3), (24, 5), (22, 10), (16, 12), (9, 10))
        for i, (x, y) in enumerate(ring):
            _twinkle(c, x, y, (ROSE, CHEESE_L, ROSE_L)[i % 3], WHITE, 2 if stage == 3 and i % 2 == 0 else 1)
        if stage == 3:                         # splinters of glass inside it
            for x, y in ((14, 7), (17, 8), (12, 8), (19, 6)):
                c.rect(x, y, 2, 1, ROSE)
        return c
    c = Canvas(32, 16)
    for x in range(LEFT, RIGHT + 1):           # the gold star's shape, hollow: rosy edges, light glass inside
        d = abs(x - 15.5)
        depth = 12 - int(d) if d < 4 else (9 if 6 < d < 10 else (7 if d < 11 else 6))
        c.vline(x, 4, depth, ROSE_L)
        c.set(x, depth, ROSE_D)
        c.set(x, depth - 1, ROSE)
    c.hline(LEFT, RIGHT, 4, ROSE)
    for x, y in ((7, 5), (8, 5), (6, 6), (20, 5), (21, 5)):     # the shine on the glass
        c.set(x, y, WHITE)
    if stage == 0:
        _crack(c, OUTLINE, WHITE, ((14, 5), (13, 5), (12, 6), (11, 6), (10, 7), (17, 7), (18, 6), (19, 6), (20, 7),
                                   (21, 7), (22, 8)))
    else:
        c = _split(c, 1, 0)
    outline(c, ROSE_D if stage else OUTLINE)
    for x, y in ((6, 12), (25, 12)) if stage == 0 else ((5, 12), (26, 12), (15, 1), (2, 2), (29, 2)):
        c.set(x, y, WHITE)
    return c


def make_platforms(previews):
    frames = [shelf(False), shelf(True), gingerbread(0), gingerbread(1), gingerbread(2), gingerbread(3),
              gingerbread(4), toy_train(0), toy_train(1), flying_sled(0), flying_sled(1), floor_board(),
              ice_shelf(), moon_rock(), star_platform(False), star_platform(True), toy_rocket(0), toy_rocket(1),
              roof_ledge(), rainbow(), starry_plank(), paper_plane(0), paper_plane(1),
              starry_plank(SMALL), ice_shelf(SMALL), *halves(ice_shelf(WIDE)), moon_rock(SMALL),
              *halves(moon_rock(WIDE)), star_platform(False, SMALL), star_platform(True, SMALL),
              *halves(star_platform(False, WIDE)), *halves(star_platform(True, WIDE))]
    save_sprite(sheet(frames, 32, 16), "climb_platforms", PLAT, previews)
    breaks = [block(stage) for block in (comet, thin_ice, moon_cheese, glass_star) for stage in range(5)]
    save_sprite(sheet(breaks, 32, 16), "climb_breaks", BREAKS, previews)


def jack(popped):
    """Jack-in-the-box: a red and gold box (rows 25-31) and, popped, a jester's head on a spring."""
    c = Canvas(16, 32)
    c.rect(3, 25, 10, 7, RED)
    c.rect(3, 25, 10, 1, GOLD)
    c.vline(7, 26, 31, GOLD)
    c.vline(8, 26, 31, GOLD)
    c.set(5, 28, GOLD)
    c.set(10, 29, GOLD)
    c.hline(3, 12, 31, RED_D)
    if not popped:
        c.rect(2, 23, 12, 2, GREEN)   # the shut lid
        c.hline(2, 13, 24, GREEN_D)
        c.set(13, 27, WOOD_L)         # the crank
        c.set(14, 26, WOOD_L)
    else:
        c.rect(1, 18, 2, 6, GREEN)    # the lid, flung open to the left
        c.vline(2, 18, 23, GREEN_D)
        for i, y in enumerate(range(15, 25)):   # the spring
            c.set(6 + (i % 2) * 3, y, STEEL)
            c.set(7 + (i % 2), y, WHITE if i % 2 else STEEL)
        disc(c, 8, 10, 3.6, SKIN)     # the jester's head
        c.set(7, 10, OUTLINE)
        c.set(9, 10, OUTLINE)
        c.set(8, 12, RED)
        c.hline(4, 12, 6, PINK)       # a two-pointed hat
        c.rect(4, 4, 2, 2, PINK)
        c.rect(11, 4, 2, 2, GREEN)
        c.hline(5, 11, 14, WHITE)     # ruff
    outline(c)
    return c


def make_spring(previews):
    save_sprite(sheet([jack(False), jack(True)], 16, 32), "climb_spring", PLAT, previews)


# ---------------------------------------------------------------------------------------------- fx
def reindeer(frame):
    """A flying reindeer seen from the side, legs tucked or stretched, a gold harness to hang on to."""
    c = Canvas(32, 32)
    # Body.
    for x in range(6, 24):
        for y in range(12, 20):
            dx = (x - 15) / 9.5
            dy = (y - 16) / 4.2
            if dx * dx + dy * dy <= 1:
                c.set(x, y, FUR)
    c.hline(9, 22, 19, FUR_D)
    c.hline(10, 21, 18, FUR_L)         # belly
    # Neck and head (facing right).
    c.rect(21, 8, 4, 6, FUR)
    disc(c, 25, 8, 3.5, FUR)
    c.rect(26, 8, 4, 3, FUR_L)         # muzzle
    c.set(30, 8, NOSE)
    c.set(30, 9, NOSE)
    c.set(29, 8, NOSE)
    c.set(25, 7, OUTLINE)              # eye
    c.set(23, 5, FUR_D)                # ear
    c.set(22, 5, FUR_D)
    # Antlers.
    for x, y in ((24, 4), (24, 3), (23, 2), (25, 2), (22, 1), (26, 1), (27, 3), (28, 2), (21, 3)):
        c.set(x, y, ANTLER)
    # Tail.
    c.set(5, 13, CREAM)
    c.set(4, 12, CREAM)
    # Legs.
    if frame >= 2:
        # Round 9: standing on a shelf, waiting for you: four straight legs, hooves on row 24.
        for x in (9, 12, 19, 22):
            c.vline(x, 19, 23, FUR_D)
            c.set(x, 24, OUTLINE)
    elif frame == 0:
        legs = ((9, 20, -1), (12, 20, -1), (19, 20, 1), (22, 19, 1))
        for x, y, d in legs:
            for i in range(5):
                c.set(x + d * (i // 2), y + i, FUR_D)
    else:
        legs = ((8, 19), (11, 20), (19, 20), (22, 19))
        for x, y in legs:
            for i in range(4):
                c.set(x - i, y + i // 2 + 1, FUR_D)
    # Harness and bells.
    c.vline(15, 12, 20, GOLD)
    c.vline(16, 12, 20, RED)
    c.set(15, 21, GOLD)
    c.set(16, 22, GOLD)                # the strap you hang on to
    c.set(15, 23, GOLD)
    c.set(16, 24, GOLD)
    c.set(13, 14, GOLD)
    c.set(18, 14, GOLD)
    if frame == 3:
        # A nod: the head and antlers dip a pixel.
        head = [(x, y, c.get(x, y)) for y in range(0, 12) for x in range(20, 32) if c.get(x, y) is not None]
        for x, y, _ in head:
            c.set(x, y, None)
        for x, y, v in head:
            c.set(x, y + 1, v)
        c.rect(21, 8, 4, 5, FUR)       # (the neck stays joined)
    outline(c)
    # Sparkle trail behind (flying only).
    for i, (x, y) in enumerate(((1, 18), (3, 22), (0, 25), (2, 15))):
        if frame < 2 and (i + frame) % 2 == 0:
            c.set(x, y, rgb("#fff080"))
    return c


def make_fx(previews):
    save_sprite(sheet([reindeer(0), reindeer(1), reindeer(2), reindeer(3)], 32, 32), "climb_reindeer", FX,
                previews)


# ---------------------------------------------------------------------------------------------- backgrounds
def save_bg(c, name, previews):
    n = len(c.colors())
    if n > 15:
        sys.exit(f"{name}: {n} colours, max 15")
    c.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=8)
    write_json(os.path.join(OUT, name + ".json"), '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_4_auto"\n}')
    tiles = set()
    flips = 0
    for ty in range(0, c.h, 8):
        for tx in range(0, c.w, 8):
            t = tuple(c.get(tx + x, ty + y) for y in range(8) for x in range(8))
            hf = tuple(c.get(tx + 7 - x, ty + y) for y in range(8) for x in range(8))
            vf = tuple(c.get(tx + x, ty + 7 - y) for y in range(8) for x in range(8))
            hv = tuple(c.get(tx + 7 - x, ty + 7 - y) for y in range(8) for x in range(8))
            if t in tiles or hf in tiles or vf in tiles or hv in tiles:
                flips += 1
                tiles.add(t)
                continue
            tiles.add(t)
    print(f"  {name}: {n} colours, about {len(tiles) - flips if flips < len(tiles) else len(tiles)} unique tiles")
    previews.append((name, c))


def fill(c, col):
    c.rect(0, 0, c.w, c.h, col)


def dither_band(c, y0, y1, top, bottom):
    """A vertical blend from `top` to `bottom` between rows y0 and y1 with an ordered 4x4 dither."""
    bayer = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))
    for y in range(y0, y1):
        t = (y - y0) / max(1, y1 - y0) * 16
        for x in range(c.w):
            c.set(x, y, bottom if bayer[y % 4][x % 4] < t else top)


# Backdrops are kept dim and low in contrast, so the bright, outlined platforms in front read clearly.
def bg_shop(previews):
    """The toy workshop's back wall: dark wooden planks, two rows of big shelves full of toys, lanterns."""
    plank = rgb("#4a2c22")
    plank_l = rgb("#58362a")
    seam = rgb("#341c18")
    shelf = rgb("#553222")
    shelf_d = rgb("#40241c")
    t_red = rgb("#683030")
    t_green = rgb("#30503a")
    t_blue = rgb("#303c64")
    t_gold = rgb("#786034")
    t_cream = rgb("#7c6a58")
    glow = rgb("#a88050")
    win = rgb("#283058")
    win_l = rgb("#8898c0")
    c = Canvas(256, 256)
    fill(c, plank)
    for x in range(0, 256, 16):
        c.vline(x, 0, 255, seam)
        c.vline(x + 8, 0, 255, plank_l)
    # Two big shelves per 256 rows (every 128), each with toys standing on it.
    rnd = random.Random(21)
    for base in (60, 188):
        c.rect(0, base, 256, 3, shelf)
        c.hline(0, 255, base + 3, shelf_d)
        for bx in range(12, 256, 48):
            c.rect(bx, base + 7, 3, 8, shelf_d)
        x = 4
        while x < 240:
            kind = rnd.randrange(5)
            if kind == 0:      # blocks
                for i in range(3):
                    col = (t_red, t_blue, t_green)[(i + x) % 3]
                    c.rect(x + i * 8, base - 8, 8, 8, col)
                    c.rect(x + i * 8 + 2, base - 6, 4, 4, t_cream)
                c.rect(x + 4, base - 16, 8, 8, t_gold)
                x += 30
            elif kind == 1:    # teddy bear
                disc(c, x + 8, base - 5, 5, t_gold)
                disc(c, x + 8, base - 13, 4, t_gold)
                disc(c, x + 4, base - 17, 1.6, t_gold)
                disc(c, x + 12, base - 17, 1.6, t_gold)
                c.set(x + 7, base - 14, seam)
                c.set(x + 9, base - 14, seam)
                x += 22
            elif kind == 2:    # drum
                c.rect(x, base - 10, 14, 10, t_red)
                for i in range(0, 14, 4):
                    c.set(x + i, base - 7, t_cream)
                    c.set(x + i + 1, base - 5, t_cream)
                c.hline(x, x + 13, base - 11, t_cream)
                c.hline(x, x + 13, base - 1, t_gold)
                x += 20
            elif kind == 3:    # rocking horse
                c.rect(x + 3, base - 12, 12, 5, t_cream)
                c.rect(x + 13, base - 18, 4, 7, t_cream)
                c.rect(x + 15, base - 19, 4, 3, t_cream)
                c.vline(x + 4, base - 7, base - 3, t_cream)
                c.vline(x + 13, base - 7, base - 3, t_cream)
                for i in range(18):
                    c.set(x + i, base - 2 + (1 if i < 3 or i > 14 else 0) - 1, t_red)
                x += 24
            else:              # ball
                disc(c, x + 6, base - 6, 6, t_blue)
                c.hline(x, x + 12, base - 6, t_gold)
                x += 16
            x += rnd.randrange(4, 12)
    # A round window with snow outside, and a hanging lantern, between the shelves.
    for wx, wy in ((52, 112), (180, 240)):
        disc(c, wx, wy % 256, 16, shelf_d)
        disc(c, wx, wy % 256, 13, win)
        for i in range(10):
            c.set(wx - 9 + rnd.randrange(18), wy % 256 - 9 + rnd.randrange(18), win_l)
        c.hline(wx - 13, wx + 13, wy % 256, shelf_d)
        c.vline(wx, wy % 256 - 13, wy % 256 + 13, shelf_d)
    for lx, ly in ((150, 96), (24, 224)):
        c.vline(lx, ly - 24, ly - 6, seam)
        c.rect(lx - 3, ly - 6, 7, 9, glow)
        c.hline(lx - 4, lx + 4, ly - 7, seam)
        c.hline(lx - 4, lx + 4, ly + 3, seam)
    save_bg(c, "climb_bg_shop", previews)


def bg_roofs(previews):
    """Above the workshop: the town's snowy rooftops at night, a hillside of houses stacked one row behind the
    next (each row's walls run down behind the roofs of the row in front), lit windows, smoking chimneys."""
    sky = rgb("#1c2048")
    roof = rgb("#7c84ac")
    roof_s = rgb("#565c88")
    wall = rgb("#302a54")
    wall_d = rgb("#221e44")
    lit = rgb("#a88a48")
    lit_d = rgb("#6c5434")
    brick = rgb("#5c3444")
    smoke = rgb("#4a5080")
    star = rgb("#a0a8d8")
    c = Canvas(256, 256)
    fill(c, sky)
    rnd = random.Random(7)
    for i in range(30):
        c.set(rnd.randrange(256), rnd.randrange(256), star)
    # Four rows of houses, 64 rows apart, drawn from the back (top) row to the front so each row's roofs cover
    # the walls of the row behind. The top row is drawn twice (at -64 too) so the picture tiles top to bottom.
    for row in (-1, 0, 1, 2, 3):
        base = row * 64 + 60
        r = row % 4
        x = (r * 24) % 48 - 48
        while x < 256 + 48:
            w = 32 if (x // 16 + r) % 3 else 48
            lift = 8 if (x // 16 + r) % 2 else 0     # neighbours stand at different heights up the hill
            top = base - lift - (22 if w == 32 else 30)
            eave = base - lift - 10
            for xx in range(x + 2, x + w - 2):
                for y in range(eave, base + 40):
                    c.set(xx % 256, y % 256, wall)
                c.set(xx % 256, (base + 40) % 256, wall_d)
            for wx in range(x + 8, x + w - 8, 16):
                for k, wy in enumerate((eave + 4, eave + 24)):
                    col = lit if (wx // 16 + r + k) % 4 else lit_d
                    for yy in range(wy, wy + 6):
                        for xx in range(wx, wx + 6):
                            c.set(xx % 256, yy % 256, col)
                    for yy in range(wy, wy + 6):
                        c.set((wx + 3) % 256, yy % 256, wall_d)
            peak = x + w // 2
            for y in range(top, eave + 1):
                t = (y - top) / (eave - top)
                l = int(peak - (w // 2 + 2) * t)
                rr = int(peak + (w // 2 + 2) * t)
                for xx in range(l, rr + 1):
                    c.set(xx % 256, y % 256, roof if xx <= peak else roof_s)
            cx = x + w - 10
            for yy in range(top + 2, top + 10):
                for xx in range(cx, cx + 4):
                    if c.get(xx % 256, yy % 256) != roof:
                        c.set(xx % 256, yy % 256, brick)
            for xx in range(cx, cx + 4):
                c.set(xx % 256, (top + 1) % 256, roof)
            for dx, dy in ((1, -2), (2, -4), (1, -6), (3, -8)):
                c.set((cx + dx) % 256, (top + dy) % 256, smoke)
            x += w
    save_bg(c, "climb_bg_roofs", previews)


def bg_clouds(previews):
    """Up in the clouds: a deep blue night with soft banks of cloud drifting past."""
    sky = rgb("#203878")
    sky_d = rgb("#1a2c64")
    cl = rgb("#5870b0")
    cl_l = rgb("#7890c8")
    cl_d = rgb("#40589a")
    star = rgb("#b8c8f0")
    c = Canvas(256, 256)
    fill(c, sky)
    rnd = random.Random(3)
    for i in range(24):
        c.set(rnd.randrange(256), rnd.randrange(256), star)
    banks = [(30, 40), (150, 70), (90, 120), (220, 160), (40, 200), (170, 236)]
    for bx, by in banks:
        for dx0, dy0, r in ((-20, 4, 9), (-8, -2, 12), (8, 0, 11), (22, 5, 8), (0, 8, 10)):
            for dy in range(-r - 1, r + 2):
                for dx in range(-r - 1, r + 2):
                    if (dx + 0.5) ** 2 + (dy + 0.5) ** 2 <= r * r:
                        c.set((bx + dx0 + dx) % 256, (by + dy0 + dy) % 256, cl)
    # Light along the top edges, shade along the bottoms.
    edits = []
    for y in range(256):
        for x in range(256):
            if c.get(x, y) != cl:
                continue
            if c.get((x - 1) % 256, (y - 2) % 256) not in (cl, cl_l, cl_d):
                edits.append((x, y, cl_l))
            elif c.get(x, (y + 2) % 256) not in (cl, cl_l, cl_d):
                edits.append((x, y, cl_d))
    for x, y, col in edits:
        c.set(x, y, col)
    save_bg(c, "climb_bg_clouds", previews)


def bg_stars(previews):
    """Among the stars: indigo night, big and small stars, a ribbon of northern lights and the moon."""
    sky = rgb("#100c30")
    sky_l = rgb("#181640")
    aur = rgb("#1c5850")
    aur_l = rgb("#2c8068")
    s1 = rgb("#f8f0c0")
    s2 = rgb("#a8a8d8")
    s3 = rgb("#606098")
    moon = rgb("#f0e8c0")
    moon_s = rgb("#c8c098")
    c = Canvas(256, 256)
    fill(c, sky)
    # Northern lights: a soft wavy ribbon.
    for x in range(256):
        y0 = 150 + int(10 * math.sin(x * 2 * math.pi / 128)) + int(4 * math.sin(x * 2 * math.pi / 64))
        for y in range(y0, y0 + 12):
            if (x + y) % 2 == 0 or 3 < y - y0 < 8:
                c.set(x, y % 256, aur_l if 4 < y - y0 < 7 else aur)
    rnd = random.Random(11)
    for i in range(70):
        x, y = rnd.randrange(256), rnd.randrange(256)
        col = (s1, s2, s3, s3)[i % 4]
        c.set(x, y, col)
        if i % 9 == 0:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                c.set((x + dx) % 256, (y + dy) % 256, s2)
    disc(c, 200, 52, 11, moon)
    disc(c, 203, 55, 7, moon_s)
    disc(c, 205, 48, 10, None)
    for y in range(36, 70):            # the crescent's bite is the sky again
        for x in range(186, 220):
            if c.get(x, y) is None:
                c.set(x, y, sky)
    save_bg(c, "climb_bg_stars", previews)


def bg_aurora(previews):
    """Above the stars: the northern lights, green and violet curtains of light rippling down the sky."""
    sky = rgb("#081c2c")
    sky_l = rgb("#0c2638")
    g_d = rgb("#145040")
    g = rgb("#20785a")
    g_l = rgb("#48b080")
    v_d = rgb("#302050")
    v = rgb("#503878")
    star = rgb("#a8c8d8")
    star_d = rgb("#507080")
    c = Canvas(256, 256)
    fill(c, sky)
    for y in range(0, 256, 2):
        for x in range((y // 2) % 2, 256, 4):
            c.set(x, y, sky_l)
    rnd = random.Random(29)
    for i in range(40):
        c.set(rnd.randrange(256), rnd.randrange(256), star if i % 3 else star_d)
    # Curtains: wavy bands running top to bottom (each repeats every 256 rows), made of vertical rays.
    for x0, col_d, col, col_l, w in ((40, g_d, g, g_l, 34), (150, v_d, v, None, 26), (214, g_d, g, g_l, 22)):
        for y in range(256):
            cx = x0 + 14 * math.sin(y * 2 * math.pi / 256) + 5 * math.sin(y * 2 * math.pi / 64)
            for x in range(int(cx - w / 2), int(cx + w / 2)):
                d = abs(x - cx) / (w / 2)
                ray = (x // 3) % 2 == 0
                if d < 0.35 and col_l is not None and ray:
                    c.set(x % 256, y, col_l)
                elif d < 0.7 and (ray or d < 0.5):
                    c.set(x % 256, y, col)
                elif (x + y) % 2 == 0:
                    c.set(x % 256, y, col_d)
    save_bg(c, "climb_bg_aurora", previews)


def bg_moon(previews):
    """Near the moon: its big cratered face drifting past, little moon rocks and stars."""
    sky = rgb("#0c0c24")
    star = rgb("#c8c8e8")
    star_d = rgb("#585880")
    moon = rgb("#a8a8b8")
    moon_l = rgb("#c8c8d0")
    moon_d = rgb("#787890")
    crater = rgb("#606078")
    rock = rgb("#484860")
    c = Canvas(256, 256)
    fill(c, sky)
    rnd = random.Random(41)
    for i in range(60):
        c.set(rnd.randrange(256), rnd.randrange(256), star if i % 4 == 0 else star_d)
    # The moon, big and low in contrast, at the left; it repeats every 256 rows like the rest.
    mx, my, r = 70, 120, 52
    for y in range(my - r - 1, my + r + 2):
        for x in range(mx - r - 1, mx + r + 2):
            d = math.hypot(x + 0.5 - mx, y + 0.5 - my)
            if d <= r:
                lit = (x - mx) + (y - my) < -r * 0.6
                shade = (x - mx) + (y - my) > r * 0.7
                c.set(x, y % 256, moon_l if lit else (moon_d if shade else moon))
    for cx, cy, cr in ((52, 100, 9), (88, 132, 12), (60, 150, 6), (95, 96, 5), (40, 128, 4), (78, 160, 4)):
        for y in range(cy - cr - 1, cy + cr + 2):
            for x in range(cx - cr - 1, cx + cr + 2):
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                if d <= cr:
                    c.set(x, y, crater if d > cr - 1.5 or (x - cx) + (y - cy) < 0 else moon_d)
    # Little moon rocks floating by.
    for bx, by, br in ((190, 40, 5), (220, 150, 4), (170, 210, 6), (140, 20, 3), (236, 90, 3)):
        for y in range(by - br - 1, by + br + 2):
            for x in range(bx - br - 1, bx + br + 2):
                if math.hypot(x + 0.5 - bx, y + 0.5 - by) <= br:
                    c.set(x % 256, y % 256, rock if (x - bx) + (y - by) > 0 else moon_d)
    save_bg(c, "climb_bg_moon", previews)


def bg_north(previews):
    """The North Star: the brightest star of all with long rays, and the little stars round it."""
    sky = rgb("#0c0820")
    sky_l = rgb("#141030")
    ray = rgb("#383060")
    ray_l = rgb("#6c5c90")
    glow = rgb("#c8b068")
    core = rgb("#f8f0c0")
    s1 = rgb("#e8e0b0")
    s2 = rgb("#8888b8")
    c = Canvas(256, 256)
    fill(c, sky)
    # A soft glow round where the star is.
    sx, sy = 168, 96
    for y in range(256):
        for x in range(256):
            d = math.hypot(x - sx, y - sy)
            if d < 70 and (x + y) % 2 == 0 and (d < 45 or (x // 2 + y // 2) % 2 == 0):
                c.set(x, y, sky_l)
    # Long rays: four big ones and four small ones.
    for k in range(8):
        a = k * math.pi / 4
        length = 90 if k % 2 == 0 else 36
        for i in range(length):
            w = max(0, 3 - i * 3 // length)
            for o in range(-w, w + 1):
                x = int(sx + math.cos(a) * i - math.sin(a) * o)
                y = int(sy + math.sin(a) * i + math.cos(a) * o)
                c.set(x % 256, y % 256, ray_l if o == 0 and i < length * 2 // 3 else ray)
    disc(c, sx, sy, 7, glow)
    disc(c, sx, sy, 4, core)
    rnd = random.Random(53)
    for i in range(55):
        x, y = rnd.randrange(256), rnd.randrange(256)
        if math.hypot(x - sx, y - sy) < 12:
            continue
        c.set(x, y, s1 if i % 5 == 0 else s2)
        if i % 11 == 0:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                c.set((x + dx) % 256, (y + dy) % 256, s2)
    save_bg(c, "climb_bg_north", previews)


def bg_frame(previews):
    """The side panels round the 144 px playfield (screen columns 48..191): dark wood, a gold edge and a candy-cane
    strip next to the playfield. Gold-framed plaques hold the numbers (the game writes the headers over the wood
    above them): left, the height (rows 20-44) and the next ornament (rows 68-104); right, the best (rows 20-56),
    and under it a gold star. The middle is see-through."""
    wood = rgb("#3a2018")
    wood_l = rgb("#4c2c20")
    grain = rgb("#2c1610")
    gold = rgb("#c89838")
    gold_l = rgb("#f0d070")
    cane_r = rgb("#d03838")
    cane_w = rgb("#f0f0f0")
    plaque = rgb("#203050")
    plaque_l = rgb("#304878")
    holly = rgb("#2a8040")
    berry = rgb("#e04040")
    c = Canvas(256, 256)
    # The screen is the image's top-left 240x160 (the game puts the background there).
    for side in (0, 1):
        x0 = 0 if side == 0 else 197        # the wood: 43 px wide
        c.rect(x0, 0, 43, 160, wood)
        for x in range(x0 + 4, x0 + 43, 8):
            c.vline(x, 0, 159, wood_l)
        for y in range(5, 160, 16):
            o = (y // 16 % 2) * 8
            c.hline(x0 + 2 + o, x0 + 6 + o, y, grain)
            c.hline(x0 + 18 + o, x0 + 22 + o, y + 8, grain)
        # Gold edge and the candy-cane strip (4 px, stripes repeating every 8 rows) next to the playfield.
        c.vline(43 if side == 0 else 196, 0, 159, gold)
        sx = 44 if side == 0 else 192
        for y in range(160):
            for i in range(4):
                c.set(sx + i, y, cane_r if (y + i * (1 if side == 0 else -1)) % 8 < 4 else cane_w)
        plaques = ((20, 25), (68, 37)) if side == 0 else ((20, 37),)
        for py0, ph in plaques:
            c.rect(x0 + 1, py0, 42, ph, gold)
            c.rect(x0 + 2, py0 + 1, 40, ph - 2, plaque)
            c.hline(x0 + 2, x0 + 41, py0 + 1, plaque_l)
        # Holly sprigs.
        for hy in ((56, 116, 150) if side == 0 else (64, 150)):
            hx = x0 + 21
            for dx, dy in ((-6, 0), (-5, -1), (-4, -1), (-3, 0), (3, 0), (4, -1), (5, -1), (6, 0), (-5, 1),
                           (-4, 1), (4, 1), (5, 1), (-2, 0), (2, 0)):
                c.set(hx + dx, hy + dy, holly)
            for dx, dy in ((-1, -1), (1, -1), (0, 0)):
                c.set(hx + dx, hy + dy, berry)
    # The right panel's gold star (the top of the climb).
    sx, sy = 197 + 21, 106
    pts = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        r = 17 if i % 2 == 0 else 7
        pts.append((sx + r * math.cos(a), sy + r * math.sin(a)))
    for y in range(sy - 18, sy + 18):
        for x in range(sx - 18, sx + 18):
            inside = False
            j = len(pts) - 1
            for i in range(len(pts)):
                xi, yi = pts[i]
                xj, yj = pts[j]
                if (yi > y + 0.5) != (yj > y + 0.5) and x + 0.5 < (xj - xi) * (y + 0.5 - yi) / (yj - yi) + xi:
                    inside = not inside
                j = i
            if inside:
                c.set(x, y, gold_l if x <= sx and y <= sy + 2 else gold)
    for x, y in ((sx - 22, sy - 14), (sx + 20, sy - 18), (sx + 17, sy + 16), (sx - 18, sy + 18)):
        c.set(x, y, gold_l)
    save_bg(c, "climb_frame", previews)


def main():
    os.makedirs(OUT, exist_ok=True)
    previews = []
    make_platforms(previews)
    make_spring(previews)
    make_fx(previews)
    bg_frame(previews)
    bg_shop(previews)
    bg_roofs(previews)
    bg_clouds(previews)
    bg_stars(previews)
    bg_aurora(previews)
    bg_moon(previews)
    bg_north(previews)
    if len(sys.argv) > 1:
        os.makedirs(sys.argv[1], exist_ok=True)
        sheets = [cv for name, cv in previews if hasattr(cv, "frame_h")]
        width = max(cv.w * (cv.h // cv.frame_h) + cv.h // cv.frame_h for cv in sheets)
        overview = Canvas(width, sum(cv.frame_h + 2 for cv in sheets))
        oy = 0
        for cv in sheets:
            for i in range(cv.h // cv.frame_h):
                for y in range(cv.frame_h):
                    for x in range(cv.w):
                        overview.set(i * (cv.w + 1) + x, oy + y, cv.get(x, i * cv.frame_h + y))
            oy += cv.frame_h + 2
        save_png(os.path.join(sys.argv[1], "climb_sprites.png"), overview, scale=4)
        for name, cv in previews:
            if not hasattr(cv, "frame_h"):
                save_png(os.path.join(sys.argv[1], name + ".png"), cv, scale=2)
    print(f"Wrote Star Climb art to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
