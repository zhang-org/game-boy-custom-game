"""Generates the Winter Derby art in gba/graphics/horse/.

    python3 tools/art/make_horse.py [PREVIEW_DIR]   # PREVIEW_DIR: optional, writes scaled PNG previews

Sprites (4bpp, 15 colours + transparent):
  horse_horse.bmp      64x64 frames: 0-3 gallop, 4 jump (legs tucked), 5 stumble, 6 stand; 7-13 the same with
                       the harness and its jingle bells on (decision 0113). The horse fills
                       the bottom 48 rows (hooves on row 47); the room above keeps the head from being cut off
  horse_rival_pal.bmp  palette swap for the rival's horse (grey horse, blue blanket); same colour order
  horse_obstacles.bmp  16x32 frames: 0 low fence, 1 tall fence (cross-country's post and rails), 2 low fence
                       knocked, 3 tall fence knocked, 4 hay bale, 5 hay bale knocked, 6 distance flag
  horse_fences.bmp     32x64 frames: the show jumping fences and the garland (decisions 0020, 0025, 0032), 3 per
                       element (standing, a pole falling, down): see FENCE_ELEMENTS; then the near half of each of
                       those 18, drawn again in front of the horse (v0.6.1)
  horse_rings.bmp      32x64 frames: the ring (decision 0032): 0 far half, 1 near half, 2 knocked (on the ground),
                       3 the near half of 2
  horse_ribbon.bmp     8x32 frames: 0 a piece of the ribbon a ring hangs from, 1 its top end with a gold hanger
  horse_banner.bmp     16x16 frames: 0 left end, 1 middle, 2 right end of the white plate behind messages
  horse_drift.bmp      32x16 frames: 0 snow drift, 1 snow drift kicked flat
  horse_puff.bmp       16x16 frames: 0-2 snow puff (landing dust)
Backgrounds (bpp_4_auto, each image uses <= 15 colours so it needs one palette bank):
  horse_far.bmp   256x256  sky, clouds, distant mountains (scrolls slowest)
  horse_mid.bmp   512x256  snowy hills, pine trees, a red barn and a farmhouse
  horse_near.bmp  256x256  paddock fence, the rival's lane, the main track, the front snow bank

All art is original and drawn with code; tweak the shapes and colours below and re-run.
"""
import math
import os
import sys

from canvas import Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "horse")

SPRITE_JSON = '{\n    "type": "sprite",\n    "height": %d\n}'
BG_JSON = '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_4_auto"\n}'
PAL_JSON = '{\n    "type": "sprite_palette",\n    "bpp_mode": "bpp_4"\n}'


