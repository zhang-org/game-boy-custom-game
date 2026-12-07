"""Generates the Snow Dash art in gba/graphics/sled/.

    python3 tools/art/make_sled.py [preview_dir]

Files (all names start with sled_ because Butano asset names are global):
  sled_hill.bmp       Background, 256x768 (three 256x256 maps). First the snowy slope (it repeats vertically, so the
                      game scrolls it forever), then the pieces of the forest banks: forest, clearings, a path in, a
                      path out, open snow. The game builds both banks from them as you ride (decision 0069).
  sled_sled.bmp       32x32 sprite, 3 frames: straight, lean left, lean right.
                      The rider (the character's FRAME_SIT) is drawn on top of it.
  sled_obstacles.bmp  32x32 sprite, 11 frames: pine, snowy pine, rock, two rocks, snowman, then (stage 4, looks
                      only) bush, snowy shrub, stump (tree-sized), round boulder, flat rock, snowy rock
                      (rock-sized). Every obstacle stands on the same spot (its "foot" is at row 27).
  sled_present.bmp    16x16 sprite, 3 frames: red, green and blue presents.
  sled_fx.bmp         16x16 sprite, 3 frames: big sparkle, small sparkle, crash star.
  sled_puff.bmp       8x8 sprite, 3 frames: snow spray puffs (big to small).
  sled_track.bmp      32x8 sprite, 3 frames: runner tracks straight, drifting left, drifting right.
  sled_course.bmp     32x32 sprite, 5 frames: red gate, blue gate, log (left half), log (right half),
                      the sled's shadow (while it flies off a ramp). sled_fx, sled_puff and sled_track share its
                      palette.
  sled_ramp.bmp       64x32 sprite, 4 frames: the snow ramp, the big shared ramp's left and right halves, the small
                      ramp (same palette as sled_course).
  sled_banner.bmp     64x32 sprite, 2 frames: the finish banner's left and right halves.
  sled_wipeout.bmp    64x32 sprite, 3 frames: the left, middle and right of the big red "WIPED OUT" stamp
                      (own palette, so it stays red while the wipeout turns the hill grey).

Pass a folder to also write PNG previews (scaled up) there.
"""
import os
import random
import sys

from canvas import Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "sled")

# ---------------------------------------------------------------------------------- palette
OUTLINE = rgb("#283048")
WHITE = rgb("#f8f8f8")
SNOW = rgb("#e8f0f8")      # base snow
SNOW_S = rgb("#c8d8f0")    # snow shade
SNOW_D = rgb("#98b0d8")    # deep snow shade / soft outline
G_D = rgb("#205840")
G_M = rgb("#308850")
G_L = rgb("#60b060")
TRUNK = rgb("#8a5a32")
TRUNK_D = rgb("#583420")
ROCK_L = rgb("#b8b8c0")
ROCK_M = rgb("#8888a0")
ROCK_D = rgb("#606078")
ORANGE = rgb("#f08828")
RED = rgb("#d83838")
RED_D = rgb("#982030")
GOLD = rgb("#f8d048")
GOLD_D = rgb("#c89028")
GREEN = rgb("#40b048")
GREEN_D = rgb("#287838")
BLUE = rgb("#4880e0")
BLUE_D = rgb("#3058a8")
WOOD = rgb("#c88848")
WOOD_L = rgb("#e8b068")
WOOD_D = rgb("#905828")


def outline(c, color=OUTLINE, skip=()):
    """1px outline on transparent pixels next to any opaque pixel (except `skip` colours)."""
    marks = []
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                v = c.get(x + dx, y + dy)
                if v is not None and v != color and v not in skip:
                    marks.append((x, y))
                    break
    for x, y in marks:
        c.set(x, y, color)


def under(c, x, y, color):
    """Paint only where the canvas is still transparent (shadows go behind things)."""
    if c.get(x, y) is None:
        c.set(x, y, color)


def shadow(c, cx, cy, rx, ry, color=SNOW_S):
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            if dx * dx + dy * dy <= 1.0:
                under(c, x, y, color)


