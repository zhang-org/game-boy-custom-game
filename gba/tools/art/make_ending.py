"""Generates the art for the ending (src/sb_ending.cpp): the star goes on the big tree, the group photo, the credits.

  graphics/ui/ending_tree.bmp    the opening scene's dusk town (make_title.py) with the town's BIG Christmas tree
                                 in the middle (the same tree as the ornament screen, make_ornament_screen.py), no
                                 star yet: the star and the seven gold ornaments are sprites
                                 (graphics/world/world_ornaments.bmp). 256x256 8bpp, the screen shows the 240x160
                                 part at x=8, y=48.
                                 Palette colours 1-6 are the tree lights and 7-8 the tinsel. They are drawn "off"
                                 (dark); the game sets them to the "on" colours (LIGHTS_ON below, copied into
                                 sb_ending.cpp) when the tree lights up, and twinkles them. Keep them first and unique.
  graphics/ui/ending_sky.bmp     the credits background: a starry night sky over far snowy hills (4bpp)
  graphics/ui/ending_ground.bmp  the credits foreground: a strip of snowy ground at the bottom of the screen, the
                                 rest transparent. It sits IN FRONT of the scrolling credit text, so the lines rise
                                 out from behind it, and the family strolls along on top of it (4bpp).

ORNAMENTS and STAR below are the sprite centres on screen (screen pixels, top-left 0, 0). They must match
ORNAMENT_SPOTS / STAR_X / STAR_Y in src/sb_ending.cpp.

Run:  python3 tools/art/make_ending.py [preview.png]
"""
import math
import os
import sys
from canvas import Canvas, rgb, write_json, save_png
import make_title as title
import make_ornament_screen as town_tree
import make_world_sprites as ws

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "ui")
W, H = 240, 160
OX, OY = 8, 48

CX = 120
# The tree's layers: (top y, bottom y, half width at the top, half width at the bottom). A smaller copy of the
# ornament screen's tree, so the family (feet at y 130 and 146) stands in front of its lowest layer.
TIERS = [(18, 44, 2, 22), (34, 68, 7, 35), (56, 92, 12, 44), (78, 112, 17, 50)]
# Ornament centres in sb::game_id order (rows of 1 / 3 / 3), all above the heads of the back row (y ~98).
ORNAMENTS = [(120, 35), (101, 57), (120, 61), (139, 57), (96, 81), (120, 85), (144, 81)]
STAR = (120, 11)

# The lights, as drawn (off) and as the game lights them (on). sb_ending.cpp has the "on" list too.
LIGHTS_OFF = [rgb(h) for h in ("#481820", "#504018", "#182850", "#482038", "#404050", "#183820")]
LIGHTS_ON = [rgb(h) for h in ("#f84848", "#f8d850", "#58a8f8", "#f878c0", "#f8f8f8", "#58e070")]
TINSEL_OFF = [rgb("#806828"), rgb("#604818")]
TINSEL_ON = [rgb("#f0c040"), rgb("#b08020")]
SPECIAL = LIGHTS_OFF + TINSEL_OFF            # palette entries 1..8

TRUNK, TRUNK_D, TRUNK_L = town_tree.TRUNK, town_tree.TRUNK_D, town_tree.TRUNK_L
OUTL = town_tree.OUTL
SNOW, SNOW_S, SNOW_D, SNOW_DD = title.SNOW, title.SNOW_S, title.SNOW_D, title.SNOW_DD
HOOK = town_tree.HOOK


def big_tree(c):
    """The ornament screen's tree drawing code, moved to the middle and made a bit smaller."""
    town_tree.CX = CX
    town_tree.TIERS = TIERS
    return town_tree.tree(c)


def garland(c, mask):
    """Tinsel draped across each layer, with lights in the six palette colours (all drawn 'off')."""
    k = 0
    for li, (yt, yb, hwt, hwb) in enumerate(TIERS):
        if li == 0:
            continue
        y_side = yt + (yb - yt) * 0.30
        hw_side = hwt + (hwb - hwt) * 0.30
        x0, x1 = CX - hw_side + 1, CX + hw_side - 1
        n = int(x1 - x0)
        prev = None
        for i in range(n + 1):
            x = int(x0 + i)
            s = (i / n) * 2 - 1
            y = int(y_side + (1 - s * s) * (yb - yt) * 0.30)
            if mask.get((x, y)) is None:
                continue
            c.set(x, y, TINSEL_OFF[0] if i % 3 else TINSEL_OFF[1])
            if prev is not None and abs(prev - y) > 1:
                for yy in range(min(prev, y) + 1, max(prev, y)):
                    c.set(x, yy, TINSEL_OFF[0])
            prev = y
            if i % 6 == 3:
                col = LIGHTS_OFF[k % 6]
                k += 1
                c.set(x, y + 1, col)
                c.set(x, y + 2, col)
                c.set(x + 1, y + 1, col)
    # loose lights scattered all over the tree (not where an ornament hangs, not touching another light)
    k = 0
    for row, y in enumerate(range(TIERS[0][0] + 6, TIERS[-1][1] - 3, 5)):
        for x in range(CX - 60 + (row * 4) % 8, CX + 60, 8):
            x += (row * 3 + x) % 3 - 1
            if any(abs(x - ox) < 9 and abs(y - oy) < 10 for ox, oy in ORNAMENTS):
                continue
            if any(mask.get((x + dx, y + dy)) is None for dx in (-1, 0, 1, 2) for dy in (-1, 0, 1, 2)):
                continue
            if any(c.get(x + dx, y + dy) in SPECIAL for dx in (-2, -1, 0, 1, 2, 3) for dy in (-2, -1, 0, 1, 2, 3)):
                continue
            col = LIGHTS_OFF[(k * 5 + row) % 6]
            k += 1
            c.rect(x, y, 2, 2, col)


