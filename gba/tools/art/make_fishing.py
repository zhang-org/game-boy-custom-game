"""Generates the Ice Fishing art in gba/graphics/fishing/ (stage 3 rebuild, docs/decisions/0019-ice-fishing-casts.md).

    python3 tools/art/make_fishing.py [preview_dir]

Background (256x512 regular bg; x 240..255 never shows):
  fishing_bg       the pond in cross-section: a winter sky, the far shore with pines and a cabin, the ice with the
                   fishing hole, then one calm, deep, clear pond (a smooth light-to-deep blue gradient, soft light
                   rays from the hole, faint weeds at the sides) down to a sandy floor. Nothing on it snags.
Sprites (all face RIGHT; flip them in code to face left):
  fishing_rod      32x32, 3 frames: 0 held out, 1 raised, 2 bent (fish on). Tips in ROD_TIPS below.
  fishing_line     16x16, 16 frames: a 1px line from (0, 0) to (k, 15) (stacked along the line).
  fishing_bobber   8x8, 2 frames: 0 floating, 1 dipped (bite).
  fishing_hook     8x8, hook with a worm; the line ties on at pixel (3, 0).
  fishing_bang     16x16 "!" speech bubble, 2 frames (wobble).
  fishing_splash   16x16 splash, 3 frames.      fishing_sparkle  8x8 twinkle, 2 frames.
  fishing_bubble   8x8 small air bubble.        fishing_smoke    16x16 chimney smoke puff, 3 frames.
  Fish (only ever caught): 32x16, 2 swim frames each. The more a fish is worth, the BIGGER, the brighter and the
  more it sparkles: minnow (small, grey) < perch < trout < salmon < carp (gold) < aurora (long, glowing).
  FISH_SIZE below gives each one's mouth and tail tip (px from the sprite centre), for the hook and the chain.
  fishing_king     64x32 the King of the Pond: 2 swim frames + frame 2, his dark shadow (the hints).
  Obstacles (they knock your newest fish off; never alive): fishing_rock 32x32 (2 variants), fishing_log 32x16
                   sunken branch, fishing_net 32x16 (2 frames), fishing_tangle 16x16 (2 frames).
  HUD: fishing_bait 8x8 (worm = a cast left / empty hook), fishing_cooler 32x32 (4 frames: empty .. full),
       fishing_meter 32x16 x3 (the power meter: left, middle, right piece; the gold perfect zone near the top),
       fishing_marker 8x16 (the meter's needle).
"""
import math
import os
import struct
import sys

from canvas import Canvas, rgb, save_png, write_json

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "fishing")

OUTLINE = rgb("#202838")
WHITE = rgb("#f8f8f8")

# Layout of the scene in screen pixels (keep in sync with src/games/fishing.cpp).
ICE_TOP = 64          # top of the ice slab
ICE_BOTTOM = 72       # first water row under the ice
HOLE_X0, HOLE_X1 = 58, 72   # the fishing hole (inclusive x range)
STOOL_X = 28          # left edge of the 16 px wide character sprite that sits on the stool

ROD_TIPS = [(29, 4), (9, 0), (29, 12)]   # rod tip pixel in each rod frame
CHIMNEY_TOP = (185, 26)   # where the smoke puffs start (the cabin is drawn at x 158, base 55)
BUCKET_TOP = (14, 55)     # middle of the bucket's rim (the caught fish pile up above it)


def sprite_json(height):
    return '{\n    "type": "sprite",\n    "height": %d\n}' % height


def save_sprite(name, canvas, frame_h, palette):
    # Sprites share a few palettes (the GBA only has 16 sprite palettes for everything on screen),
    # so every image is saved with one of the shared palettes below, in the same order.
    canvas.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=palette)
    write_json(os.path.join(OUT, name + ".json"), sprite_json(frame_h))


def outline_all(c, color=OUTLINE):
    """1px outline around every non-transparent pixel."""
    marks = []
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                v = c.get(x + dx, y + dy)
                if v is not None and v != color:
                    marks.append((x, y))
                    break
    for x, y in marks:
        c.set(x, y, color)


def line(c, x0, y0, x1, y1, col):
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
    err = dx + dy
    while True:
        c.set(x0, y0, col)
        if x0 == x1 and y0 == y1:
            break
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x0 += sx
        if e2 <= dx:
            err += dx
            y0 += sy


def stack(frames):
    w, h = frames[0].w, frames[0].h
    s = Canvas(w, h * len(frames))
    for i, f in enumerate(frames):
        s.blit(f, 0, i * h)
    return s


# =============================================================================== background
SKY = [rgb("#b8e0f8"), rgb("#c8e8f8"), rgb("#d8f0f8")]
CLOUD, CLOUD_S = WHITE, rgb("#d0e0f0")
HILL, HILL_S = rgb("#a8b8e0"), rgb("#9098c8")
SNOW, SNOW_S, SNOW_D = WHITE, rgb("#d0e0f0"), rgb("#a0b8d8")
PINE, PINE_L, PINE_D = rgb("#307850"), rgb("#48a060"), rgb("#205038")
TRUNK = rgb("#704830")
LOG, LOG_D, LOG_L = rgb("#b06838"), rgb("#804820"), rgb("#c88850")
ROOF = rgb("#c83838")
WINDOW, WINDOW_L = rgb("#f8d040"), rgb("#f8f0a0")
BRICK = rgb("#a84030")
SMOKE = rgb("#e8e8f0")
ICE_TOP_C, ICE, ICE_M, ICE_D = rgb("#e8f8f8"), rgb("#b0e0f0"), rgb("#88c8e8"), rgb("#5898c8")
WATER = [rgb("#4898d8"), rgb("#3880c0"), rgb("#2868a8"), rgb("#205090"), rgb("#183c78")]
RAY = [rgb("#68b0e8"), rgb("#5098d0"), rgb("#3c80b8"), rgb("#3068a0"), rgb("#285488")]
SAND, SAND_D = rgb("#a89068"), rgb("#786848")
ROCK, ROCK_L = rgb("#687890"), rgb("#98a8b8")
REED, REED_D = rgb("#58a048"), rgb("#387838")
WOOD, WOOD_D = rgb("#c08048"), rgb("#885028")
BUCKET, BUCKET_D = rgb("#e05050"), rgb("#a03038")

def draw_sky(c):
    # Soft bands with a checker dither between them.
    bands = [(0, 0), (18, 1), (34, 2)]
    for y in range(0, ICE_TOP):
        for x in range(240):
            i = 0
            for y0, b in bands:
                if y >= y0:
                    i = b
            # dither 2 rows above each band change
            for y0, b in bands[1:]:
                if y0 - 2 <= y < y0 and (x + y) % 2 == 0:
                    i = b
            c.set(x, y, SKY[i])


def cloud(c, x, y, w):
    for i, (dx, r) in enumerate([(0, 4), (5, 6), (12, 5), (18, 3)]):
        if dx + r > w + 4:
            break
        c.ellipse(x + dx, y, r + 1, r * 0.7 + 1, CLOUD)
    for xx in range(x - 6, x + w + 6):
        for yy in range(y, y + 6):
            if c.get(xx, yy) == CLOUD and c.get(xx, yy + 1) != CLOUD:
                c.set(xx, yy, CLOUD_S)