# ------------------------------------------------------------------------------------ trees
def pine(c, cx, tiers, trunk_top, trunk_bottom, snow_amount=0.42, trunk_w=4):
    """Snow-laden pine. tiers = [(top_y, bottom_y, half_width)] from the top down.
    Light comes from the top left."""
    # Trunk first, so the lowest tier hangs over it.
    for y in range(trunk_top, trunk_bottom + 1):
        for x in range(cx - trunk_w // 2, cx + trunk_w // 2):
            c.set(x, y, TRUNK_D if x >= cx else TRUNK)
    # Draw the lowest tier first: each tier above sits in front of the one below.
    for top, bottom, hw in reversed(tiers):
        height = bottom - top
        snow_rows = max(2, int(height * snow_amount))
        for y in range(top, bottom + 1):
            t = (y - top) / height
            w = 0.6 + hw * t
            for x in range(int(cx - w - 1), int(cx + w + 2)):
                dx = x + 0.5 - cx
                if abs(dx) > w:
                    continue
                # Droopy branch tips along the bottom edge.
                if y == bottom and (x - cx) % 3 == 1:
                    continue
                rel = dx / max(w, 1)
                drip = 1 if (x * 7 + top) % 5 == 0 else 0
                if y - top < snow_rows + drip:
                    col = SNOW_S if rel > 0.45 else WHITE
                    if y - top == snow_rows + drip - 1 and rel > -0.2:
                        col = SNOW_S if rel <= 0.45 else SNOW_D
                elif y >= bottom - 1:
                    col = G_D
                elif rel < -0.35:
                    col = G_L
                elif rel > 0.4:
                    col = G_D
                else:
                    col = G_M
                c.set(x, y, col)


def frame_pine():
    c = Canvas(32, 32)
    pine(c, 16, [(2, 10, 5), (6, 17, 9), (11, 25, 13)], 24, 28)
    outline(c)
    shadow(c, 17, 28, 12, 3)
    return c


def frame_snowy_pine():
    """A rounder pine almost buried in snow."""
    c = Canvas(32, 32)
    pine(c, 16, [(3, 12, 6), (8, 19, 10), (13, 25, 12)], 24, 28, snow_amount=0.62)
    outline(c)
    shadow(c, 17, 28, 11, 3)
    return c


# ------------------------------------------------------------------------------------ rocks
def rock(c, cx, cy, rx, ry, cap_rows):
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            # Slightly flat bottom, lumpy top.
            if dy > 0:
                dy *= 1.15
            d = dx * dx + dy * dy
            if d > 1.0:
                continue
            top_edge = cy - ry
            wave = 1 if (x % 4 in (0, 1)) else 0
            if y < top_edge + cap_rows + wave:
                col = WHITE if dx < 0.35 else SNOW_S
                if y == int(top_edge + cap_rows + wave) - 1 and dx > -0.5:
                    col = SNOW_S if dx < 0.35 else SNOW_D
            elif dy > 0.55 or dx > 0.55:
                col = ROCK_D
            elif dx < -0.35 and dy < 0.2:
                col = ROCK_L
            else:
                col = ROCK_M
            c.set(x, y, col)


def frame_rock():
    c = Canvas(32, 32)
    rock(c, 16, 22, 10, 6.5, 4)
    # A little crack.
    c.set(18, 24, ROCK_D)
    c.set(19, 25, ROCK_D)
    c.set(13, 23, ROCK_M)
    outline(c)
    shadow(c, 17, 28, 12, 2.5)
    return c


def frame_rocks():
    c = Canvas(32, 32)
    rock(c, 20, 21, 8, 6, 3)
    rock(c, 10, 24, 6, 4.5, 3)
    outline(c)
    shadow(c, 16, 28, 13, 2.5)
    return c


# ------------------------------------------------------------------- more obstacles (stage 4, looks only)
# Each one stands in for a tree or a rock and keeps its hitbox (sled.cpp: obstacle_boxes), so only the look changes.
# Tree-sized (pine hitbox: 14 px wide, rows 21-29): bush, snowy shrub, stump. Rock-sized (rock hitbox: 18 px wide,
# rows 17-28): round boulder, flat rock, snowy rock. They use the same 15 colours as the trees and rocks.
def blob(c, cx, cy, rx, ry, fill, shade=None, light=None):
    """A soft round shape lit from the top left: `light` on the upper left, `shade` on the lower right."""
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
            if dx * dx + dy * dy > 1.0:
                continue
            col = fill
            if shade is not None and dx + dy > 0.55:
                col = shade
            elif light is not None and dx + dy < -0.6:
                col = light
            c.set(x, y, col)


def snow_cap(c, cx, top, half, rows, wobble=True):
    """Snow lying on top of whatever is already drawn: the top `rows` opaque rows of each column near cx."""
    for x in range(cx - half, cx + half + 1):
        first = None
        for y in range(c.h):
            if c.get(x, y) is not None:
                first = y
                break
        if first is None or first < top - 2:
            continue
        depth = rows + (1 if wobble and (x * 5) % 7 < 3 else 0)
        for y in range(first, first + depth):
            right = x > cx + half // 3
            c.set(x, y, SNOW_S if right else WHITE)
        c.set(x, first + depth - 1, SNOW_D if x > cx else SNOW_S)


def frame_bush():
    """A round holly bush with snow on top and a few red berries."""
    c = Canvas(32, 32)
    blob(c, 11, 21, 6, 5.5, G_M, G_D, G_L)
    blob(c, 21, 21, 6, 5.5, G_M, G_D, G_L)
    blob(c, 16, 17, 7, 6, G_M, G_D, G_L)
    blob(c, 16, 24, 9, 4, G_M, G_D)
    for x, y in ((9, 19), (13, 15), (19, 16), (22, 20), (12, 24), (18, 23)):     # leaf points
        c.set(x, y, G_D)
    snow_cap(c, 16, 11, 9, 2)
    for x, y in ((10, 21), (11, 22), (19, 20), (14, 25), (22, 24)):              # berries
        c.set(x, y, RED)
    c.set(20, 21, RED_D)
    outline(c)
    shadow(c, 17, 28, 11, 2.5)
    return c


def frame_snowy_shrub():
    """A shrub almost buried in a snow drift: a white mound with dark twigs sticking out."""
    c = Canvas(32, 32)
    for x0, y0, dx in ((12, 18, -1), (15, 16, 0), (18, 17, 1), (20, 19, 1), (10, 20, -1)):    # twigs
        x, y = x0, y0
        for i in range(7):
            c.set(x, y, TRUNK_D)
            y -= 1
            if i % 2 == 1:
                x += dx
        c.set(x - dx, y + 2, TRUNK)
    c.set(13, 12, G_D)
    c.set(19, 13, G_D)
    blob(c, 16, 23, 10, 5.5, WHITE, SNOW_S)
    blob(c, 11, 22, 5, 3.5, WHITE, SNOW_S)
    for x in range(8, 25):
        if (x * 3) % 5 == 0:
            c.set(x, 25, SNOW_D)
    for x, y in ((12, 20), (17, 19), (20, 21)):                                   # a little green showing
        c.set(x, y, G_M)
    outline(c, SNOW_D)
    shadow(c, 17, 28, 11, 2.5)
    return c


def frame_stump():
    """A sawn-off tree stump with roots and a cap of snow."""
    c = Canvas(32, 32)
    for y in range(17, 28):
        for x in range(10, 23):
            col = TRUNK if x < 16 else TRUNK_D
            if x in (12, 19) and y % 3 != 0:
                col = TRUNK_D if x == 12 else OUTLINE     # bark lines
            c.set(x, y, col)
    for x, y in ((8, 27), (9, 27), (9, 26), (23, 27), (24, 27), (23, 26), (14, 28), (15, 28)):   # roots
        c.set(x, y, TRUNK_D)
    for y in range(20, 23):                                                       # a sawn-off branch
        c.set(23, y, TRUNK)
        c.set(24, y, TRUNK_D)
    c.set(24, 19, WHITE)
    c.set(23, 19, WHITE)
    blob(c, 16, 17, 7.5, 2.5, WHITE, SNOW_S)                                      # the snow on the cut
    c.hline(11, 21, 19, SNOW_S)
    c.set(13, 19, TRUNK)
    c.set(18, 19, TRUNK_D)
    outline(c)
    shadow(c, 17, 28, 11, 2.5)
    return c


def frame_boulder():
    """A big round boulder with a dusting of snow."""
    c = Canvas(32, 32)
    blob(c, 16, 19, 10, 9, ROCK_M, ROCK_D, ROCK_L)
    for x, y in ((19, 22), (20, 23), (20, 24), (12, 18), (13, 18)):              # cracks
        c.set(x, y, ROCK_D)
    c.set(10, 16, ROCK_L)
    snow_cap(c, 14, 10, 6, 2)
    outline(c)
    shadow(c, 17, 28, 12, 2.5)
    return c


def frame_flat_rock():
    """A wide flat slab of rock with a layer of snow on it."""
    c = Canvas(32, 32)
    for y in range(20, 28):
        t = (y - 20) / 8
        half = int(10 + 2 * t)
        for x in range(16 - half, 16 + half):
            col = ROCK_M
            if y >= 26 or x >= 16 + half - 3:
                col = ROCK_D
            elif y == 24 and x % 5 == 0:
                col = ROCK_D
            c.set(x, y, col)
    for x in range(5, 27):                                                        # the snow layer on top
        h = 3 if 8 <= x <= 23 else 2
        for y in range(20 - h + (1 if x % 6 == 0 else 0), 21):
            c.set(x, y, WHITE if x < 20 else SNOW_S)
        c.set(x, 21, SNOW_S if x < 20 else SNOW_D)
    outline(c)
    shadow(c, 17, 28, 13, 2.5)
    return c


def frame_snowy_rock():
    """A rock under a thick pillow of snow: only its bottom edge shows."""
    c = Canvas(32, 32)
    blob(c, 16, 22, 10, 6, ROCK_M, ROCK_D, ROCK_L)
    blob(c, 15, 17, 10, 5.5, WHITE, SNOW_S)
    blob(c, 20, 19, 5, 3.5, WHITE, SNOW_S)
    for x in range(7, 26):
        if c.get(x, 23) in (WHITE, SNOW_S):
            c.set(x, 23, SNOW_D if (x * 3) % 4 else SNOW_S)
    c.set(10, 15, SNOW_S)
    outline(c)
    shadow(c, 17, 28, 12, 2.5)
    return c


# ------------------------------------------------------------------------------- the wipeout stamp
# "WIPED OUT" in our own chunky pixel letters: a 5x7 grid (3x7 for the I) of 4x3 px
# cells (20x21 px letters, 4 px upright strokes),
# red with a dark red shade on the right of every stroke, a white shine on the top, and a dark outline.
# Three 64x32 frames side by side make the 192 px word (sled.cpp stamps them onto the screen at the third crash).
STAMP_PAL = [OUTLINE, WHITE, RED, RED_D, rgb("#f88878"), rgb("#601828")]
STAMP_LETTERS = {
    "W": ["X...X", "X...X", "X...X", "X.X.X", "X.X.X", "XX.XX", "X...X"],
    "I": ["XXX", ".X.", ".X.", ".X.", ".X.", ".X.", "XXX"],
    "P": ["XXXX.", "X...X", "X...X", "XXXX.", "X....", "X....", "X...."],
    "E": ["XXXXX", "X....", "X....", "XXXX.", "X....", "X....", "XXXXX"],
    "D": ["XXXX.", "X...X", "X...X", "X...X", "X...X", "X...X", "XXXX."],
    "O": [".XXX.", "X...X", "X...X", "X...X", "X...X", "X...X", ".XXX."],
    "U": ["X...X", "X...X", "X...X", "X...X", "X...X", "X...X", ".XXX."],
    "T": ["XXXXX", "..X..", "..X..", "..X..", "..X..", "..X..", "..X.."],
}


def wipeout_word():
    """The whole word on a 192x32 canvas (cut into three 64x32 frames)."""
    cw, ch_ = 4, 3                                  # a grid cell: 4 px wide, 3 tall (bold upright strokes)
    word = "WIPED OUT"
    gap, space = 3, 13
    width = sum(space if ch == " " else len(STAMP_LETTERS[ch][0]) * cw + gap for ch in word) - gap
    c = Canvas(192, 32)
    x = (192 - width) // 2
    top = 4
    shine = rgb("#f88878")
    for ch in word:
        if ch == " ":
            x += space - gap
            continue
        rows = STAMP_LETTERS[ch]
        for gy, row in enumerate(rows):
            for gx, bit in enumerate(row):
                if bit != "X":
                    continue
                right_edge = gx + 1 >= len(row) or row[gx + 1] != "X"
                bottom_edge = gy + 1 >= len(rows) or rows[gy + 1][gx] != "X"
                top_edge = gy == 0 or rows[gy - 1][gx] != "X"
                for yy in range(ch_):
                    for xx in range(cw):
                        col = RED
                        if (right_edge and xx == cw - 1) or (bottom_edge and yy == ch_ - 1):
                            col = RED_D
                        elif top_edge and yy == 0:
                            col = shine
                        c.set(x + gx * cw + xx, top + gy * ch_ + yy, col)
        x += len(rows[0]) * cw + gap
    # A heavy drop shadow (2 px down, 1 right), then the outline round everything.
    shadow_px = []
    for y in range(c.h):
        for xx in range(c.w):
            if c.get(xx, y) is None and c.get(xx - 1, y - 2) in (RED, RED_D, shine):
                shadow_px.append((xx, y))
    for xx, y in shadow_px:
        c.set(xx, y, rgb("#601828"))
    outline(c)
    return c


def frames_wipeout():
    word = wipeout_word()
    frames = []
    for i in range(3):
        f = Canvas(64, 32)
        for y in range(32):
            for x in range(64):
                v = word.get(i * 64 + x, y)
                if v is not None:
                    f.set(x, y, v)
        frames.append(f)
    return frames


# --------------------------------------------------------------------------------- snowman
def ball(c, cx, cy, r):
    for y in range(int(cy - r) - 1, int(cy + r) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            dx, dy = (x + 0.5 - cx) / r, (y + 0.5 - cy) / r
            d = dx * dx + dy * dy
            if d > 1.0:
                continue
            if dx + dy > 0.75:
                col = SNOW_D
            elif dx + dy > 0.2:
                col = SNOW_S
            else:
                col = WHITE
            c.set(x, y, col)


def frame_snowman():
    c = Canvas(32, 32)
    ball(c, 16, 22, 6.5)
    ball(c, 16, 12.5, 5)
    # Stick arms.
    for i in range(5):
        c.set(10 - i, 17 - i // 2, TRUNK)
        c.set(22 + i, 17 - i // 2, TRUNK)
    c.set(7, 14, TRUNK)
    c.set(25, 14, TRUNK)
    # Scarf.
    c.hline(12, 20, 17, RED)
    c.hline(13, 19, 18, RED_D)
    c.rect(18, 18, 2, 4, RED)
    c.set(19, 21, RED_D)
    # Face: coal eyes, carrot nose, smile.
    c.set(14, 11, OUTLINE)
    c.set(17, 11, OUTLINE)
    c.set(15, 13, ORANGE)
    c.set(16, 13, ORANGE)
    c.set(17, 13, ORANGE)
    c.set(14, 15, ROCK_D)
    c.set(15, 15, ROCK_D)
    c.set(16, 15, ROCK_D)
    # Buttons.
    c.set(16, 21, OUTLINE)
    c.set(16, 24, OUTLINE)
    # Little red bobble hat.
    c.rect(13, 6, 6, 2, RED)
    c.rect(14, 5, 4, 1, RED)
    c.hline(12, 19, 8, WHITE)
    c.set(15, 4, WHITE)
    c.set(16, 4, WHITE)
    c.set(17, 6, RED_D)
    c.set(18, 7, RED_D)
    outline(c)
    shadow(c, 17, 28, 9, 2.5)
    return c


# --------------------------------------------------------------------------------- presents
def frame_present(box, box_d, ribbon, ribbon_d):
    c = Canvas(16, 16)
    # Top face (rows 5..7) and front face (rows 8..13), 3/4 view.
    for y in range(5, 8):
        for x in range(2, 14):
            c.set(x, y, box)
    for y in range(8, 14):
        for x in range(2, 14):
            c.set(x, y, box_d if x >= 11 else box)
    c.hline(2, 13, 8, box_d)
    # Highlight on the top face.
    c.hline(3, 5, 5, WHITE)
    # Ribbon: down the middle of both faces and across the top face.
    for y in range(5, 14):
        c.set(7, y, ribbon)
        c.set(8, y, ribbon_d if y >= 8 else ribbon)
    c.hline(2, 13, 6, ribbon)
    # Bow: two loops and two tails.
    c.ascii(3, 1, ["..rr....rr..",
                   ".rRrr..rrRr.",
                   ".rr.rrrr.rr.",
                   "..rrrRRrrr..",
                   "....r..r...."], {"r": ribbon, "R": ribbon_d})
    outline(c)
    for x in range(3, 14):
        under(c, x, 15, SNOW_S)
    return c


# ------------------------------------------------------------------------------------- sled
def sled_base():
    """The sled from the front-top: wooden deck, red runners curling into a front bar.
    The rider covers the middle (x 9..22, rows 0..27), so mostly the sides and the front show."""
    c = Canvas(32, 32)
    for y in range(15, 28):
        x0, x1 = (7, 24) if y == 15 else (6, 25)
        for x in range(x0, x1 + 1):
            k = (y - 16) % 4
            col = WOOD_D if y == 15 or k == 3 else WOOD_L if k == 0 else WOOD
            if x in (x0, x1):
                col = WOOD_D
            c.set(x, y, col)
    # Runners along both sides, curling up into a bar across the front.
    for y in range(18, 28):
        c.set(5, y, RED)
        c.set(26, y, RED_D)
    c.hline(5, 26, 28, RED)
    c.hline(5, 26, 29, RED)
    c.set(26, 29, RED_D)
    c.hline(6, 25, 30, RED_D)
    for x, y in ((4, 26), (4, 27), (4, 28), (27, 26), (27, 27), (27, 28)):
        c.set(x, y, RED if x == 4 else RED_D)
    # Shine on the front bar.
    c.hline(8, 11, 28, rgb("#f88878"))
    return c


def frame_sled(lean=0):
    base = sled_base()
    if lean == 0:
        c = base
    else:
        # Lean: the side we turn towards dips, the other side lifts (a small shear).
        c = Canvas(32, 32)
        for y in range(32):
            for x in range(32):
                v = base.get(x, y)
                if v is None:
                    continue
                lift = int(round((x - 15.5) / 15.5 * 2 * lean))
                c.set(x + lean, y + lift, v)
    outline(c)
    shadow(c, 16, 31, 12, 1.5)
    return c


# ---------------------------------------------------------------------------------- effects
def frame_sparkle(big):
    c = Canvas(16, 16)
    if big:
        c.ascii(0, 0, ["................",
                       ".......y........",
                       ".......y........",
                       "......yWy.......",
                       "..y...yWy...y...",
                       "...y.yWWWy.y....",
                       "....yWWWWWy.....",
                       ".yyyWWWWWWWyyyy.",
                       "....yWWWWWy.....",
                       "...y.yWWWy.y....",
                       "..y...yWy...y...",
                       "......yWy.......",
                       ".......y........",
                       ".......y........",
                       "................",
                       "................"], {"y": GOLD, "W": WHITE})
    else:
        c.ascii(0, 0, ["................",
                       "................",
                       "................",
                       "................",
                       ".......y........",
                       ".......y........",
                       "......yWy.......",
                       "....yyWWWyy.....",
                       "......yWy.......",
                       ".......y........",
                       ".......y........",
                       "................",
                       "................",
                       "................",
                       "................",
                       "................"], {"y": GOLD, "W": WHITE})
    return c


def frame_crash():
    c = Canvas(16, 16)
    c.ascii(0, 0, ["................",
                   ".......o........",
                   "..o...oyo...o...",
                   "..oyo.oyo.oyo...",
                   "...oyooWooyo....",
                   "....oyWWWyo.....",
                   ".ooooWWWWWoooo..",
                   "oyyyWWWWWWWyyyo.",
                   ".ooooWWWWWoooo..",
                   "....oyWWWyo.....",
                   "...oyooWooyo....",
                   "..oyo.oyo.oyo...",
                   "..o...oyo...o...",
                   ".......o........",
                   "................",
                   "................"], {"y": GOLD, "W": WHITE, "o": ORANGE})
    return c


def frame_puff(size):
    """Soft snow spray: white clumps with a pale shade, no hard outline."""
    c = Canvas(8, 8)
    shapes = {
        2: [".wwww...", "wwwwwws.", "wwwwwws.", "wwwwwss.", ".wwwss..", "..ss....", "........", "........"],
        1: ["........", ".www....", "wwwws...", "wwwss...", ".sss....", "........", "........", "........"],
        0: ["........", "........", ".ww.....", ".wws....", "..s.....", "........", "........", "........"],
    }
    c.ascii(0, 0, shapes[size], {"w": WHITE, "s": SNOW_S})
    outline(c, SNOW_S)  # a soft pale-blue rim so the spray shows up on white snow
    return c


def frame_track(slant):
    c = Canvas(32, 8)
    for y in range(8):
        # slant: 0 straight, -1 the sled drifts left (marks above are further right), +1 right.
        off = int(round((3.5 - y) * 0.5 * -slant)) if slant else 0
        for rx in (5, 25):
            c.set(rx + off, y, SNOW_S)
            c.set(rx + off + 1, y, SNOW_D if y % 4 else SNOW_S)
    return c


# ------------------------------------------------------------------------------- background
BANK_W = 30   # forest bank width in background pixels (each side, inside the visible 240)


def hill():
    """256x256, repeats vertically: the snow of the run. Visible columns are 8..247 (the bg is centred on screen). The
    banks (columns 8..47 and 208..247) are covered by the bank pieces (bank_pieces())."""
    W, H = 256, 256
    c = Canvas(W, H, SNOW)
    rnd = random.Random(7)

    def wset(x, y, col):
        c.set(x % W, y % H, col)

    # Snowfield details on an 8px grid so they repeat into the same tiles.
    def ripple(tx, ty, flip):
        pts = [(0, 3), (1, 2), (2, 2), (3, 1), (4, 1), (5, 1), (6, 1), (7, 1), (8, 2), (9, 2), (10, 3)]
        for px, py in pts:
            xx = tx + (10 - px if flip else px) + 2
            wset(xx, ty + py + 2, SNOW_S)
            wset(xx, ty + py + 1, WHITE)

    def sparkle(tx, ty):
        wset(tx + 3, ty + 2, WHITE)
        wset(tx + 2, ty + 3, WHITE)
        wset(tx + 3, ty + 3, WHITE)
        wset(tx + 4, ty + 3, WHITE)
        wset(tx + 3, ty + 4, WHITE)
        wset(tx + 3, ty + 5, SNOW_S)

    def dot(tx, ty):
        wset(tx + 5, ty + 5, WHITE)
        wset(tx + 5, ty + 6, SNOW_S)

    def mound(tx, ty):
        # A soft snow bump, 16x8.
        for xx in range(2, 14):
            h = 3 - abs(xx - 7.5) / 2.5
            for yy in range(int(5 - h), 6):
                wset(tx + xx, ty + yy, WHITE)
            wset(tx + xx, ty + 6, SNOW_S)
        for xx in range(4, 12):
            wset(tx + xx, ty + 7, SNOW_S)

    inner_min, inner_max = 8 + BANK_W + 8, 247 - BANK_W - 8 - 16
    used = set()

    def free(tx, ty, w):
        return all(((tx + i * 8) // 8, (ty // 8)) not in used for i in range(w))

    def claim(tx, ty, w):
        for i in range(-1, w + 1):
            for j in (-1, 0, 1):
                used.add(((tx // 8) + i, (ty // 8 + j) % 32))

    for kind, count, w in (("mound", 7, 2), ("ripple", 14, 2), ("sparkle", 18, 1), ("dot", 20, 1)):
        n = 0
        while n < count:
            tx = rnd.randrange(inner_min // 8, inner_max // 8) * 8
            ty = rnd.randrange(0, 32) * 8
            if not free(tx, ty, w):
                continue
            claim(tx, ty, w)
            if kind == "mound":
                mound(tx, ty)
            elif kind == "ripple":
                ripple(tx, ty, rnd.random() < 0.5)
            elif kind == "sparkle":
                sparkle(tx, ty)
            else:
                dot(tx, ty)
            n += 1

    return c


# The forest banks (decision 0069). Each side of the hill is put together while you ride from these pieces, 40 px wide
# (the 40 screen pixels next to the edge) and 64 px tall; a path is two pieces (128 px). sled.cpp copies their map cells
# into the hill's map below the bottom of the screen (mirrored on the right). Two pieces join if the ends that touch are
# the same kind of joint: the trees that cross a joint are the same wherever it is used, and every other tree stays
# inside its own piece, so nothing is ever cut off and lower trees always overlap higher ones.
#   A, B  forest (two different pairs of trees across the joint)
#   T     a clearing (nothing crosses the joint)
#   O     open snow, no bank (the bottom of a level, for the family's crowd)
PIECE_W, PIECE_H = 40, 64
TREE_EDGE = 33      # no tree reaches further in than this: gates and obstacles never stand on one (87 px from the middle)
SPOT_EDGE = 27      # ... and beside a path or in a clearing this (someone sleds or stands at screen x 28-46)


def bank_tree(kind):
    """A bank plant on a transparent canvas, and its foot's (x, y) in it."""
    if kind == "pine":
        c = Canvas(22, 30)
        pine(c, 10, [(1, 9, 4), (5, 16, 7), (11, 23, 9)], 22, 26, trunk_w=2)
    elif kind == "tall":
        c = Canvas(24, 36)
        pine(c, 11, [(1, 10, 4), (6, 17, 7), (12, 23, 9), (18, 29, 10)], 28, 32, trunk_w=4)
    elif kind == "snowy":
        c = Canvas(22, 30)
        pine(c, 10, [(2, 11, 5), (7, 17, 8), (12, 23, 9)], 22, 26, snow_amount=0.62, trunk_w=2)
    elif kind == "small":
        c = Canvas(16, 22)
        pine(c, 7, [(1, 7, 3), (4, 12, 5), (8, 16, 6)], 15, 18, trunk_w=2)
    elif kind == "bush":
        c = Canvas(18, 14)
        blob(c, 5, 7, 4, 3.6, G_M, G_D, G_L)
        blob(c, 11, 7, 4, 3.6, G_M, G_D, G_L)
        blob(c, 8, 5, 4.6, 3.8, G_M, G_D, G_L)
        snow_cap(c, 8, 1, 6, 2)
    else:   # "stump"
        c = Canvas(14, 13)
        for y in range(4, 10):
            for x in range(3, 10):
                c.set(x, y, TRUNK if x < 7 else TRUNK_D)
        c.set(2, 9, TRUNK_D)
        c.set(10, 9, TRUNK_D)
        blob(c, 6.5, 4, 4, 1.8, WHITE, SNOW_S)
    outline(c)
    foot = max(y for y in range(c.h) if any(c.get(x, y) is not None for x in range(c.w)))
    shadow(c, c.w // 2, foot, c.w // 2 - 2, 2.2, SNOW_D)
    return c, (c.w // 2 - 1, foot)


BANK_TREES = {k: bank_tree(k) for k in ("pine", "tall", "snowy", "small", "bush", "stump")}

# The trees across each joint: (kind, foot x, foot y from the joint). They keep inside SPOT_EDGE.
JOINTS = {
    "A": [("pine", 15, 8), ("snowy", 1, 19)],
    "B": [("tall", 5, 11), ("small", 19, 12)],
    "T": [],
    "O": [],
}

# The way someone takes along a path, as their sprite's middle (piece pixels): from off the screen to the side of the
# hill, 64 px down the hill for 54.4 px across (PATH_LEN, PATH_OUT_X, PATH_IN_X in sled.cpp at 80%). The snow they ride
# on is PATH_FOOT px lower. Nothing below the path reaches up into it, so nobody is ever drawn over a tree.
PATH_X0, PATH_X1 = -17.6, 36.8
PATH_IN_Y, PATH_OUT_Y = 24, 40
PATH_FOOT = 9


def path_mid(way, x):
    t = (x - PATH_X0) / (PATH_X1 - PATH_X0)
    return (PATH_IN_Y + 64 * t if way == "in" else PATH_OUT_Y + 64 * (1 - t)) + PATH_FOOT


BANK_ERRORS = set()     # (a tree that breaks a rule stops the build of the art: hill_sheet())


def bank_piece(top, bottom, trees, way=None, h=PIECE_H):
    """One bank piece. trees = [(kind, foot x, foot y)] inside it; way = "in" / "out" for a path."""
    c = Canvas(PIECE_W, h, SNOW)
    for y in range(h):
        for x in range(PIECE_W):
            edge = BANK_W + 2                           # the bank: shaded snow, curving up from the run
            if bottom == "O":                           # it tapers off to nothing (the bottom of a level)
                edge = -8 if top == "O" else int(40 * max(0.0, 1 - (y / 52) ** 2)) - 8
            if x < edge or (x < edge + 4 and (x + y) % 2 == 0):
                c.set(x, y, SNOW_S)
    if way:
        for x in range(PIECE_W):
            my = path_mid(way, x)
            half = 9 + max(0, x - 20) * 0.5             # it widens onto the side of the hill
            for y in range(int(my - half) - 3, int(my + half) + 4):
                d = y + 0.5 - my
                fade = x > 30 and (x + y) % 2 == 0 or x > 35
                if abs(d) <= half - 2:
                    col = SNOW
                    if abs(abs(d) - 3) < 0.55 and (x + y) % 9 != 0:
                        col = SNOW_S                    # tracks worn down the middle
                    c.set(x, y, col)
                elif d < 0 and abs(d) <= half and not fade:
                    c.set(x, y, WHITE)                  # snow banked up along it, catching the light ...
                elif d > 0 and abs(d) <= half and not fade:
                    c.set(x, y, WHITE if abs(d) <= half - 1 else SNOW_D)
                elif d < 0 and abs(d) <= half + 1 and not fade:
                    c.set(x, y, SNOW_D)                 # ... and the edge cut into the bank
    full = [(k, x, y) for k, x, y in JOINTS[top]] + list(trees) + [(k, x, y + h) for k, x, y in JOINTS[bottom]]
    for kind, fx, fy in sorted(full, key=lambda t: t[2]):
        img, (cx, cy) = BANK_TREES[kind]
        inside = (kind, fx, fy) in trees
        for y in range(img.h):
            for x in range(img.w):
                v = img.get(x, y)
                if v is None:
                    continue
                px, py = fx + x - cx, fy + y - cy
                if v == SNOW_D and y > cy - 3 and px < PIECE_W and c.get(px, py) not in (SNOW, SNOW_S, None):
                    continue                            # (a shadow falls on snow only)
                if inside and not 0 <= py < h:
                    BANK_ERRORS.add(f"bank piece {top}{bottom}: {kind} at {fx},{fy} crosses the joint")
                if px > TREE_EDGE and v != SNOW_D:
                    BANK_ERRORS.add(f"bank piece {top}{bottom}: {kind} at {fx},{fy} reaches x {px}")
                if way and 0 <= px and py + 0.5 > path_mid(way, px) and fy > path_mid(way, px) and \
                        py < path_mid(way, px) + 6:
                    BANK_ERRORS.add(f"path {way}: {kind} at {fx},{fy} stands up into the path")
                c.set(px, py, v)
    return c


def bank_pieces():
    """Every piece, in sled.cpp's order (bank_piece_id)."""
    return [
        # ---- forest
        bank_piece("A", "A", [("pine", 23, 33), ("tall", 8, 43), ("small", 25, 50)]),
        bank_piece("A", "A", [("snowy", 23, 39), ("pine", 3, 47), ("bush", 25, 55)]),
        bank_piece("A", "B", [("pine", 23, 34), ("snowy", 7, 42), ("pine", 22, 58)]),
        bank_piece("A", "B", [("tall", 21, 44), ("pine", 4, 46)]),
        bank_piece("B", "A", [("pine", 23, 41), ("tall", 8, 44)]),
        bank_piece("B", "A", [("snowy", 14, 37), ("pine", 1, 46), ("small", 26, 50)]),
        bank_piece("B", "B", [("snowy", 23, 40), ("pine", 9, 47), ("stump", 25, 56)]),
        bank_piece("B", "B", [("pine", 12, 36), ("pine", 23, 49), ("small", 2, 50)]),
        # ---- clearings
        bank_piece("A", "T", [("pine", 3, 47), ("bush", 17, 44)]),
        bank_piece("T", "A", [("small", 5, 26), ("stump", 17, 36)]),
        bank_piece("T", "T", [("snowy", 5, 38), ("small", 18, 54)]),
        bank_piece("T", "T", [("stump", 16, 18), ("pine", 4, 56)]),
        bank_piece("T", "T", [("pine", 15, 35), ("bush", 4, 51)]),
        # ---- the end of the bank, and open snow
        bank_piece("A", "O", [("small", 14, 37)]),
        bank_piece("O", "O", []),
    ] + [half for way, trees in (
        ("in", [("pine", 23, 33), ("small", 7, 44), ("small", 26, 49), ("pine", 5, 105), ("bush", 18, 111)]),
        ("out", [("small", 6, 41), ("pine", 1, 62), ("pine", 23, 113), ("pine", 8, 121)]),
    ) for half in split_piece(bank_piece("A", "A", trees, way, 2 * PIECE_H))]


def split_piece(c):
    halves = []
    for i in range(2):
        half = Canvas(PIECE_W, PIECE_H)
        for y in range(PIECE_H):
            for x in range(PIECE_W):
                half.set(x, y, c.get(x, y + i * PIECE_H))
        halves.append(half)
    return halves


def hill_sheet():
    """sled_hill.bmp: 256x768, three maps of 256x256. The first is hill(); the others hold the bank pieces, 6 to a row,
    from x 0, 40, 80 ... (map cells, not a picture: sled.cpp copies them)."""
    c = Canvas(256, 768, SNOW)
    c.blit(hill(), 0, 0)
    for i, p in enumerate(bank_pieces()):
        c.blit(p, (i % 6) * PIECE_W, 256 + (i // 6) * PIECE_H)
    if BANK_ERRORS:
        sys.exit("\n".join(sorted(BANK_ERRORS)))
    return c


# ---------------------------------------------------------------------------------- the race course
# Gates, ramps, logs, the sled's shadow, the finish banner, the sparkles and crash star, the puffs of snow and the
# tracks share ONE palette (one sprite palette slot; decision 0069 added the last three: 3 slots saved).
COURSE_PAL = [OUTLINE, WHITE, SNOW, SNOW_S, SNOW_D, RED, RED_D, BLUE, BLUE_D, WOOD, WOOD_D, WOOD_L,
              rgb("#303038"), GOLD, ORANGE]
CHECK_BLACK = rgb("#303038")


def frame_gate(flag, flag_d):
    """A slalom pole with a flag: 32x32, the pole stands at x=15, its foot at row 28."""
    c = Canvas(32, 32)
    for y in range(4, 29):
        c.set(15, y, WHITE if (y // 3) % 2 else flag)
        c.set(16, y, SNOW_S if (y // 3) % 2 else flag_d)
    for y in range(4, 13):                          # the flag, waving to the side
        w = 9 - abs(y - 8)
        for x in range(17, 17 + w):
            c.set(x, y, flag if x < 17 + w - 2 else flag_d)
    c.set(15, 3, GOLD)
    c.set(16, 3, GOLD)
    for x in range(12, 20):                         # a little snow heap at the foot
        c.set(x, 29, SNOW_S)
    outline(c)
    return c


def frame_ramp():
    """A wide snow kicker you ride up: 64x32, the lip (where you take off) at the top, foot at row 28.
    The lip is 36 px wide and the foot 44 px, to match RAMP_HALF = 20 in sled.cpp (hit it with the middle
    of the sled within 20 px of the middle of the ramp)."""
    c = Canvas(64, 32)
    for y in range(12, 29):
        t = (y - 12) / 16
        half = int(18 + 4 * t)
        for x in range(32 - half, 32 + half):
            col = WHITE if y < 15 else SNOW if x < 32 else SNOW_S
            if x in (32 - half, 32 + half - 1):
                col = SNOW_D
            c.set(x, y, col)
    for x in range(13, 51):                         # wooden lip
        c.set(x, 12, WOOD)
        c.set(x, 13, WOOD_D)
    for y in range(18, 28, 3):                      # ridges showing the slope
        for x in range(22, 43):
            if (x + y) % 3:
                c.set(x, y, SNOW_S)
    for x in (16, 47):                              # little marker flags on the corners of the lip
        for y in range(5, 12):
            c.set(x, y, WOOD_D)
        for y in range(5, 8):
            for dx in range(1, 4 - (y - 5)):
                c.set(x + (dx if x < 32 else -dx), y, GOLD)
    outline(c)
    return c


def frame_big_ramp(half):
    """The big kicker two people share (decision 0069): 128 px wide in two 64x32 halves (left, right). The lip is
    92 px wide, the foot 100 (BIG_RAMP_HALF = 46 in sled.cpp). The lip at row 8: taller than the plain ramp."""
    c = Canvas(64, 32)
    ox = 0 if half == 0 else -64
    for y in range(8, 29):
        t = (y - 8) / 20
        h = int(46 + 4 * t)
        for x in range(64 - h, 64 + h):
            col = WHITE if y < 12 else SNOW if x < 64 else SNOW_S
            if x in (64 - h, 64 + h - 1):
                col = SNOW_D
            c.set(x + ox, y, col)
    for x in range(18, 110):                        # wooden lip
        c.set(x + ox, 8, WOOD)
        c.set(x + ox, 9, WOOD_D)
    for y in range(15, 28, 3):                      # ridges showing the slope
        for x in range(27, 102):
            if (x + y) % 3:
                c.set(x + ox, y, SNOW_S if x < 64 else SNOW_D)
    for x in (21, 106):                             # a flag at each end of the lip
        for y in range(0, 8):
            c.set(x + ox, y + 1, WOOD_D)
        for y in range(1, 5):
            for dx in range(1, 5 - (y - 1)):
                c.set(x + (dx if x < 64 else -dx) + ox, y, RED)
    outline(c)
    for y in range(32):                             # (no outline down the seam between the halves)
        if c.get(63 if half == 0 else 0, y) == OUTLINE and 8 <= y <= 28 and c.get(62 if half == 0 else 1, y) != OUTLINE:
            c.set(63 if half == 0 else 0, y, c.get(62 if half == 0 else 1, y))
    return c


def frame_small_ramp():
    """A little snow bump with a wooden lip (decision 0069: three in a row): 64x32, as wide as the plain ramp
    (RAMP_HALF = 20) but low: the lip at row 19, foot at row 28."""
    c = Canvas(64, 32)
    for y in range(19, 29):
        t = (y - 19) / 9
        half = int(18 + 3 * t)
        for x in range(32 - half, 32 + half):
            col = WHITE if y < 22 else SNOW if x < 32 else SNOW_S
            if x in (32 - half, 32 + half - 1):
                col = SNOW_D
            c.set(x, y, col)
    for x in range(13, 51):
        c.set(x, 19, WOOD)
        c.set(x, 20, WOOD_D)
    for x in range(20, 45):
        if x % 3:
            c.set(x, 25, SNOW_S)
    outline(c)
    return c


def frame_log(half):
    """Half of a 64 px wide log lying across the track (two frames: left half, right half). Foot at row 28."""
    c = Canvas(32, 32)
    for x in range(32):
        gx = x if half == 0 else x + 32
        if gx < 3 or gx > 60:
            continue
        for y in range(20, 28):
            col = WOOD if y < 24 else WOOD_D
            if y == 21 and gx % 7 == 0:
                col = WOOD_L
            c.set(x, y, col)
        for y in range(18, 20):                     # snow on top
            if (gx // 5) % 3 != 2:
                c.set(x, y, WHITE)
    if half == 0:                                   # the cut end with rings
        for y in range(20, 28):
            for x in range(3, 7):
                c.set(x, y, WOOD_L)
        c.set(4, 23, WOOD_D)
        c.set(5, 24, WOOD_D)
    outline(c)
    return c


def frame_shadow():
    """The sled's shadow on the snow while it flies off a ramp."""
    c = Canvas(32, 32)
    for y in range(14, 19):
        for x in range(6, 26):
            dx, dy = (x - 15.5) / 10, (y - 16) / 2.6
            if dx * dx + dy * dy <= 1:
                c.set(x, y, SNOW_D)
    return c


def frame_banner(half):
    """The finish banner: 64x32 halves (left, right) with posts at both ends and a checkered flag band."""
    c = Canvas(64, 32)
    for x in range(64):
        gx = x if half == 0 else x + 64
        if gx in (2, 3) or gx in (124, 125):        # the posts
            for y in range(4, 30):
                c.set(x, y, WOOD if gx in (2, 124) else WOOD_D)
            continue
        if 4 <= gx <= 123:
            for y in range(5, 15):
                c.set(x, y, CHECK_BLACK if ((gx // 4) + (y - 5) // 5) % 2 else WHITE)
            c.set(x, 4, RED)
            c.set(x, 15, RED)
    outline(c)
    return c


def stack(frames):
    w, h = frames[0].w, frames[0].h
    s = Canvas(w, h * len(frames))
    for i, f in enumerate(frames):
        s.blit(f, 0, h * i)
    return s


def save_sprite(name, frames, preview_dir, palette=None):
    s = stack(frames)
    n = len(s.colors())
    if n > 15:
        sys.exit(f"{name}: {n} colours, max 15")
    s.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=palette)
    write_json(os.path.join(OUT, name + ".json"),
               '{\n    "type": "sprite",\n    "height": %d\n}' % frames[0].h)
    if preview_dir:
        save_png(os.path.join(preview_dir, name + ".png"), s, scale=4)


def main():
    preview_dir = sys.argv[1] if len(sys.argv) > 1 else None
    os.makedirs(OUT, exist_ok=True)
    save_sprite("sled_sled", [frame_sled(0), frame_sled(-1), frame_sled(1)], preview_dir)
    save_sprite("sled_obstacles", [frame_pine(), frame_snowy_pine(), frame_rock(), frame_rocks(), frame_snowman(),
                                   frame_bush(), frame_snowy_shrub(), frame_stump(), frame_boulder(),
                                   frame_flat_rock(), frame_snowy_rock()], preview_dir)
    save_sprite("sled_present", [frame_present(RED, RED_D, GOLD, GOLD_D),
                                 frame_present(GREEN, GREEN_D, RED, RED_D),
                                 frame_present(BLUE, BLUE_D, WHITE, SNOW_S)], preview_dir)
    save_sprite("sled_fx", [frame_sparkle(True), frame_sparkle(False), frame_crash()], preview_dir, COURSE_PAL)
    save_sprite("sled_puff", [frame_puff(2), frame_puff(1), frame_puff(0)], preview_dir, COURSE_PAL)
    save_sprite("sled_track", [frame_track(0), frame_track(-1), frame_track(1)], preview_dir, COURSE_PAL)
    save_sprite("sled_course", [frame_gate(RED, RED_D), frame_gate(BLUE, BLUE_D), frame_log(0),
                                frame_log(1), frame_shadow()], preview_dir, COURSE_PAL)
    save_sprite("sled_ramp", [frame_ramp(), frame_big_ramp(0), frame_big_ramp(1), frame_small_ramp()], preview_dir,
                COURSE_PAL)
    save_sprite("sled_banner", [frame_banner(0), frame_banner(1)], preview_dir, COURSE_PAL)
    save_sprite("sled_wipeout", frames_wipeout(), preview_dir, STAMP_PAL)

    bg = hill_sheet()
    bg.save_bmp(os.path.join(OUT, "sled_hill.bmp"), bpp=8)
    write_json(os.path.join(OUT, "sled_hill.json"),
               '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_4_auto",\n    "height": 256\n}')
    if preview_dir:
        save_png(os.path.join(preview_dir, "sled_hill.png"), bg, scale=2)
    print("Snow Dash art written to", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
