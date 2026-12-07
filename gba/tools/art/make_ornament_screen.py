"""Generates the art for the ornament screen (sb_ornament_screen.cpp): the town's big Christmas tree at night,
with a hook for each game's ornament.

  graphics/ui/ornament_tree.bmp     the picture (256x256 8bpp background; the screen shows the 240x160 part at
                                    x=8, y=48). The right part of the screen is covered by the info panel, so the
                                    tree stands in the left 128 px. Palette colours 1-4 are the tree lights: the
                                    game rotates them so the lights twinkle (keep them first and unique).
  graphics/ui/ornament_marks.bmp    sprites (16x16, the game shows them at 2x):
                                      0 empty ornament (a dashed glass bauble: "not won yet")
                                      1 empty star mount (dashed star: "all gold puts the star here")
  graphics/ui/ornament_corner.bmp   the cursor: one 8x8 corner bracket (the game flips it for the other three)
  graphics/ui/ornament_gold_text.bmp  a text palette (like font_pal_*.bmp, tools/art/make_ui.py): dark gold ink
                                    with a light gold shadow, for "Gold" lines on the white info panel (the
                                    shared YELLOW text is too light on white)

The earned ornaments and the stars themselves come from graphics/world/world_ornaments.bmp
(tools/art/make_world_sprites.py). The sprites here use exactly the same palette, so on screen they all
share one sprite palette.

SLOTS and STAR below are the ornament centres on screen (screen pixels, top-left 0, 0). They must match
SLOT_X / SLOT_Y / STAR_Y in src/sb_ornament_screen.cpp.

Run:  python3 tools/art/make_ornament_screen.py [preview.png]
"""
import math
import os
import sys
from canvas import Canvas, rgb, write_json, save_png
import make_world_sprites as ws

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "ui")
W, H = 240, 160          # what the screen shows
OX, OY = 8, 48           # where that sits inside the 256x256 background image

CX = 60                  # the tree's middle
# Ornament centres in game_id order (rows of 2 / 3 / 2, top to bottom, like the hooks on the town map's tree:
# TREE_HOOKS in make_world.py), and the star.
SLOTS = [(45, 65), (75, 65), (27, 98), (60, 98), (93, 98), (41, 129), (79, 129)]
STAR = (CX, 15)

# The info panel's gold text: (ink, shadow), readable on the white panel.
GOLD_TEXT = (rgb("#a06800"), rgb("#f0d890"))

# The four tree-light colours (palette entries 1..4, rotated by the game). Nothing else may be drawn in them, or it
# flashes with the lights (the green present's ribbon did): only_lights() checks that.
LIGHTS = [rgb("#f84848"), rgb("#f8d850"), rgb("#58a8f8"), rgb("#f878c0")]

OUTL = rgb("#101830")
SKY = [rgb(h) for h in ("#0c1030", "#101640", "#161e50", "#1e2660", "#282e70", "#36387c", "#463f88", "#5a4890")]
STAR_C, STAR_D = rgb("#f8f0d0"), rgb("#9098c8")
MOON, MOON_D = rgb("#f8f0c0"), rgb("#d8c890")
HILL, HILL_D = rgb("#7480b8"), rgb("#5c68a0")
HOUSE, HOUSE_D, ROOF, WIN = rgb("#3c3460"), rgb("#2c2850"), rgb("#9098c8"), rgb("#f8d878")
PINE = rgb("#203c50")
SNOW, SNOW_S, SNOW_D, SNOW_DD = rgb("#f0f4fc"), rgb("#d4ddf4"), rgb("#b0c0e8"), rgb("#8898d0")
TREE = [rgb(h) for h in ("#0c3020", "#14482c", "#1c6038", "#287848", "#40985a")]   # darkest .. lightest
TINSEL, TINSEL_D = rgb("#f0c040"), rgb("#b08020")
HOOK = rgb("#c8d0e0")
TRUNK, TRUNK_D, TRUNK_L = rgb("#6a3c24"), rgb("#482818"), rgb("#8c5434")
# (paper, ribbon). Never a LIGHTS colour: the green present's ribbon was one and flashed with the tree lights.
PRESENTS = [(rgb("#d83838"), rgb("#f8e070")), (rgb("#3870d8"), rgb("#f0f4fc")), (rgb("#38a058"), rgb("#e83838")),
            (rgb("#e0b030"), rgb("#d83838")), (rgb("#a050c8"), rgb("#f8e070"))]

