"""Generates the Star Climb art (the Toy Workshop's endless jumper) in gba/graphics/climb/.

    python3 tools/art/make_climb.py [PREVIEW_DIR]   (PREVIEW_DIR: also write scaled PNG previews there)

All of it is our own, drawn here with code (decision 0021). Files (names start with climb_: Butano asset names
are global):

  climb_platforms  32x16 sprites, the things you bounce on. The top surface is row SURFACE_ROW (4) of every frame:
                   0 toy shelf, 1 snowy shelf (above the workshop), 2 gingerbread, 3 gingerbread cracked,
                   4 gingerbread broken in two (falling), 5 cloud puff, 6 cloud puff popping, 7-8 toy train
                   (wheels turn), 9-10 flying sled (sparkle), 11 the workshop floor (5 of them side by side)
  climb_spring     16x32 jack-in-the-box: 0 shut, 1 popped (the spring and the jester up). The box's bottom is the
                   frame's bottom row; its lid is row 22.
  climb_soldier    16x32 wind-up toy soldier: 0-1 marching (the key turns), 2 knocked out. Feet on the bottom row.
  climb_imp        16x16 snow imp: 0-1 hovering (wings flap), 2 hit
  climb_cloud      32x16 grumpy snow cloud: 0-1 huffing, 2 hit (a snowball splat on its face)
  climb_snowball   8x8: 0 snowball, 1 splat
  climb_reindeer   32x32 the reindeer that tows you up (seen from below and the side): 0-1 flying
  climb_marks      16x16: 0 stomp star, 1 sparkle, 2 dizzy stars (over a knocked-down player)
  climb_frame      256x256 background: the side panels (screen columns 0-39 and 200-239) around the 160 px middle (a 144 px playfield inside candy-cane stripes)
  climb_bg_shop    256x256 backdrops, each tiling top to bottom, scrolled slowly behind the playfield:
  climb_bg_roofs     the workshop's toy shelves, the town's rooftops at night, the clouds, the stars
  climb_bg_clouds
  climb_bg_stars

The sprites share three palettes (PLAT, FOE, FX below), so the game uses few of the GBA's 16 sprite palettes.
"""
import math
import os
import random
import sys
from canvas import Canvas, rgb, write_json, save_png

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

BLUE = rgb("#3058c8")
BLUE_D = rgb("#202c70")
HAT = rgb("#282838")
FACE = rgb("#f0b890")
ICE = rgb("#a8e0f8")
ICE_D = rgb("#5890d0")
CLOUD = rgb("#a0a8c0")
CLOUD_D = rgb("#646c88")
CHEEK = rgb("#f08890")
FOE = [OUTLINE, RED, RED_D, BLUE, BLUE_D, HAT, GOLD, FACE, WHITE, ICE, ICE_D, CLOUD, CLOUD_D, CHEEK]

FUR_D = rgb("#5a3418")
FUR = rgb("#8c5a30")
FUR_L = rgb("#c89060")
CREAM = rgb("#f0d8b0")
ANTLER = rgb("#d8b880")
NOSE = rgb("#f02828")
FX = [OUTLINE, FUR_D, FUR, FUR_L, CREAM, ANTLER, NOSE, GOLD, WHITE, SNOW_S, STEEL, GREEN, RED, rgb("#fff080")]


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
def shelf(snowy):
    """A toy shelf: a light wooden plank (the surface is row 4) on two dark brackets."""
    c = Canvas(32, 16)
    c.rect(1, 4, 30, 4, WOOD_L)
    c.hline(1, 30, 6, WOOD)
    c.hline(1, 30, 7, WOOD)
    for x in (6, 14, 23):          # wood grain
        c.set(x, 5, WOOD)
    # Brackets under the plank.
    for bx in (5, 25):
        c.rect(bx, 8, 2, 4, WOOD_D)
        c.set(bx + 1, 12, WOOD_D)
    if snowy:
        c.hline(1, 30, 3, WHITE)
        c.hline(2, 29, 2, WHITE)
        for x in (4, 9, 13, 20, 27):
            c.set(x, 1, WHITE)
        for x in (3, 11, 18, 26):  # icicles under the plank
            c.set(x, 8, SNOW_S)
            c.set(x, 9, SNOW_S)
    else:
        # Little toys on the shelf's front edge would stick up into the feet: a red trim instead.
        c.hline(1, 30, 7, RED)
        for x in range(3, 30, 6):
            c.set(x, 7, GOLD)
    outline(c)
    return c