# ----------------------------------------------------------------------------- drawing helpers
def disc(c, cx, cy, r, col):
    for y in range(int(cy - r) - 1, int(cy + r) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                c.set(x, y, col)


def thick_line(c, x0, y0, x1, y1, r, col):
    n = max(1, int(max(abs(x1 - x0), abs(y1 - y0)) * 2))
    for i in range(n + 1):
        t = i / n
        disc(c, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, r, col)


def outline_all(c, col, keep=()):
    """1px outline around every opaque pixel (4-neighbourhood)."""
    marks = []
    off = getattr(c, "off", 0)
    for y in range(-off, c.h - off):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if c.get(x + dx, y + dy) is not None:
                    marks.append((x, y))
                    break
    for x, y in marks:
        c.set(x, y, col)


def layer(dst, src):
    if getattr(dst, "off", 0) or getattr(src, "off", 0):
        for i, p in enumerate(src.px):      # same-size tall canvases: copy the raw pixels
            if p is not None:
                dst.px[i] = p
    else:
        dst.blit(src, 0, 0)


# The horse is drawn in the old 64x32 coordinates (hooves on row 31) but saved in 64x64 frames with
# HORSE_TOP extra rows above, so the head and ears are never cut off (they reach row -2 when jumping).
# The sprite's centre stays on old row 16, so the game positions it exactly as before.
HORSE_TOP = 16


class Tall(Canvas):
    off = HORSE_TOP

    def __init__(self):
        super().__init__(64, 64)

    def get(self, x, y):
        return super().get(x, y + HORSE_TOP)

    def set(self, x, y, c):
        super().set(x, y + HORSE_TOP, c)


def recolor(c, mapping):
    c.px = [mapping.get(p, p) for p in c.px]


# ----------------------------------------------------------------------------- the horse
OUTLINE = rgb("#301820")
COAT = rgb("#b8602c")
COAT_S = rgb("#86401c")
COAT_L = rgb("#e08c4c")
MANE = rgb("#f8e0a8")
MANE_S = rgb("#c8a060")
HOOF = rgb("#403840")
BLANKET = rgb("#d83838")
BLANKET_S = rgb("#982030")
TRIM = rgb("#f8c840")
SADDLE = rgb("#5c3420")
EYE = rgb("#181018")
WHITE = rgb("#f8f8f8")
MUZZLE = rgb("#6c3424")
FAR_LEG = rgb("#6c3018")

HORSE_PALETTE = [OUTLINE, COAT, COAT_S, COAT_L, MANE, MANE_S, HOOF, BLANKET, BLANKET_S, TRIM, SADDLE, EYE,
                 WHITE, MUZZLE, FAR_LEG]

# The rival rides a dapple-grey horse with a dark mane and a blue blanket (same colour order).
RIVAL_PALETTE = [rgb("#282838"), rgb("#c0c0d0"), rgb("#8888a0"), rgb("#e8e8f0"), rgb("#484058"),
                 rgb("#302838"), rgb("#383040"), rgb("#3070d8"), rgb("#204098"), rgb("#f8f8f8"),
                 rgb("#383038"), rgb("#181018"), rgb("#f8f8f8"), rgb("#707088"), rgb("#686880")]

# Leg poses: (hip angle, knee angle) in degrees from straight down; positive = pointing forward.
# Order: front near, front far, hind near, hind far. bob moves the body up (-) / down (+).
POSES = {
    "gallop0": dict(legs=[(45, 70), (30, 45), (-40, -60), (-25, -40)], bob=-1),
    "gallop1": dict(legs=[(25, 15), (40, 60), (-10, 5), (-30, -45)], bob=0),
    "gallop2": dict(legs=[(-10, -60), (5, 0), (25, 0), (10, -5)], bob=1),
    "gallop3": dict(legs=[(5, -30), (-20, -50), (10, 20), (30, 15)], bob=0),
    "jump":    dict(legs=[(60, -40), (50, -50), (-55, -80), (-45, -70)], bob=-1, head=-1),
    "stumble": dict(legs=[(35, 30), (-15, -10), (-10, -20), (5, 0)], bob=2, head=4),
    "stand":   dict(legs=[(2, 0), (-4, 0), (0, 2), (6, 0)], bob=0),
}
FRAMES = ["gallop0", "gallop1", "gallop2", "gallop3", "jump", "stumble", "stand"]

UPPER, LOWER = 6.5, 7.0
FRONT_HIP = (41, 17)
HIND_HIP = (19, 17)


def leg(c, hip, angles, col, bob):
    hx, hy = hip[0], hip[1] + bob
    a1, a2 = math.radians(angles[0]), math.radians(angles[1])
    kx, ky = hx + math.sin(a1) * UPPER, hy + math.cos(a1) * UPPER
    fx, fy = kx + math.sin(a2) * LOWER, ky + math.cos(a2) * LOWER
    # Keep standing hooves on the ground line.
    if fy > 30.5:
        shift = fy - 30.5
        ky -= shift
        fy -= shift
    thick_line(c, hx, hy - 2, kx, ky, 2.0, col)
    thick_line(c, kx, ky, fx, fy, 1.3, col)
    # Hoof: a small dark blob at the end, angled with the lower leg.
    disc(c, fx + math.sin(a2) * 0.8, fy + math.cos(a2) * 0.8, 1.4, HOOF)


def bell(c, x, y):
    """A round gold jingle bell, 3x3 and a dark outline, (x, y) its middle."""
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            if abs(dx) + abs(dy) <= 3:
                c.set(x + dx, y + dy, OUTLINE)
    for dy in range(-1, 2):
        for dx in range(-1, 2):
            c.set(x + dx, y + dy, TRIM)
    c.set(x - 1, y - 1, WHITE)
    c.set(x, y + 1, OUTLINE)


def harness(c, bob, head):
    """The red harness with gold jingle bells from Ella (decision 0113): a collar round the base of the neck and a strap
    round the rump to the blanket, each edged dark so the red stands out on the brown coat, with five big bells."""
    body = list(c.px)

    def strap(points, rows):
        for x, y in points:
            for dy, col in rows:
                at = body[(int(y) + dy + HORSE_TOP) * 64 + int(x)]
                if at is not None and at != OUTLINE:
                    c.set(int(x), int(y) + dy, col)

    collar = [(39 + i, 6 + i * 0.9 + bob + head * i / 14) for i in range(10)]
    strap(collar, ((-2, OUTLINE), (2, OUTLINE), (-1, BLANKET), (0, BLANKET), (1, BLANKET_S)))
    strap([(x, 10 + bob) for x in range(12, 22)], ((-1, OUTLINE), (2, OUTLINE), (0, BLANKET), (1, BLANKET)))
    for x, y in ((14, 14), (19, 14)):
        bell(c, x, y + bob)
    for i, dy in ((1, 3), (5, 3), (8, 4)):
        x, y = collar[i]
        bell(c, int(x) - (1 if i < 8 else 2), int(y) + dy)


def horse_frame(name, bells=False):
    pose = POSES[name]
    bob = pose["bob"]
    head = pose.get("head", 0)
    legs = pose["legs"]
    c = Tall()

    # Far legs (darker), each outlined so they read as separate from the near legs.
    far = Tall()
    leg(far, FRONT_HIP, legs[1], FAR_LEG, bob)
    leg(far, HIND_HIP, legs[3], FAR_LEG, bob)
    outline_all(far, OUTLINE)
    layer(c, far)

    # Tail (behind the body): flows back in the wind.
    tail = Tall()
    tail_pts = [(13, 10), (9, 10), (6, 12), (4, 15), (3, 19)] if name != "stand" else \
        [(13, 10), (11, 12), (10, 16), (10, 20), (10, 23)]
    for (x0, y0), (x1, y1) in zip(tail_pts, tail_pts[1:]):
        thick_line(tail, x0, y0 + bob, x1, y1 + bob, 2.0 if x0 > 8 else 1.6, MANE)
    for x, y in [(p[0], p[1] + bob + 1) for p in tail_pts[1:]]:
        tail.set(int(x), int(y) + 1, MANE_S)
    outline_all(tail, OUTLINE)
    layer(c, tail)

    # Near legs.
    near = Tall()
    leg(near, FRONT_HIP, legs[0], COAT, bob)
    leg(near, HIND_HIP, legs[2], COAT, bob)
    outline_all(near, OUTLINE)
    layer(c, near)

    # Body, neck and head as one shape.
    b = Tall()
    b.ellipse(30, 13.5 + bob, 14, 6, COAT)          # barrel
    b.ellipse(19, 12.5 + bob, 7.5, 6.5, COAT)       # hindquarters
    b.ellipse(40, 13.5 + bob, 6.5, 6, COAT)         # chest
    hb = bob + head
    thick_line(b, 40, 12 + bob, 49, 4.5 + hb, 4.0, COAT)  # neck
    b.ellipse(52, 4.5 + hb, 5, 3.6, COAT)                 # head
    b.ellipse(57, 7.5 + hb, 3.6, 2.8, COAT)               # muzzle
    # Shading: highlight along the top edge, shadow along the belly.
    for y in range(-HORSE_TOP, 32):
        for x in range(64):
            if b.get(x, y) != COAT:
                continue
            if b.get(x, y - 1) is None and y < 12 + bob:
                b.set(x, y, COAT_L)
            elif b.get(x, y + 2) is None or (b.get(x, y + 3) is None and x < 46):
                b.set(x, y, COAT_S)
    # Muzzle tip darker, nostril, eye with a glint.
    for y in range(-HORSE_TOP, 32):
        for x in range(58, 64):
            if b.get(x, y) in (COAT, COAT_S, COAT_L):
                b.set(x, y, MUZZLE)
    b.set(59, 7 + hb, EYE)
    b.set(53, 3 + hb, EYE)
    b.set(53, 4 + hb, EYE)
    b.set(52, 3 + hb, WHITE)
    # A white blaze down the face.
    for x, y in ((55, 4), (56, 5), (57, 6)):
        b.set(x, y + hb, WHITE)
    # Ears.
    b.set(50, 0 + hb, COAT)
    b.set(50, 1 + hb, COAT)
    b.set(51, 1 + hb, COAT_S)
    # Red winter blanket over the back with a gold trim, and the saddle on top.
    for y in range(-HORSE_TOP, 32):
        for x in range(22, 38):
            if b.get(x, y) is not None and y <= 16 + bob:
                b.set(x, y, BLANKET if y < 14 + bob else BLANKET_S)
        if b.get(22, y) is not None and y <= 16 + bob:
            b.set(22, y, BLANKET_S)
    for x in range(22, 38):
        b.set(x, 17 + bob, TRIM)
    for x in range(26, 34):
        b.set(x, 7 + bob, SADDLE)
        b.set(x, 8 + bob, SADDLE)
    b.set(25, 6 + bob, SADDLE)
    b.set(34, 7 + bob, SADDLE)
    # Girth strap.
    for y in range(9, 18):
        b.set(31, y + bob, SADDLE)
    # Bridle.
    for x, y in ((54, 6), (55, 7), (56, 8)):
        b.set(x, y + hb, SADDLE)
    outline_all(b, OUTLINE)
    layer(c, b)

    # Mane along the top of the neck, blowing back, plus a forelock.
    for i in range(7):
        t = i / 6
        x = 42 + t * 7
        y = 7.5 + bob - t * 6 + (head * t)
        disc(c, x, y, 1.5, MANE)
        c.set(int(x) - 2, int(y) + (1 if name != "stand" else 2), MANE_S)
    c.set(51, 2 + hb, MANE)
    c.set(52, 2 + hb, MANE)
    c.set(52, 1 + hb, MANE_S)
    if bells:
        harness(c, bob, head)
    return c


def horse_sheet(palette):
    s = Canvas(64, 64 * 2 * len(FRAMES))
    for i, f in enumerate(FRAMES):
        s.blit(horse_frame(f), 0, 64 * i)
        s.blit(horse_frame(f, bells=True), 0, 64 * (len(FRAMES) + i))
    if palette is not HORSE_PALETTE:
        recolor(s, dict(zip(HORSE_PALETTE, palette)))
    return s


# ----------------------------------------------------------------------------- obstacles
WOOD = rgb("#a86c34")
WOOD_S = rgb("#704420")
WOOD_L = rgb("#d09858")
WOOD_O = rgb("#382018")
SNOW = rgb("#f8f8f8")
SNOW_S = rgb("#b8d0f0")
HAY = rgb("#e8c048")
HAY_S = rgb("#b88828")
HAY_L = rgb("#f8e888")
FLAG = rgb("#e03838")
FLAG_S = rgb("#a02028")
POLE = rgb("#e8e8f0")
TWINE = rgb("#985828")

POLE_BLUE = rgb("#3868d0")
POLE_BLUE_S = rgb("#284090")
OBST_PALETTE = [WOOD_O, WOOD, WOOD_S, WOOD_L, SNOW, SNOW_S, HAY, HAY_S, HAY_L, FLAG, FLAG_S, POLE, TWINE,
                POLE_BLUE, POLE_BLUE_S]


def snow_cap(c, x0, x1, y):
    for x in range(x0, x1 + 1):
        c.set(x, y, SNOW)
        c.set(x, y + 1, SNOW_S if (x % 3 == 0) else SNOW)
    c.set(x0, y + 1, SNOW_S)


def fence(height, rails):
    """Two posts with rails between them, standing on row 31, `height` px tall (snow cap included)."""
    c = Canvas(16, 32)
    top = 32 - height
    p = Canvas(16, 32)
    for px in (2, 12):
        p.rect(px, top + 2, 2, height - 2, WOOD)
        p.vline(px + 1, top + 2, 31, WOOD_S)
    for i in range(rails):
        ry = top + 4 + i * ((height - 8) // max(1, rails - 1) if rails > 1 else 0)
        p.rect(1, ry, 15, 2, WOOD)
        p.hline(1, 15, ry, WOOD_L)
    outline_all(p, WOOD_O)
    layer(c, p)
    # Snow on the post tops and the top rail.
    snow_cap(c, 1, 4, top)
    snow_cap(c, 11, 14, top)
    ry = top + 4
    for x in range(2, 15):
        c.set(x, ry - 1, SNOW)
    return c


def fence_knocked(height):
    """The same fence after the horse crashed through it: rails on the ground, posts leaning."""
    c = Canvas(16, 32)
    p = Canvas(16, 32)
    h = height - 4
    for i in range(h):
        p.set(2 + i // 5, 31 - i, WOOD)
        p.set(3 + i // 5, 31 - i, WOOD_S)
        p.set(12 + i // 6, 31 - i, WOOD)
        p.set(13 + i // 6, 31 - i, WOOD_S)
    p.rect(0, 28, 16, 2, WOOD)
    p.hline(0, 15, 28, WOOD_L)
    for x in range(4, 13):
        p.set(x, 25 + (x - 4) // 3, WOOD)
    outline_all(p, WOOD_O)
    layer(c, p)
    for x in (1, 5, 9, 14):
        c.set(x, 30, SNOW)
        c.set(x + 1, 30, SNOW)
    return c


def hay_bale(knocked=False):
    c = Canvas(16, 32)
    b = Canvas(16, 32)
    if not knocked:
        b.rect(1, 21, 14, 10, HAY)
        for x in range(1, 15):
            b.set(x, 30, HAY_S)
            b.set(x, 21, HAY_L)
        for y in range(22, 30):
            for x in range(1, 15):
                if (x + y * 2) % 7 == 0:
                    b.set(x, y, HAY_S)
        for x in (4, 11):
            b.vline(x, 21, 30, TWINE)
        outline_all(b, WOOD_O)
        layer(c, b)
        for x in range(1, 15):
            c.set(x, 20, SNOW)
        for x in (2, 3, 7, 8, 9, 12, 13):
            c.set(x, 19, SNOW)
            c.set(x, 21, SNOW_S if x % 2 else SNOW)
    else:
        for (x, y) in ((1, 27), (6, 28), (11, 26)):
            b.rect(x, y, 5, 4, HAY)
            b.hline(x, x + 4, y, HAY_L)
            b.set(x + 2, y + 2, HAY_S)
        outline_all(b, WOOD_O)
        layer(c, b)
        for x in (0, 5, 10, 15):
            c.set(x, 30, HAY_L)
    return c


def flag():
    c = Canvas(16, 32)
    p = Canvas(16, 32)
    p.rect(3, 4, 2, 28, POLE)
    p.vline(4, 4, 31, SNOW_S)
    for y in range(5, 13):
        w = 9 - abs(y - 9) * 2 // 2
        p.hline(5, 5 + max(1, w), y, FLAG)
    p.hline(5, 12, 11, FLAG_S)
    p.hline(5, 11, 12, FLAG_S)
    outline_all(p, WOOD_O)
    layer(c, p)
    disc(c, 4, 3, 1.6, HAY)
    c.set(4, 2, HAY_L)
    for x in range(1, 8):
        c.set(x, 31, SNOW)
    return c


def banner_plate():
    """The white plate behind the in-game messages (so red text reads over the red barn too): 16x16 pieces,
    0 the left end, 1 the middle (repeats), 2 the right end. A plain white sign with a soft grey edge."""
    frames = []
    for piece in range(3):
        c = Canvas(16, 16)
        for x in range(16):
            if piece == 0 and x < 1 or piece == 2 and x > 14:
                continue
            for y in range(1, 15):
                c.set(x, y, rgb("#f8f8f8"))
            c.set(x, 0, STONE_S)
            c.set(x, 15, STONE_S)
            c.set(x, 14, SNOW_S)
        if piece == 0:
            c.vline(0, 1, 14, STONE_S)
            c.set(0, 0, None)
            c.set(0, 15, None)
            c.set(1, 1, STONE_S)
            c.set(1, 14, STONE_S)
        if piece == 2:
            c.vline(15, 1, 14, STONE_S)
            c.set(15, 0, None)
            c.set(15, 15, None)
            c.set(14, 1, STONE_S)
            c.set(14, 14, STONE_S)
        frames.append(c)
    return frames


def obstacle_sheet():
    frames = [fence(15, 2), fence(23, 3), fence_knocked(15), fence_knocked(23), hay_bale(), hay_bale(True), flag()]
    s = Canvas(16, 32 * len(frames))
    for i, f in enumerate(frames):
        s.blit(f, 0, 32 * i)
    return s


def drift_sheet():
    s = Canvas(32, 32)
    for i, h in enumerate((10, 4)):
        c = Canvas(32, 16)
        for x in range(32):
            t = (x - 15.5) / 15.5
            top = 16 - int(round(h * max(0.0, 1 - t * t) ** 0.6)) - (1 if i == 0 and 4 < x < 28 else 0)
            for y in range(max(0, top), 16):
                c.set(x, y, SNOW)
        for y in range(16):
            for x in range(32):
                if c.get(x, y) == SNOW and (x > 18 and c.get(x + 3, y) != SNOW or y == 15):
                    c.set(x, y, SNOW_S)
        outline_all(c, STONE)
        if i == 1:
            for x in (5, 12, 20, 26):
                c.set(x, 10, SNOW)
        s.blit(c, 0, 16 * i)
    return s


def smoke_puff(i):
    """The farmhouse's chimney smoke (decision 0060): a puff that grows as it rises (i = 0, 1, 2), puffy on top,
    then thins out. The game (horse_ride.cpp) sends 4 of them up from the chimney, like the town's chimneys."""
    c = Canvas(16, 16)
    r = (1.6, 2.4, 3.2)[i]
    disc(c, 8, 9, r, SNOW)
    if i > 0:
        disc(c, 8 - r * 0.7, 9.5, r * 0.6, SNOW)
        disc(c, 8 + r * 0.6, 8.5, r * 0.7, SNOW)
    if i < 2:
        outline_all(c, SNOW_S)
    else:
        # the last, biggest puff thins out: a dither of the shadow colour inside, no outline
        for y in range(16):
            for x in range(16):
                if c.get(x, y) is not None and (x + y) % 2 == 0:
                    c.set(x, y, SNOW_S)
    return c


SMOKE_FIRST_FRAME = 3           # horse_puff's frames 3-5 (horse_ride.cpp: SMOKE_FRAME)


def puff_sheet():
    s = Canvas(16, 48 + 48)
    for i, (r, n) in enumerate(((2.5, 3), (3.5, 4), (3.0, 4))):
        c = Canvas(16, 16)
        for k in range(n):
            a = math.pi * (0.15 + 0.7 * k / max(1, n - 1))
            cx = 8 - math.cos(a) * (2 + i * 2)
            cy = 13 - math.sin(a) * (1 + i * 2)
            disc(c, cx, cy, r if i < 2 else r - k * 0.4, SNOW if i < 2 else SNOW_S)
        if i < 2:
            outline_all(c, SNOW_S)
        s.blit(c, 0, 16 * i)
    for i in range(3):
        s.blit(smoke_puff(i), 0, 16 * (SMOKE_FIRST_FRAME + i))
    return s


# ----------------------------------------------------------------------------- race course + HUD
# Walls, the finish line, the rhythm lane and the progress bar share ONE palette
# (COURSE_PAL; the snow drift and puffs use it too), so the race needs only one more palette slot.
STONE = rgb("#8890a0")
STONE_S = rgb("#586070")
STONE_L = rgb("#b8c0c8")
WATER = rgb("#3870c0")
WATER_D = rgb("#204888")
ICE = rgb("#90c8f0")
INK = rgb("#282830")
GOLD = rgb("#f8c840")
GOLD_D = rgb("#c08820")
PIN_RED = rgb("#e03838")
PIN_BLUE = rgb("#3070d8")
GREEN = rgb("#48b048")
COURSE_PAL = [INK, STONE, STONE_S, STONE_L, SNOW, SNOW_S, WATER, WATER_D, ICE, GOLD, GOLD_D, PIN_RED, PIN_BLUE,
              GREEN, WOOD]


def stone_wall(knocked=False):
    """A dry stone wall with a snow cap: 32x32, 20 px wide, 26 px tall (snow included), foot on row 31."""
    c = Canvas(32, 32)
    w = Canvas(32, 32)
    if not knocked:
        top = 8
        for row, y in enumerate(range(top, 32, 4)):
            shift = 0 if row % 2 else 3
            for x in range(6, 26):
                w.set(x, y, STONE_S)                       # mortar line
                for yy in range(y + 1, min(y + 4, 32)):
                    edge = (x - 6 + shift) % 6 == 0
                    w.set(x, yy, STONE_S if edge else (STONE_L if yy == y + 1 else STONE))
        outline_all(w, INK)
        layer(c, w)
        for x in range(5, 27):                             # snow cap, drooping over the edge
            c.set(x, top - 2, SNOW_S if x in (5, 26) else SNOW)
            c.set(x, top - 1, SNOW)
            if x % 5 == 1:
                c.set(x, top, SNOW)
                c.set(x, top + 1, SNOW_S)
        for x in range(8, 24):
            c.set(x, top - 3, SNOW if 9 < x < 22 else SNOW_S)
        c.set(x, top - 3, SNOW_S)
    else:
        for (x, y, ww) in ((3, 27, 7), (10, 28, 6), (16, 26, 8), (24, 28, 6), (12, 23, 6)):
            w.rect(x, y, ww, 32 - y, STONE)
            w.hline(x, x + ww - 1, y, STONE_L)
        outline_all(w, INK)
        layer(c, w)
        for x in (4, 9, 18, 27):
            c.set(x, 25, SNOW)
            c.set(x + 1, 25, SNOW)
    return c


def finish_pole():
    """The finish post with a checkered flag: 32x64 (the post is on the left, at x 2-4; the flag flies to
    the right), foot on row 63 (stands on the bank between lanes)."""
    c = Canvas(32, 64)
    p = Canvas(32, 64)
    p.rect(2, 6, 3, 58, STONE_L)
    for y in range(6, 64):
        if (y // 4) % 2:
            p.set(3, y, PIN_RED)
            p.set(2, y, PIN_RED)
    for y in range(7, 23):
        wave = 1 if 10 < y < 18 else 0
        for x in range(5, 27):
            p.set(x, y + (wave if x > 15 else 0), INK if ((x - 5) // 4 + (y - 7) // 4) % 2 else SNOW)
    outline_all(p, INK)
    layer(c, p)
    disc(c, 3.5, 4, 2.2, GOLD)
    c.set(3, 3, rgb("#f8f8f8"))
    return c


def finish_strip():
    """A checkered line painted across a lane: 8x32 (two squares wide), drawn flat on the track."""
    c = Canvas(8, 32)
    for y in range(32):
        for x in range(8):
            c.set(x, y, INK if (x // 4 + y // 4) % 2 else SNOW)
    return c


def horseshoe(dim=False):
    """A beat note in the rhythm lane: a golden horseshoe, 16x16. dim = a beat that went by."""
    c = Canvas(16, 16)
    body, shade = (GOLD, GOLD_D) if not dim else (STONE_L, STONE)
    for y in range(16):
        for x in range(16):
            dx, dy = (x + 0.5 - 8) / 6.5, (y + 0.5 - 7) / 6.5
            r = dx * dx + dy * dy
            if 0.36 <= r <= 1.0 and y < 15:
                c.set(x, y, shade if y > 9 or dx > 0.55 else body)
    for y in range(9, 15):                          # the shoe is open at the bottom
        for x in range(6, 10):
            c.set(x, y, None)
    for (x, y) in ((3, 6), (12, 6), (4, 10), (11, 10)):
        c.set(x, y, INK)                            # nail holes
    outline_all(c, INK)
    return c


def target_ring(kind):
    """Where the beat lands: 0 idle, 1 perfect (gold burst), 2 good (white flash), 3 tired (grey)."""
    c = Canvas(16, 16)
    col = {0: SNOW, 1: GOLD, 2: rgb("#f8f8f8"), 3: STONE}[kind]
    inner = {0: STONE_S, 1: GOLD_D, 2: SNOW_S, 3: STONE_S}[kind]
    for y in range(16):
        for x in range(16):
            r = ((x + 0.5 - 8) ** 2 + (y + 0.5 - 8) ** 2) ** 0.5
            if 5.5 <= r <= 7.5:
                c.set(x, y, col)
            elif 4.5 <= r < 5.5:
                c.set(x, y, inner)
    if kind == 1:
        for (x, y) in ((8, 0), (8, 15), (0, 8), (15, 8), (2, 2), (13, 2), (2, 13), (13, 13)):
            c.set(x, y, rgb("#f8f8f8"))
    if kind != 1:
        outline_all(c, INK)
    return c


def bar_piece():
    """The race progress bar (top of the screen), 32x8; three of them side by side, the last one ends in a
    checkered finish square."""
    frames = []
    for last in (False, True):
        c = Canvas(32, 8)
        for x in range(32):
            c.set(x, 3, SNOW)
            c.set(x, 4, STONE_S)
        if last:
            for y in range(0, 8):
                for x in range(26, 32):
                    c.set(x, y, INK if ((x - 26) // 3 + y // 3) % 2 else SNOW)
        frames.append(c)
    return frames


def pin(col):
    """A rider's marker on the progress bar, 8x8."""
    c = Canvas(8, 8)
    disc(c, 3.5, 3, 2.6, col)
    c.set(3, 6, col)
    c.set(4, 6, col)
    c.set(3, 7, col)
    outline_all(c, INK)
    c.set(2, 2, rgb("#f8f8f8"))
    return c


def save_course_art(preview):
    """horse_finish 32x64,
    horse_strip 8x32, horse_notes 16x16 (0 shoe, 1 dim shoe, 2-5 ring idle/perfect/good/tired),
    horse_bar 32x8 (0 bar, 1 bar end), horse_pins 8x8 (0 the takeoff pin, 1 rival)."""
    sheets = {
        "horse_finish": (64, [finish_pole()]),
        "horse_strip": (32, [finish_strip()]),
        "horse_notes": (16, [horseshoe(), horseshoe(True)] + [target_ring(k) for k in range(4)]),
        "horse_bar": (8, bar_piece()),
        "horse_pins": (8, [pin(PIN_RED), pin(PIN_BLUE)]),
        "horse_banner": (16, banner_plate()),
    }
    out = []
    for name, (h, frames) in sheets.items():
        w = frames[0].w
        sh = Canvas(w, h * len(frames))
        for i, f in enumerate(frames):
            sh.blit(f, 0, h * i)
        extra = [col for col in sh.colors() if col not in COURSE_PAL]
        if extra:
            sys.exit(f"{name}: colours not in COURSE_PAL: {extra}")
        sh.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=COURSE_PAL)
        write_json(os.path.join(OUT, name + ".json"), SPRITE_JSON % h)
        out.append(sh)
    if preview:
        os.makedirs(preview, exist_ok=True)
        wsum = sum(sh.w + 4 for sh in out)
        prev = Canvas(wsum, max(sh.h for sh in out))
        x = 0
        for sh in out:
            prev.blit(sh, x, 0)
            x += sh.w + 4
        save_png(os.path.join(preview, "course.png"), prev, scale=3)


# ----------------------------------------------------------------------------- cross-country (Endless), retired
# Cross-country rides over the arena's own obstacles since decision 0032, so the log (xc_log) and the stone wall
# (stone_wall) are no longer saved. Their drawing code stays here in case country fences come back.
EARTH = rgb("#8c6448")
EARTH_D = rgb("#5c3c30")
EARTH_L = rgb("#b08868")
RING = rgb("#e0b878")           # the log's cut end
TRENCH = rgb("#30283c")         # the bottom of the ditch
XC_PAL = [WOOD_O, WOOD, WOOD_S, WOOD_L, SNOW, SNOW_S, EARTH, EARTH_D, EARTH_L, RING, TRENCH, STONE]


def xc_log(knocked=False):
    """A fallen tree trunk on two short stakes, 32x32, foot on row 31: 24 px long, 14 px tall with its snow.
    knocked: the trunk has rolled off its stakes onto the ground."""
    c = Canvas(32, 32)
    t = Canvas(32, 32)
    if not knocked:
        x0, x1, y0, y1 = 4, 27, 19, 28
        for sx in (8, 22):                          # the stakes it rests on
            t.vline(sx, 27, 31, WOOD_S)
            t.vline(sx + 1, 28, 31, WOOD)
    else:
        x0, x1, y0, y1 = 7, 30, 23, 31
        t.set(9, 31, WOOD_S)                        # the stakes, flattened
        t.hline(8, 12, 30, WOOD_S)
        t.hline(21, 25, 31, WOOD_S)
    for y in range(y0, y1 + 1):                     # the trunk, side on, with rounded ends and bark lines
        inset = 1 if y in (y0, y1) else 0
        for x in range(x0 + inset, x1 + 1 - inset):
            col = WOOD_L if y == y0 + 1 else WOOD_S if y >= y1 - 1 else WOOD
            if col == WOOD and (x * 5 + y * 3) % 11 == 0:
                col = WOOD_S
            t.set(x, y, col)
    for y in range(y0 + 1, y1):                     # the cut end
        t.set(x1 - 1, y, RING)
        t.set(x1, y, RING if y0 + 2 < y < y1 - 1 else WOOD_L)
    t.set(x1 - 1, (y0 + y1) // 2, WOOD_S)
    t.set(x0 + 6, y0 - 1, WOOD_S)                   # a broken-off branch
    t.set(x0 + 7, y0 - 2, WOOD_S)
    outline_all(t, WOOD_O)
    layer(c, t)
    if not knocked:
        for x in range(x0 + 1, x1):                 # snow along the top
            c.set(x, y0 - 1, SNOW)
            if (x * 3) % 7 < 4:
                c.set(x, y0 - 2, SNOW if x % 4 else SNOW_S)
    else:
        for x in (3, 6, 14, 27, 30):
            c.set(x, 30, SNOW)
            c.set(x + 1, 29, SNOW_S)
    return c


def frames_of(sheet, h, i):
    f = Canvas(sheet.w, h)
    f.blit(sheet, 0, -h * i)
    return f


def save_xc_art(preview):
    """horse_xc 32x32 (0 log, 1 log knocked). One palette: XC_PAL."""
    sheets = {
        "horse_xc": (32, [xc_log(), xc_log(True)]),
    }
    out = []
    for name, (h, frames) in sheets.items():
        w = frames[0].w
        sh = Canvas(w, h * len(frames))
        for i, f in enumerate(frames):
            sh.blit(f, 0, h * i)
        extra = [col for col in sh.colors() if col not in XC_PAL]
        if extra:
            sys.exit(f"{name}: colours not in XC_PAL: {extra}")
        sh.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=XC_PAL)
        write_json(os.path.join(OUT, name + ".json"), SPRITE_JSON % h)
        out.append(sh)
    if preview:
        os.makedirs(preview, exist_ok=True)
        # The log and the knocked log on the track.
        row = Canvas(32 * 3, 40, rgb("#d0d8e8"))
        row.blit(frames_of(out[0], 32, 0), 4, 0)
        row.blit(frames_of(out[0], 32, 1), 52, 0)
        save_png(os.path.join(preview, "xc.png"), row, scale=4)


# ----------------------------------------------------------------------------- show jumping fences (stage 3)
# The arena's fences (decisions 0020 and 0025): striped poles (red/white, blue/white) resting in cups on white wing
# standards, small and tall, and a painted brick wall (the tallest). Drawn at a slight angle (the track runs left to right, the fence goes into
# the screen): the near standard is a little lower and to the left, the far one higher and to the right, so you see
# the length of the poles and both wings. The horse gallops along the middle of the track, so the fence's middle
# (column 16, on the GROUND row) is where the game judges it.
#
# horse_fences.bmp: 32x64 frames, 3 per element: standing, a pole falling (one end has dropped out of its cup),
# down (the pole lies on the ground). The game shows the falling frame for a moment, then the down frame.
F_INK = rgb("#282030")
F_WHITE = rgb("#f8f8f8")
F_GREY = rgb("#b0b8d0")
F_RED = rgb("#e03030")
F_RED_D = rgb("#982028")
F_BLUE = rgb("#3060d8")
F_BLUE_D = rgb("#203890")
F_BRICK = rgb("#c05838")
F_BRICK_D = rgb("#803828")
F_WATER = rgb("#3878d0")
F_WATER_L = rgb("#90c8f8")
F_GREEN = rgb("#40a040")
F_GREEN_D = rgb("#286028")
F_GOLD = rgb("#f8c840")
F_SNOW_S = rgb("#d0e0f8")
FENCE_PAL = [F_INK, F_WHITE, F_GREY, F_RED, F_RED_D, F_BLUE, F_BLUE_D, F_BRICK, F_BRICK_D, F_WATER, F_WATER_L,
             F_GREEN, F_GREEN_D, F_GOLD, F_SNOW_S]

FENCE_GROUND = 55               # the ground under the fence's middle (sprite centre row 32 = GROUND_Y - 23)
FENCE_CX = 16
DEPTH_X, DEPTH_Y = 8, 4         # the near standard is (-8, +4) from the middle, the far one (+8, -4)
POLE_COLOURS = {"red": (F_RED, F_WHITE, F_RED_D), "blue": (F_BLUE, F_WHITE, F_BLUE_D)}


def _line_points(x0, y0, x1, y1):
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    return [(round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n)) for i in range(n + 1)]


def striped_pole(c, x0, y0, x1, y1, colour):
    """A striped pole from (x0, y0) to (x1, y1), 2 px thick with a dark underside."""
    a, b, d = POLE_COLOURS[colour]
    pts = _line_points(x0, y0, x1, y1)
    for i, (x, y) in enumerate(pts):
        col = a if (i // 4) % 2 == 0 else b
        c.set(x, y, col)
        c.set(x, y + 1, d if col == a else F_GREY)
    for (x, y) in pts:
        if c.get(x, y + 2) is None:
            c.set(x, y + 2, F_INK)
        if c.get(x, y - 1) is None:
            c.set(x, y - 1, F_INK)
    c.set(pts[0][0] - 1, pts[0][1], F_INK)
    c.set(pts[-1][0] + 1, pts[-1][1], F_INK)


def wing_standard(c, x, foot, height, colour, side, wing=True):
    """A white standard (2 px post) at column x standing on row foot, with a wing on its outer side (side -1:
    the near one, its wing comes towards you, down and left; +1: the far one, up and right)."""
    a, _, d = POLE_COLOURS[colour]
    top = foot - height
    if wing:
        # The wing: a white panel framed in the pole colour, two stripes across, its top sloping down outwards.
        w = 6
        for k in range(1, w + 1):
            wx = x + side * k + (1 if side > 0 else 0)
            shear = -side * k * DEPTH_Y // DEPTH_X          # follows the fence angle
            wf = foot + shear
            wtop = top + 3 + shear + k // 2
            for y in range(wtop, wf + 1):
                band = (y - wtop) * 3 // max(1, wf - wtop + 1)
                edge = k == w or y == wtop
                c.set(wx, y, d if edge else (a if band == 1 else F_WHITE))
            c.set(wx, wtop - 1, F_INK)
            c.set(wx, wf + 1, F_INK)
        ex = x + side * (w + 1) + (1 if side > 0 else 0)
        ef = foot - side * (w + 1) * DEPTH_Y // DEPTH_X
        c.vline(ex, top + 4 + ef - foot + (w + 1) // 2, ef, F_INK)
    for y in range(top, foot + 1):
        c.set(x, y, F_WHITE)
        c.set(x + 1, y, F_GREY)
        if c.get(x - 1, y) is None or side < 0:
            c.set(x - 1, y, F_INK)
        if c.get(x + 2, y) is None or side > 0:
            c.set(x + 2, y, F_INK)
    c.hline(x - 1, x + 2, top - 1, F_INK)
    c.set(x, top, a)                                # a coloured cap
    c.set(x + 1, top, d)
    c.hline(x - 1, x + 2, foot + 1, F_INK)          # the foot


def fence_cups(h):
    """The pole's near and far cup at height h (px above the ground at the fence's middle)."""
    g = FENCE_GROUND
    return (FENCE_CX - DEPTH_X, g + DEPTH_Y - h), (FENCE_CX + DEPTH_X - 1, g - DEPTH_Y - h)


def fence_element(heights, colour, state, wings=True):
    """One element: poles at the given heights, the top one first in the list. state 0 standing, 1 the top pole
    falling, 2 the top pole on the ground."""
    c = Canvas(32, 64)
    g = FENCE_GROUND
    top_h = heights[0]
    # The far standard first (behind the poles), then the poles, then the near standard in front.
    (nx, ny), (fx, fy) = fence_cups(0)
    wing_standard(c, fx, fy, top_h + 3, colour, +1, wings)
    for i, h in enumerate(heights):
        if i == 0 and state > 0:
            continue
        (ax, ay), (bx, by) = fence_cups(h)
        striped_pole(c, ax, ay, bx, by, colour)

    def fallen(x0, y0, x1, y1):
        striped_pole(c, x0, y0, x1, y1, colour)

    if state == 1:                                  # the near end has dropped out of its cup
        (ax, ay), (bx, by) = fence_cups(top_h)
        fallen(ax - 2, g + DEPTH_Y - 2, bx, by + 3)
    elif state == 2:                                # lying on the ground in front of the standards
        fallen(FENCE_CX - DEPTH_X - 3, g + DEPTH_Y + 2, FENCE_CX + DEPTH_X - 2, g - DEPTH_Y + 4)
    wing_standard(c, nx, ny, top_h + 3, colour, -1, wings)
    return c


def brick_wall(state, kmax=2 * DEPTH_X, outline=True):
    """A show jumping wall: painted wooden bricks with white coping blocks on top, 29 px tall at the middle.
    Seen at the fence angle: the near face, the top and the right side. state 1: the coping is falling, 2: the
    coping blocks lie in front of the wall."""
    c = Canvas(32, 64)
    g = FENCE_GROUND
    half = 8                                        # half its thickness along the track
    h = 29
    nx0, nx1 = FENCE_CX - half - DEPTH_X, FENCE_CX + half - DEPTH_X - 1
    near_foot = g + DEPTH_Y
    cop = 0 if state == 0 else 4                    # coping height (gone when knocked)
    body_top = near_foot - h + 4
    # The right side (a parallelogram going back and up), then the near face.
    for k in range(0, kmax + 1):
        x = nx1 + 1 + k
        dy = k * DEPTH_Y // DEPTH_X
        for y in range(body_top - dy, near_foot - dy + 1):
            c.set(x, y, F_RED_D if (y - body_top + dy) % 3 == 0 else F_BRICK_D)
    for x in range(nx0, nx1 + 1):
        for y in range(body_top, near_foot + 1):
            row = (y - body_top) // 3
            mortar = (y - body_top) % 3 == 0 or (x - nx0 + (2 if row % 2 else 0)) % 6 == 0
            c.set(x, y, F_WHITE if mortar else F_BRICK)
    # The top (bricks seen from above), going back.
    for k in range(0, kmax + 1):
        dy = k * DEPTH_Y // DEPTH_X
        for x in range(nx0 + k, nx1 + 1 + k):
            c.set(x, body_top - dy - 1, F_BRICK_D)
    if state == 0:                                  # white coping blocks along the top
        for k in range(0, kmax + 1):
            dy = k * DEPTH_Y // DEPTH_X
            for x in range(nx0 - 1 + k, nx1 + 2 + k):
                for y in range(body_top - dy - 5, body_top - dy - 1):
                    c.set(x, y, F_GREY if (k == 2 * DEPTH_X or y == body_top - dy - 2) else F_WHITE)
            if k % 3 == 0:
                c.vline(nx0 - 1 + k + (nx1 - nx0) // 2, body_top - dy - 5, body_top - dy - 2, F_GREY)
    if outline:
        outline_all(c, F_INK)
    if state == 1:                                  # two blocks tumbling off the near side
        c.rect(nx0 - 3, body_top - 2, 6, 4, F_WHITE)
        c.rect(nx0 + 8, body_top + 3, 6, 4, F_WHITE)
        c.hline(nx0 - 3, nx0 + 2, body_top + 1, F_GREY)
        c.hline(nx0 + 8, nx0 + 13, body_top + 6, F_GREY)
    elif state == 2:                                # on the ground in front
        c.rect(nx0 - 4, near_foot + 1, 6, 3, F_WHITE)
        c.rect(nx0 + 6, near_foot + 2, 6, 3, F_WHITE)
        c.rect(nx0 + 14, near_foot + 1, 6, 3, F_WHITE)
        for x in range(nx0 - 4, nx0 + 20):
            if c.get(x, near_foot + 4) is None:
                c.set(x, near_foot + 4, F_INK)
    return c


GARLAND_LOW = 41                # the garland's lowest point, px above the ground at the middle (decision 0032)


def _garland_path(c, pts, baubles=True):
    """A thick Christmas garland along pts (a list of (x, y)), with red and gold baubles hanging under it."""
    for (x, y) in pts:
        c.set(x, y - 1, F_GREEN)
        c.set(x, y, F_GREEN_D if x % 2 else F_GREEN)
        c.set(x, y + 1, F_GREEN if x % 2 else F_GREEN_D)
        c.set(x, y + 2, F_GREEN_D)
    for (x, y) in pts:
        for yy in (y - 2, y + 3):
            if c.get(x, yy) is None:
                c.set(x, yy, F_INK)
    if baubles:
        for i, (x, y) in enumerate(pts):
            if i % 4 == 2:
                c.set(x, y + 3, F_RED if (i // 4) % 2 == 0 else F_GOLD)
                c.set(x, y + 4, F_INK)


def garland(state):
    """The duck obstacle (decision 0032): a green garland with baubles strung across the track between two tall
    white posts, low enough that a rider sitting up hits it (GARLAND_LOW above the ground in the middle). state 0
    up, 1 torn off the near post (hanging from the far one), 2 lying on the ground. Its near half (near_half()) is
    drawn again in front of the horse and rider, so the horse runs between the posts (decision 0060)."""
    c = Canvas(32, 64)
    g = FENCE_GROUND
    post_h = 47
    (nx, ny), (fx, fy) = fence_cups(0)
    wing_standard(c, fx, fy, post_h, "red", +1, wing=False)
    a = (nx + 1, ny - post_h + 1)                   # tied just under the near post's cap ...
    b = (fx, fy - post_h + 1)                       # ... and the far one's
    mid_y = g - GARLAND_LOW
    pts = []
    if state == 0:
        lin = (a[1] + b[1]) / 2
        sag = mid_y - lin
        for x in range(a[0], b[0] + 1):
            s = (x - a[0]) / (b[0] - a[0])
            pts.append((x, round(a[1] + (b[1] - a[1]) * s + sag * 4 * s * (1 - s))))
    elif state == 1:                                # hangs from the far post down to the ground
        for i in range(0, 41):
            s = i / 40
            pts.append((round(b[0] - 12 * s + 2 * math.sin(s * 6)), round(b[1] + (g + 2 - b[1]) * s)))
    else:                                           # lies on the ground in front of the posts
        for x in range(4, 27):
            pts.append((x, g + 3 - (x - 4) * DEPTH_Y // 22 + (1 if x % 6 < 3 else 0)))
    # one pixel wide path without gaps
    path = []
    for p in pts:
        if path:
            for q in _line_points(path[-1][0], path[-1][1], p[0], p[1])[1:]:
                path.append(q)
        else:
            path.append(p)
    if path:
        _garland_path(c, path)
    wing_standard(c, nx, ny, post_h, "red", -1, wing=False)
    return c


# The elements, in the order of horse_jumps.h's `obstacle_kind` enum: (name, args). Each has 3 frames. Small fences
# are 15 px high (tap A), tall ones 25 (hold A), the wall 29 (decision 0025). The garland (decision 0032) hangs over
# the track: hold B to duck under it.
FENCE_ELEMENTS = [
    ("small red", dict(heights=[15, 8], colour="red")),
    ("small blue", dict(heights=[15, 8], colour="blue")),
    ("tall blue", dict(heights=[25, 17, 9], colour="blue")),
    ("tall red", dict(heights=[25, 17, 9], colour="red")),
    ("wall", None),
    ("garland", "garland"),
]


def near_half(full, near_mask=None):
    """The part of an obstacle frame that's nearer than the middle of the track (where the horse runs): copied from
    the full frame, so drawn over it nothing changes, and the horse is sandwiched between the two. Thin things
    (standards, poles, the garland) cross the track at the fence angle, so that's everything left of the middle
    column. The wall is thick: near_mask is the wall drawn only up to the middle of the track (its near face, and its
    top and side up to the middle), plus the full frame's outline round it."""
    c = Canvas(32, 64)
    for y in range(64):
        for x in range(32):
            col = full.get(x, y)
            if col is None:
                continue
            if near_mask is None:
                keep = x < FENCE_CX
            else:
                keep = near_mask.get(x, y) is not None or (col == F_INK and any(
                    near_mask.get(x + dx, y + dy) is not None for dx in (-1, 0, 1) for dy in (-1, 0, 1)))
            if keep:
                c.set(x, y, col)
    return c


def fence_sheet():
    frames = []
    for name, args in FENCE_ELEMENTS:
        for state in range(3):
            if args is None:
                frames.append(brick_wall(state))
            elif args == "garland":
                frames.append(garland(state))
            else:
                frames.append(fence_element(state=state, **args))
    # Then each of those 18 frames' near half once more, in the same order (horse_jumps.h: FRONT_FRAME): the game
    # draws it a second time in front of the horse and rider, so they pass between the near and far parts
    # (v0.6.1; the garland's near post since decision 0060).
    for i, (name, args) in enumerate(FENCE_ELEMENTS):
        for state in range(3):
            frames.append(near_half(frames[i * 3 + state], brick_wall(state, DEPTH_X, False) if args is None else None))
    sh = Canvas(32, 64 * len(frames))
    for i, f in enumerate(frames):
        sh.blit(f, 0, 64 * i)
    return sh, frames


# ----------------------------------------------------------------------------- the rings (decision 0032)
# A big Christmas wreath hung on a long red ribbon over the track: the horse and rider jump through it. Seen at the
# fence angle, so it's a tall, thin ellipse: the near half (left) draws in front of the horse and rider, the far half
# (right) behind, so they pass through it. The game hangs it low (tap A) or high (hold A).
RING_R = 27                     # the wreath's middle line: px from the centre, up and down
RING_U = 8                      # ... and across (the depth: the near side is left and lower)


def _ring_full():
    c = Canvas(32, 64)
    cx, cy = 16, 32
    pts = []
    for i in range(240):
        th = 2 * math.pi * i / 240
        u = math.cos(th)
        pts.append((cx + RING_U * u, cy - RING_U / 2 * u - RING_R * math.sin(th), th))
    for (x, y, th) in pts:
        disc(c, x, y, 2.6, F_GREEN)
    for (x, y, th) in pts:                          # the shade on the inside of the wreath
        ix = x - (x - cx) * 0.1
        iy = y - (y - cy) * 0.09
        c.set(int(ix), int(iy), F_GREEN_D)
    for k, (x, y, th) in enumerate(pts):            # berries and gold bits
        if k % 20 == 7:
            c.set(int(x), int(y), F_RED)
        elif k % 20 == 17:
            c.set(int(x), int(y), F_GOLD)
    outline_all(c, F_INK)
    # The bow at the top (on the near side of the knot, so it draws in front).
    bx, by = cx - 1, cy - RING_R - 1
    for dx, dy in ((-3, -1), (-2, -1), (-2, 0), (-1, 0), (1, 0), (2, 0), (2, -1), (3, -1), (-3, 0), (3, 0),
                   (0, 0), (-1, 1), (1, 1), (-2, 2), (2, 2)):
        c.set(bx + dx, by + dy, F_RED_D if dy == 2 or abs(dx) == 3 else F_RED)
    return c


def ring_frames():
    """horse_rings 32x64: 0 the far half (with the ribbon's end), 1 the near half and the bow, 2 the wreath lying on the
    ground (knocked: the ribbon snapped; row FENCE_GROUND is the ground, as the fences), 3 the near half of 2 (drawn
    again in front of the horse, so it runs over the wreath, not on top of it: v0.6.1)."""
    full = _ring_full()
    back, front = Canvas(32, 64), Canvas(32, 64)
    top = 32 - RING_R - 3
    for y in range(64):
        for x in range(32):
            col = full.get(x, y)
            if col is None:
                continue
            (front if x < 16 or y < top + 4 else back).set(x, y, col)
    for y in range(0, top + 1):                     # the ribbon down to the knot
        back.set(15, y, F_RED)
        back.set(16, y, F_RED_D)
    fallen = Canvas(32, 64)
    g = FENCE_GROUND
    for i in range(200):
        ph = 2 * math.pi * i / 200
        disc(fallen, 16 + 12 * math.cos(ph), g - 1 + 2.5 * math.sin(ph), 1.6, F_GREEN)
    for i in range(0, 200, 25):
        ph = 2 * math.pi * i / 200
        fallen.set(int(16 + 12 * math.cos(ph)), int(g - 1 + 2.5 * math.sin(ph)), F_RED if i % 50 else F_GOLD)
    outline_all(fallen, F_INK)
    for dx in (-2, -1, 1, 2):
        fallen.set(4 + dx, g - 2 + abs(dx) // 2, F_RED)
    fallen.set(4, g - 1, F_RED_D)
    return [back, front, fallen, near_half(fallen)]


RIBBON_HOOK_ROW = 8             # the end piece's gold hanger starts on this row (RIBBON_HOOK_ROW in horse_jumps.cpp)


def ribbon_piece():
    """horse_ribbon 8x32 frames: 0 a piece of the red ribbon a ring hangs from, 1 the ribbon's top end, hung from a
    small gold hanger (the game stacks plain pieces up from the ring and puts the end piece just below the HUD)."""
    c = Canvas(8, 64)
    for y in range(32):
        c.set(3, y, F_RED)
        c.set(4, y, F_RED_D)
    h = 32 + RIBBON_HOOK_ROW
    for x, y in ((3, 0), (4, 0), (2, 1), (5, 1), (2, 2), (5, 2), (3, 3), (4, 3)):
        c.set(x, h + y, F_GOLD)
    for y in range(h + 4, 64):
        c.set(3, y, F_RED)
        c.set(4, y, F_RED_D)
    return c


def save_fence_art(preview):
    sh, frames = fence_sheet()
    rings = ring_frames()
    ring_sheet = Canvas(32, 64 * len(rings))
    for i, f in enumerate(rings):
        ring_sheet.blit(f, 0, 64 * i)
    for name, canvas, h in (("horse_fences", sh, 64), ("horse_rings", ring_sheet, 64), ("horse_ribbon", ribbon_piece(), 32)):
        extra = [col for col in canvas.colors() if col not in FENCE_PAL]
        if extra:
            sys.exit(f"{name}: colours not in FENCE_PAL: {extra}")
        canvas.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=FENCE_PAL)
        write_json(os.path.join(OUT, name + ".json"), SPRITE_JSON % h)
    if preview:
        os.makedirs(preview, exist_ok=True)
        # Every element's 3 frames in a row, on a snowy track.
        n = len(FENCE_ELEMENTS)
        prev = Canvas(32 * n, 64 * 3, rgb("#e8eef8"))
        for y in range(64 * 3):
            if y % 64 in range(FENCE_GROUND - 6, FENCE_GROUND + 7):
                prev.hline(0, prev.w - 1, y, rgb("#c8d4e8"))
        for i in range(n):
            for st in range(3):
                prev.blit(frames[i * 3 + st], 32 * i, 64 * st)
        save_png(os.path.join(preview, "fences.png"), prev, scale=4)
        # The rings: low and high, as in the game (decision 0032), next to a horse and rider for scale.
        sc = Canvas(32 * 4, 110, rgb("#e8eef8"))
        gy = 100
        sc.hline(0, sc.w - 1, gy, rgb("#c8d4e8"))
        for i, centre in enumerate((40, 58)):
            ox = 16 + 48 * i
            top = gy - centre - 32
            sc.blit(rings[0], ox, top)
            sc.blit(rings[1], ox, top)
            for y in range(0, top):
                sc.set(ox + 15, y, F_RED)
        sc.blit(rings[2], 96, gy - FENCE_GROUND)
        save_png(os.path.join(preview, "rings.png"), sc, scale=4)


# ----------------------------------------------------------------------------- backgrounds
def dither_band(c, y0, y1, top_col, bottom_col, x0=0, x1=None):
    """Fills rows y0..y1-1 with top_col, with a 2-row checker transition into bottom_col at the end."""
    x1 = c.w if x1 is None else x1
    for y in range(y0, y1):
        for x in range(x0, x1):
            col = top_col
            if y == y1 - 2 and (x + y) % 4 == 0:
                col = bottom_col
            elif y == y1 - 1 and (x + y) % 2 == 0:
                col = bottom_col
            c.set(x, y, col)


def make_far():
    c = Canvas(256, 256)
    s1, s2, s3, s4 = rgb("#68a8e8"), rgb("#88c0f0"), rgb("#a8d4f8"), rgb("#c8e4f8")
    dither_band(c, 0, 22, s1, s2)
    dither_band(c, 22, 40, s2, s3)
    dither_band(c, 40, 58, s3, s4)
    c.rect(0, 58, 256, 198, s4)
    # Clouds: two soft puffy clouds per 256 px.
    cw, cs = rgb("#f8f8f8"), rgb("#d8e8f8")
    for (cx, cy, scale) in ((44, 16, 1.0), (170, 30, 0.75)):
        cl = Canvas(256, 256)
        for (dx, dy, r) in ((-14, 3, 5), (-6, -1, 7), (4, -3, 8), (13, 1, 6), (20, 4, 4), (-20, 5, 3)):
            disc(cl, cx + dx * scale, cy + dy * scale, r * scale, cw)
        for y in range(256):
            for x in range(256):
                if cl.get(x, y) == cw and cl.get(x, y + 2) is None:
                    cl.set(x, y, cs)
        c.blit(cl, 0, 0)
    # Distant mountains: two ranges, the far one paler.
    m1, m1s, msnow = rgb("#b0c4e8"), rgb("#98acd8"), rgb("#eef4fc")
    m2, m2s = rgb("#90a8d8"), rgb("#7890c0")

    def ridge(x, peaks):
        h = 0
        for (px, ph, pw) in peaks:
            for off in (-256, 0, 256):
                d = abs(x - px - off)
                h = max(h, ph - d * ph / pw)
        return h

    far_peaks = [(20, 34, 40), (80, 26, 34), (130, 38, 44), (200, 30, 40), (240, 22, 26)]
    near_peaks = [(50, 22, 36), (110, 16, 30), (170, 24, 38), (225, 14, 26)]
    for x in range(256):
        h = int(ridge(x, far_peaks))
        base = 78
        for y in range(base - h, base + 30):
            from_top = y - (base - h)
            col = m1 if (x % 64) < 40 or from_top > 8 else m1s
            if from_top < 4 and h > 22:
                col = msnow
            c.set(x, y, col)
        h2 = int(ridge(x, near_peaks))
        base2 = 86
        for y in range(base2 - h2, base2 + 30):
            from_top = y - (base2 - h2)
            col = m2 if from_top > 1 else msnow
            if from_top > 6 and (x // 2) % 3 == 0:
                col = m2s
            c.set(x, y, col)
    return c


# Mid layer colours.
HILL = rgb("#f0f8f8")
HILL_S = rgb("#c8dcf0")
HILL_D = rgb("#a0b8e0")
DARK = rgb("#283048")
PINE = rgb("#1f6848")
PINE_L = rgb("#38905c")
TRUNK = rgb("#6c4028")
BARN = rgb("#c83828")
BARN_S = rgb("#882028")
CREAM = rgb("#f0d8a0")
CREAM_S = rgb("#c09868")
WINDOW = rgb("#f8e070")
ROOF = rgb("#704838")


def pine(c, x, base, h):
    t = Canvas(c.w, c.h)
    t.rect(x - 1, base - 3, 3, 3, TRUNK)
    tiers = 3 if h >= 16 else 2
    for i in range(tiers):
        ty = base - 3 - (i * h) // (tiers + 1)
        w = (tiers - i) * 3 + 2
        th = h // (tiers) + 2
        for k in range(th):
            half = int(w * (k + 1) / th)
            t.hline(x - half, x + half, ty - th + k + 1, PINE if k > th // 3 else PINE_L)
    # Snow on the tiers' upper edges.
    for y in range(t.h):
        for xx in range(x - 14, x + 15):
            if t.get(xx, y) in (PINE, PINE_L) and t.get(xx, y - 1) is None and (xx + y) % 3 != 0:
                t.set(xx, y, HILL)
    outline_all(t, DARK)
    c.blit(t, 0, 0)


def barn(c, x, base):
    b = Canvas(c.w, c.h)
    w, h = 40, 22
    b.rect(x, base - h, w, h, BARN)
    for xx in range(x, x + w):
        if (xx - x) % 4 == 3:
            b.vline(xx, base - h, base - 1, BARN_S)
    # Gambrel roof with snow.
    for k in range(12):
        b.hline(x - 2 + k // 2, x + w + 1 - k // 2, base - h - 1 - k, ROOF if k < 3 else HILL)
    for k in range(5):
        b.hline(x + 6 + k, x + w - 7 - k, base - h - 13 - k, HILL)
    # White X door and hay loft.
    dx = x + 13
    b.rect(dx, base - 13, 14, 13, BARN_S)
    for i in range(13):
        b.set(dx + i, base - 13 + i, CREAM)
        b.set(dx + 13 - i, base - 13 + i, CREAM)
    b.hline(dx, dx + 13, base - 13, CREAM)
    b.vline(dx, base - 13, base - 1, CREAM)
    b.vline(dx + 13, base - 13, base - 1, CREAM)
    b.rect(x + 16, base - h - 6, 8, 6, DARK)
    b.rect(x + 17, base - h - 5, 6, 4, WINDOW)
    outline_all(b, DARK)
    c.blit(b, 0, 0)


def farmhouse(c, x, base):
    f = Canvas(c.w, c.h)
    w, h = 36, 18
    f.rect(x, base - h, w, h, CREAM)
    f.rect(x + w - 6, base - h, 6, h, CREAM_S)
    # Roof with snow, and a chimney (its smoke is sprites: horse_puff frames 3-5, horse_ride.cpp, decision 0060).
    f.rect(x + 26, base - h - 16, 4, 10, BARN_S)
    for k in range(10):
        f.hline(x - 3 + k, x + w + 2 - k, base - h - 1 - k, ROOF if k < 2 else HILL)
    f.rect(x + 26, base - h - 17, 4, 1, HILL)
    for (wx) in (x + 4, x + 22):
        f.rect(wx, base - h + 5, 7, 6, DARK)
        f.rect(wx + 1, base - h + 6, 5, 4, WINDOW)
        f.vline(wx + 3, base - h + 6, base - h + 9, DARK)
    f.rect(x + 14, base - 11, 6, 11, ROOF)
    f.set(x + 18, base - 6, WINDOW)
    outline_all(f, DARK)
    c.blit(f, 0, 0)
    print(f"farmhouse chimney top: x {x + 26}..{x + 29}, y {base - h - 17} (horse_ride.cpp: CHIMNEY_X / CHIMNEY_Y)")


def make_mid():
    c = Canvas(512, 256)

    def hill_h(x):
        return (14 + 8 * math.sin(x * 2 * math.pi / 512 * 2) + 5 * math.sin(x * 2 * math.pi / 512 * 5 + 1.3))

    base = 92
    for x in range(512):
        top = base - int(hill_h(x))
        for y in range(top, 140):
            col = HILL
            if y == top:
                col = HILL
            elif (y - top) in (2, 3) and (x // 24) % 3 == 0 and x % 2 == y % 2:
                col = HILL_S
            c.set(x, y, col)
        c.set(x, top - 1, HILL_D)
    # A second, lower rolling hill line in front with a shaded edge.
    for x in range(512):
        top = 100 - int(6 + 4 * math.sin(x * 2 * math.pi / 512 * 3 + 0.5))
        c.set(x, top - 1, HILL_D)
        for y in range(top, 140):
            c.set(x, y, HILL_S if y - top < 2 else HILL)

    def ground(x):
        return base - int(hill_h(x)) + 2

    farmhouse(c, 60, ground(78) + 2)
    barn(c, 300, ground(320) + 2)
    for (px, h) in ((24, 18), (36, 14), (130, 20), (144, 15), (158, 22), (210, 16), (250, 20),
                    (370, 18), (384, 24), (398, 15), (452, 20), (470, 14), (494, 18)):
        pine(c, px, ground(px) + 1, h)
    return c


# Near layer colours.
N_SNOW = rgb("#f8f8f8")
N_SNOW2 = rgb("#e0ecf8")
N_SNOW_S = rgb("#b8cce8")
N_SNOW_D = rgb("#8ca4d0")
TRACK = rgb("#d0d8e8")
TRACK_S = rgb("#b0bcd4")
PRINT = rgb("#98a4c4")
FENCE_W = rgb("#a86c34")
FENCE_S = rgb("#704420")
N_DARK = rgb("#383048")
BUSH = rgb("#2f7850")
BERRY = rgb("#d83030")


def make_near():
    c = Canvas(256, 256)
    # Back field (the rival's lane) from row 86.
    c.rect(0, 86, 256, 170, N_SNOW)
    for x in range(256):
        if (x // 2) % 2 == 0:
            c.set(x, 86, N_SNOW2)
    # Rival's trodden lane.
    c.rect(0, 96, 256, 9, N_SNOW2)
    for x in range(0, 256, 16):
        for k in range(3):
            c.set(x + k * 5 + 1, 99 + (k % 2) * 2, N_SNOW_S)
    # Paddock fence along the back of the field (posts every 32 px, two rails).
    f = Canvas(256, 256)
    for x in range(0, 256, 32):
        f.rect(x + 4, 74, 3, 14, FENCE_W)
        f.vline(x + 6, 74, 87, FENCE_S)
    for ry in (77, 82):
        f.rect(0, ry, 256, 2, FENCE_W)
        f.hline(0, 255, ry + 1, FENCE_S)
    outline_all(f, N_DARK)
    c.blit(f, 0, 0)
    for x in range(0, 256, 32):
        c.hline(x + 3, x + 7, 73, N_SNOW)
        c.hline(x + 4, x + 6, 72, N_SNOW)
    for x in range(256):
        if x % 32 not in range(3, 9):
            c.set(x, 76, N_SNOW)
    # Snow bank between the lanes, with little holly bushes.
    for x in range(256):
        top = 106 + int(1.5 * math.sin(x * 2 * math.pi / 64))
        for y in range(top, 114):
            c.set(x, y, N_SNOW if y < top + 3 else N_SNOW_S)
        c.set(x, top - 1, N_SNOW_S)
    for bx in (20, 92, 150, 214):
        b = Canvas(256, 256)
        b.ellipse(bx, 106, 7, 4, BUSH)
        outline_all(b, N_DARK)
        c.blit(b, 0, 0)
        for (dx, dy) in ((-3, -1), (2, 0), (0, -3), (4, -2)):
            c.set(bx + dx, 106 + dy, BERRY)
        c.hline(bx - 5, bx + 4, 102, N_SNOW)
        c.hline(bx - 3, bx + 2, 101, N_SNOW)
    # Main track: packed snow with hoof prints and runner lines.
    c.rect(0, 114, 256, 34, TRACK)
    c.hline(0, 255, 114, N_SNOW_S)
    c.hline(0, 255, 115, N_SNOW_S)
    for x in range(256):
        if (x // 4) % 2 == 0:
            c.set(x, 116, N_SNOW_S)
    for y in (124, 136):
        for x in range(256):
            if (x // 8) % 3 != 2:
                c.set(x, y, TRACK_S)
    for x in range(0, 256, 32):
        for (dx, dy) in ((3, 128), (13, 131), (21, 127), (28, 132)):
            c.set(x + dx, dy, PRINT)
            c.set(x + dx + 1, dy, PRINT)
            c.set(x + dx, dy + 1, TRACK_S)
    for x in range(256):
        if (x // 2) % 3 == 0:
            c.set(x, 141, TRACK_S)
    # Front snow bank (scalloped edge, shaded).
    for x in range(256):
        top = 147 - int(2.5 * abs(math.sin(x * math.pi / 32)))
        c.set(x, top - 1, N_SNOW_D)
        for y in range(top, 256):
            d = y - top
            c.set(x, y, N_SNOW if d < 4 else N_SNOW2 if d < 8 else N_SNOW_S)
        for y in range(top + 4, top + 8):
            if (x + y) % 6 == 0:
                c.set(x, y, N_SNOW_S)
    return c


# ----------------------------------------------------------------------------- output
def tile_count(c):
    tiles = set()
    for ty in range(0, c.h, 8):
        for tx in range(0, c.w, 8):
            t = tuple(c.get(tx + x, ty + y) for y in range(8) for x in range(8))
            tf = tuple(c.get(tx + 7 - x, ty + y) for y in range(8) for x in range(8))
            tiles.add(min(t, tf, key=repr))
    return len(tiles)


def check_sprite(name, c):
    n = len(c.colors())
    if n > 15:
        sys.exit(f"{name}: {n} colours (max 15)")


def main():
    os.makedirs(OUT, exist_ok=True)
    preview = sys.argv[1] if len(sys.argv) > 1 else None

    horse = horse_sheet(HORSE_PALETTE)
    check_sprite("horse", horse)
    horse.save_bmp(os.path.join(OUT, "horse_horse.bmp"), bpp=4, palette=HORSE_PALETTE)
    write_json(os.path.join(OUT, "horse_horse.json"), SPRITE_JSON % 64)

    pal = Canvas(16, 8)
    for i, col in enumerate(RIVAL_PALETTE):
        pal.set(i, 0, col)
    pal.save_bmp(os.path.join(OUT, "horse_rival_pal.bmp"), bpp=4, palette=RIVAL_PALETTE)
    write_json(os.path.join(OUT, "horse_rival_pal.json"), PAL_JSON)

    obst = obstacle_sheet()
    check_sprite("obstacles", obst)
    extra = [col for col in obst.colors() if col not in OBST_PALETTE]
    if extra:
        sys.exit(f"obstacles: colours not in OBST_PALETTE: {extra}")
    obst.save_bmp(os.path.join(OUT, "horse_obstacles.bmp"), bpp=4, palette=OBST_PALETTE)
    write_json(os.path.join(OUT, "horse_obstacles.json"), SPRITE_JSON % 32)

    drift = drift_sheet()
    drift.save_bmp(os.path.join(OUT, "horse_drift.bmp"), bpp=4, palette=COURSE_PAL)
    write_json(os.path.join(OUT, "horse_drift.json"), SPRITE_JSON % 16)

    puff = puff_sheet()
    puff.save_bmp(os.path.join(OUT, "horse_puff.bmp"), bpp=4, palette=COURSE_PAL)
    save_course_art(preview)
    save_fence_art(preview)
    write_json(os.path.join(OUT, "horse_puff.json"), SPRITE_JSON % 16)

    bgs = {"horse_far": make_far(), "horse_mid": make_mid(), "horse_near": make_near()}
    for name, bg in bgs.items():
        n = len(bg.colors())
        if n > 15:
            sys.exit(f"{name}: {n} colours (max 15 so it fits one palette bank)")
        bg.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=8)
        write_json(os.path.join(OUT, name + ".json"), BG_JSON)
        print(f"{name}: {n} colours, ~{tile_count(bg)} unique tiles")

    if preview:
        os.makedirs(preview, exist_ok=True)
        rival = horse_sheet(RIVAL_PALETTE)
        sheet = Canvas(64 * 2 + 4 + 16 * 2 + 4 + 32 + 4 + 16, 64 * 2 * len(FRAMES))
        sheet.blit(horse, 0, 0)
        sheet.blit(rival, 68, 0)
        sheet.blit(obst, 136, 0)
        sheet.blit(drift, 156, 0)
        sheet.blit(puff, 192, 0)
        save_png(os.path.join(preview, "sprites.png"), sheet, scale=3)
        scene = compose_scene(bgs, horse)
        save_png(os.path.join(preview, "scene.png"), scene, scale=2)
    print(f"Wrote Winter Derby art to {os.path.normpath(OUT)}")


def compose_scene(bgs, horse):
    """Rough mock-up of the game screen (240x160) for previews."""
    sc = Canvas(240, 160, rgb("#68a8e8"))
    for name, ox in (("horse_far", 0), ("horse_mid", 40), ("horse_near", 0)):
        bg = bgs[name]
        for y in range(160):
            for x in range(240):
                col = bg.get((x + ox) % bg.w, y)
                if col is not None:
                    sc.set(x, y, col)
    sys.path.insert(0, os.path.dirname(__file__))
    import make_characters as mc
    rider = mc._crop(mc.sheet(mc.CHARACTERS[1]), 10)
    other = mc._crop(mc.sheet(mc.CHARACTERS[3]), 10)
    rival = horse_sheet(RIVAL_PALETTE)
    frame0 = Canvas(64, 64)
    frame0.blit(rival, 0, 0)
    sc.blit(frame0, 110, 104 - 48)
    sc.blit(other, 110 + RIDER_DX, 104 - 32 + RIDER_DY)
    f0 = Canvas(64, 64)
    f0.blit(horse, 0, -64 * 4)
    sc.blit(f0, 30, 140 - 48)
    sc.blit(rider, 30 + RIDER_DX, 140 - 32 + RIDER_DY)
    # The arena's fences on the track (hoof line on row 140): a small one, a tall one, the wall.
    _, frames = fence_sheet()
    for (element, x) in ((0, 150), (2, 186), (4, 214)):
        sc.blit(frames[element * 3], x - FENCE_CX, 140 - FENCE_GROUND)
    return sc


# Rider sprite (16x32) offset from the horse sprite's top-left corner (used by the preview and the game).
RIDER_DX = 22
RIDER_DY = -21

if __name__ == "__main__":
    main()
