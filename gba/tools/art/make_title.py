"""Generates the art for the opening scene (the family group photo by the big tree):

  graphics/ui/title_scene.bmp   the picture behind the family: dusk sky, snowy hills, the big Christmas tree with
                                a pile of presents under it (256x256, the screen shows the 240x160 part at x=8,
                                y=48). The tree is always the same, fully decorated: it does NOT show progress
                                (decision 0036). Palette colours 1-3 are its three groups of lights (TREE_LIGHTS):
                                src/scenes.cpp twinkles them (TITLE_LIGHT_COLORS there). Keep them first and
                                unique. TITLE_SHINY are the star and baubles the sprite sparkle visits
                                (TITLE_SHINY_SPOTS in scenes.cpp).
  graphics/ui/title_frame.bmp   a white photo border that appears when the picture is taken
  graphics/ui/title_camera.bmp  the camera on its tripod (16x32, 2 frames: waiting / flash)

The GAME'S NAME is not drawn here: see tools/art/game_title.txt and make_ui.py.

Run:  python3 tools/art/make_title.py
"""
import os
import sys
from canvas import Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "ui")
W, H = 240, 160          # what the screen shows
OX, OY = 8, 48           # where that sits inside the 256x256 background image

OUTL = rgb("#282048")
SKY = [rgb(h) for h in ("#141a48", "#1c2460", "#283074", "#3c3c88", "#584c96", "#8a5c9c", "#c87a9a", "#f0a090")]
STAR = rgb("#f8f0d0")
MOUNT, MOUNT_L = rgb("#3a4488"), rgb("#5460a0")
HILL, HILL_L, HILL_D = rgb("#c8d4f0"), rgb("#e4ecfc"), rgb("#a8b8e0")
SNOW, SNOW_S, SNOW_D, SNOW_DD = rgb("#f0f4fc"), rgb("#dce4f8"), rgb("#c0d0ee"), rgb("#a4b8e0")
PINE, PINE_L = rgb("#1c4a48"), rgb("#2c6860")
TREE_D, TREE_M, TREE_L = rgb("#185838"), rgb("#28784a"), rgb("#48a060")
TRUNK = rgb("#704028")
# The title tree's three groups of lights (palette entries 1-3, drawn lit): scenes.cpp dims one group at a time.
# Must stay unique in the picture and match TITLE_LIGHT_COLORS in scenes.cpp (5-bit: these are 8x those).
TREE_LIGHTS = [rgb("#f8d058"), rgb("#f85048"), rgb("#58c8f8")]
# Where the sprite sparkle twinkles (screen pixels): the star's top, then some baubles. Match TITLE_SHINY_SPOTS.
TITLE_SHINY = [(120, 42), (107, 64), (131, 72), (101, 80), (140, 84)]
GOLD, RED, BLUE, PINK, PURPLE, WIN = (rgb("#f8d040"), rgb("#e84040"), rgb("#4890f0"), rgb("#f080b8"),
                                      rgb("#a070e0"), rgb("#f8e078"))
HOUSE, HOUSE_D, ROOF = rgb("#605078"), rgb("#483c64"), rgb("#8a90b8")
WOOD, WOOD_D, BLACK, GREY, GREY_D, GREY_L = (rgb("#a06838"), rgb("#6a4020"), rgb("#303038"), rgb("#8890a0"),
                                              rgb("#585c70"), rgb("#c0c8d8"))


def dither_band(c, y0, y1, col_a, col_b):
    """Fills rows y0..y1 with col_a and dithers the last rows towards col_b."""
    for y in range(y0, y1 + 1):
        for x in range(W):
            c.set(x, y, col_a)
    for k, y in enumerate(range(y1 - 2, y1 + 1)):
        for x in range(W):
            if (x + y) % 2 == 0 and k >= 1 or (x % 4 == 0 and (y % 2 == 0) and k == 0):
                c.set(x, y, col_b)