# The tree's layers: (top y, bottom y, half width at the top, half width at the bottom)
TIERS = [(22, 54, 2, 27), (42, 84, 9, 43), (70, 113, 15, 54), (98, 142, 21, 62)]


def lcg(seed):
    while True:
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        yield seed >> 8


def sky(c):
    bands = [0, 18, 36, 54, 72, 88, 102, 114]
    for i, y0 in enumerate(bands):
        y1 = bands[i + 1] if i + 1 < len(bands) else 124
        for y in range(y0, y1):
            for x in range(W):
                c.set(x, y, SKY[i])
        # dither into the next band
        if i + 1 < len(SKY):
            for y in range(y1 - 3, y1):
                k = y - (y1 - 3)
                for x in range(W):
                    if (k == 0 and x % 4 == (y % 2) * 2) or (k == 1 and (x + y) % 2 == 0) or \
                       (k == 2 and x % 4 != (y % 2) * 2):
                        c.set(x, y, SKY[i + 1])
    rnd = lcg(4242)
    for i in range(70):
        x, y = next(rnd) % W, next(rnd) % 96
        c.set(x, y, STAR_C if i % 3 else STAR_D)
        if i % 9 == 0:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                c.set(x + dx, y + dy, STAR_D)
    # a crescent moon, top left
    mx, my, r = 16, 16, 8
    for y in range(my - r - 1, my + r + 2):
        for x in range(mx - r - 1, mx + r + 2):
            d = math.hypot(x + 0.5 - mx, y + 0.5 - my)
            d2 = math.hypot(x + 0.5 - mx - 4, y + 0.5 - my + 2)
            if d <= r and d2 > r - 1:
                c.set(x, y, MOON if d2 > r + 1.2 else MOON_D)


