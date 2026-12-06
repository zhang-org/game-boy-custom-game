"""Generates the Ice Fishing art in gba/graphics/fishing/ (stage 3 rebuild, docs/decisions/0019-ice-fishing-casts.md).

    python3 tools/art/make_fishing.py [preview_dir]

Background (256x1024 big regular bg; x 240..255 never shows; the camera never goes below the sandy floor):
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
  fishing_shark    64x32 the Ice Shark (2 frames), fishing_shark_shadow its 3/4-size silhouette (the warning
                   pass in the background). (fishing_target, the red mark where it locked on, is gone: round 9,
                   decision 0061.)
  Obstacles (they knock your newest fish off; never alive): fishing_rock 32x32 (2 variants), fishing_log 32x16
                   sunken branch, fishing_net 32x16 (2 frames), fishing_tangle 16x16 (2 frames).
  fishing_diver_<name>  32x16, 2 frames: each family member scuba diving (v0.6.1), in the background near the bottom.
                   Each has its own palette (built from their mini sprite and CHARACTERS in make_characters.py).
  The seabed (v0.6.1) is part of fishing_bg: a wrecked little Titanic model, a wrecked tourist sub, an anchor, an old
                   boot and a treasure chest on the sand.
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
# World layout in background pixels (keep in sync with src/games/fishing.cpp): the background is 256x1024 and the
# camera scrolls down with the hook. The water starts under the ice at ICE_BOTTOM; the sandy floor at POND_FLOOR.
# Round 5 (decision 0033): about 12 % deeper again. The map is 1024 rows (a Butano big map is a multiple of 256
# px); the camera stops above the floor, so the rows under it are plain sand that never shows.
BG_H = 1024           # stage 4 (decision 0029): 768
POND_FLOOR = 774      # stage 4: 700

# Water colour stops (row, colour): a smooth gradient from sunlit turquoise to a deep (but never murky) blue,
# dithered between neighbours so it reads as one soft fade. (Stage 4's stops, stretched to the deeper floor.)
_STOPS_STAGE4 = [(72, "#68c0e8"), (150, "#58b0e0"), (240, "#48a0d8"), (330, "#4090d0"), (420, "#3880c0"),
                 (510, "#3070b0"), (600, "#2c64a0"), (690, "#285890"), (768, "#205088")]
DEPTH_STOPS = [(72 + (y - 72) * (POND_FLOOR - 72) // (700 - 72), rgb(col)) for y, col in _STOPS_STAGE4]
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


# ---- the seabed (v0.6.1, Adam: "a wrecked small Titanic replica, the sub wreck, and maybe some other fun things").
# Drawn into the background on the sandy floor, so it costs no sprites and no sprite palettes, and it sits behind
# everything (fish, hook, divers). It only shows when the camera is near the bottom. Everything is tinted a little
# towards the deep water colour so it reads as far away and never competes with the fish.
DEEP = DEPTH_STOPS[-1][1]


def sunk(hexcol, f=0.3):
    r, g, b = rgb(hexcol)
    return tuple(int(round(v + (w - v) * f)) & 0xF8 for v, w in zip((r, g, b), DEEP))


W_OUT = sunk("#181c28", 0.2)
SHIP_HULL, SHIP_HULL_L = sunk("#303038"), sunk("#585868")
SHIP_RED = sunk("#a84838")
SHIP_WHITE, SHIP_WHITE_S = sunk("#e8e0d0"), sunk("#a8a090")
SHIP_FUNNEL, SHIP_FUNNEL_D = sunk("#e8a848"), sunk("#a87030")
RUST = sunk("#b06030")
SUB_W, SUB_S = sunk("#e8ecf0"), sunk("#a0a8b8")
SUB_DOME, SUB_DOME_D = sunk("#90d0e8"), sunk("#4890b0")
SUB_ORANGE = sunk("#f08838")
GOLD, GOLD_D = sunk("#f8d850", 0.15), sunk("#c09028", 0.15)
WOOD, WOOD_D = sunk("#906038"), sunk("#604028")
IRON, IRON_L = sunk("#505868"), sunk("#7880a0")
BOOT, BOOT_D = sunk("#805030"), sunk("#583820")


def floor_top(x):
    """The first sand row at x (the same wavy line deep_water() draws)."""
    return int(POND_FLOOR + 2 * math.sin(x / 17.0) + math.sin(x / 6.3 + 1))


def outline_new(c, before):
    """A dark outline around everything drawn since `before` (a copy of c.px) on the water and sand around it."""
    drawn = {(i % c.w, i // c.w) for i, (a, b) in enumerate(zip(before, c.px)) if a != b}
    marks = set()
    for x, y in drawn:
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            p = (x + dx, y + dy)
            if p not in drawn and 0 <= p[0] < 240:
                marks.add(p)
    for x, y in marks:
        c.set(x, y, W_OUT)


def ship_model():
    """The little Titanic model, 84x30, bow to the right: black hull, red below the waterline, a white deck house,
    four buff funnels with black tops and two masts. (Whole: the wreck below breaks it in two.)"""
    s = Canvas(84, 30)
    keel = 29
    for x in range(84):
        # the hull: a straight sheer, a raked bow (right) and a rounded stern (left)
        top = 16 if x > 3 else 17
        bot = keel - (max(0, x - 70) // 2) - (max(0, 6 - x) // 2)
        if x > 78:
            top += (x - 78) // 3
        for y in range(top, bot + 1):
            s.set(x, y, SHIP_RED if y >= 25 else SHIP_HULL)
        s.set(x, top, SHIP_HULL_L)
        if 8 < x < 76 and x % 3 == 0:
            s.set(x, 19, SHIP_HULL_L)            # a row of portholes
    # the deck house (white), with a row of windows
    s.rect(14, 11, 54, 5, SHIP_WHITE)
    s.hline(14, 67, 15, SHIP_WHITE_S)
    for x in range(16, 66, 3):
        s.set(x, 13, SHIP_HULL)
    s.rect(60, 9, 8, 2, SHIP_WHITE)              # the bridge
    # raked funnels (the wreck's third one has fallen off: titanic_wreck() lays it in the sand)
    for fx in (22, 33, 55):
        for y in range(2, 11):
            lean = (10 - y) // 4
            for x in range(fx - lean, fx - lean + 5):
                s.set(x, y, SHIP_HULL if y < 4 else (SHIP_FUNNEL_D if x == fx - lean + 4 else SHIP_FUNNEL))
    # masts
    s.vline(8, 2, 15, SHIP_HULL)
    s.vline(74, 1, 15, SHIP_HULL)
    return s


def blit_sheared(c, src, x0, base, cols, slope, lift=0):
    """Blits columns `cols` of `src` with their bottoms on row `base` (+ slope px per column, so it tilts), skipping
    pixels below the sand (the wreck has sunk into it)."""
    for i, sx in enumerate(cols):
        x = x0 + i
        dy = int(round(slope * i)) - lift
        for sy in range(src.h):
            col = src.get(sx, sy)
            y = base - (src.h - 1 - sy) + dy
            if col is not None and 0 <= x < 240 and y < floor_top(x) + 1:
                c.set(x, y, col)


def titanic_wreck(c, x0):
    model = ship_model()
    before = list(c.px)
    # the stern half (columns 0..37) sinks deep, tilted down to the left; the bow half (44..83) sits up, nose high
    blit_sheared(c, model, x0, floor_top(x0 + 18) + 3, range(0, 38), 0.1)
    blit_sheared(c, model, x0 + 46, floor_top(x0 + 66) + 3, range(44, 84), -0.1)
    # the torn ends: jagged, rusty edges
    for x, h in ((x0 + 37, 0), (x0 + 46, 0)):
        for y in range(floor_top(x) - 18, floor_top(x)):
            if c.get(x, y) in (SHIP_HULL, SHIP_RED, SHIP_WHITE, SHIP_FUNNEL):
                c.set(x, y, RUST if (y * 7) % 3 else W_OUT)
    # rust streaks running down the hull, and a hole
    for x in (x0 + 6, x0 + 15, x0 + 27, x0 + 52, x0 + 63, x0 + 75):
        for y in range(floor_top(x) - 14, floor_top(x)):
            if c.get(x, y) == SHIP_HULL and (y + x) % 4:
                c.set(x, y, RUST)
    c.ellipse(x0 + 58, floor_top(x0 + 58) - 5, 2.5, 1.6, W_OUT)
    # the third funnel has fallen off and lies in the sand between the halves; debris
    for i in range(9):
        for j in range(4):
            c.set(x0 + 38 + i, floor_top(x0 + 40) - 1 - j + i // 5, SHIP_HULL if i < 2 else SHIP_FUNNEL)
    for dx in (41, 43, 44):
        c.set(x0 + dx, floor_top(x0 + dx) - 1, SHIP_WHITE_S)
    outline_new(c, before)


def sub_wreck(c, x0):
    """A small tourist submarine, wrecked: a white tube lying in the sand, tilted, its front dome cracked off and
    lying beside it, a thruster ring at the back (generic: no names)."""
    before = list(c.px)
    base = floor_top(x0 + 18) + 3
    for i in range(34):
        x = x0 + 6 + i
        cy = base - 6 - i // 9                   # tilted: the back end pokes up out of the sand
        half = 6 if 3 < i < 31 else 4
        for y in range(cy - half, cy + half + 1):
            if y < floor_top(x) + 1:
                c.set(x, y, SUB_S if y > cy + 2 else SUB_W)
        if i % 6 == 2:
            c.vline(x, cy - half, min(cy + half, floor_top(x)), SUB_S)    # hull rings
        if i in (14, 15, 16) or i in (24, 25):
            c.set(x, cy - 2, SUB_DOME_D)                                   # little windows
    # the open front (left), dark inside, and its dome lying broken in the sand in front
    for y in range(base - 11, base):
        if y < floor_top(x0 + 6) + 1:
            c.set(x0 + 6, y, W_OUT)
            c.set(x0 + 7, y, SUB_DOME_D)
    c.ellipse(x0 + 2, floor_top(x0 + 2) - 2, 3.5, 3.0, SUB_DOME)
    c.set(x0 + 1, floor_top(x0 + 2) - 4, SUB_W)
    c.set(x0 + 2, floor_top(x0 + 2) - 2, SUB_DOME_D)
    c.set(x0 + 3, floor_top(x0 + 2) - 1, SUB_DOME_D)
    # the thruster ring at the back (right), bent, with an orange stripe
    bx = x0 + 40
    cy = base - 6 - 34 // 9
    c.rect(bx, cy - 5, 2, 11, SUB_ORANGE)
    c.rect(bx + 2, cy - 4, 3, 9, IRON)
    c.vline(bx + 5, cy - 6, cy + 2, IRON_L)
    c.set(bx + 6, cy - 7, IRON_L)
    # a long rust stain and a crack
    line(c, x0 + 20, base - 11, x0 + 23, base - 3, W_OUT)
    for x in range(x0 + 10, x0 + 34, 5):
        c.set(x, base - 1 - (x - x0) // 9, RUST)
    outline_new(c, before)


def treasure_chest(c, x0):
    before = list(c.px)
    base = floor_top(x0 + 7) + 1
    c.rect(x0, base - 7, 14, 7, WOOD)
    c.hline(x0, x0 + 13, base - 7, WOOD_D)
    c.vline(x0 + 3, base - 7, base - 1, GOLD_D)
    c.vline(x0 + 10, base - 7, base - 1, GOLD_D)
    c.rect(x0 + 6, base - 6, 2, 2, GOLD)              # the lock
    # the lid stands open behind it, and the gold heaps up out of it
    c.rect(x0 + 1, base - 13, 12, 5, WOOD_D)
    c.hline(x0 + 1, x0 + 12, base - 13, WOOD)
    for x, h in ((1, 1), (2, 2), (3, 3), (4, 3), (5, 4), (6, 4), (7, 4), (8, 3), (9, 3), (10, 2), (11, 2), (12, 1)):
        for y in range(h):
            c.set(x0 + x, base - 8 - y, GOLD if (x + y) % 3 else GOLD_D)
    c.set(x0 + 6, base - 12, rgb("#f8f8f8"))           # a glint
    # a few coins spilled in the sand
    for dx in (16, 18, -3):
        c.set(x0 + dx, floor_top(x0 + dx), GOLD)
    outline_new(c, before)


def anchor(c, x0):
    """An old anchor standing tilted in the sand (the classic shape: a ring, a cross bar, a shank and two curved
    arms, the left one buried), with a bit of chain trailing off."""
    before = list(c.px)
    base = floor_top(x0 + 7) + 1
    top = base - 20
    for i in range(18):                                     # the shank, leaning a little to the right
        x = x0 + 6 + i // 7
        c.set(x, top + 3 + i, IRON)
        c.set(x + 1, top + 3 + i, IRON_L if i % 4 == 1 else IRON)
    c.rect(x0 + 2, top + 6, 10, 2, IRON)                    # the cross bar
    c.set(x0 + 2, top + 6, IRON_L)
    c.ellipse(x0 + 7, top + 2, 2.2, 2.2, IRON)              # the ring
    c.set(x0 + 7, top + 2, None)
    c.set(x0 + 7, top + 2, DEEP)
    for i in range(7):                                      # the arms curving up from the crown
        c.set(x0 + 8 + i, base - 3 - (i * i) // 7, IRON)
        c.set(x0 + 8 + i, base - 2 - (i * i) // 7, IRON)
        c.set(x0 + 7 - i, base - 2 - (i * i) // 7, IRON)
    c.rect(x0 + 14, base - 11, 2, 3, IRON_L)                # the fluke sticking up out of the sand
    for i in range(5):                                      # the chain from the ring
        c.set(x0 + 10 + i * 2, top + 1 + i, IRON_L)
        c.set(x0 + 11 + i * 2, top + 2 + i, IRON)
    for x in range(x0 - 2, x0 + 20):                        # the sand has drifted over its foot
        for y in range(floor_top(x) - 1, floor_top(x) + 1):
            if c.get(x, y) in (IRON, IRON_L) and (x + y) % 2 == 0:
                c.set(x, y, SAND)
    outline_new(c, before)


def old_boot(c, x0):
    before = list(c.px)
    base = floor_top(x0 + 4)
    c.rect(x0, base - 9, 4, 8, BOOT)                        # the leg
    c.rect(x0, base - 3, 9, 3, BOOT)                        # the foot
    c.hline(x0, x0 + 9, base - 1, BOOT_D)                   # the sole (the toe a bit open)
    c.set(x0 + 9, base - 2, BOOT_D)
    c.hline(x0, x0 + 3, base - 9, BOOT_D)
    for y in (base - 7, base - 5):
        c.set(x0 + 3, y, BOOT_D)                            # laces
    outline_new(c, before)


def seabed(c):
    sub_wreck(c, 22)
    old_boot(c, 76)
    anchor(c, 92)
    titanic_wreck(c, 118)
    treasure_chest(c, 214)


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
    seabed(c)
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


HOOK_GOLD, HOOK_GOLD_D = rgb("#f8e858"), rgb("#c88820")


def make_hook():
    """The hook with its bait, 8x8, 2 frames: 0 a silver hook with a pink worm, 1 the King bait (decision 0029): a
    golden hook with a golden worm, so it's plain to see that the King bait is on."""
    frames = []
    for golden in (0, 1):
        c = Canvas(8, 8)
        hook = HOOK_GOLD_D if golden else REEL
        worm = HOOK_GOLD if golden else rgb("#f088a0")
        c.set(3, 0, hook)
        c.vline(3, 1, 5, hook)
        c.ascii(0, 4, ["..wp...", ".pw.p..", "..pppp.", "...pp.."], {"w": hook, "p": worm})
        c.set(1, 2, hook)
        c.set(1, 3, hook)
        c.set(2, 6, hook)
        c.set(3, 6, hook)
        c.set(4, 6, hook)
        c.set(5, 5, hook)
        c.set(5, 4, hook)
        if golden:
            c.set(4, 6, WHITE)          # a glint
            c.set(2, 5, HOOK_GOLD_D)
        frames.append(c)
    return stack(frames)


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