def scene(bare=False):
    """The dusk town with the big tree. bare=True (the title screen): the old simple tree and its presents are
    left out and title_tree() paints the big decorated tree and its pile of presents instead. The default (the
    ending's background, make_ending.py, which paints its own big tree over this one) is unchanged."""
    c = Canvas(W, H)
    # sky: bands with dithered edges
    bands = [0, 12, 24, 36, 48, 58, 68, 78]
    for i, y0 in enumerate(bands):
        y1 = bands[i + 1] - 1 if i + 1 < len(bands) else 84
        dither_band(c, y0, y1, SKY[i], SKY[min(i + 1, len(SKY) - 1)])
    # stars (a tiny pseudo-random scatter)
    seed = 12345
    for i in range(48):
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        x = (seed >> 8) % W
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        y = (seed >> 8) % 50
        c.set(x, y, STAR)
        if i % 8 == 0:
            c.set(x + 1, y, STAR); c.set(x - 1, y, STAR); c.set(x, y - 1, STAR); c.set(x, y + 1, STAR)
    # far mountains (smooth rolling silhouette)
    import math
    for x in range(W):
        h = int(20 + 8 * math.sin(x / 19.0 + 0.5) + 5 * math.sin(x / 7.0 + 2.0) + 3 * math.sin(x / 3.1))
        for y in range(84 - h, 90):
            c.set(x, y, MOUNT if (x + y) % 9 else MOUNT_L)
    # rolling snowy hills
    for x in range(W):
        y_top = 82 + int(5 * (1 + math.sin(x / 21.0)) + 3 * (1 + math.sin(x / 9.0 + 1)))
        for y in range(y_top, 100):
            c.set(x, y, HILL_L if y < y_top + 2 else HILL if (x + y) % 11 else HILL_D)
    # distant cottages with warm windows
    for hx, hy in ((18, 86), (176, 84), (206, 89)):
        c.rect(hx, hy, 18, 12, HOUSE)
        c.rect(hx, hy + 9, 18, 3, HOUSE_D)
        for i in range(8):
            c.hline(hx - 2 + i // 2, hx + 19 - i // 2, hy - 1 - i, ROOF if i % 3 else rgb("#a8aed0"))
        c.rect(hx + 3, hy + 3, 4, 4, WIN)
        c.rect(hx + 11, hy + 3, 4, 4, WIN)
        c.rect(hx + 13, hy - 8, 3, 5, HOUSE_D)
    # pine tree line
    for tx in range(4, W, 11):
        ty = 92 + ((tx * 5) % 7)
        for i in range(9):
            half = 1 + i // 2
            c.hline(tx - half, tx + half, ty - 9 + i, PINE if i % 3 else PINE_L)
    # snowy ground
    for y in range(96, H):
        t = (y - 96) / (H - 96)
        for x in range(W):
            if t < 0.35:
                col = SNOW
            elif t < 0.65:
                col = SNOW if (x + y) % 3 else SNOW_S
            else:
                col = SNOW_S if (x + y) % 4 else SNOW_D
            c.set(x, y, col)
    for i in range(40):                       # little drifts
        x, y = (i * 47 + 9) % W, 100 + (i * 23) % 56
        c.hline(x, x + 3 + i % 4, y, SNOW_D)
    # the big Christmas tree behind the family (the title's is title_tree(), painted last)
    cx, base = 120, 104
    top_y = 50
    height = base - top_y
    spread = 27
    for i in range(height if not bare else 0):
        half = 2 + i * spread // height
        if i % 17 > 14:
            half -= 3
        col = TREE_M if (i // 3) % 3 else TREE_D
        c.hline(cx - half, cx + half, top_y + i, col)
        c.set(cx - half - 1, top_y + i, OUTL)
        c.set(cx + half + 1, top_y + i, OUTL)
        if i % 17 == 16:
            c.hline(cx - half, cx + half, top_y + i, TREE_D)
    if not bare:
        c.rect(cx - 4, base, 8, 6, TRUNK)
    # garland, ornaments and lights
    colors = [RED, GOLD, BLUE, PINK, SNOW, PURPLE]
    k = 0
    for i in range(10, height - 4, 7):
        if bare:
            break
        half = 2 + i * spread // height
        for x in range(cx - half + 3, cx + half - 2, 6):
            c.set(x + (i // 7) % 3, top_y + i, colors[k % 6])
            c.set(x + (i // 7) % 3 + 1, top_y + i, colors[k % 6])
            k += 1
    for i in range(14, height if not bare else 0, 9):
        half = 2 + i * spread // height
        for x in range(cx - half + 1, cx + half, 3):
            c.set(x, top_y + i + (x % 3), WIN)
    # big star on top
    c.ascii(cx - 6, top_y - 11, [] if bare else [
        ".....o.....", "....oGo....", "...oGGGo...", "ooooGGGoooo", ".oGGGwGGGo.", "..oGGGGGo..", "...oGGGo...",
        "..oGGoGGo..", "..ooo.ooo..",
    ], {"o": OUTL, "G": GOLD, "w": rgb("#ffffff")})
    # presents under the tree
    for bx, by, w, h, col, rib in () if bare else ((cx - 42, 98, 10, 8, RED, GOLD), (cx - 30, 100, 8, 6, BLUE, SNOW),
                                                   (cx + 30, 99, 11, 8, GOLD, RED), (cx + 43, 101, 8, 6, PINK, BLUE)):
        c.rect(bx, by, w, h, OUTL)
        c.rect(bx + 1, by + 1, w - 2, h - 2, col)
        c.vline(bx + w // 2, by + 1, by + h - 2, rib)
        c.hline(bx + 1, bx + w - 2, by + h // 2, rib)
    # lamp posts at both sides with a string of lights between them and the tree
    for lx in (14, 226):
        c.rect(lx - 1, 52, 3, 54, BLACK)
        c.rect(lx - 4, 46, 9, 7, WIN)
        c.hline(lx - 5, lx + 5, 45, OUTL)
        c.rect(lx - 4, 106, 9, 2, GREY_D)
    for i in range(W - 28):
        x = 14 + i
        sag = int(8 * (1 - ((x - 120) / 106.0) ** 2))
        y = 50 + sag
        if i % 7 == 0:
            c.set(x, y + 1, colors[(i // 7) % 6])
            c.set(x, y + 2, colors[(i // 7) % 6])
        c.set(x, y, OUTL)
    # footprints leading to the photo spot
    for i in range(8):
        c.set(60 + i * 7, 148 - (i % 2) * 2, SNOW_DD)
        c.set(61 + i * 7, 148 - (i % 2) * 2, SNOW_DD)
    if bare:
        title_tree(c)
    return c

# The title tree's own colours.
TT_OUT = rgb("#0c2028")
TT_D, TT_M, TT_L, TT_H = rgb("#10402c"), rgb("#1c6038"), rgb("#2e8044"), rgb("#58a850")
TT_SNOW, TT_SNOW_S = rgb("#f8fcff"), rgb("#c8d8f0")
TT_GOLD, TT_GOLD_D = rgb("#f8d838"), rgb("#c08820")
TT_TRUNK, TT_TRUNK_D = rgb("#784828"), rgb("#4c2c18")
TT_STAR, TT_STAR_L, TT_STAR_D, TT_GLOW = rgb("#f8d030"), rgb("#fff8c0"), rgb("#d89010"), rgb("#ffe890")
# Bauble colours: (colour, its dark side)
TT_BAUBLES = [(rgb("#e83848"), rgb("#981830")), (rgb("#4878f0"), rgb("#2840a0")), (rgb("#f8c840"), rgb("#b88018")),
              (rgb("#f070b0"), rgb("#a83878")), (rgb("#d8e0f0"), rgb("#8890b0")), (rgb("#a060e0"), rgb("#603098"))]
# Present colours: (front, top/light, side/dark)
PR_RED = (rgb("#d83040"), rgb("#f86068"), rgb("#902030"))
PR_BLUE = (rgb("#3c68d8"), rgb("#6898f8"), rgb("#203c90"))
PR_GOLD = (rgb("#f0b830"), rgb("#f8e070"), rgb("#a87018"))
PR_PINK = (rgb("#e868a8"), rgb("#f8a0d0"), rgb("#a03870"))
PR_TEAL = (rgb("#30a8a0"), rgb("#68d8c8"), rgb("#186860"))
PR_PURPLE = (rgb("#8850d0"), rgb("#b088f0"), rgb("#503090"))
PR_WHITE = (rgb("#e8ecf8"), rgb("#ffffff"), rgb("#a8b0c8"))
RIB_GOLD, RIB_RED, RIB_WHITE, RIB_GREEN = (TT_GOLD, TT_GOLD_D), (rgb("#e83040"), rgb("#a01828")), \
    (rgb("#ffffff"), rgb("#b8c0d8")), (rgb("#48b048"), rgb("#286828"))

# Tiers of branches, top to bottom: (top row, bottom row, half width at the bottom). Screen pixels.
TT_CX = 120
TT_STAR_TOP = 36        # just under the game's name (which covers anything higher), above the subtitle
TT_TIERS = [(47, 59, 11), (54, 68, 20), (62, 78, 29), (71, 87, 37)]


def _half(k, t):
    """Half width of tier k at fraction t (0 top .. 1 bottom) of its height. Each tier starts narrow and flares
    out, so it sticks out well past the top of the tier below."""
    start = 1.5 if k == 0 else 3
    return int(round(start + (TT_TIERS[k][2] - start) * t))


def _scallop(x, cx):
    """How far (0-2 px) the bottom edge of a tier lifts at column x: little drooping branch tips every 7 px."""
    k = (x - cx + 3) % 7
    return (0, 0, 0, 1, 2, 2, 1)[k]


def title_tree(c):
    """The title screen's big Christmas tree, fully decorated, with a pile of wrapped presents under it. Always
    the same picture (it does not show progress). The family stands in front of its lower part (their heads start
    at about y=100), so the presents sit between the bottom branches and the back row's heads."""
    import math
    cx = TT_CX
    # a soft dithered glow in the sky around the tree: one sky band lighter, thinning out towards the edge
    for y in range(24, 92):
        for x in range(cx - 46, cx + 47):
            d = math.hypot((x - cx) / 1.15, y - 62)
            here = c.get(x, y)
            if here not in SKY or SKY.index(here) + 1 >= len(SKY):
                continue
            if d < 30 and (x + y) % 2 == 0 or 30 <= d < 40 and x % 2 == 0 and y % 2 == 0:
                c.set(x, y, SKY[SKY.index(here) + 1])
    # trunk
    c.rect(cx - 4, 85, 9, 8, TT_TRUNK)
    c.rect(cx + 2, 85, 3, 8, TT_TRUNK_D)
    c.rect(cx - 4, 85, 9, 2, TT_TRUNK_D)
    # the tiers, bottom one first so each upper tier's skirt covers the top of the one below
    mask = {}
    for k in range(len(TT_TIERS) - 1, -1, -1):
        top, bottom, hb = TT_TIERS[k]
        rows = bottom - top
        for y in range(top, bottom + 1):
            t = (y - top) / rows
            half = _half(k, t)
            for x in range(cx - half, cx + half + 1):
                if y > bottom - _scallop(x, cx) and t > 0.5:
                    continue
                u = (x - cx) / max(half, 1)            # -1 left edge .. 1 right edge
                # light comes from the upper left: lit left side, darker right side, a band of needles
                if u < -0.45:
                    col = TT_L
                elif u < 0.35:
                    col = TT_M
                else:
                    col = TT_D if (x + y) % 3 == 0 or u > 0.75 else TT_M
                # needle texture: short diagonal strokes
                if (x * 2 + y * 3) % 13 == 0 and (x + y) % 2 == 0:
                    col = TT_H if u < -0.2 else TT_L if u < 0.4 else TT_M
                # shade under the skirt of the tier above
                if k > 0:
                    pb = TT_TIERS[k - 1][1]
                    if pb < y <= pb + 3 and abs(x - cx) <= TT_TIERS[k - 1][2] + 1:
                        col = TT_D
                # lit drooping tips along the bottom edge, over the dark shade of the tier below
                if y >= bottom - _scallop(x, cx) - 1 and t > 0.5:
                    col = TT_H if u < -0.3 else TT_L if u < 0.5 else TT_M
                c.set(x, y, col)
                mask[(x, y)] = k
    # outline around the whole tree (and its trunk), not over it
    tree = set(mask)
    marks = set()
    for (x, y) in tree:
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if (x + dx, y + dy) not in tree:
                marks.add((x + dx, y + dy))
    for (x, y) in marks:
        if not (cx - 4 <= x <= cx + 4 and 85 <= y <= 93):
            c.set(x, y, TT_OUT)
    # a dark line where each tier's drooping skirt hangs over the tier below, so the tiers read clearly
    for (x, y), k in list(mask.items()):
        below = mask.get((x, y + 1))
        if below is not None and below > k:
            c.set(x, y + 1, TT_OUT)
    for k, (top, bottom, hb) in enumerate(TT_TIERS):
        # snow on the tier's two outer tips (more on the lit left one)
        for sx, big in ((cx - hb, True), (cx + hb, False)):
            y = max(yy for yy in range(top, bottom + 2) if (sx, yy) in tree) if any((sx, yy) in tree for yy in range(top, bottom + 2)) else bottom
            c.set(sx, y - 1, TT_SNOW)
            c.set(sx + (1 if big else -1), y - 1, TT_SNOW if big else TT_SNOW_S)
            if big:
                c.set(sx + 2, y - 1, TT_SNOW_S)
                c.set(sx + 1, y - 2, TT_SNOW_S)
        # snow along the left slope
        for y in range(top + 2, bottom - 1, 3):
            t = (y - top) / (bottom - top)
            half = _half(k, t)
            c.set(cx - half, y, TT_SNOW)
            c.set(cx - half + 1, y, TT_SNOW_S)

    def on_tree(x, y):
        return (x, y) in tree and (x, y - 1) in tree and (x, y + 1) in tree

    # gold garland: a sagging swag across each of the lower three tiers
    for k in (1, 2, 3):
        top, bottom, hb = TT_TIERS[k]
        y0 = top + (bottom - top) * 45 // 100
        half = _half(k, 0.45) + 2
        for x in range(cx - half, cx + half + 1):
            u = (x - cx) / half
            y = int(round(y0 + 4 * (1 - u * u) + 3 * u))
            if on_tree(x, y):
                c.set(x, y, TT_GOLD if x % 2 else TT_GOLD_D)
                if on_tree(x, y + 1) and x % 3 == 0:
                    c.set(x, y + 1, TT_GOLD_D)
    # strings of lights: three groups (palette 1-3) taking turns along a gentle zigzag on every tier
    n = 0
    for k, (top, bottom, hb) in enumerate(TT_TIERS):
        for frac in ((0.35, 0.8) if k else (0.6,)):
            y0 = top + int((bottom - top) * frac)
            half = _half(k, frac)
            for x in range(cx - half + 2, cx + half - 1, 4):
                y = y0 + (1 if (x // 4) % 2 else -1) + (x - cx) // 12
                if on_tree(x, y) and c.get(x, y) not in (TT_GOLD, TT_GOLD_D):
                    c.set(x, y, TREE_LIGHTS[n % 3])
                    n += 1
    # baubles: little round ornaments with a shine, the same spots every time
    for i, (bx, by) in enumerate([(107, 64), (124, 58), (116, 53), (131, 72), (113, 73), (101, 80), (140, 84),
                                  (121, 83), (97, 72), (146, 76), (110, 84), (132, 64), (88, 84), (152, 85)]):
        col, dark = TT_BAUBLES[i % len(TT_BAUBLES)]
        pts = [(0, -1), (-1, 0), (0, 0), (1, 0), (-1, 1), (0, 1), (1, 1), (0, 2), (1, -1), (-1, -1)]
        for dx, dy in pts:
            if (bx + dx, by + dy) in tree:
                c.set(bx + dx, by + dy, dark if dx == 1 or dy == 2 else col)
        if (bx, by - 2) in tree:
            c.set(bx - 1, by - 1, TT_SNOW)
            c.set(bx, by - 2, TT_GOLD_D)
    # the star on top, with a few rays of glow
    c.ascii(cx - 6, TT_STAR_TOP, [
        "......o......",
        ".....oYo.....",
        ".....oYo.....",
        "....oYWYo....",
        "ooooYYWYYoooo",
        "oYYYYWWWYYYDo",
        ".oYYYWWWYYDo.",
        "..oYYYYYYDo..",
        "...oYYYYYo...",
        "..oYYDoDYYo..",
        "..oYDo.oDYo..",
        ".ooo.....ooo.",
    ], {"o": TT_OUT, "Y": TT_STAR, "W": TT_STAR_L, "D": TT_STAR_D})
    for dx, dy in ((-9, 0), (-10, 0), (9, 0), (10, 0), (0, -3), (-8, -5), (8, -5), (-7, 7), (7, 7)):
        c.set(cx + dx, TT_STAR_TOP + 5 + dy, TT_GLOW)
    # presents under the tree: a back row tucked under the bottom branches, a front row in front of it, and a few
    # small ones on top. (x, top y, width, height, colours, ribbon, bow)
    def present(x, y, w, h, cols, rib, bow=True, stripes=False):
        front, light, side = cols
        rc, rd = rib
        c.rect(x, y, w, h, TT_OUT)
        c.rect(x + 1, y + 1, w - 2, h - 2, front)
        c.hline(x + 1, x + w - 2, y + 1, light)                 # lit top
        c.vline(x + w - 2, y + 2, y + h - 2, side)              # shaded side
        if stripes:
            for xx in range(x + 1, x + w - 1):
                for yy in range(y + 2, y + h - 1):
                    if (xx + yy) % 4 == 0:
                        c.set(xx, yy, rc)
        mx = x + w // 2
        c.vline(mx, y + 1, y + h - 2, rc)
        c.vline(mx + 1, y + 1, y + h - 2, rd)
        my = y + h // 2
        c.hline(x + 1, x + w - 2, my, rc)
        if bow:
            c.ascii(mx - 2, y - 3, ["oo.oo.", "oRoRDo", ".oRDo."], {"o": TT_OUT, "R": rc, "D": rd})
    for args in (
        (87, 86, 14, 11, PR_PURPLE, RIB_GOLD),
        (103, 84, 12, 10, PR_GOLD, RIB_RED),
        (126, 83, 16, 12, PR_RED, RIB_GOLD),
        (144, 86, 13, 11, PR_TEAL, RIB_WHITE),
        (77, 92, 12, 9, PR_PINK, RIB_WHITE),
        (92, 93, 13, 8, PR_BLUE, RIB_GOLD),
        (108, 91, 15, 10, PR_WHITE, RIB_RED, True, True),
        (125, 93, 11, 8, PR_GOLD, RIB_GREEN),
        (138, 92, 14, 9, PR_RED, RIB_WHITE),
        (154, 93, 11, 8, PR_PURPLE, RIB_GOLD),
        (166, 95, 8, 6, PR_BLUE, RIB_WHITE, False),
        (68, 96, 8, 5, PR_GOLD, RIB_RED, False),
    ):
        present(*args)


def frame():
    c = Canvas(W, H)
    paper, paper_d, paper_l = rgb("#f8f4e8"), rgb("#d8d0bc"), rgb("#ffffff")
    b = 5
    for y in range(H):
        for x in range(W):
            if x < b or x >= W - b or y < b or y >= H - b - 3:
                c.set(x, y, paper)
    for x in range(W):
        c.set(x, 0, paper_l)
    c.hline(b - 1, W - b, b - 1, paper_d)
    c.hline(b - 1, W - b, H - b - 4, paper_l)
    c.vline(b - 1, b - 1, H - b - 4, paper_d)
    c.vline(W - b, b - 1, H - b - 4, paper_l)
    # corner decorations (holly)
    for (hx, hy) in ((8, 8), (W - 14, 8), (8, H - 17), (W - 14, H - 17)):
        c.ascii(hx, hy, ["gg.gg", "ggggg", ".grg.", ".rrr."][0:3], {"g": rgb("#40a050"), "r": rgb("#e03838")})
        c.set(hx + 2, hy + 1, rgb("#e03838"))
    out = Canvas(256, 256)
    out.blit(c, OX, OY)
    return out


def camera():
    """16x32 frames: 0 waiting (red light), 1 flash."""
    frames = []
    for flash in (False, True):
        c = Canvas(16, 32)
        # tripod legs
        for (x0, x1) in ((8, 3), (8, 8), (8, 13)):
            steps = 14
            for i in range(steps + 1):
                c.set(x0 + round((x1 - x0) * i / steps), 17 + i, GREY_D)
        c.rect(7, 14, 3, 4, GREY_D)
        # camera body
        c.rect(2, 4, 12, 10, OUTL)
        c.rect(3, 5, 10, 8, GREY)
        c.rect(3, 5, 10, 2, GREY_L)
        c.rect(3, 11, 10, 2, GREY_D)
        c.rect(5, 2, 4, 3, OUTL)
        c.rect(6, 3, 2, 1, GREY_L)
        # lens
        c.ellipse(8, 9, 3.2, 3.2, BLACK, OUTL)
        c.set(7, 8, rgb("#80a0e0"))
        # light
        c.set(12, 6, WIN if flash else RED)
        if flash:
            for (x, y) in ((8, 9), (3, 4), (13, 4), (2, 12), (14, 12), (8, 1), (0, 8), (15, 8)):
                c.set(x, y, rgb("#ffffff"))
            for dx, dy in ((0, 1), (1, 0), (-1, 0), (0, -1)):
                c.set(8 + dx, 9 + dy, rgb("#ffffff"))
        frames.append(c)
    sheet = Canvas(16, 64)
    for i, f in enumerate(frames):
        sheet.blit(f, 0, i * 32)
    return sheet


def main():
    os.makedirs(OUT, exist_ok=True)
    s = scene(bare=True)
    big = Canvas(256, 256)
    big.px = [rgb("#141a48")] * (256 * 256)
    big.blit(s, OX, OY)
    for light in TREE_LIGHTS:
        assert light in big.colors(), "the tree lights must be in the picture"
    others = [col for col in big.colors() if col not in TREE_LIGHTS]
    palette = TREE_LIGHTS + others               # the lights are palette entries 1-3 (scenes.cpp)
    print(f"title scene: {len(palette)} colours")
    big.save_bmp(os.path.join(OUT, "title_scene.bmp"), bpp=8, palette=palette)
    write_json(os.path.join(OUT, "title_scene.json"), '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_8"\n}')
    fr = frame()
    fr.save_bmp(os.path.join(OUT, "title_frame.bmp"), bpp=4)
    write_json(os.path.join(OUT, "title_frame.json"), '{\n    "type": "regular_bg"\n}')
    camera().save_bmp(os.path.join(OUT, "title_camera.bmp"), bpp=4)
    write_json(os.path.join(OUT, "title_camera.json"), '{\n    "type": "sprite",\n    "height": 32\n}')
    if len(sys.argv) > 1:
        save_png(sys.argv[1], s, scale=3)          # preview of the screen (the family not included)

if __name__ == "__main__":
    main()