def hills(c):
    import math
    for x in range(240):
        top = int(40 + 5 * math.sin(x / 23.0) + 3 * math.sin(x / 9.0 + 1))
        for y in range(top, 56):
            c.set(x, y, HILL)
        c.set(x, top, HILL_S if x % 3 else HILL)
        # snowy tops
        c.set(x, top, SNOW_S)
        c.set(x, top + 1, SNOW_S if x % 4 == 0 else HILL)


def pine(c, cx, base, h):
    """Snowy pine tree, base = y of the ground."""
    tiers = 3 if h < 20 else 4
    trunk_h = 3
    c.rect(cx - 1, base - trunk_h, 2, trunk_h, TRUNK)
    top = base - h
    tier_h = (h - trunk_h) // tiers + 2
    for t in range(tiers):
        y0 = top + t * (tier_h - 2)
        for dy in range(tier_h):
            half = 1 + (dy * (3 + t * 2 + h // 12)) // tier_h
            for x in range(cx - half, cx + half + 1):
                col = PINE
                if x > cx + half // 3:
                    col = PINE_D
                elif x < cx - half // 2:
                    col = PINE_L
                c.set(x, y0 + dy, col)
        # snow on the tier
        for dy in range(2):
            half = 1 + (dy * (3 + t * 2 + h // 12)) // tier_h
            for x in range(cx - half - 1, cx + half + 1):
                c.set(x, y0 + dy, SNOW)
        bh = 1 + ((tier_h - 1) * (3 + t * 2 + h // 12)) // tier_h
        for x in range(cx - bh, cx - bh // 3, 2):
            c.set(x, y0 + tier_h - 1, SNOW)
    c.set(cx, top - 1, SNOW)


def cabin(c, x, base):
    w, wall_h = 34, 13
    y = base - wall_h
    # walls (logs)
    for yy in range(y, base):
        for xx in range(x, x + w):
            c.set(xx, yy, LOG_D if (yy - y) % 3 == 2 else LOG)
    for yy in range(y, base, 3):
        c.set(x - 1, yy, LOG_L)
        c.set(x + w, yy, LOG_L)
    # door
    c.rect(x + 22, base - 9, 6, 9, LOG_D)
    c.rect(x + 23, base - 8, 4, 8, TRUNK)
    c.set(x + 26, base - 4, WINDOW)
    # window with warm light
    c.rect(x + 5, y + 3, 9, 7, OUTLINE)
    c.rect(x + 6, y + 4, 7, 5, WINDOW)
    c.rect(x + 6, y + 4, 3, 2, WINDOW_L)
    c.vline(x + 9, y + 4, y + 8, LOG_D)
    c.hline(x + 6, x + 12, y + 6, LOG_D)
    # roof: red with a thick layer of snow
    rh = 11
    for i in range(rh):
        x0, x1 = x - 4 + i, x + w + 3 - i
        yy = y - 1 - i
        for xx in range(x0, x1 + 1):
            c.set(xx, yy, ROOF)
    for i in range(rh):
        x0, x1 = x - 4 + i, x + w + 3 - i
        yy = y - 1 - i
        for xx in range(x0, x1 + 1):
            if i >= 2 or xx % 5 not in (1, 2):
                c.set(xx, yy - 1, SNOW)
        c.set(x0, yy, SNOW_S)
    c.hline(x - 4, x + w + 3, y - 1, ROOF)
    c.hline(x - 4, x + w + 3, y, OUTLINE)
    # chimney (the smoke is animated sprites: fishing_smoke, CHIMNEY_TOP)
    cx = x + w - 9
    c.rect(cx, y - 13, 5, 7, BRICK)
    c.rect(cx - 1, y - 15, 7, 2, SNOW)


def snow_bank(c):
    import math
    for x in range(240):
        top = int(53 + 2 * math.sin(x / 13.0) + math.sin(x / 5.0))
        for y in range(top, ICE_TOP - 4):
            c.set(x, y, SNOW if y < top + 3 else SNOW_S)
        c.set(x, top - 1, SNOW_S if x % 7 == 0 else c.get(x, top - 1))


def ice(c):
    # Ice surface seen slightly from above (4 rows), then the slab's front face.
    for x in range(240):
        c.set(x, ICE_TOP - 4, SNOW_D)
        c.set(x, ICE_TOP - 3, ICE)
        c.set(x, ICE_TOP - 2, ICE_TOP_C)
        c.set(x, ICE_TOP - 1, ICE_TOP_C)
        c.set(x, ICE_TOP, WHITE)
        for y in range(ICE_TOP + 1, ICE_BOTTOM):
            col = ICE if y < ICE_TOP + 4 else ICE_M
            if y == ICE_BOTTOM - 1:
                col = ICE_D
            c.set(x, y, col)
    # streaks on the surface and cracks on the face
    for x0 in (14, 92, 150, 205):
        c.hline(x0, x0 + 9, ICE_TOP - 3, ICE_TOP_C)
        c.hline(x0 + 3, x0 + 12, ICE_TOP - 2, ICE)
    for x0 in (20, 110, 176, 228):
        c.set(x0, ICE_TOP + 2, ICE_TOP_C)
        c.set(x0 + 1, ICE_TOP + 3, ICE_TOP_C)
        c.set(x0 + 1, ICE_TOP + 4, ICE_TOP_C)
        c.set(x0 + 2, ICE_TOP + 5, WHITE)
    # the hole: an opening through the slab filled with dark water
    c.rect(HOLE_X0 - 2, ICE_TOP - 4, HOLE_X1 - HOLE_X0 + 5, 4, SNOW_D)
    c.rect(HOLE_X0 - 1, ICE_TOP - 3, HOLE_X1 - HOLE_X0 + 3, 3, ICE_D)
    for y in range(ICE_TOP, ICE_BOTTOM):
        for x in range(HOLE_X0, HOLE_X1 + 1):
            c.set(x, y, WATER[0] if y > ICE_TOP + 1 else RAY[0])
        c.set(HOLE_X0 - 1, y, ICE_D)
        c.set(HOLE_X1 + 1, y, ICE_D)
    # a little snow heap by the hole
    for x in range(HOLE_X1 + 2, HOLE_X1 + 10):
        h = 2 - abs(x - (HOLE_X1 + 5)) // 2
        for y in range(ICE_TOP - 4 - h, ICE_TOP - 3):
            c.set(x, y, WHITE)


def stool(c):
    # Wooden stool the character sits on (seat top = ICE_TOP - 7).
    sx = STOOL_X + 3
    seat = ICE_TOP - 7
    c.rect(sx, seat, 10, 2, WOOD)
    c.hline(sx, sx + 9, seat + 1, WOOD_D)
    for lx in (sx + 1, sx + 7):
        c.rect(lx, seat + 2, 2, ICE_TOP - seat - 2, WOOD_D)
    c.hline(sx - 1, sx + 10, seat - 1, OUTLINE)
    c.vline(sx - 1, seat, seat + 1, OUTLINE)
    c.vline(sx + 10, seat, seat + 1, OUTLINE)


# ---- the pond below the ice: one calm, clear, deep pond (Adam, stage 3: "chill and good-looking").
# World layout in background pixels (keep in sync with src/games/fishing.cpp): the background is 256x512 and the
# camera scrolls down with the hook. The water starts under the ice at ICE_BOTTOM; the sandy floor at POND_FLOOR.
BG_H = 512
POND_FLOOR = 492

# Water colour stops (row, colour): a smooth gradient from sunlit turquoise to a deep (but never murky) blue,
# dithered between neighbours so it reads as one soft fade.
DEPTH_STOPS = [(72, rgb("#68c0e8")), (130, rgb("#58b0e0")), (190, rgb("#48a0d8")), (250, rgb("#4090d0")),
               (310, rgb("#3880c0")), (370, rgb("#3070b0")), (430, rgb("#2c64a0")), (512, rgb("#285890"))]
BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
RAY_C = rgb("#88d0f0")
WEED_FAR, WEED_FAR_D = rgb("#3c8ca8"), rgb("#307890")       # soft, low-contrast weeds far behind
SAND, SAND_D, SAND_L = rgb("#c8b888"), rgb("#a09068"), rgb("#e0d0a0")
PEBBLE, PEBBLE_D = rgb("#8898a8"), rgb("#687888")


def depth_color(x, y):
    for (y0, c0), (y1, c1) in zip(DEPTH_STOPS, DEPTH_STOPS[1:]):
        if y0 <= y < y1:
            t = (y - y0) / (y1 - y0)
            # an ordered dither across the whole step: a smooth fade, and still cheap (it repeats every 4 px)
            return c1 if t * 16 > BAYER4[y % 4][x % 4] else c0
    return DEPTH_STOPS[-1][1]


def frond(c, x0, base, h, sway, col, dark):
    """A soft weed frond growing up from `base` (far behind: no outline)."""
    for i in range(h):
        x = int(round(x0 + sway * math.sin(i / 9.0)))
        y = base - i
        c.set(x, y, col)
        c.set(x + 1, y, dark if i % 6 < 3 else col)
        if i % 7 == 3 and i < h - 4:            # little leaves
            c.set(x + 2, y - 1, col)
            c.set(x - 1, y - 1, col)


def deep_water(c):
    for y in range(ICE_BOTTOM, BG_H):
        for x in range(240):
            c.set(x, y, depth_color(x, y))
    # just under the ice the water is a bit brighter
    for x in range(240):
        c.set(x, ICE_BOTTOM, RAY_C)
        if x % 2 == 0:
            c.set(x, ICE_BOTTOM + 1, RAY_C)
    # soft light rays slanting down from the hole and thin spots in the ice, fading out with depth
    for rx, width, length in ((HOLE_X0 + 2, 10, 150), (128, 6, 90), (178, 8, 120), (222, 5, 70)):
        for y in range(ICE_BOTTOM, ICE_BOTTOM + length):
            off = (y - ICE_BOTTOM) // 3
            fade = (y - ICE_BOTTOM) / length
            for x in range(rx + off, rx + off + width):
                if fade > 0.35 and (x + y) % 2:
                    continue
                if fade > 0.7 and (x + y) % 4:
                    continue
                if 0 <= x < 240:
                    c.set(x, y, RAY_C)
    # faint weeds along the sides and on the floor, far behind (soft, so the fish stay easy to read)
    for x0, h, sway in ((6, 120, 2), (13, 80, 1.5), (20, 46, 1), (226, 110, 2), (232, 70, 1.5), (218, 40, 1),
                        (60, 34, 1), (96, 22, 1), (150, 30, 1), (176, 50, 1.5), (200, 26, 1)):
        frond(c, x0, POND_FLOOR + 1, h, sway, WEED_FAR, WEED_FAR_D)
    # the sandy floor with a few pebbles
    for x in range(240):
        top = int(POND_FLOOR + 2 * math.sin(x / 17.0) + math.sin(x / 6.3 + 1))
        for y in range(top, BG_H):
            c.set(x, y, SAND_D if (x * 3 + y * 5) % 11 == 0 else SAND)
        c.set(x, top, SAND_L)
    for x0, w, h in ((28, 10, 5), (84, 6, 4), (120, 14, 6), (170, 8, 4), (204, 12, 5)):
        c.ellipse(x0 + w / 2, POND_FLOOR + 3, w / 2, h / 2, PEBBLE)
        for xx in range(x0, x0 + w):
            for yy in range(POND_FLOOR, POND_FLOOR + 6):
                if c.get(xx, yy) == PEBBLE and c.get(xx, yy + 1) not in (PEBBLE, None) and yy > POND_FLOOR + 2:
                    c.set(xx, yy, PEBBLE_D)


def make_background():
    c = Canvas(256, BG_H)
    draw_sky(c)
    cloud(c, 96, 12, 18)
    cloud(c, 196, 20, 14)
    cloud(c, 28, 26, 10)
    hills(c)
    for cx, h in ((6, 18), (20, 24), (34, 16), (82, 20), (96, 28), (110, 18), (130, 22),
                  (226, 26), (238, 18)):
        pine(c, cx, 56, h)
    cabin(c, 158, 55)
    for cx, h in ((146, 14), (204, 16), (214, 22)):
        pine(c, cx, 56, h)
    snow_bank(c)
    ice(c)
    deep_water(c)
    stool(c)
    # Off-screen filler (x 240..255 never shows): one plain tile per row band.
    for y in range(BG_H):
        for x in range(240, 256):
            c.set(x, y, DEPTH_STOPS[-1][1])
    return c


def tile_stats(c):
    tiles = set()
    worst = 0
    for ty in range(0, c.h, 8):
        for tx in range(0, c.w, 8):
            block = tuple(c.px[(ty + y) * c.w + tx + x] for y in range(8) for x in range(8))
            tiles.add(block)
            worst = max(worst, len(set(block)))
    return len(tiles), worst


# =============================================================================== rod, line, ui bits
ROD, ROD_L = rgb("#383848"), rgb("#8890a8")
CORK, CORK_D = rgb("#d8a868"), rgb("#a87840")
REEL, REEL_L = rgb("#a0a8b8"), rgb("#e0e8f0")
LINE = rgb("#f0f8f8")


def rod_frame(tip, bend=0):
    c = Canvas(32, 32)
    hx, hy = 3, 27
    tx, ty = tip
    # main shaft: straight from the handle, with an optional droop near the tip
    if bend:
        mx, my = (hx + tx) // 2 + 4, (hy + ty) // 2 - 6
        line(c, hx, hy, mx, my, ROD)
        line(c, mx, my, tx, ty, ROD)
    else:
        line(c, hx, hy, tx, ty, ROD)
    # handle (cork) at the hand, two pixels thick
    for i in range(6):
        px = hx - 2 + (i * (tx - hx)) // max(1, abs(ty - hy) + abs(tx - hx)) * 0
    steps = 6
    dx = (tx - hx) / max(abs(tx - hx), abs(ty - hy))
    dy = (ty - hy) / max(abs(tx - hx), abs(ty - hy))
    for i in range(-2, steps):
        x, y = round(hx + dx * i), round(hy + dy * i)
        c.set(x, y, CORK)
        c.set(x, y + 1, CORK_D)
    # reel just above the hand, under the rod
    rx, ry = round(hx + dx * 4), round(hy + dy * 4)
    c.ellipse(rx + 0.5, ry + 3.5, 2, 2, REEL)
    c.set(rx, ry + 3, LINE)
    c.set(rx + 1, ry + 2, ROD)
    # line guides (tiny highlights)
    for f in (0.45, 0.7):
        gx, gy = round(hx + (tx - hx) * f), round(hy + (ty - hy) * f)
        if not bend:
            c.set(gx, gy + 1, ROD_L)
    c.set(tx, ty, ROD_L)
    return c


def make_rod():
    return stack([rod_frame(ROD_TIPS[0]), rod_frame(ROD_TIPS[1]), rod_frame(ROD_TIPS[2], bend=1)])


BOB_R, BOB_W = rgb("#e83838"), WHITE


def make_bobber():
    frames = []
    for dip in (0, 1):
        c = Canvas(8, 8)
        c.ellipse(3.5, 4.5, 3, 3, BOB_W)
        for y in range(8):
            for x in range(8):
                if c.get(x, y) == BOB_W and y >= 4:
                    c.set(x, y, BOB_R)
        c.set(2, 3, rgb("#ffffff") if False else BOB_W)
        c.set(3, 0, OUTLINE)
        c.set(3, 1, OUTLINE)
        outline_all(c)
        c.set(2, 3, rgb("#f8d0d0"))
        if dip:
            # little ripple marks either side
            c.set(0, 7, LINE)
            c.set(7, 7, LINE)
        frames.append(c)
    return stack(frames)


def make_hook():
    c = Canvas(8, 8)
    hook = REEL
    c.set(3, 0, hook)
    c.vline(3, 1, 5, hook)
    c.ascii(0, 4, ["..wp...", ".pw.p..", "..pppp.", "...pp.."], {"w": hook, "p": rgb("#f088a0")})
    c.set(1, 2, hook)
    c.set(1, 3, hook)
    c.set(2, 6, hook)
    c.set(3, 6, hook)
    c.set(4, 6, hook)
    c.set(5, 5, hook)
    c.set(5, 4, hook)
    return c


def make_bang():
    frames = []
    for wob in (0, 1):
        c = Canvas(16, 16)
        c.ellipse(8, 7 - wob, 6.5, 6.5, WHITE, outline=OUTLINE)
        # tail
        c.set(4, 13 - wob, WHITE)
        c.set(3, 14 - wob, WHITE)
        c.set(4, 14 - wob, OUTLINE)
        c.set(2, 15 - wob, OUTLINE)
        c.set(3, 15 - wob, OUTLINE)
        c.set(5, 13 - wob, WHITE)
        red = BOB_R
        c.rect(7, 3 - wob, 2, 6, red)
        c.rect(7, 10 - wob, 2, 2, red)
        frames.append(c)
    return stack(frames)


BAR_IN, BAR_IN_D, BAR_FR = rgb("#e8e0d0"), rgb("#c8c0b0"), rgb("#7890c8")


def make_splash():
    frames = []
    s, sd = WHITE, rgb("#a8d8f8")
    shapes = [
        ["................", "................", "................", "................", "................",
         "................", "................", "................", "......s..s......", ".....s.ss.s.....",
         "....sddssdds....", "...............", "", "", "", ""],
        ["................", "................", "................", "....s......s....", "...s..s..s..s...",
         "......s..s......", "..s...s..s...s..", "...s..dssd..s...", "...d.dssssd.d...", "..sdddsddsddds..",
         ".ssdddddddddss..", "", "", "", "", ""],
        ["................", ".s............s.", "..s..........s..", "................", "s..............s",
         "................", "..s..........s..", "................", ".s............s.", "..d..........d..",
         "...dd......dd...", "", "", "", "", ""],
    ]
    for rows in shapes:
        c = Canvas(16, 16)
        c.ascii(0, 0, rows, {"s": s, "d": sd})
        frames.append(c)
    return stack(frames)


def make_sparkle():
    frames = []
    y, w = rgb("#f8e858"), WHITE
    for big in (1, 0):
        c = Canvas(8, 8)
        if big:
            c.ascii(0, 0, ["...y....", "...y....", "..ywy...", "yywwwyy.", "..ywy...", "...y....",
                           "...y....", "........"], {"y": y, "w": w})
        else:
            c.ascii(0, 0, ["........", "........", "...y....", "..ywy...", "...y....", "........",
                           "........", "........"], {"y": y, "w": w})
        frames.append(c)
    return stack(frames)


def make_bubble():
    c = Canvas(8, 8)
    c.ellipse(3, 3, 2.5, 2.5, rgb("#a8d8f8"))
    c.ellipse(3, 3, 1.5, 1.5, None) if False else None
    for yy in range(8):
        for xx in range(8):
            if c.get(xx, yy) and 1 < xx < 4 and 1 < yy < 4:
                c.set(xx, yy, rgb("#68b0e8"))
    c.set(2, 2, WHITE)
    return c


def fish_body(c, x0, x1, h, back, side, belly, cy=8):
    """Fills a fish body between x0 (tail end) and x1 (nose). Head is rounder than the tail."""
    length = x1 - x0
    for x in range(x0, x1 + 1):
        t = (x - x0) / length          # 0 at tail, 1 at nose
        if t < 0.65:
            prof = 0.35 + 0.65 * (t / 0.65) ** 0.7
        else:
            u = (t - 0.65) / 0.35
            prof = (1 - u ** 2.2) ** 0.5
        half = max(1.0, h / 2 * prof)
        top = round(cy - half)
        bot = round(cy + half) - 1
        for y in range(top, bot + 1):
            rel = (y - top) / max(1, bot - top)
            col = back if rel < 0.35 else side if rel < 0.7 else belly
            c.set(x, y, col)


def tail(c, x, cy, size, col, phase):
    """Forked tail joined to the body at x, fanning out to the left. phase 1 = wagged 1px down."""
    for i in range(size):
        xx = x - i
        spread = 1 + (i * 4) // (size + 1)
        shift = phase if i > size // 2 else 0
        notch = i - (size * 3) // 5
        for y in range(cy - 1 - spread, cy + spread + 1):
            d = abs(y - cy + 0.5)
            if notch > 0 and d < notch:
                continue
            c.set(xx, y + shift, col)


def eye(c, x, y):
    c.set(x, y, OUTLINE)
    c.set(x, y - 1, WHITE)
    c.set(x - 1, y, WHITE)
    c.set(x - 1, y - 1, WHITE)


def make_smoke():
    """A puff of chimney smoke, 16x16: 3 frames, growing and thinning as it rises."""
    frames = []
    for i, r in enumerate((3, 4.5, 5.5)):
        c = Canvas(16, 16)
        c.ellipse(8, 8, r, r * 0.8, WHITE if i < 2 else LINE)
        if i == 2:
            for y in range(16):
                for x in range(16):
                    if c.get(x, y) is not None and (x + y) % 3 == 0:
                        c.set(x, y, None)
        frames.append(c)
    return stack(frames)


# =============================================================================== obstacles (never alive)
ROCK_C, ROCK_LT, ROCK_DK, MOSS = rgb("#687890"), rgb("#98a8b8"), rgb("#485068"), rgb("#58a048")
LOG_C, LOG_DK, LOG_LT = rgb("#7a5434"), rgb("#4e3420"), rgb("#a07850")
CAN_RED, CAN_GREY = rgb("#d84040"), rgb("#b8c0c8")
NET_C, NET_D, LURE_C = CAN_GREY, LOG_DK, rgb("#f8d040")

def make_line_slopes():
    """Fishing line pieces, 16x16: frame k is a 1px line from (0, 0) to (k, 15). Flipped in code for lines that
    lean left. Stacked along the line from the rod tip and the hole to the hook (16 rows per piece, so the
    longest line on screen takes about 12 sprites)."""
    frames = []
    for k in range(16):
        c = Canvas(16, 16)
        for y in range(16):
            c.set(round(k * y / 15), y, LINE)
        frames.append(c)
    return stack(frames)


def make_rock(variant):
    """A boulder on its own, 32x32 (snags the hook). The solid part is about 26x22, centred."""
    import math
    c = Canvas(32, 32)
    rx, ry = (13, 10) if variant == 0 else (11, 12)
    for y in range(32):
        for x in range(32):
            dx, dy = (x + 0.5 - 16) / rx, (y + 0.5 - 17) / ry
            wob = 0.08 * math.sin(x * 1.7 + variant) + 0.06 * math.sin(y * 2.3)
            if dx * dx + dy * dy <= 1 + wob:
                col = ROCK_C
                if dx < -0.2 and dy < -0.1:
                    col = ROCK_LT
                elif dx > 0.35 or dy > 0.55:
                    col = ROCK_DK
                c.set(x, y, col)
    # cracks and a tuft of moss on top
    for i in range(5):
        c.set(14 + i // 2, 14 + i, ROCK_DK)
    for x in range(10, 20):
        top = next((y for y in range(32) if c.get(x, y) is not None), None)
        if top is not None and (x + variant) % 3:
            c.set(x, top, MOSS)
    outline_all(c)
    return c


def make_log():
    """A sunken branch, 32x16 (snags the hook). The wood is about 28x8 around the middle."""
    c = Canvas(32, 16)
    for x in range(2, 30):
        y0 = 6 + (1 if 10 < x < 22 else 0)
        for y in range(y0, y0 + 5):
            c.set(x, y, LOG_LT if y == y0 else LOG_DK if y == y0 + 4 else LOG_C)
    # stubs of broken twigs
    for (x, y, dx) in ((8, 5, -1), (19, 4, 1), (25, 12, 1)):
        for i in range(3):
            c.set(x + dx * i, y - i if y < 8 else y + i, LOG_C)
    # rings on the cut end
    c.vline(2, 6, 10, LOG_LT)
    c.set(3, 8, LOG_DK)
    for x in range(6, 28, 5):
        c.set(x, 9, LOG_DK)
    c.set(12, 7, MOSS)
    c.set(13, 7, MOSS)
    outline_all(c)
    return c


def make_net(phase):
    """An old torn fishing net drifting in the current (an obstacle: it snags the hook), 32x16, 2 frames (the
    mesh sways). A rope with red and white floats along the top, the mesh hanging below it, about 28x11."""
    c = Canvas(32, 16)
    top = 3
    for x in range(2, 30):
        c.set(x, top, NET_D)
        c.set(x, top + 1, NET_D)
    # floats on the rope
    for i, x in enumerate((4, 11, 19, 26)):
        c.rect(x - 1, top - 2, 3, 4, CAN_RED if i % 2 == 0 else WHITE)
    outline_all(c)
    # the mesh (no outline, so it stays see-through): diamonds 6 px wide, the bottom edge sagging and torn
    for x in range(3, 29):
        sag = 2 if 9 < x < 22 else 1 if 6 < x < 26 else 0
        bottom = 12 + sag - (2 if x in (8, 9, 20) else 0)
        for y in range(top + 2, bottom + 1):
            shift = phase * ((y - top) // 3)
            if (x + y + shift) % 6 == 0 or (x - y + shift) % 6 == 0:
                c.set(x, y, NET_C)
    return c


def make_tangle(phase):
    """A tangle of lost fishing line with an old lure caught in it (an obstacle), 16x16, 2 frames (it turns
    over as it drifts). The loops fill about 12x10 around the middle."""
    import math
    c = Canvas(16, 16)
    loops = ((8, 8, 5, 3.5, 0.0), (7, 7, 3, 4.5, 0.7), (9, 9, 4.5, 2.5, 1.9))
    for (cx, cy, rx, ry, rot) in loops:
        rot += phase * 0.9
        for i in range(48):
            a = i * 2 * math.pi / 48
            x = rx * math.cos(a)
            y = ry * math.sin(a)
            xr = cx + x * math.cos(rot) - y * math.sin(rot)
            yr = cy + x * math.sin(rot) + y * math.cos(rot)
            c.set(int(round(xr)), int(round(yr)), WHITE if i % 12 < 9 else CAN_GREY)
    # the lure: a little yellow and red spoon with a hook
    lx, ly = (11, 5) if phase == 0 else (4, 10)
    c.rect(lx, ly, 2, 3, LURE_C)
    c.set(lx, ly + 2, CAN_RED)
    c.set(lx + 2, ly + 3, CAN_GREY)
    return c


LEG_S, LEG_SD, LEG_I, LEG_ID, LEG_B, LEG_G, LEG_GD = (rgb("#b8c8d8"), rgb("#7888a0"), rgb("#d8f0f8"),
                                                       rgb("#5878a0"), rgb("#f0f8f8"), rgb("#f8d040"),
                                                       rgb("#c89020"))


# =============================================================================== fish
# Value must be obvious at a glance (Adam, stage 3): each fish worth more is BIGGER, BRIGHTER and sparklier.
#   minnow  small, plain silver-grey          perch   a bit bigger, olive and yellow with dark bars
#   trout   bigger, a pink stripe and spots   salmon  big, rosy red with a silver back
#   carp    bigger still and deep, shining gold (the game adds a sparkle)
#   aurora  the longest, glowing cyan-violet-pink with ice-white fins (the game adds two sparkles)
FISH_SIZE = {}      # kind -> (mouth x, tail tip x), px from the sprite centre (16, 8); printed for fishing.cpp

# palette A: minnow, perch, trout
MIN_B, MIN_S, BELLY = rgb("#7088a8"), rgb("#b8c8d8"), rgb("#f0f0e0")
PER_B, PER_S, PER_L, PER_F, PER_D = rgb("#6a9030"), rgb("#c8c848"), rgb("#f0e8a8"), rgb("#e07030"), rgb("#3c5820")
TRO_B, TRO_S, TRO_D, TRO_F = rgb("#6a7a48"), rgb("#e88898"), rgb("#303c28"), rgb("#a8a070")
# palette B: salmon, carp, aurora
SAL_B, SAL_S, SAL_L, SAL_F = rgb("#5070a0"), rgb("#f06878"), rgb("#f8c8c8"), rgb("#c04060")
CARP_B, CARP_S, CARP_L, CARP_F, CARP_D = rgb("#e89020"), rgb("#f8c830"), rgb("#f8f0a0"), rgb("#f07020"), rgb("#a06020")
AUR_C, AUR_V, AUR_M, AUR_W = rgb("#48d0e8"), rgb("#8878f0"), rgb("#e868d0"), rgb("#d8f8f8")


def make_fish(kind, phase):
    c = Canvas(32, 16)
    if kind == "minnow":
        x0, x1, h = 13, 25, 5
        tail(c, x0 + 1, 8, 5, MIN_S, phase)
        fish_body(c, x0, x1, h, MIN_B, MIN_S, BELLY)
        c.hline(x0 + 2, x1 - 3, 8, MIN_B)
        outline_all(c)
        eye(c, x1 - 2, 7)
    elif kind == "perch":
        x0, x1, h = 10, 26, 8
        tail(c, x0 + 1, 8, 5, PER_F, phase)
        for i, x in enumerate(range(x0 + 5, x0 + 12)):          # spiky dorsal fin
            c.vline(x, 3 + (i % 2), 5, PER_F)
        fish_body(c, x0, x1, h, PER_B, PER_S, PER_L)
        for x in (x0 + 4, x0 + 8, x0 + 12):
            c.vline(x, 5, 9, PER_D)
        c.set(x0 + 10, 12, PER_F)
        c.set(x0 + 11, 13 - phase, PER_F)
        outline_all(c)
        eye(c, x1 - 3, 7)
        c.set(x1 - 1, 9, OUTLINE)
    elif kind == "trout":
        x0, x1, h = 8, 27, 9
        tail(c, x0 + 1, 8, 6, TRO_F, phase)
        c.hline(x0 + 8, x0 + 13, 3, TRO_F)
        c.hline(x0 + 9, x0 + 12, 2, TRO_F)
        fish_body(c, x0, x1, h, TRO_B, TRO_S, BELLY)
        for x, y in ((x0 + 5, 5), (x0 + 9, 4), (x0 + 12, 6), (x0 + 15, 4), (x0 + 18, 5), (x0 + 7, 10), (x0 + 13, 9)):
            c.set(x, y, TRO_D)
        c.set(x0 + 12, 12, TRO_F)
        c.set(x0 + 13, 13 - phase, TRO_F)
        outline_all(c)
        eye(c, x1 - 3, 7)
        c.set(x1 - 1, 9, OUTLINE)
    elif kind == "salmon":
        x0, x1, h = 7, 28, 10
        tail(c, x0 + 1, 8, 7, SAL_F, phase)
        c.hline(x0 + 9, x0 + 15, 3, SAL_F)
        c.hline(x0 + 10, x0 + 14, 2, SAL_F)
        fish_body(c, x0, x1, h, SAL_B, SAL_S, SAL_L)
        c.hline(x0 + 6, x1 - 6, 7, SAL_L)
        for x, y in ((x0 + 7, 5), (x0 + 11, 4), (x0 + 15, 5), (x0 + 19, 4)):
            c.set(x, y, OUTLINE)
        c.set(x0 + 14, 13, SAL_F)
        c.set(x0 + 15, 14 - phase, SAL_F)
        outline_all(c)
        eye(c, x1 - 3, 7)
        c.set(x1 - 1, 9, OUTLINE)
        c.set(x1 - 2, 9, OUTLINE)
    elif kind == "carp":
        x0, x1, h = 7, 28, 13
        tail(c, x0 + 1, 8, 7, CARP_F, phase)
        for i, x in enumerate(range(x0 + 8, x0 + 19)):
            c.vline(x, 1 + (1 if i in (0, 10) else 0), 3, CARP_F)
        fish_body(c, x0, x1, h, CARP_B, CARP_S, CARP_L)
        for y in (5, 8, 11):                                     # scales
            for x in range(x0 + 6 + (y % 2) * 2, x1 - 5, 4):
                col = CARP_L if y < 8 else CARP_B
                c.set(x, y, col)
                c.set(x + 1, y - 1, col)
        c.set(x0 + 14, 14, CARP_F)
        c.set(x0 + 15, 14 - phase, CARP_F)
        outline_all(c)
        eye(c, x1 - 4, 7)
        c.set(x1, 10, OUTLINE)                                   # whiskers
        c.set(x1 + 1, 11, CARP_D)
        c.set(x1 + 2, 12 - phase, CARP_D)
        c.set(x1 - 1, 9, OUTLINE)
        for x, y in ((x0 + 9, 5), (x0 + 10, 5), (x0 + 9, 6)):    # shine
            c.set(x, y, WHITE)
    elif kind == "aurora":
        x0, x1, h = 6, 29, 9
        tail(c, x0 + 1, 8, 7, AUR_W, phase)
        for i, x in enumerate(range(x0 + 10, x0 + 20)):          # tall glowing dorsal fin
            c.vline(x, 1 + abs(i - 4) // 2, 4, AUR_W if (i + phase) % 3 else AUR_C)
        fish_body(c, x0, x1, h, AUR_C, AUR_V, AUR_W)
        # the glow: bands of colour along the body that shift between the frames
        for x in range(x0 + 3, x1 - 2):
            band = ((x + phase * 3) // 4) % 3
            col = (AUR_C, AUR_V, AUR_M)[band]
            for y in (7, 8):
                if c.get(x, y) is not None:
                    c.set(x, y, col)
        c.set(x0 + 16, 12, AUR_W)
        c.set(x0 + 17, 13 - phase, AUR_W)
        c.set(x0 + 18, 13, AUR_W)
        outline_all(c)
        eye(c, x1 - 3, 7)
        c.set(x1 - 1, 9, OUTLINE)
        for x, y in ((x0 + 12, 5), (x0 + 20, 6), (x0 + 7, 6)):   # glints
            c.set(x, y, WHITE)
    left = next(x for x in range(32) if any(c.get(x, y) is not None for y in range(16)))
    right = max(x for x in range(32) if any(c.get(x, y) is not None for y in range(16)))
    FISH_SIZE[kind] = (right + 1 - 16, 16 - left)
    return c


# The King of the Pond (decision 0019): a huge old fish, deep teal with a golden crown of fins on his head and a
# long white beard of whiskers. 64x32, faces right, mouth at about x 61, y 18. Frame 2 is his shadow: the same
# shape in one dark colour, for the hints after a perfect cast (it flickers far below).
KING_B, KING_S, KING_L = rgb("#1c5850"), rgb("#2c8070"), rgb("#d8e8c0")
KING_G, KING_GD, KING_F, KING_W = rgb("#f8d040"), rgb("#c08818"), rgb("#c84858"), rgb("#e8f0f8")
KING_SCALE, KING_SHADOW = rgb("#3c9c88"), rgb("#183058")


def make_king(phase):
    c = Canvas(64, 32)
    x0, x1, h = 11, 60, 20
    tail(c, x0 + 1, 17, 10, KING_F, phase)
    for i, x in enumerate(range(x0 + 14, x0 + 34)):             # a long red dorsal fin
        c.vline(x, 6 + abs(i - 9) // 4, 9, KING_F)
    fish_body(c, x0, x1, h, KING_B, KING_S, KING_L, cy=17)
    for y in range(11, 22, 3):                                  # big scales
        for x in range(x0 + 8 + (y % 2) * 3, x1 - 12, 6):
            c.set(x, y, KING_SCALE)
            c.set(x + 1, y + 1, KING_SCALE)
            c.set(x + 2, y, KING_SCALE)
    c.set(x0 + 28, 26, KING_F)                                  # belly fins
    c.set(x0 + 29, 27 - phase, KING_F)
    c.set(x0 + 30, 27 - phase, KING_F)
    outline_all(c)
    # the golden crown on his head: three points
    cx = x1 - 14
    for i, (dx, hgt) in enumerate(((0, 4), (4, 6), (8, 4))):
        for k in range(hgt):
            c.hline(cx + dx - (1 if k < hgt - 2 else 0), cx + dx + 1, 8 - k, KING_G if k else KING_GD)
        c.set(cx + dx, 8 - hgt, KING_W)
    c.hline(cx - 1, cx + 9, 9, KING_GD)
    c.hline(cx - 1, cx + 9, 8, KING_G)
    c.set(cx + 4, 8, KING_F)                                    # a red jewel
    # the eye, with a glint
    ex, ey = x1 - 8, 14
    c.rect(ex - 1, ey - 1, 3, 3, WHITE)
    c.set(ex, ey, OUTLINE)
    c.set(ex + 1, ey, OUTLINE)
    c.set(ex - 1, ey - 1, KING_W)
    c.hline(ex - 2, ex + 2, ey - 2, OUTLINE)                    # a wise old brow
    # the mouth and the long white beard
    c.hline(x1 - 4, x1, 18, OUTLINE)
    for i in range(7):
        c.set(x1 - 3 - i, 20 + i // 2 + (phase if i > 3 else 0), KING_W)
        c.set(x1 - 1 - i, 21 + i, KING_W)
        c.set(x1 - 5 - i, 20 + i, KING_W if i % 2 else KING_L)
    return c


def make_king_shadow():
    shape = make_king(0)
    c = Canvas(64, 32)
    for y in range(32):
        for x in range(64):
            if shape.get(x, y) is not None:
                c.set(x, y, KING_SHADOW)
    return c


# =============================================================================== HUD: the cooler and the meter
COOL_R, COOL_RD, COOL_W, COOL_G = rgb("#e04848"), rgb("#a03040"), rgb("#f8f8f8"), rgb("#c8d0d8")
MET_B, MET_G, MET_Y, MET_O = rgb("#58a8e8"), rgb("#58c058"), rgb("#f8e058"), rgb("#f89838")
GOLD, GOLD_D = rgb("#f8c830"), rgb("#c88820")
WORM, WORM_D, HUD_GREY, TAIL_C = rgb("#f088a0"), rgb("#c05070"), rgb("#8890a0"), rgb("#88b0d0")


def make_cooler():
    """The cooler in the top right corner, 32x32, 4 frames: empty, then more and more fish tails sticking out of
    it after each cast (the run total is written next to it)."""
    frames = []
    tails = [(10, TAIL_C), (19, GOLD), (14, WORM), (23, MET_G), (7, MET_B)]
    for n in (0, 1, 3, 5):
        c = Canvas(32, 32)
        # the lid, open and leaning back
        for i in range(5):
            c.hline(6 + i, 25 + i, 6 + i, COOL_W if i < 4 else COOL_G)
        # fish tails over the rim
        for (x, col) in tails[:n]:
            for y in range(11, 16):
                c.set(x, y, col)
                c.set(x + 1, y, col)
            for dx in (-1, 0, 1, 2):
                c.set(x + dx, 10, col)
            c.set(x - 1, 9, col)
            c.set(x + 2, 9, col)
        # the box: red with a white band and a handle
        c.rect(3, 15, 26, 13, COOL_R)
        c.rect(3, 15, 26, 3, COOL_W)
        c.hline(3, 28, 18, COOL_G)
        c.hline(4, 27, 27, COOL_RD)
        c.rect(12, 21, 8, 2, COOL_RD)
        c.vline(28, 18, 27, COOL_RD)
        outline_all(c)
        frames.append(c)
    return stack(frames)


METER_W = 96
TRACK_X0, TRACK_W = 4, 88       # the inner track (keep in sync with fishing.cpp: METER_TRACK_X0 / _W)
PERFECT_LO, PERFECT_HI = 86, 96     # the perfect zone, in % of the track (fishing.cpp: PERFECT_LO / _HI)


def make_meter():
    """The power meter, 96x16 cut into 3 pieces of 32x16 (left, middle, right). A rounded frame with a track that
    fades from blue (weak) through green and yellow to orange (strong), and the gold PERFECT zone near the top."""
    c = Canvas(METER_W, 16)
    c.rect(1, 2, METER_W - 2, 12, OUTLINE)
    c.rect(2, 3, METER_W - 4, 10, COOL_W)
    stops = [MET_B, MET_G, MET_Y, MET_O]
    for x in range(TRACK_W):
        p = x * 100 / TRACK_W
        band = min(3, int(p / 25))
        col = stops[band]
        if p % 25 > 20 and band < 3 and x % 2:      # a little dither between the bands
            col = stops[band + 1]
        for y in range(5, 11):
            c.set(TRACK_X0 + x, y, col)
    lo = TRACK_X0 + round(PERFECT_LO * TRACK_W / 100)
    hi = TRACK_X0 + round(PERFECT_HI * TRACK_W / 100) - 1
    for x in range(lo, hi + 1):
        for y in range(4, 12):
            c.set(x, y, GOLD if 5 <= y <= 10 else GOLD_D)
    for x, y in ((lo + 2, 6), (lo + 3, 7), (lo + 5, 6), (lo + 6, 8)):    # glints
        c.set(x, y, COOL_W)
    c.vline(lo - 1, 4, 11, OUTLINE)
    c.vline(hi + 1, 4, 11, OUTLINE)
    # round the corners
    for (x, y) in ((1, 2), (METER_W - 2, 2), (1, 13), (METER_W - 2, 13)):
        c.set(x, y, None)
    return stack([frame_of_w(c, 32, i) for i in range(3)])


def frame_of_w(sheet, fw, i):
    c = Canvas(fw, sheet.h)
    for y in range(sheet.h):
        for x in range(fw):
            c.set(x, y, sheet.get(i * fw + x, y))
    return c


def make_marker():
    """The meter's needle, 8x16: a red bar with a white tip."""
    c = Canvas(8, 16)
    c.ascii(0, 0, ["..ooo...", ".orrro..", "..oro...", "..oro...", "..oro...", "..oro...", "..oro...",
                   "..oro...", "..oro...", "..oro...", "..oro...", "..oro...", "..ooo...", ".orrro..",
                   "..ooo...", "........"], {"o": OUTLINE, "r": COOL_R})
    c.set(3, 2, COOL_W)
    return c


FISH_KINDS = ["minnow", "perch", "trout", "salmon", "carp", "aurora"]

# ---- shared sprite palettes (15 colours max each)
PAL_TACKLE = [OUTLINE, WHITE, ROD, ROD_L, CORK, CORK_D, REEL, LINE, BOB_R, rgb("#f8d0d0"), rgb("#f088a0"),
              rgb("#a8d8f8"), rgb("#68b0e8"), rgb("#f8e858")]
PAL_FISH_A = [OUTLINE, WHITE, MIN_B, MIN_S, BELLY, PER_B, PER_S, PER_L, PER_F, PER_D, TRO_B, TRO_S, TRO_D, TRO_F]
PAL_FISH_B = [OUTLINE, WHITE, SAL_B, SAL_S, SAL_L, SAL_F, CARP_B, CARP_S, CARP_L, CARP_F, CARP_D, AUR_C, AUR_V,
              AUR_M, AUR_W]
FISH_PALETTE = {"minnow": PAL_FISH_A, "perch": PAL_FISH_A, "trout": PAL_FISH_A,
                "salmon": PAL_FISH_B, "carp": PAL_FISH_B, "aurora": PAL_FISH_B}
PAL_KING = [OUTLINE, WHITE, KING_B, KING_S, KING_L, KING_G, KING_GD, KING_F, KING_W, KING_SCALE, KING_SHADOW]
PAL_NATURE = [OUTLINE, WHITE, ROCK_C, ROCK_LT, ROCK_DK, MOSS, LOG_C, LOG_DK, LOG_LT, CAN_RED, CAN_GREY, LURE_C]
PAL_HUD = [OUTLINE, WHITE, COOL_R, COOL_RD, COOL_G, MET_B, MET_G, MET_Y, MET_O, GOLD, GOLD_D, WORM, WORM_D,
           HUD_GREY, TAIL_C]


def make_bait():
    """Bait left, 8x8: frame 0 a wriggly worm, frame 1 an empty hook (bait used up)."""
    worm, worm_d = rgb("#f088a0"), rgb("#c05070")
    a = Canvas(8, 8)
    a.ascii(0, 1, ["..pp....", ".p..p.pp", "p....pdp", "p.....d.", ".p...p..", "..ppp..."], {"p": worm, "d": worm_d})
    outline_all(a)
    b = Canvas(8, 8)
    b.ascii(0, 0, ["...g....", "...g....", "...g....", "...g....", "g..g....", "g..g....", ".gg....."], {"g": HUD_GREY})
    return stack([a, b])


# =============================================================================== preview helpers
def load_bmp(path):
    """Reads a 4bpp indexed BMP written by canvas.save_bmp (index 0 = transparent)."""
    with open(path, "rb") as f:
        data = f.read()
    offset = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    pal = []
    for i in range(16 if bpp == 4 else 256):
        b, g, r, _ = struct.unpack_from("<BBBB", data, 54 + i * 4)
        pal.append((r, g, b))
    c = Canvas(w, h)
    stride = (((w * bpp + 7) // 8) + 3) & ~3
    for y in range(h):
        row = offset + (h - 1 - y) * stride
        for x in range(w):
            if bpp == 4:
                v = data[row + x // 2]
                i = (v >> 4) if x % 2 == 0 else (v & 15)
            else:
                i = data[row + x]
            if i:
                c.set(x, y, pal[i])
    return c


def frame_of(sheet, fh, i):
    c = Canvas(sheet.w, fh)
    for y in range(fh):
        for x in range(sheet.w):
            c.set(x, y, sheet.get(x, i * fh + y))
    return c


def main():
    os.makedirs(OUT, exist_ok=True)
    preview_dir = sys.argv[1] if len(sys.argv) > 1 else None

    bg = make_background()
    tiles, worst = tile_stats(bg)
    print(f"fishing_bg: {tiles} unique tiles, at most {worst} colours in one tile, "
          f"{len(bg.colors())} colours in total")
    if worst > 15:
        sys.exit("a background tile has more than 15 colours")
    if tiles > 1024:
        sys.exit("the background needs more than 1024 tiles")
    bg.save_bmp(os.path.join(OUT, "fishing_bg.bmp"), bpp=8)
    write_json(os.path.join(OUT, "fishing_bg.json"),
               '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_4_auto"\n}')

    sprites = {
        "fishing_rod": (make_rod(), 32, PAL_TACKLE),
        "fishing_line": (make_line_slopes(), 16, PAL_TACKLE),
        "fishing_bobber": (make_bobber(), 8, PAL_TACKLE),
        "fishing_hook": (make_hook(), 8, PAL_TACKLE),
        "fishing_bang": (make_bang(), 16, PAL_TACKLE),
        "fishing_splash": (make_splash(), 16, PAL_TACKLE),
        "fishing_sparkle": (make_sparkle(), 8, PAL_TACKLE),
        "fishing_bubble": (make_bubble(), 8, PAL_TACKLE),
        "fishing_smoke": (make_smoke(), 16, PAL_TACKLE),
    }
    for kind in FISH_KINDS:
        sprites["fishing_" + kind] = (stack([make_fish(kind, 0), make_fish(kind, 1)]), 16, FISH_PALETTE[kind])
    sprites["fishing_king"] = (stack([make_king(0), make_king(1), make_king_shadow()]), 32, PAL_KING)
    sprites["fishing_rock"] = (stack([make_rock(0), make_rock(1)]), 32, PAL_NATURE)
    sprites["fishing_log"] = (make_log(), 16, PAL_NATURE)
    sprites["fishing_net"] = (stack([make_net(0), make_net(1)]), 16, PAL_NATURE)
    sprites["fishing_tangle"] = (stack([make_tangle(0), make_tangle(1)]), 16, PAL_NATURE)
    sprites["fishing_bait"] = (make_bait(), 8, PAL_HUD)
    sprites["fishing_cooler"] = (make_cooler(), 32, PAL_HUD)
    sprites["fishing_meter"] = (make_meter(), 16, PAL_HUD)
    sprites["fishing_marker"] = (make_marker(), 16, PAL_HUD)

    # Art from the old depth game that this one no longer uses.
    for old in ("bar", "zone", "gauge", "gauge_mark", "dots", "bucket", "ice", "reed", "can", "boot", "legend",
                "minnow_old"):
        for ext in (".bmp", ".json"):
            path = os.path.join(OUT, "fishing_" + old + ext)
            if os.path.exists(path):
                os.remove(path)

    for name, (canvas, fh, pal) in sprites.items():
        save_sprite(name, canvas, fh, pal)
    sprites = {k: (v[0], v[1]) for k, v in sprites.items()}
    print("fish size (mouth x, tail x from the centre):", FISH_SIZE)
    print(f"Wrote {1 + len(sprites)} images to {os.path.normpath(OUT)}")

    if preview_dir:
        os.makedirs(preview_dir, exist_ok=True)
        pond = Canvas(240, BG_H)
        pond.blit(bg, 0, 0)
        chr_sheet = load_bmp(os.path.join(ROOT, "graphics", "characters", "chr_charly.bmp"))
        pond.blit(frame_of(chr_sheet, 32, 10), STOOL_X, ICE_TOP - 36)
        pond.blit(frame_of(sprites["fishing_rod"][0], 32, 0), STOOL_X + 8, ICE_TOP - 38)
        y = 120
        for kind in FISH_KINDS:
            pond.blit(frame_of(sprites["fishing_" + kind][0], 16, 0), 40 + (y * 7) % 120, y)
            y += 50
        pond.blit(frame_of(sprites["fishing_king"][0], 32, 0), 120, 440)
        pond.blit(frame_of(sprites["fishing_king"][0], 32, 2), 30, 400)
        pond.blit(frame_of(sprites["fishing_log"][0], 16, 0), 150, 210)
        pond.blit(frame_of(sprites["fishing_rock"][0], 32, 0), 196, 300)
        pond.blit(frame_of(sprites["fishing_net"][0], 16, 0), 80, 340)
        for i in range(3):
            pond.blit(frame_of(sprites["fishing_meter"][0], 16, i), 72 + i * 32, 4)
        pond.blit(frame_of(sprites["fishing_cooler"][0], 32, 2), 206, 0)
        save_png(os.path.join(preview_dir, "fishing_pond.png"), pond, scale=2)
        for i, top in enumerate((0, 176, 352)):
            view = Canvas(240, 160)
            for yy in range(160):
                for x in range(240):
                    view.set(x, yy, pond.get(x, top + yy))
            save_png(os.path.join(preview_dir, "fishing_view%d.png" % i), view, scale=3)
        fish = Canvas(32 * 2 + 6, 18 * len(FISH_KINDS))
        for i, kind in enumerate(FISH_KINDS):
            for p in (0, 1):
                fish.blit(frame_of(sprites["fishing_" + kind][0], 16, p), p * 36, i * 18)
        save_png(os.path.join(preview_dir, "fishing_fish.png"), fish, scale=6, background=DEPTH_STOPS[3][1])
        king = Canvas(64 * 3 + 8, 32)
        for p in range(3):
            king.blit(frame_of(sprites["fishing_king"][0], 32, p), p * 68, 0)
        save_png(os.path.join(preview_dir, "fishing_king.png"), king, scale=5, background=DEPTH_STOPS[5][1])
        hud = Canvas(32 * 4 + 12, 50)
        for p in range(4):
            hud.blit(frame_of(sprites["fishing_cooler"][0], 32, p), p * 34, 0)
        for i in range(3):
            hud.blit(frame_of(sprites["fishing_meter"][0], 16, i), i * 32, 34)
        save_png(os.path.join(preview_dir, "fishing_hud.png"), hud, scale=5, background=rgb("#c8e8f8"))


if __name__ == "__main__":
    main()