def town(c):
    # rolling snowy hills far away
    for x in range(W):
        top = 112 + int(4 * math.sin(x / 17.0 + 1.0) + 3 * math.sin(x / 7.0))
        for y in range(top, 136):
            c.set(x, y, HILL if y > top + 1 or (x % 3) else SNOW_D)
        c.set(x, top, SNOW_DD)
    # distant pines and cottages with warm windows
    for tx in range(-3, W, 9):
        ty = 126 + (tx * 7) % 5
        for i in range(11):
            half = i // 2
            c.hline(tx - half, tx + half, ty - 11 + i, PINE)
        c.set(tx, ty - 11, SNOW_D)
    for hx, hy in ((2, 118), (106, 120)):
        c.rect(hx, hy, 16, 12, HOUSE)
        c.rect(hx, hy + 9, 16, 3, HOUSE_D)
        for i in range(7):
            c.hline(hx - 2 + i // 2, hx + 17 - i // 2, hy - 1 - i, ROOF if i % 3 else SNOW_S)
        c.rect(hx + 3, hy + 3, 3, 4, WIN)
        c.rect(hx + 10, hy + 3, 3, 4, WIN)
    # snowy ground
    for y in range(132, H):
        for x in range(W):
            t = (y - 132) / (H - 132)
            if t < 0.25:
                col = SNOW if (x + y) % 5 else SNOW_S
            elif t < 0.6:
                col = SNOW if (x * 3 + y) % 4 else SNOW_S
            else:
                col = SNOW_S if (x + y * 2) % 5 else SNOW_D
            c.set(x, y, col)
    for x in range(W):           # soft edge between the hills and the ground
        y = 132 + int(1.5 + 1.5 * math.sin(x / 11.0))
        c.vline(x, 132, y, SNOW)
        c.set(x, 131, SNOW_S)


def tier_bottom(x, y_bot, hw):
    """Bottom edge of a tree layer at column x: drooping branch tips (scallops)."""
    u = (x - CX) / hw
    scallop = abs(math.sin((x - CX) * math.pi / 9.0 + 0.4))
    return y_bot - int(round(4 * (1 - scallop))) + int(round(3 * u * u))


def tree(c):
    mask = {}       # (x, y) -> layer index of the tree pixel there (front layer wins)
    for li, (yt, yb, hwt, hwb) in enumerate(TIERS):
        for y in range(yt, yb + 4):
            t = min(1.0, (y - yt) / (yb - yt))
            hw = hwt + (hwb - hwt) * t
            for x in range(int(CX - hw) - 1, int(CX + hw) + 2):
                if abs(x + 0.5 - CX) > hw:
                    continue
                if y > tier_bottom(x, yb, hwb):
                    continue
                mask.setdefault((x, y), li)      # the layer above hangs in front of the one below
    # paint: shade by side (light from the upper right), needle texture, shadow under the layer above
    for (x, y), li in mask.items():
        yt, yb, hwt, hwb = TIERS[li]
        t = min(1.0, (y - yt) / (yb - yt))
        hw = hwt + (hwb - hwt) * t
        u = (x + 0.5 - CX) / max(hw, 1)
        shade = 2
        if u < -0.55:
            shade = 1
        elif u > 0.25:
            shade = 3
        if u > 0.6 and (x + y) % 2 == 0:
            shade = 4
        # needles: short diagonal strokes going down and out from the middle
        if (y * 2 + (x if x < CX else -x)) % 7 == 0:
            shade -= 1
        # shadow cast by the layer above (just under its drooping tips)
        if li > 0 and mask.get((x, y - 1), li) == li - 1:
            shade = 0
        elif li > 0 and mask.get((x, y - 2), li) == li - 1:
            shade = max(0, shade - 2)
        elif li > 0 and mask.get((x, y - 3), li) == li - 1:
            shade = max(0, shade - 1)
        c.set(x, y, TREE[max(0, min(4, shade))])
    # snow on the drooping tips of every layer
    for li, (yt, yb, hwt, hwb) in enumerate(TIERS):
        for x in range(int(CX - hwb), int(CX + hwb) + 1):
            yb_x = tier_bottom(x, yb, hwb)
            if mask.get((x, yb_x)) != li:
                continue
            scallop = abs(math.sin((x - CX) * math.pi / 9.0 + 0.4))
            depth = 1 + (1 if scallop > 0.5 else 0) + (1 if (x * 7) % 5 == 0 else 0)
            for k in range(depth):
                if mask.get((x, yb_x - k)) == li:
                    c.set(x, yb_x - k, SNOW if x >= CX - 6 or k == 0 else SNOW_S)
            if (x * 5) % 11 == 0 and mask.get((x, yb_x - depth)) == li:      # a few clumps higher up
                c.set(x, yb_x - depth, SNOW_S)
    # dark outline around the whole tree
    tree_px = set(mask)
    for (x, y) in list(tree_px):
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            if (x + dx, y + dy) not in tree_px:
                c.set(x + dx, y + dy, OUTL)
    return mask


def garland(c, mask):
    """Gold tinsel draped across each layer, with lights in the four rotating colours."""
    k = 0
    for li, (yt, yb, hwt, hwb) in enumerate(TIERS):
        if li == 0:
            continue
        # one drape per layer, sagging between the two sides
        y_side = yt + (yb - yt) * 0.35
        hw_side = hwt + (hwb - hwt) * 0.35
        x0, x1 = CX - hw_side + 1, CX + hw_side - 1
        n = int(x1 - x0)
        prev = None
        for i in range(n + 1):
            x = int(x0 + i)
            s = (i / n) * 2 - 1
            y = int(y_side + (1 - s * s) * (yb - yt) * 0.32)
            if mask.get((x, y)) is None:
                continue
            c.set(x, y, TINSEL if i % 3 else TINSEL_D)
            if prev is not None and abs(prev - y) > 1:
                for yy in range(min(prev, y) + 1, max(prev, y)):
                    c.set(x, yy, TINSEL)
            prev = y
            if i % 7 == 3:
                col = LIGHTS[k % 4]
                k += 1
                c.set(x, y + 1, col)
                c.set(x, y + 2, col)
                c.set(x + 1, y + 1, col)
    # loose lights scattered on the top layer
    for i, (x, y) in enumerate(((CX - 4, 32), (CX + 4, 40), (CX - 7, 46), (CX + 8, 49), (CX, 52))):
        c.set(x, y, LIGHTS[i % 4])
        c.set(x + 1, y, LIGHTS[i % 4])


def hooks(c):
    for sx, sy in SLOTS:
        top = sy - 15            # top of the bauble's cap at 2x
        c.vline(sx, top - 4, top - 1, HOOK)
        c.set(sx - 1, top - 4, HOOK)
        c.set(sx - 1, top - 5, TREE[0])
    # the star mount: a little stem above the tree tip
    c.vline(CX, STAR[1] + 6, 22, TRUNK)


def base(c):
    # trunk
    c.rect(CX - 7, 140, 14, 10, TRUNK)
    c.rect(CX - 7, 140, 3, 10, TRUNK_D)
    c.rect(CX + 3, 140, 2, 10, TRUNK_L)
    c.rect(CX - 7, 140, 14, 2, TREE[0])
    c.hline(CX - 8, CX + 7, 150, SNOW_DD)
    # a snow drift around the foot
    for x in range(CX - 30, CX + 31):
        h = int(3 * (1 - ((x - CX) / 30.0) ** 2) + 0.5)
        for y in range(151 - h, 152):
            c.set(x, y, SNOW)
        c.set(x, 152, SNOW_S)
    # presents
    for (bx, by, w, h), (col, rib) in zip(((CX - 34, 141, 13, 10), (CX - 21, 145, 9, 7), (CX + 10, 143, 11, 8),
                                           (CX + 22, 140, 12, 11), (CX + 36, 146, 8, 6)), PRESENTS):
        c.rect(bx - 1, by - 1, w + 2, h + 2, OUTL)
        c.rect(bx, by, w, h, col)
        c.rect(bx, by + h - 2, w, 2, OUTL if w > 9 else col)
        c.rect(bx, by + h - 2, w, 1, col)
        c.vline(bx + w // 2, by, by + h - 1, rib)
        c.hline(bx, bx + w - 1, by + h // 2 - 1, rib)
        c.set(bx + w // 2 - 1, by - 2, rib); c.set(bx + w // 2 + 1, by - 2, rib)


def animated_pixels(c, colours):
    return {(x, y) for y in range(c.h) for x in range(c.w) if c.get(x, y) in colours}


def only_lights(c, colours, draw_lights, draw_rest):
    """Draws the lights, then what goes in front of them, and checks that nothing but the lights has their animated
    palette colours."""
    assert not animated_pixels(c, colours), "something behind the lights is drawn in their animated colours"
    draw_lights()
    lights = animated_pixels(c, colours)
    draw_rest()
    extra = animated_pixels(c, colours) - lights
    assert not extra, f"these pixels would flash with the lights: {sorted(extra)[:8]}"


def picture():
    c = Canvas(W, H)
    sky(c)
    town(c)
    mask = tree(c)
    only_lights(c, LIGHTS, lambda: garland(c, mask), lambda: (hooks(c), base(c)))
    return c


# ----------------------------------------------------------------------------- sprites (world palette)
def dashed(c, pts_inside, col_a, col_b):
    """Draws a dashed outline around the pixels where pts_inside(x, y) is true."""
    marks = []
    for y in range(c.h):
        for x in range(c.w):
            if pts_inside(x, y):
                continue
            if any(pts_inside(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                marks.append((x, y))
    for x, y in marks:
        a = math.atan2(y - 8, x - 8)
        c.set(x, y, col_a if int((a + math.pi) / (2 * math.pi) * 14) % 2 == 0 else col_b)


def empty_bauble():
    c = Canvas(16, 16)
    cx, cy, r = 8, 9.5, 5.6

    def inside(x, y):
        return math.hypot(x + 0.5 - cx, y + 0.5 - cy) <= r

    for y in range(16):          # a dark hollow where the ornament will hang
        for x in range(16):
            if inside(x, y):
                c.set(x, y, ws.OUTL)
    dashed(c, inside, ws.WHITE, ws.SNOW_D)
    # the cap and its loop, in grey (the hook in the picture comes down to it)
    c.rect(6, 2, 4, 2, ws.GREY)
    c.set(7, 1, ws.GREY); c.set(8, 1, ws.GREY)
    # a small "?" inside
    c.ascii(6, 6, [".oo.", "o..o", "..o.", ".o..", "....", ".o.."], {"o": ws.SNOW_D})
    return c


def empty_star():
    c = Canvas(16, 16)
    pts = ws.star_points(8, 8.6, 7.0, 2.9)
    mask = Canvas(16, 16)
    ws.polygon(mask, pts, ws.WHITE)
    dashed(c, lambda x, y: mask.get(x, y) is not None, ws.WHITE, ws.SNOW_D)
    return c


def corner():
    c = Canvas(8, 8)
    c.ascii(0, 0, [
        "oooooo..",
        "owGGGGo.",
        "oGGGGo..",
        "oGGoo...",
        "oGGo....",
        "oGo.....",
        ".o......",
        "........",
    ], {"o": ws.OUTL, "G": ws.GOLD, "w": ws.WHITE})
    return c


def save_sprite(name, canvas, frame_h):
    extra = [c for c in canvas.colors() if c not in ws.PALETTE]
    assert not extra, f"{name}: colours {extra} are not in the shared world palette"
    canvas.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=ws.PALETTE)
    write_json(os.path.join(OUT, name + ".json"), '{\n    "type": "sprite",\n    "height": %d\n}' % frame_h)


def count_tiles(c):
    seen = set()
    for ty in range(0, c.h, 8):
        for tx in range(0, c.w, 8):
            block = tuple(tuple(c.get(tx + x, ty + y) for x in range(8)) for y in range(8))
            flips = (block, tuple(r[::-1] for r in block), block[::-1], tuple(r[::-1] for r in block[::-1]))
            if not any(f in seen for f in flips):
                seen.add(block)
    return len(seen)


def main():
    os.makedirs(OUT, exist_ok=True)
    pic = picture()
    big = Canvas(256, 256)
    big.px = [SKY[0]] * (256 * 256)
    big.blit(pic, OX, OY)
    others = [col for col in big.colors() if col not in LIGHTS]
    assert len(set(LIGHTS)) == 4 and not any(col in others for col in LIGHTS)
    palette = LIGHTS + others
    print(f"ornament tree: {len(palette)} colours, ~{count_tiles(big)} tiles (8bpp)")
    big.save_bmp(os.path.join(OUT, "ornament_tree.bmp"), bpp=8, palette=palette)
    write_json(os.path.join(OUT, "ornament_tree.json"), '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_8"\n}')
    save_sprite("ornament_marks", ws.sheet([empty_bauble(), empty_star()]), 16)
    save_sprite("ornament_corner", corner(), 8)
    gold = Canvas(8, 8)
    gold.set(0, 0, GOLD_TEXT[0])
    gold.set(1, 0, GOLD_TEXT[1])
    gold.save_bmp(os.path.join(OUT, "ornament_gold_text.bmp"), bpp=4, palette=list(GOLD_TEXT))
    write_json(os.path.join(OUT, "ornament_gold_text.json"), '{\n    "type": "sprite_palette",\n    "bpp_mode": "bpp_4"\n}')
    if len(sys.argv) > 1:
        # preview: the picture with every ornament at 2x, gold star, and the panel area greyed
        prev = Canvas(W, H)
        prev.px = list(pic.px)
        frames = [ws.ornament(g, g % 3) for g in range(7)]
        for (sx, sy), f in zip(SLOTS, frames):
            for y in range(16):
                for x in range(16):
                    col = f.get(x, y)
                    if col is not None:
                        prev.rect(sx - 16 + x * 2, sy - 16 + y * 2, 2, 2, col)
        f = ws.star(True)
        for y in range(16):
            for x in range(16):
                if f.get(x, y) is not None:
                    prev.rect(STAR[0] - 16 + x * 2, STAR[1] - 16 + y * 2, 2, 2, f.get(x, y))
        prev.rect(120, 0, 120, 160, (232, 232, 232))
        save_png(sys.argv[1], prev, scale=3)


if __name__ == "__main__":
    main()