def hooks(c):
    for sx, sy in ORNAMENTS:
        top = sy - 7             # top of the bauble's cap
        c.vline(sx, top - 3, top - 1, HOOK)
        c.set(sx - 1, top - 3, HOOK)
    # the star mount: a little stem above the tree tip
    c.vline(CX, STAR[1] + 5, TIERS[0][0], TRUNK)


def base(c):
    yb = TIERS[-1][1]
    c.rect(CX - 6, yb - 2, 12, 9, TRUNK)
    c.rect(CX - 6, yb - 2, 3, 9, TRUNK_D)
    c.rect(CX + 3, yb - 2, 2, 9, TRUNK_L)
    c.hline(CX - 7, CX + 6, yb + 7, SNOW_DD)
    for x in range(CX - 34, CX + 35):         # a snow drift around the foot
        h = int(3 * (1 - ((x - CX) / 34.0) ** 2) + 0.5)
        for y in range(yb + 8 - h, yb + 9):
            c.set(x, y, SNOW)
        c.set(x, yb + 9, SNOW_S)
    for (bx, by, w, h), (col, rib) in zip(((CX - 38, yb - 1, 13, 10), (CX - 23, yb + 2, 9, 7),
                                           (CX + 11, yb + 1, 11, 8), (CX + 24, yb - 2, 12, 11),
                                           (CX + 38, yb + 3, 8, 6)), town_tree.PRESENTS):
        c.rect(bx - 1, by - 1, w + 2, h + 2, OUTL)
        c.rect(bx, by, w, h, col)
        c.vline(bx + w // 2, by, by + h - 1, rib)
        c.hline(bx, bx + w - 1, by + h // 2 - 1, rib)
        c.set(bx + w // 2 - 1, by - 2, rib)
        c.set(bx + w // 2 + 1, by - 2, rib)


def tree_picture():
    c = title.scene()
    mask = big_tree(c)
    town_tree.only_lights(c, SPECIAL, lambda: garland(c, mask), lambda: (hooks(c), base(c)))
    return c


# ------------------------------------------------------------------------------------------------- credits
SKY = [rgb(h) for h in ("#080c28", "#0c1234", "#101840", "#161e4c", "#1e2458", "#282a64", "#343070")]
STAR_C, STAR_D = rgb("#f8f0d0"), rgb("#8890c8")
MOON, MOON_D = rgb("#f8f0c0"), rgb("#d0c088")
HILL, HILL_D, HILL_L = rgb("#58609c"), rgb("#444c88"), rgb("#7078b0")
GROUND_TOP = 128          # the ground strip starts here (screen y)


def sky_picture():
    c = Canvas(W, H)
    bands = [0, 22, 44, 64, 82, 98, 112]
    for i, y0 in enumerate(bands):
        y1 = bands[i + 1] if i + 1 < len(bands) else H
        for y in range(y0, y1):
            for x in range(W):
                c.set(x, y, SKY[i])
        if i + 1 < len(SKY):
            for y in range(y1 - 3, y1):
                k = y - (y1 - 3)
                for x in range(W):
                    if (k == 0 and x % 4 == (y % 2) * 2) or (k == 1 and (x + y) % 2 == 0) or \
                       (k == 2 and x % 4 != (y % 2) * 2):
                        c.set(x, y, SKY[i + 1])
    rnd = town_tree.lcg(777)
    for i in range(90):
        x, y = next(rnd) % W, next(rnd) % 110
        c.set(x, y, STAR_C if i % 3 else STAR_D)
        if i % 11 == 0:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                c.set(x + dx, y + dy, STAR_D)
    # a round full moon, top right
    mx, my, r = 206, 24, 10
    for y in range(my - r - 1, my + r + 2):
        for x in range(mx - r - 1, mx + r + 2):
            d = math.hypot(x + 0.5 - mx, y + 0.5 - my)
            if d <= r:
                spot = math.hypot(x + 0.5 - mx + 3, y + 0.5 - my + 2) < 3 or \
                    math.hypot(x + 0.5 - mx - 4, y + 0.5 - my - 3) < 2.2
                c.set(x, y, MOON_D if spot or d > r - 1 else MOON)
    # far snowy hills along the bottom (mostly behind the ground strip)
    for x in range(W):
        top = 108 + int(5 * math.sin(x / 23.0 + 0.7) + 3 * math.sin(x / 9.0))
        for y in range(top, H):
            c.set(x, y, HILL if (x + y) % 7 else HILL_D)
        c.set(x, top, HILL_L)
        c.set(x, top + 1, HILL_L if x % 2 else HILL)
    return c


def ground_picture():
    c = Canvas(W, H)
    pine, pine_d = rgb("#1c4a48"), rgb("#143438")
    # a row of little snowy pines standing on the far edge of the ground
    for tx in range(6, W, 19):
        ty = GROUND_TOP + 2 + (tx * 7) % 3
        hgt = 13 + (tx * 5) % 6
        for i in range(hgt):
            half = 1 + i * 5 // hgt
            c.hline(tx - half, tx + half, ty - hgt + i, pine if i % 4 else pine_d)
            if i % 4 == 3:
                c.set(tx - half, ty - hgt + i, SNOW_S)
                c.set(tx + half, ty - hgt + i, SNOW_S)
        c.set(tx, ty - hgt, SNOW)
    # the snowy ground, with a soft wavy top edge
    for x in range(W):
        top = GROUND_TOP + int(1.5 + 1.5 * math.sin(x / 13.0))
        c.set(x, top - 1, SNOW_S)
        for y in range(top, H):
            t = (y - GROUND_TOP) / (H - GROUND_TOP)
            if t < 0.3:
                col = SNOW if (x + y) % 5 else SNOW_S
            elif t < 0.7:
                col = SNOW if (x * 3 + y) % 4 else SNOW_S
            else:
                col = SNOW_S if (x + y * 2) % 5 else SNOW_D
            c.set(x, y, col)
    for i in range(30):                       # little drifts
        x, y = (i * 53 + 7) % W, GROUND_TOP + 8 + (i * 17) % 22
        c.hline(x, x + 2 + i % 4, y, SNOW_D)
    return c


def count_tiles(c):
    return town_tree.count_tiles(c)


def place(c, fill):
    big = Canvas(256, 256)
    big.px = [fill] * (256 * 256)
    big.blit(c, OX, OY)
    return big


def main():
    os.makedirs(OUT, exist_ok=True)
    pic = tree_picture()
    big = place(pic, title.SKY[0])
    others = [col for col in big.colors() if col not in SPECIAL]
    assert len(set(SPECIAL)) == len(SPECIAL) and not any(col in others for col in SPECIAL)
    palette = SPECIAL + others
    print(f"ending tree: {len(palette)} colours, ~{count_tiles(big)} tiles (8bpp)")
    big.save_bmp(os.path.join(OUT, "ending_tree.bmp"), bpp=8, palette=palette)
    write_json(os.path.join(OUT, "ending_tree.json"), '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_8"\n}')

    sky = place(sky_picture(), SKY[0])
    print(f"ending sky: {len(sky.colors())} colours, ~{count_tiles(sky)} tiles")
    sky.save_bmp(os.path.join(OUT, "ending_sky.bmp"), bpp=4)
    write_json(os.path.join(OUT, "ending_sky.json"), '{\n    "type": "regular_bg"\n}')

    ground_c = ground_picture()
    ground = Canvas(256, 256)
    ground.blit(ground_c, OX, OY)
    print(f"ending ground: {len(ground.colors())} colours, ~{count_tiles(ground)} tiles")
    ground.save_bmp(os.path.join(OUT, "ending_ground.bmp"), bpp=4)
    write_json(os.path.join(OUT, "ending_ground.json"), '{\n    "type": "regular_bg"\n}')

    if len(sys.argv) > 1:
        # preview: the tree lit, with the gold ornaments and the star, then the credits background
        prev = Canvas(W, H * 2)
        lit = {a: b for a, b in zip(SPECIAL, LIGHTS_ON + TINSEL_ON)}
        prev.px[:W * H] = [lit.get(p, p) for p in pic.px]
        for g, (sx, sy) in enumerate(ORNAMENTS):
            prev.blit(ws.ornament(g, 2), sx - 8, sy - 8)
        prev.blit(ws.star(True), STAR[0] - 8, STAR[1] - 8)
        prev.blit(sky_picture(), 0, H)
        g = ground_picture()
        for y in range(H):
            for x in range(W):
                if g.get(x, y) is not None:
                    prev.set(x, H + y, g.get(x, y))
        save_png(sys.argv[1], prev, scale=2)


if __name__ == "__main__":
    main()