def gingerbread(stage):
    """Gingerbread biscuit bar with white icing zigzag and pink buttons. stage 0 whole, 1 cracked, 2 broken."""
    c = Canvas(32, 16)
    base = Canvas(30, 6)
    base.rect(0, 0, 30, 6, WOOD)
    base.hline(0, 29, 5, WOOD_D)
    for x in range(30):            # icing zigzag
        y = 1 + (1 if (x // 2) % 2 else 0)
        base.set(x, y, WHITE)
    for x in (5, 15, 24):
        base.set(x, 3, PINK)
        base.set(x + 1, 3, PINK)
    if stage == 0:
        c.blit(base, 1, 4)
    elif stage == 1:
        c.blit(base, 1, 4)
        for y, x in ((4, 15), (5, 16), (6, 15), (7, 16), (8, 16), (9, 15)):
            c.set(x, y, WOOD_D)
    else:
        left = Canvas(15, 6)
        right = Canvas(15, 6)
        for y in range(6):
            for x in range(15):
                left.set(x, y, base.get(x, y))
                right.set(x, y, base.get(15 + x, y))
        # The halves tip away from each other.
        for x in range(15):
            for y in range(6):
                v = left.get(x, y)
                if v is not None:
                    c.set(x, 6 + y + (14 - x) // 5, v)
                v = right.get(x, y)
                if v is not None:
                    c.set(17 + x, 6 + y + x // 5, v)
        c.set(15, 13, WOOD_L)
        c.set(13, 14, WOOD)
        c.set(19, 15, WOOD)
    outline(c)
    return c


def cloud_puff(popping):
    """A small fluffy cloud you can bounce on once."""
    c = Canvas(32, 16)
    if not popping:
        for cx, cy, r in ((8, 9, 4.5), (16, 7, 5.5), (24, 9, 4.5), (12, 10, 4), (20, 10, 4)):
            disc(c, cx, cy, r, WHITE)
        for x in range(4, 29):     # flat-ish shaded bottom
            for y in range(11, 15):
                if c.get(x, y) == WHITE and y >= 12:
                    c.set(x, y, SNOW_S)
        c.set(13, 7, SNOW_S)
        c.set(19, 6, SNOW_S)
    else:
        for cx, cy, r in ((5, 8, 2.5), (13, 5, 3), (21, 6, 2.5), (27, 10, 2), (10, 12, 2), (19, 12, 2.5)):
            disc(c, cx, cy, r, WHITE)
            c.set(int(cx), int(cy + r - 1), SNOW_S)
    outline(c, STEEL)
    return c


def toy_train(phase):
    """A toy train: engine (front, right) and one carriage. The roofs are the surface (row 4)."""
    c = Canvas(32, 16)
    # Carriage (left): green with gold windows.
    c.rect(1, 5, 13, 7, GREEN)
    c.hline(1, 13, 11, GREEN_D)
    c.rect(1, 4, 13, 1, RED)
    for wx in (3, 8):
        c.rect(wx, 6, 3, 3, GOLD)
    # Engine (right): red body, black boiler front, a cab with a gold window.
    c.rect(16, 4, 7, 8, RED)
    c.rect(18, 6, 3, 3, GOLD)
    c.rect(23, 7, 7, 5, RED)
    c.hline(23, 29, 7, RED_D)
    c.rect(29, 8, 2, 4, IRON)
    c.rect(25, 3, 2, 4, IRON)          # chimney
    c.set(25, 2, IRON)
    c.set(26, 2, IRON)
    c.rect(16, 4, 7, 1, IRON)          # cab roof
    c.hline(14, 15, 9, IRON)           # coupling
    # Wheels.
    for wx in (3, 10, 18, 26):
        c.rect(wx, 12, 3, 3, IRON)
        spoke = (wx + phase) % 2
        c.set(wx + 1, 13, GOLD if spoke else STEEL)
    outline(c)
    # Puff of steam over the chimney (not outlined).
    if phase == 0:
        c.set(24, 0, WHITE)
        c.set(25, 0, WHITE)
    else:
        c.set(26, 0, WHITE)
        c.set(27, 1, WHITE)
    return c


def flying_sled(phase):
    """Santa's spare sled: red with gold runners, a sparkle trail. The seat top is the surface (row 4)."""
    c = Canvas(32, 16)
    c.rect(3, 4, 25, 6, RED)
    c.hline(3, 27, 4, RED_D)
    c.hline(4, 26, 9, RED_D)
    c.rect(26, 2, 3, 7, RED)           # curled front
    c.set(28, 1, RED)
    c.hline(5, 25, 6, GOLD)            # gold trim
    # Runners.
    c.hline(2, 28, 12, GOLD)
    c.set(29, 11, GOLD)
    c.set(30, 10, GOLD)
    for x in (7, 22):
        c.vline(x, 10, 11, GOLD)
    outline(c)
    for i, (x, y) in enumerate(((0, 13), (1, 9), (0, 5))):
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


def make_platforms(previews):
    frames = [shelf(False), shelf(True), gingerbread(0), gingerbread(1), gingerbread(2), cloud_puff(False),
              cloud_puff(True), toy_train(0), toy_train(1), flying_sled(0), flying_sled(1), floor_board()]
    save_sprite(sheet(frames, 32, 16), "climb_platforms", PLAT, previews)


def jack(popped):
    """Jack-in-the-box: a red and gold box (rows 22-31) and, popped, a jester's head on a spring."""
    c = Canvas(16, 32)
    c.rect(2, 23, 12, 9, RED)
    c.rect(2, 23, 12, 1, GOLD)
    c.vline(7, 24, 31, GOLD)
    c.vline(8, 24, 31, GOLD)
    c.rect(4, 26, 2, 2, GOLD)
    c.rect(10, 28, 2, 2, GOLD)
    c.hline(2, 13, 31, RED_D)
    if not popped:
        c.rect(1, 21, 14, 2, GREEN)   # the shut lid
        c.hline(1, 14, 22, GREEN_D)
        c.set(14, 25, WOOD_L)         # the crank
        c.set(15, 24, WOOD_L)
    else:
        c.rect(0, 15, 2, 7, GREEN)    # the lid, flung open to the left
        c.vline(1, 15, 21, GREEN_D)
        for i, y in enumerate(range(12, 23)):   # the spring
            c.set(6 + (i % 2) * 3, y, STEEL)
            c.set(7 + (i % 2), y, WHITE if i % 2 else STEEL)
        disc(c, 8, 6, 4.5, SKIN)      # the jester's head
        c.set(6, 6, OUTLINE)
        c.set(10, 6, OUTLINE)
        c.set(8, 8, RED)
        c.hline(6, 10, 9, RED_D)
        c.hline(3, 13, 2, PINK)       # a two-pointed hat
        c.rect(3, 0, 2, 2, PINK)
        c.rect(12, 0, 2, 2, GREEN)
        c.set(5, 1, PINK)
        c.set(11, 1, GREEN)
        c.hline(4, 12, 11, WHITE)     # ruff
    outline(c)
    return c


def make_spring(previews):
    save_sprite(sheet([jack(False), jack(True)], 16, 32), "climb_spring", PLAT, previews)


# ---------------------------------------------------------------------------------------------- enemies
def soldier(step):
    """A wind-up toy soldier marching right (the game flips it): tall black hat, red coat, a gold key."""
    c = Canvas(16, 32)
    if step == 2:                      # knocked out: tipped over, stars come from the game
        c.rect(1, 25, 4, 5, HAT)
        c.rect(5, 25, 3, 5, FACE)
        c.rect(8, 24, 5, 7, RED)
        c.rect(13, 25, 3, 5, BLUE)
        c.set(6, 26, OUTLINE)
        c.set(6, 28, OUTLINE)
        c.rect(9, 21, 1, 3, GOLD)
        c.rect(8, 20, 3, 1, GOLD)
        outline(c)
        return c
    c.rect(5, 10, 6, 6, HAT)           # the tall hat
    c.hline(5, 10, 10, IRON_HAT)
    c.rect(5, 15, 6, 1, GOLD)          # chin strap
    c.rect(6, 16, 4, 3, FACE)
    c.set(8, 17, OUTLINE)
    c.set(6, 18, CHEEK)
    c.rect(4, 19, 8, 6, RED)           # coat
    c.vline(7, 19, 24, GOLD)           # buttons
    c.hline(4, 11, 22, WHITE)          # belt
    c.rect(1, 18, 3, 3, GOLD)          # the wind-up key on his back
    c.set(2, 17 if step == 0 else 21, GOLD)
    c.set(0, 19, GOLD)
    if step == 0:                      # legs
        c.rect(5, 25, 2, 6, BLUE)
        c.rect(9, 25, 2, 6, BLUE)
        c.hline(4, 6, 31, OUTLINE_FOE)
        c.hline(9, 11, 31, OUTLINE_FOE)
    else:
        c.rect(6, 25, 2, 6, BLUE)
        c.rect(8, 25, 2, 5, BLUE_D)
        c.hline(6, 8, 31, OUTLINE_FOE)
        c.hline(8, 10, 30, OUTLINE_FOE)
    c.rect(12, 19, 2, 5, RED_D)        # arm swinging
    c.set(12 + step, 24, FACE)
    outline(c)
    return c


IRON_HAT = rgb("#282838")
OUTLINE_FOE = OUTLINE


def imp(frame):
    """A snow imp: a round icy blue sprite with pointy ears, frosty wings and a cheeky grin."""
    c = Canvas(16, 16)
    hit = frame == 2
    disc(c, 8, 9, 5, ICE)
    for x in range(4, 13):
        for y in range(11, 15):
            if c.get(x, y) == ICE:
                c.set(x, y, ICE_D)
    c.set(4, 3, ICE)                   # ears
    c.set(4, 4, ICE)
    c.set(5, 5, ICE)
    c.set(12, 3, ICE)
    c.set(12, 4, ICE)
    c.set(11, 5, ICE)
    if hit:
        for x, y in ((6, 8), (10, 8)):
            c.set(x - 1, y - 1, OUTLINE)
            c.set(x + 1, y + 1, OUTLINE)
            c.set(x, y, OUTLINE)
        c.hline(7, 9, 11, OUTLINE)
    else:
        c.set(6, 8, OUTLINE)
        c.set(10, 8, OUTLINE)
        c.set(6, 7, WHITE)
        c.set(10, 7, WHITE)
        c.hline(6, 10, 11, OUTLINE)    # grin
        c.set(5, 10, OUTLINE)
        c.set(11, 10, OUTLINE)
        c.set(4, 10, CHEEK)
        c.set(12, 10, CHEEK)
    # Wings, up or down.
    up = frame == 0
    for side in (-1, 1):
        x0 = 8 + side * 6
        if up:
            c.set(x0, 6, WHITE)
            c.set(x0 + side, 5, WHITE)
            c.set(x0 + side, 6, WHITE)
            c.set(x0 + 2 * side, 4, WHITE)
        else:
            c.set(x0, 10, WHITE)
            c.set(x0 + side, 11, WHITE)
            c.set(x0 + side, 10, WHITE)
            c.set(x0 + 2 * side, 12, WHITE)
    outline(c)
    return c


def grumpy_cloud(frame):
    """A grumpy snow cloud: dark-bottomed, frowning, puffing a little gust."""
    c = Canvas(32, 16)
    for cx, cy, r in ((8, 9, 5), (15, 6, 6), (23, 8, 5.5), (12, 10, 4.5), (20, 11, 4)):
        disc(c, cx, cy, r, CLOUD)
    for x in range(32):
        for y in range(10, 16):
            if c.get(x, y) == CLOUD:
                c.set(x, y, CLOUD_D)
    # Face.
    c.hline(10, 12, 6, OUTLINE)        # angry brows
    c.set(13, 7, OUTLINE)
    c.hline(18, 20, 6, OUTLINE)
    c.set(17, 7, OUTLINE)
    if frame == 2:
        c.rect(11, 8, 2, 2, OUTLINE)
        disc(c, 18, 9, 2.5, WHITE)     # splat
        c.set(21, 7, WHITE)
        c.set(15, 11, WHITE)
    else:
        c.rect(11, 8, 2, 2, OUTLINE)
        c.rect(18, 8, 2, 2, OUTLINE)
        c.hline(13, 17, 11 if frame == 0 else 12, OUTLINE)   # a frown
        c.set(12, 12 if frame == 0 else 13, OUTLINE)
        c.set(18, 12 if frame == 0 else 13, OUTLINE)
    outline(c)
    # Snowflakes falling under it.
    flakes = ((6, 15), (14, 15), (26, 14)) if frame == 0 else ((10, 15), (21, 15), (29, 13))
    for x, y in flakes:
        c.set(x, y, WHITE)
    return c


def make_enemies(previews):
    save_sprite(sheet([soldier(0), soldier(1), soldier(2)], 16, 32), "climb_soldier", FOE, previews)
    save_sprite(sheet([imp(0), imp(1), imp(2)], 16, 16), "climb_imp", FOE, previews)
    save_sprite(sheet([grumpy_cloud(0), grumpy_cloud(1), grumpy_cloud(2)], 32, 16), "climb_cloud", FOE, previews)


# ---------------------------------------------------------------------------------------------- fx
def snowball(frame):
    c = Canvas(8, 8)
    if frame == 0:
        disc(c, 4, 4, 2.6, WHITE)
        c.set(5, 5, SNOW_S)
        c.set(4, 5, SNOW_S)
        outline(c, STEEL)
    else:
        for x, y in ((1, 1), (6, 1), (3, 3), (4, 4), (1, 6), (6, 6), (4, 2), (2, 4), (5, 5)):
            c.set(x, y, WHITE)
    return c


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
    if frame == 0:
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
    outline(c)
    # Sparkle trail behind.
    for i, (x, y) in enumerate(((1, 18), (3, 22), (0, 25), (2, 15))):
        if (i + frame) % 2 == 0:
            c.set(x, y, rgb("#fff080"))
    return c


def marks(frame):
    c = Canvas(16, 16)
    if frame == 0:                     # stomp: a yellow burst
        for i in range(8):
            a = i * math.pi / 4
            for r in (4, 5, 6):
                c.set(int(round(8 + r * math.cos(a))), int(round(8 + r * math.sin(a))), rgb("#fff080"))
        disc(c, 8, 8, 2, WHITE)
    elif frame == 1:                   # sparkle
        c.vline(8, 2, 13, rgb("#fff080"))
        c.hline(2, 13, 8, rgb("#fff080"))
        c.set(8, 8, WHITE)
        for d in (1, 2):
            c.set(8 + d, 8 + d, GOLD)
            c.set(8 - d, 8 - d, GOLD)
            c.set(8 + d, 8 - d, GOLD)
            c.set(8 - d, 8 + d, GOLD)
    else:                              # dizzy stars
        for x, y in ((3, 6), (12, 4), (8, 10)):
            c.set(x, y, rgb("#fff080"))
            c.set(x - 1, y, GOLD)
            c.set(x + 1, y, GOLD)
            c.set(x, y - 1, GOLD)
            c.set(x, y + 1, GOLD)
    return c


def make_fx(previews):
    save_sprite(sheet([snowball(0), snowball(1)], 8, 8), "climb_snowball", FX, previews)
    save_sprite(sheet([reindeer(0), reindeer(1)], 32, 32), "climb_reindeer", FX, previews)
    save_sprite(sheet([marks(0), marks(1), marks(2)], 16, 16), "climb_marks", FX, previews)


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


# Backdrops are kept dim and low in contrast, so the bright, outlined platforms and toys in front read clearly.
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
    make_enemies(previews)
    make_fx(previews)
    bg_frame(previews)
    bg_shop(previews)
    bg_roofs(previews)
    bg_clouds(previews)
    bg_stars(previews)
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