# =============================================================================== the Ice Shark (round 5)
# The one bad fish (Adam, Preview 4 playtest): it never gets caught. Once in a while during a reel it shows up at
# the side of the screen level with the hook and darts straight across at that row (side to side only, round 9);
# a bite eats your newest fish. fishing.cpp's bite box (SHARK_BODY_*) is its body here: x 20-60, y 11-24. It must read as BAD at a glance and never as a catchable fish: much bigger than any of them (about
# 54x22 in a 64x32 sprite), dark slate blue with a pale belly, a tall dorsal fin, a scarred back, a red eye under
# an angry brow and a wide open mouth full of white teeth. Our own design (on the obstacles' palette).
SHARK_B, SHARK_M, SHARK_SC = rgb("#34405c"), rgb("#701830"), rgb("#8898b0")
SHARK_MOUTH = {}        # "x", "y": the middle of its open mouth, px from the sprite centre (32, 16), for fishing.cpp


def make_shark(phase):
    """64x32, facing right. phase 0: mouth open, tail up; phase 1: mouth wide open (chomping), tail down."""
    c = Canvas(64, 32)
    cy = 17
    x0, x1 = 12, 58          # the tail end and the nose of the body
    # the tail: a tall crescent, the top lobe longer (a shark's), wagging with the phase
    wag = -1 if phase == 0 else 1
    for i in range(10):
        x = x0 - i
        shift = wag if i > 4 else 0
        top = cy - 2 - (i * 12) // 9 + shift
        bot = cy + 1 + (i * 7) // 9 + shift
        for y in range(top, bot + 1):
            if i > 5 and cy - 3 + shift + (9 - i) <= y <= cy + shift + (i - 7):
                continue        # the crescent's notch
            c.set(x, y, SHARK_B if y < cy + 2 + shift else ROCK_C)
    # the body: dark back, slate side, pale belly
    fish_body(c, x0, x1, 18, SHARK_B, ROCK_C, CAN_GREY, cy=cy)
    for x in range(x0 + 6, x1 - 8):            # a white belly line (counter-shading)
        bottom = max(y for y in range(32) if c.get(x, y) is not None)
        c.set(x, bottom, WHITE)
    # the dorsal fin: a tall swept-back triangle
    for i in range(10):
        y = cy - 8 - i
        for x in range(28 + i, 40 - i // 3):
            c.set(x, y, SHARK_B)
    # the pectoral fin, swept back under the body
    for i in range(6):
        for x in range(38 - i, 43 - i // 2):
            c.set(x, cy + 8 + i // 2, SHARK_B)
    # scars across the back
    for x, y in ((22, cy - 5), (23, cy - 4), (24, cy - 3), (25, cy - 5), (26, cy - 4), (27, cy - 3)):
        c.set(x, y, SHARK_SC)
    # gill slits
    for gx in (40, 42, 44):
        c.vline(gx, cy - 2, cy + 3, SHARK_B)
    # the open mouth: a wedge cut from the nose, dark red inside, white teeth on both jaws
    open_h = 4 if phase == 0 else 6
    for x in range(46, x1 + 2):
        k = (x - 46) / (x1 + 1 - 46)
        half = 0.5 + open_h * k
        top, bot = int(round(cy + 2 - half)), int(round(cy + 2 + half))
        for y in range(top, bot + 1):
            c.set(x, y, SHARK_M)
        if x > 49 and x % 2 == 0:
            c.vline(x, top, top + 1, WHITE)         # pointed teeth on the top jaw ...
        if x > 49 and x % 2 == 1:
            c.vline(x, bot - 1, bot, WHITE)         # ... and on the bottom one, in between
    # a red eye under an angry brow (slanting down towards the nose)
    ex, ey = 50, cy - 5
    c.rect(ex, ey, 3, 2, CAN_RED)
    c.set(ex + 2, ey, WHITE)
    for i in range(5):
        c.set(ex - 2 + i, ey - 3 + i // 2, OUTLINE)
    outline_all(c)
    SHARK_MOUTH.update({"x": x1 - 32, "y": cy + 2 - 16})
    return c


def make_shark_shadow():
    """64x32, 2 frames (tail up, tail down): the Ice Shark's silhouette at 3/4 size in the darkest colour, the
    shadow that crosses the BACKGROUND (behind the fish) a few seconds before it attacks (round 6, Adam: "if you
    see it in the background go across once as like a shadow, then you know that it's about to come attack you").
    A shark's shape (tall fin, crescent tail), so it never reads as the King's round shadow."""
    frames = []
    for phase in (0, 1):
        shape = make_shark(phase)
        c = Canvas(64, 32)
        for y in range(32):
            for x in range(64):
                sx, sy = 32 + (x - 32) * 4 / 3, 16 + (y - 16) * 4 / 3
                if not (0 <= sx < 64 and 0 <= sy < 32):
                    continue
                v = shape.get(int(sx), int(sy))
                if v is not None and v != SHARK_M and sx < 59:     # (its jaws open)
                    c.set(x, y, OUTLINE)
        frames.append(c)
    return stack(frames)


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
# palette A also: the Ice Smelt (decision 0042), tiny and see-through pale ice blue
SMELT = rgb("#a8e0f0")
# palette C (decision 0042): the Candy Char and the Star Angler
CHAR_W, CHAR_R, CHAR_RD, CHAR_G = rgb("#f8e8e8"), rgb("#e03040"), rgb("#a01830"), rgb("#40a050")
ANG_N, ANG_NL = rgb("#283068"), rgb("#4858a8")
RAINBOW = [rgb("#f04848"), rgb("#f89838"), rgb("#f8e048"), rgb("#58d068"), rgb("#48a8f8"), rgb("#a868e8")]
STAR_Y = rgb("#f8d030")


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
    elif kind == "smelt":
        # The smallest: a slim, see-through sliver of ice with a silver stripe (decision 0042).
        x0, x1, h = 16, 25, 4
        tail(c, x0 + 1, 8, 4, SMELT, phase)
        fish_body(c, x0, x1, h, MIN_S, SMELT, BELLY)
        c.hline(x0 + 2, x1 - 2, 8, WHITE)
        outline_all(c)
        c.set(x1 - 2, 7, OUTLINE)
    elif kind == "char":
        # Mid-size like a trout, but candy-cane striped: white with slanting red bands and holly-green fins.
        x0, x1, h = 8, 27, 9
        tail(c, x0 + 1, 8, 6, CHAR_G, phase)
        c.hline(x0 + 8, x0 + 13, 3, CHAR_G)
        c.hline(x0 + 9, x0 + 12, 2, CHAR_G)
        fish_body(c, x0, x1, h, CHAR_W, WHITE, CHAR_W)
        for x in range(x0, x1 + 1):
            for y in range(16):
                if c.get(x, y) in (CHAR_W, WHITE) and (x + y + phase) % 5 in (0, 1):
                    c.set(x, y, CHAR_R if y < 9 else CHAR_RD)
        c.set(x0 + 12, 12, CHAR_G)
        c.set(x0 + 13, 13 - phase, CHAR_G)
        outline_all(c)
        eye(c, x1 - 3, 7)
        c.set(x1 - 1, 9, OUTLINE)
    elif kind == "angler":
        # The rare one: a deep, round dark-blue fish whose belly glows in rainbow bands that shift between the
        # frames, with rainbow fins and a lure on a stalk that ends in a shining golden star (decision 0042).
        x0, x1, h, cy = 9, 24, 12, 9
        tail(c, x0 + 1, cy, 6, RAINBOW[(4 + phase) % 6], phase)
        for i, x in enumerate(range(x0 + 4, x0 + 11)):           # rainbow dorsal fin
            c.vline(x, 2 + abs(i - 3) // 2, 4, RAINBOW[(i + phase) % 6])
        fish_body(c, x0, x1, h, ANG_N, ANG_NL, ANG_NL, cy=cy)
        for x in range(x0 + 2, x1 - 1):                           # the glow: rainbow bands on the belly
            col = RAINBOW[((x + phase * 2) // 2) % 6]
            for y in (cy + 1, cy + 2, cy + 3):
                if c.get(x, y) is not None and c.get(x, y + 1) is not None:
                    c.set(x, y, col)
        line(c, x1 - 4, cy - 6, x1 - 1, 1, ANG_NL)                # the stalk, arching forward over the head
        c.set(x1, 1, ANG_NL)
        sx, sy = x1 + 3, 2                                        # the star
        c.vline(sx, sy - 2, sy + 2, STAR_Y)
        c.hline(sx - 2, sx + 2, sy, STAR_Y)
        c.set(sx, sy, WHITE if phase == 0 else STAR_Y)
        c.set(sx - 1, sy + 1, STAR_Y)
        c.set(sx + 1, sy + 1, STAR_Y)
        c.set(x0 + 9, 15, RAINBOW[(2 + phase) % 6])              # belly fin
        outline_all(c)
        if phase == 0:                                            # the star twinkles
            c.set(sx, sy - 3, WHITE)
            c.set(sx + 3, sy, WHITE)
        eye(c, x1 - 3, cy - 2)
        c.set(x1 - 1, cy + 1, OUTLINE)
        c.set(x1 - 2, cy + 1, OUTLINE)
        for x in range(x1 - 4, x1 - 1, 2):                        # teeth
            c.set(x, cy + 2, WHITE)
    left = next(x for x in range(32) if any(c.get(x, y) is not None for y in range(16)))
    right = max(x for x in range(32) if any(c.get(x, y) is not None for y in range(16)))
    FISH_SIZE[kind] = (right + 1 - 16, 16 - left)
    return c


# =============================================================================== the catch strip's icons
# Decision 0042: every fish caught this cast shows as a small icon along the top of the screen. 16x8 each, facing
# right, the same colours as the fish (so on the same palettes), and the more a fish is worth, the bigger the icon.
# fishing_icon_a / _b / _c: one frame per fish on that palette (ICON_FRAMES), fishing_icon_lost: the same icons in
# red (the HUD's palette), one frame per fish in FISH_KINDS order, for the flash when a fish is lost.
ICON_FRAMES = {"a": ["minnow", "perch", "trout", "smelt"], "b": ["salmon", "carp", "aurora"],
               "c": ["char", "angler"]}


def make_small_icon(kind):
    """The two smallest fish are drawn by hand: shrunk, both came out as the same pale grey sliver. The minnow is
    a little fish with a dark slate back, a silver side and a pale belly (3 rows); the smelt is slimmer and shorter
    (2 rows), pale ice blue with a white stripe and a forked tail, so the two read apart at a glance."""
    c = Canvas(16, 8)
    if kind == "minnow":
        c.hline(7, 12, 2, MIN_B)
        c.hline(6, 13, 3, MIN_S)
        c.hline(7, 12, 4, BELLY)
        c.set(5, 3, MIN_B)
        c.set(4, 2, MIN_B)
        c.set(4, 4, MIN_B)
        outline_all(c)
        c.set(12, 3, OUTLINE)
    else:
        c.hline(8, 12, 3, SMELT)
        c.hline(8, 13, 4, WHITE)
        c.set(7, 3, SMELT)
        c.set(7, 4, SMELT)
        c.set(6, 2, SMELT)
        c.set(6, 5, SMELT)
        outline_all(c)
        c.set(11, 3, OUTLINE)
    return c


def make_icon(kind):
    """The fish itself at half size: each 2x2 block of its first frame (without its outline) becomes the colour most
    of the block has, then the icon gets its own outline and an eye."""
    if kind in ("minnow", "smelt"):
        return make_small_icon(kind)
    big = make_fish(kind, 0)
    c = Canvas(16, 8)
    for y in range(8):
        for x in range(16):
            cols = [big.get(2 * x + dx, 2 * y + dy) for dy in (0, 1) for dx in (0, 1)]
            cols = [v for v in cols if v is not None and v != OUTLINE]
            if len(cols) >= 2:
                # (ties go to the brighter colour, so the glow and the stripes survive)
                c.set(x, y, max(cols, key=lambda v: (cols.count(v), sum(v))))
    outline_all(c)
    right = max(x for x in range(16) if any(c.get(x, y) not in (None, OUTLINE) for y in (3, 4)))
    c.set(right - 1, 3, OUTLINE)
    return c


def make_icon_lost(kind):
    """The icon in red: what flashes when the fish is lost."""
    c = make_icon(kind)
    for y in range(c.h):
        for x in range(c.w):
            v = c.get(x, y)
            if v is not None and v != OUTLINE:
                c.set(x, y, COOL_W if v == WHITE else COOL_R)
    return c


# The King of the Pond (decisions 0019 and 0029): a HUGE old fish, 128x64 (two 64x64 sprites side by side, 4 frames
# in fishing_king: left 0, right 0, left 1, right 1). Deep teal with golden-rimmed scales, a golden crown on his
# head (three points, red and blue jewels; round 6), a red dorsal fin, a flowing red-and-gold tail, a golden pectoral fin, a long white
# beard of whiskers, and a shimmering glow around him that moves between the two frames. Faces right.
# fishing_king_shadow (64x32) is his silhouette, half size, in one dark colour, for the hints after a perfect cast.
KING_B, KING_S, KING_L = rgb("#1c5850"), rgb("#2c8070"), rgb("#d8e8c0")
KING_G, KING_GD, KING_F, KING_W = rgb("#f8d040"), rgb("#c08818"), rgb("#c84858"), rgb("#e8f0f8")
KING_SCALE, KING_SHADOW = rgb("#3c9c88"), rgb("#183058")
KING_GLOW, KING_GLOW2, KING_JEWEL = rgb("#a0f0f0"), rgb("#f8f0a0"), rgb("#4870e8")
KING_W_PX, KING_H_PX = 128, 64
KING_MOUTH = {}         # "x", "y": the mouth, px from the centre of the 128x64 picture (printed for fishing.cpp)


# The crown on his head: a flat band (x 90..104, rows 16..20) whose bottom row sits 1-4px down inside his forehead
# (its top is rows 16..19 there), so it never floats, with a dark rim under it and three points with round tips.
KING_CROWN_X0, KING_CROWN_X1, KING_CROWN_TOP, KING_CROWN_BOTTOM = 90, 104, 16, 20
KING_CROWN_POINTS = ((92, 5), (97, 7), (102, 5))        # (x, height above the band)


def king_body_top(x0, x1, h, cy, x):
    """The top row of the King's body at column x (the same profile as fish_body)."""
    t = (x - x0) / (x1 - x0)
    prof = 0.35 + 0.65 * (t / 0.65) ** 0.7 if t < 0.65 else (1 - ((t - 0.65) / 0.35) ** 2.2) ** 0.5
    return round(cy - max(1.0, h / 2 * prof))


def king_tail(c, x, cy, phase):
    """The big flowing tail: a forked fan to the left of x, red with golden rays and tips. phase 1 wags it."""
    size = 20
    for i in range(size):
        xx = x - i
        spread = 3 + (i * 19) // size
        shift = (phase * (i * 3) // size) if i > 4 else 0
        notch = i - 11
        for y in range(cy - spread, cy + spread + 1):
            d = abs(y - cy)
            if notch > 0 and d < notch * 1.3:
                continue
            col = KING_F
            if (y - cy + i) % 6 == 0 and i > 3:
                col = KING_G                       # golden rays along the fin
            if i >= size - 3 or (notch > 0 and d < notch * 1.3 + 2):
                col = KING_G                       # golden tips and fork edge
            c.set(xx, y + shift, col)


def king_picture(phase):
    c = Canvas(KING_W_PX, KING_H_PX)
    x0, x1, h, cy = 24, 118, 40, 36
    king_tail(c, x0 + 2, cy, phase)
    # a red dorsal fin with golden rays along his back (the crown sits on his head, below)
    for x in range(56, 87):
        k = x - 56
        fh = min(7, 2 + k // 3) if k < 18 else max(2, 7 - (k - 18) // 2)
        top = king_body_top(x0, x1, h, cy, x)
        for y in range(top - fh, top + 2):
            c.set(x, y, KING_G if (x % 5 == 0 or y == top - fh) else KING_F)
    fish_body(c, x0, x1, h, KING_B, KING_S, KING_L, cy=cy)
    # the golden crown, sitting on top of his head (Adam, round 6: "put it on his head")
    for x in range(KING_CROWN_X0, KING_CROWN_X1 + 1):
        for y in range(KING_CROWN_TOP, KING_CROWN_BOTTOM + 1):
            c.set(x, y, KING_GD if y == KING_CROWN_BOTTOM else KING_G)
        c.set(x, KING_CROWN_BOTTOM + 1, OUTLINE)            # the dark rim where it rests on his head
    for px, ph in KING_CROWN_POINTS:
        for k in range(1, ph + 1):
            half = 2 if k <= 2 else 1 if k < ph else 0
            c.hline(px - half, px + half, KING_CROWN_TOP - k, KING_G)
        c.hline(px - 1, px + 1, KING_CROWN_TOP - ph - 1, KING_G)    # a round ball on the tip
        c.set(px, KING_CROWN_TOP - ph - 2, KING_G)
    # golden-rimmed scales: rows of little arcs, light teal with a gold rim on the top rows
    for row, y in enumerate(range(23, 48, 4)):
        for x in range(x0 + 10 + (row % 2) * 3, x1 - 26, 6):
            if c.get(x, y) is None or c.get(x + 3, y + 2) is None:
                continue
            rim = KING_G if row < 2 else KING_SCALE
            c.set(x, y + 1, rim)
            c.set(x + 1, y, rim)
            c.set(x + 2, y, rim)
            c.set(x + 3, y + 1, rim)
            c.set(x + 1, y + 1, KING_SCALE)
            c.set(x + 2, y + 1, KING_SCALE)
    # a glowing line along his side
    for x in range(x0 + 8, x1 - 24):
        y = cy + 2 + (1 if (x + phase * 2) % 16 < 8 else 0)
        if c.get(x, y) is not None:
            c.set(x, y, KING_GLOW if (x + phase) % 3 else WHITE)
    # the gill: a dark arc behind the head
    gx = x1 - 26
    for y in range(cy - 12, cy + 12):
        xx = gx + int(round(3 * (1 - ((y - cy) / 12) ** 2)))
        if c.get(xx, y) is not None:
            c.set(xx, y, KING_B)
    # belly fins and a golden pectoral fin behind the gill
    for i in range(6):
        c.hline(x0 + 40 + i, x0 + 46, cy + 19 + i // 2 + (phase if i > 3 else 0), KING_F)
    for i in range(10):
        c.hline(gx - 6 - i, gx - 1 - i // 2, cy + 4 + i + (phase if i > 6 else 0), KING_G if i % 3 else KING_GD)
    # the long beard of whiskers from the corners of his mouth, swaying between the frames
    mouth_y = cy + 5
    for k, (length, dx) in enumerate(((21, 0), (17, -6))):
        x, y = x1 - 2 + dx, mouth_y + 1
        for i in range(length):
            sway = (phase if i > length // 2 else 0)
            curl = (i * i) // 60
            c.set(x - curl + sway, y + i, KING_W)
    outline_all(c)
    # jewels on the crown band, a shine along its top and a glint on each tip (after the outline so they stay bright)
    for x in range(KING_CROWN_X0 + 1, KING_CROWN_X1):
        c.set(x, KING_CROWN_TOP, KING_GLOW2)
    for (px, _), col in zip(KING_CROWN_POINTS, (KING_F, KING_JEWEL, KING_F)):
        c.rect(px - 1, KING_CROWN_TOP + 1, 3, 3, col)
        c.set(px - 1, KING_CROWN_TOP + 1, WHITE)
    for px, ph in KING_CROWN_POINTS:
        c.set(px, KING_CROWN_TOP - ph - 1, WHITE)
    # the eye: big and round, a golden ring, a glint, and a wise old brow
    ex, ey = x1 - 13, 29
    c.ascii(ex - 3, ey - 3, [".www.", "wwggw", "wgoow", "wgoow", ".www."],
            {"w": WHITE, "g": KING_G, "o": OUTLINE})
    c.set(ex - 1, ey - 2, WHITE)
    c.hline(ex - 4, ex + 2, ey - 5, OUTLINE)
    c.hline(ex - 3, ex + 1, ey - 6, KING_W)
    # the mouth: a wide, proud line
    c.hline(x1 - 8, x1, mouth_y, OUTLINE)
    c.set(x1 - 9, mouth_y - 1, OUTLINE)
    # the glow: a shimmering ring outside the outline (it moves between the frames)
    ring = []
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            near = any(c.get(x + dx, y + dy) == OUTLINE for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
            if near and (x + y + phase) % 2 == 0:
                ring.append((x, y, KING_GLOW if (x // 3 + phase) % 3 else KING_GLOW2))
    for x, y, col in ring:
        c.set(x, y, col)
    KING_MOUTH["x"] = x1 + 1 - KING_W_PX // 2
    KING_MOUTH["y"] = mouth_y - KING_H_PX // 2
    return c


def king_halves(phase):
    pic = king_picture(phase)
    return [frame_of_w(pic, 64, 0), frame_of_w(pic, 64, 1)]


def make_king():
    frames = []
    for phase in (0, 1):
        frames += king_halves(phase)
    return stack(frames)


def make_king_shadow():
    """His silhouette at half size (64x32), one dark colour: the shadow that flickers past in the hints."""
    shape = king_picture(0)
    c = Canvas(64, 32)
    for y in range(32):
        for x in range(64):
            if sum(shape.get(x * 2 + dx, y * 2 + dy) is not None for dx in (0, 1) for dy in (0, 1)) >= 2:
                c.set(x, y, KING_SHADOW)
    return c


def make_rays(phase):
    """Light rays for the King's reveal, 64x64: one quarter of a sunburst, the centre at the bottom-right corner.
    The game puts four of them round a point (flipped) and lets them shimmer between the two frames."""
    c = Canvas(64, 64)
    cx, cy = 63.5, 63.5
    for y in range(64):
        for x in range(64):
            dx, dy = cx - x, cy - y
            r = math.hypot(dx, dy)
            if r < 6 or r > 63:
                continue
            a = math.degrees(math.atan2(dy, dx)) + phase * 7.5     # 0..90 across the quarter
            k = a % 22.5
            if k > 9:
                continue
            fade = r / 63
            if fade > 0.55 and (x + y) % 2:
                continue
            if fade > 0.8 and (x + y) % 4:
                continue
            c.set(x, y, WHITE if r < 22 or k < 2 else KING_GLOW2)
    return c


# Our own pixel letters for the title card: 5x7, drawn bold (each pixel twice across).
TITLE_FONT = {
    "K": ["X...X", "X..X.", "X.X..", "XX...", "X.X..", "X..X.", "X...X"],
    "I": ["XXX", ".X.", ".X.", ".X.", ".X.", ".X.", "XXX"],
    "N": ["X...X", "XX..X", "X.X.X", "X..XX", "X...X", "X...X", "X...X"],
    "G": [".XXX.", "X...X", "X....", "X.XXX", "X...X", "X...X", ".XXX."],
    "O": [".XXX.", "X...X", "X...X", "X...X", "X...X", "X...X", ".XXX."],
    "F": ["XXXXX", "X....", "X....", "XXXX.", "X....", "X....", "X...."],
    "T": ["XXXXX", "..X..", "..X..", "..X..", "..X..", "..X..", "..X.."],
    "H": ["X...X", "X...X", "X...X", "XXXXX", "X...X", "X...X", "X...X"],
    "E": ["XXXXX", "X....", "X....", "XXXX.", "X....", "X....", "XXXXX"],
    "P": ["XXXX.", "X...X", "X...X", "XXXX.", "X....", "X....", "X...."],
    "D": ["XXXX.", "X...X", "X...X", "X...X", "X...X", "X...X", "XXXX."],
}


def make_title():
    """The big title card of the King's reveal, 128x32 (two 64x32 frames: left, right): a golden ribbon with
    folded ends and "KING OF THE POND" in our own bold pixel letters."""
    c = Canvas(128, 32)
    top, bottom = 7, 25
    # the folded ribbon ends, behind the band
    for i in range(10):
        for y in range(top + 4, bottom + 4):
            if i < 4 and abs(y - (top + bottom + 8) // 2) < 4 - i:
                continue                                   # the notch in each tail
            c.set(i, y, KING_GD)
            c.set(127 - i, y, KING_GD)
    for x in range(8, 120):
        for y in range(top, bottom + 1):
            col = KING_G
            if y == top + 1:
                col = KING_GLOW2
            elif y >= bottom - 1:
                col = KING_GD
            c.set(x, y, col)
    outline_all(c)
    # the letters, centred
    text = "KING OF THE POND"
    widths = [(len(TITLE_FONT[ch][0]) + 1 + 1) if ch != " " else 4 for ch in text]
    x = (128 - sum(widths) + 1) // 2
    y0 = top + 5
    letters = Canvas(128, 32)
    for ch, w in zip(text, widths):
        if ch != " ":
            for ry, row in enumerate(TITLE_FONT[ch]):
                for rx, v in enumerate(row):
                    if v == "X":
                        letters.set(x + rx, y0 + ry, WHITE)
                        letters.set(x + rx + 1, y0 + ry, WHITE)
        x += w
    for y in range(32):
        for xx in range(128):
            if letters.get(xx, y) is None:
                continue
            c.set(xx + 1, y + 1, KING_F)                    # a red drop shadow
    for y in range(32):
        for xx in range(128):
            if letters.get(xx, y) is not None:
                c.set(xx, y, WHITE)
    return stack([frame_of_w(c, 64, 0), frame_of_w(c, 64, 1)])


def make_burst():
    """A big splash for the King's leap, 32x32, 3 frames: a crown of water shooting up, then spray falling."""
    frames = []
    s, sd = WHITE, rgb("#a8d8f8")
    for f in range(3):
        c = Canvas(32, 32)
        for i in range(9):
            a = math.radians(-90 + (i - 4) * 18)
            length = (10, 15, 12)[f] + (4 if i % 2 == 0 else 0) - abs(i - 4)
            for r in range(length):
                rr = r + (6 if f == 2 else 0)
                x = int(round(16 + math.cos(a) * rr * 0.9))
                y = int(round(30 + math.sin(a) * rr * 1.4)) + (f * r // 5 if f == 2 else 0)
                if f == 2 and r % 3:
                    continue
                c.set(x, y, s if r < length - 2 else sd)
                if f < 2 and r < length - 3:
                    c.set(x + 1, y, sd)
        for x in range(4, 28):
            if f < 2:
                c.set(x, 30 + (x % 3 == 0), sd)
        frames.append(c)
    return stack(frames)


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


FISH_KINDS = ["minnow", "perch", "trout", "salmon", "carp", "aurora", "smelt", "char", "angler"]

# ---- shared sprite palettes (15 colours max each)
PAL_TACKLE = [OUTLINE, WHITE, ROD, ROD_L, CORK, CORK_D, REEL, LINE, BOB_R, rgb("#f8d0d0"), rgb("#f088a0"),
              rgb("#a8d8f8"), rgb("#68b0e8"), HOOK_GOLD, HOOK_GOLD_D]
PAL_FISH_A = [OUTLINE, WHITE, MIN_B, MIN_S, BELLY, PER_B, PER_S, PER_L, PER_F, PER_D, TRO_B, TRO_S, TRO_D, TRO_F,
              SMELT]
PAL_FISH_B = [OUTLINE, WHITE, SAL_B, SAL_S, SAL_L, SAL_F, CARP_B, CARP_S, CARP_L, CARP_F, CARP_D, AUR_C, AUR_V,
              AUR_M, AUR_W]
PAL_FISH_C = [OUTLINE, WHITE, CHAR_W, CHAR_R, CHAR_RD, CHAR_G, ANG_N, ANG_NL] + RAINBOW + [STAR_Y]
FISH_PALETTE = {"minnow": PAL_FISH_A, "perch": PAL_FISH_A, "trout": PAL_FISH_A, "smelt": PAL_FISH_A,
                "salmon": PAL_FISH_B, "carp": PAL_FISH_B, "aurora": PAL_FISH_B,
                "char": PAL_FISH_C, "angler": PAL_FISH_C}
ICON_PALETTE = {"a": PAL_FISH_A, "b": PAL_FISH_B, "c": PAL_FISH_C}
PAL_KING = [OUTLINE, WHITE, KING_B, KING_S, KING_L, KING_G, KING_GD, KING_F, KING_W, KING_SCALE, KING_SHADOW,
            KING_GLOW, KING_GLOW2, KING_JEWEL]
PAL_NATURE = [OUTLINE, WHITE, ROCK_C, ROCK_LT, ROCK_DK, MOSS, LOG_C, LOG_DK, LOG_LT, CAN_RED, CAN_GREY, LURE_C,
              SHARK_B, SHARK_M, SHARK_SC]     # (the Ice Shark, round 5)
PAL_HUD = [OUTLINE, WHITE, COOL_R, COOL_RD, COOL_G, MET_B, MET_G, MET_Y, MET_O, GOLD, GOLD_D, WORM, WORM_D,
           HUD_GREY, TAIL_C]


def make_bait():
    """Casts left, 8x8: frame 0 a wriggly worm, frame 1 an empty hook (that cast is used), frame 2 a golden worm
    (the King bait is on, decision 0029)."""
    worm, worm_d = rgb("#f088a0"), rgb("#c05070")
    rows = ["..pp....", ".p..p.pp", "p....pdp", "p.....d.", ".p...p..", "..ppp..."]
    a = Canvas(8, 8)
    a.ascii(0, 1, rows, {"p": worm, "d": worm_d})
    outline_all(a)
    b = Canvas(8, 8)
    b.ascii(0, 0, ["...g....", "...g....", "...g....", "...g....", "g..g....", "g..g....", ".gg....."], {"g": HUD_GREY})
    g = Canvas(8, 8)
    g.ascii(0, 1, rows, {"p": GOLD, "d": GOLD_D})
    outline_all(g)
    g.set(2, 1, WHITE)
    g.set(6, 2, WHITE)
    return stack([a, b, g])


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


# =============================================================================== the scuba divers (v0.6.1)
# Family members scuba diving in the background near the bottom (fishing.cpp picks two at random, never the
# player). Every character has one: fishing_diver_<name>, 32x16, facing RIGHT, 2 frames (the legs kick). The head is
# that person's own 16x16 "mini" side frame (graphics/characters/chr_<name>_mini.bmp, so it is them: their hair,
# skin, hats), with a dive mask over the eyes and a regulator in the mouth, on a black wetsuit with stripes and fins
# in their own colour (their coat, or their scarf/accent when the coat is too dark) and a grey air tank.
# Long hair streams out behind them. Re-run this script after a character's look changes.
from make_characters import CHARACTERS, HAIR, SKIN      # (read only: the hat team owns make_characters.py)

DIVER_SUIT, DIVER_SUIT_L = rgb("#282830"), rgb("#686878")
DIVER_GLASS = rgb("#a8e8f8")
DIVER_TANK, DIVER_TANK_L, DIVER_TANK_D = rgb("#f0c838"), rgb("#f8f0a0"), rgb("#b88820")
LONG_HAIR = ("longpart", "long", "straight", "curtain")


def _lum(hexcol):
    r, g, b = rgb(hexcol)
    return (0.3 * r + 0.59 * g + 0.11 * b) / 255


def diver_colours(entry):
    name, skin, hair, style, coat, pants, accent, extras = entry
    suit = coat if _lum(coat) > 0.3 else accent
    r, g, b = rgb(suit)
    return rgb(suit), (int(r * 0.7) & 0xF8, int(g * 0.7) & 0xF8, int(b * 0.7) & 0xF8)


def make_diver(entry, phase):
    name, skin, hair, style, coat, pants, accent, extras = entry
    suit, suit_d = diver_colours(entry)
    hair_c, hair_d, _ = (rgb(h) for h in HAIR[hair])
    mini = frame_of(load_bmp(os.path.join(ROOT, "graphics", "characters", "chr_%s_mini.bmp" % name.lower())), 16, 6)
    c = Canvas(32, 16)
    # the air tank on the back (yellow, a highlight along the top, the valve at the neck end)
    c.rect(8, 6, 10, 3, DIVER_TANK)
    c.hline(9, 16, 6, DIVER_TANK_L)
    c.hline(8, 17, 8, DIVER_TANK_D)
    c.rect(18, 6, 1, 2, DIVER_SUIT_L)
    # long hair streams out behind, over the tank
    if style in LONG_HAIR:
        for x in range(9, 20):
            y = 3 + (1 if (x + phase * 2) % 6 < 3 else 0)
            c.vline(x, y, y + (2 if x > 13 else 1), hair_c)
            if (x + phase) % 4 == 0:
                c.set(x, y + 1, hair_d)
    # the legs: a scissor kick (frame 0 wide open, frame 1 crossing), and big fins in their colour
    legs = ((9, 6), (12, 14)) if phase == 0 else ((10, 12), (11, 9))
    for hip_y, foot_y in legs:
        for x in range(5, 11):
            y = int(round(foot_y + (hip_y - foot_y) * (x - 5) / 5))
            c.set(x, y, suit_d)
            c.set(x, y + 1, suit_d)
        c.rect(1, foot_y, 4, 2, suit)
        c.set(0, foot_y + (0 if foot_y < 10 else 1), suit)
        c.hline(1, 4, foot_y + 1, suit_d)
    # the body: a wetsuit in their colour, black down the side, an arm along it
    c.rect(10, 9, 10, 5, suit)
    c.hline(10, 19, 12, DIVER_SUIT)
    c.hline(10, 19, 13, suit_d)
    c.hline(12, 18, 11, suit_d)
    c.set(19, 11, rgb(SKIN[skin][0]))                      # the hand
    # the head: rows 0..9 of their mini side frame (top of the head to the chin)
    for y in range(10):
        for x in range(16):
            col = mini.get(x, y)
            if col is not None:
                c.set(16 + x, 3 + y, col)
    # the mask over the eyes (the frame and strap in their colour) and the regulator in the mouth
    hx, hy = 16, 3
    for x in range(hx + 2, hx + 10):
        if c.get(x, hy + 6) is not None:
            c.set(x, hy + 6, suit_d)
    c.rect(hx + 10, hy + 5, 5, 4, suit_d)
    c.rect(hx + 11, hy + 6, 3, 2, DIVER_GLASS)
    c.set(hx + 13, hy + 6, WHITE)
    c.rect(hx + 13, hy + 9, 2, 2, DIVER_SUIT)
    outline_all(c, OUTLINE)
    return c


def reduce_colours(c, limit=15):
    """Folds the least-used colours into their nearest neighbours until the image fits one sprite palette."""
    while True:
        counts = {}
        for p in c.px:
            if p is not None:
                counts[p] = counts.get(p, 0) + 1
        if len(counts) <= limit:
            return
        rare = min(counts, key=counts.get)
        near = min((k for k in counts if k != rare), key=lambda k: sum((a - b) ** 2 for a, b in zip(k, rare)))
        c.px = [near if p == rare else p for p in c.px]


def make_divers():
    """{name: 32x32 sheet (2 frames of 32x16)} for every character."""
    sheets = {}
    for entry in CHARACTERS:
        sheet = stack([make_diver(entry, 0), make_diver(entry, 1)])
        reduce_colours(sheet)
        sheets[entry[0].lower()] = sheet
    return sheets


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
    for group, kinds in ICON_FRAMES.items():
        sprites["fishing_icon_" + group] = (stack([make_icon(k) for k in kinds]), 8, ICON_PALETTE[group])
    sprites["fishing_icon_lost"] = (stack([make_icon_lost(k) for k in FISH_KINDS]), 8, PAL_HUD)
    sprites["fishing_king"] = (make_king(), 64, PAL_KING)
    sprites["fishing_king_shadow"] = (make_king_shadow(), 32, PAL_KING)
    sprites["fishing_rays"] = (stack([make_rays(0), make_rays(1)]), 64, PAL_KING)
    sprites["fishing_title"] = (make_title(), 32, PAL_KING)
    sprites["fishing_burst"] = (make_burst(), 32, PAL_TACKLE)
    sprites["fishing_rock"] = (stack([make_rock(0), make_rock(1)]), 32, PAL_NATURE)
    sprites["fishing_log"] = (make_log(), 16, PAL_NATURE)
    sprites["fishing_net"] = (stack([make_net(0), make_net(1)]), 16, PAL_NATURE)
    sprites["fishing_tangle"] = (stack([make_tangle(0), make_tangle(1)]), 16, PAL_NATURE)
    sprites["fishing_shark"] = (stack([make_shark(0), make_shark(1)]), 32, PAL_NATURE)
    sprites["fishing_shark_shadow"] = (make_shark_shadow(), 32, PAL_NATURE)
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
    divers = make_divers()
    for name, sheet in divers.items():
        save_sprite("fishing_diver_" + name, sheet, 16, None)     # (each diver has its own palette)
    sprites = {k: (v[0], v[1]) for k, v in sprites.items()}
    print("fish size (mouth x, tail x from the centre):", FISH_SIZE)
    print("King of the Pond mouth (from the centre of his 128x64 picture):", KING_MOUTH)
    print("Ice Shark mouth (from the centre of its 64x32 picture):", SHARK_MOUTH)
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
        pond.blit(king_picture(0), 100, 600)
        pond.blit(frame_of(sprites["fishing_king_shadow"][0], 32, 0), 30, 560)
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
        icons = Canvas(18 * len(FISH_KINDS), 20)
        for i, kind in enumerate(FISH_KINDS):
            icons.blit(make_icon(kind), i * 18, 0)
            icons.blit(make_icon_lost(kind), i * 18, 10)
        save_png(os.path.join(preview_dir, "fishing_icons.png"), icons, scale=6, background=DEPTH_STOPS[1][1])
        shark = Canvas(64 * 2 + 4, 64)
        for p in (0, 1):
            shark.blit(frame_of(sprites["fishing_shark"][0], 32, p), p * 68, 0)
            shark.blit(frame_of(sprites["fishing_shark_shadow"][0], 32, p), p * 68, 32)
        save_png(os.path.join(preview_dir, "fishing_shark.png"), shark, scale=6, background=DEPTH_STOPS[4][1])
        king = Canvas(128 * 2 + 8, 64 + 4 + 32 + 4 + 64)
        for p in range(2):
            king.blit(king_picture(p), p * 132, 0)
        king.blit(frame_of(sprites["fishing_king_shadow"][0], 32, 0), 0, 68)
        title = frame_of(sprites["fishing_title"][0], 32, 0)
        king.blit(title, 70, 68)
        king.blit(frame_of(sprites["fishing_title"][0], 32, 1), 134, 68)
        rays = frame_of(sprites["fishing_rays"][0], 64, 0)
        king.blit(rays, 0, 104)
        king.blit(rays, 64, 104, flip_x=True)
        for i in range(3):
            king.blit(frame_of(sprites["fishing_burst"][0], 32, i), 140 + i * 36, 110)
        for i in range(2):
            king.blit(frame_of(sprites["fishing_hook"][0], 8, i), 140 + i * 12, 150)
        for i in range(3):
            king.blit(frame_of(sprites["fishing_bait"][0], 8, i), 170 + i * 12, 150)
        save_png(os.path.join(preview_dir, "fishing_king.png"), king, scale=4, background=DEPTH_STOPS[5][1])
        hud = Canvas(32 * 4 + 12, 50)
        for p in range(4):
            hud.blit(frame_of(sprites["fishing_cooler"][0], 32, p), p * 34, 0)
        for i in range(3):
            hud.blit(frame_of(sprites["fishing_meter"][0], 16, i), i * 32, 34)
        save_png(os.path.join(preview_dir, "fishing_hud.png"), hud, scale=5, background=rgb("#c8e8f8"))
        sheet = Canvas(40 * 5, 44 * 2)
        for i, (name, d) in enumerate(divers.items()):
            for p in (0, 1):
                sheet.blit(frame_of(d, 16, p), (i % 5) * 40 + 4, (i // 5) * 44 + 2 + p * 20)
        save_png(os.path.join(preview_dir, "fishing_divers.png"), sheet, scale=6, background=DEPTH_STOPS[-2][1])
        deep = Canvas(240, 160)
        for yy in range(160):
            for x in range(240):
                deep.set(x, yy, bg.get(x, POND_FLOOR - 116 + yy))
        deep.blit(frame_of(divers["cherry"], 16, 0), 40, 50)
        deep.blit(frame_of(divers["cheng"], 16, 1), 150, 80, flip_x=True)
        save_png(os.path.join(preview_dir, "fishing_seabed.png"), deep, scale=3)


if __name__ == "__main__":
    main()
