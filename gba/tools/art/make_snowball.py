"""Generates the Snowball Fight art in gba/graphics/snowball/ (the Battle Royale arena, decision 0008).

    python3 tools/art/make_snowball.py [PREVIEW_DIR]   (PREVIEW_DIR: also write scaled PNG previews there)

Background (256x256, the screen is pixels 8..247 x 48..207 of it):
  snowball_arena   one snowy field seen from above, with snow banks around it and a dark strip at the top
                   for the HUD (BG priority 3). The walls are sprites, so they can break.
Sprites that share ONE palette (FX_PAL, a single sprite palette slot):
  snowball_wall    16x16  a snow-brick block: 0 whole, 1 cracked, 2 crumbling, 3 rubble (walk-through)
  snowball_ball    8x8    0 a snowball, 1 its shadow on the snow, 2 a small snowball (held, wind-up)
  snowball_splat   16x16  0-2 a snowball bursting
  snowball_charge  16x8   0-4 the charge bar over your head while you hold A
  snowball_icons   8x8    0 heart, 1 empty heart, 2 a little person ("left")
  snowball_heart   16x16  Endless's heart on the field (decision 0110): 0 the heart, 1 its beat (bigger), 2 its shadow
  snowball_count   16x16  its big countdown: frame n - 1 shows n (1-3 red, 4-10 gold)
The people, the ring under your feet and the arrow over your head are team A's 16x16 minis
(graphics/characters/chr_<name>_mini.bmp, chr_mini_ring.bmp, chr_mini_arrow.bmp: tools/art/make_characters_mini.py).

The arenas' wall layouts are in src/games/snowball.cpp (ARENAS); only the walls' look is drawn here.
"""
import math
import os
import sys

from canvas import Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "snowball")

OUTLINE = rgb("#283048")
WHITE = rgb("#f8f8f8")
SNOW, SNOW_S, SNOW_D, SNOW_DD = rgb("#f0f4fc"), rgb("#d0dcf0"), rgb("#a8bce0"), rgb("#8098c8")
SKY = [rgb(h) for h in ("#182040", "#202c58", "#283868", "#344880")]
PINE, PINE_S = rgb("#2c6850"), rgb("#1c4838")
RED, RED_S, GOLD, GOLD_S = rgb("#e83838"), rgb("#a02028"), rgb("#f8d040"), rgb("#c89020")
ICE, PINK, BLUE, GREEN = rgb("#88c0f0"), rgb("#f8a0a0"), rgb("#3868d8"), rgb("#38b058")
FIELD, FIELD_S = rgb("#d8e2f2"), rgb("#c4d2ea")     # the trampled snow of the field (darker than the walls)

SCREEN_X, SCREEN_Y = 8, 48        # where the 240x160 screen sits in the 256x256 background
HUD_H = 14                        # the dark strip at the top (screen y 0..13)

FX_PAL = [OUTLINE, WHITE, SNOW, SNOW_S, SNOW_D, SNOW_DD, ICE, RED, RED_S, GOLD, GOLD_S, PINK, BLUE, GREEN, PINE]

def outline(c, col=OUTLINE):
    marks = []
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if c.get(x + dx, y + dy) is not None and c.get(x + dx, y + dy) != col:
                    marks.append((x, y))
                    break
    for x, y in marks:
        c.set(x, y, col)


def disc(c, cx, cy, r, col):
    for y in range(int(cy - r) - 1, int(cy + r) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            if (x + 0.5 - cx) ** 2 + (y + 0.5 - cy) ** 2 <= r * r:
                c.set(x, y, col)


def shaded_ball(c, cx, cy, r):
    """A snowball: white with a blue shadow at the bottom right."""
    for y in range(int(cy - r) - 1, int(cy + r) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            if dx * dx + dy * dy <= r * r:
                shade = (dx + dy) / max(r, 1)
                c.set(x, y, WHITE if shade < 0.2 else SNOW_S if shade < 0.9 else SNOW_D)


# ============================================================================ background
def pine(s, cx, base, h):
    for i in range(h):
        half = 1 + i * 5 // h
        s.hline(cx - half, cx + half, base - h + i, PINE if i % 4 != 3 else PINE_S)
    s.hline(cx - 1, cx + 1, base - h, SNOW)
    s.rect(cx - 1, base, 2, 2, rgb("#704830"))


def make_arena():
    c = Canvas(256, 256, SKY[0])
    s = Canvas(240, 160)
    # The HUD strip: night sky with a few stars.
    for y in range(HUD_H):
        for x in range(240):
            band = min(3, y // 4)
            s.set(x, y, SKY[band] if (x + y) % 2 == 0 or y % 4 != 3 else SKY[min(3, band + 1)])
    for (sx, sy) in ((40, 3), (88, 7), (150, 2), (196, 6), (226, 3), (24, 8)):
        s.set(sx, sy, WHITE)
    # The field: soft snow with a sparse sparkle and a few old footprints.
    for y in range(HUD_H, 160):
        for x in range(240):
            col = FIELD
            h = (x * 73 + y * 151 + (x * y) % 7) % 97
            if h == 0:
                col = WHITE
            elif h in (11, 47):
                col = FIELD_S
            s.set(x, y, col)
    for (fx, fy) in ((30, 60), (36, 66), (42, 72), (190, 110), (196, 104), (202, 98), (120, 130), (126, 136)):
        s.rect(fx, fy, 2, 3, FIELD_S)
    # Snow banks around the field: top (under the HUD strip), sides and bottom.
    for x in range(240):
        top = HUD_H + 5 + int(1.5 * math.sin(x / 7.0) + math.sin(x / 3.1))
        for y in range(HUD_H, top):
            s.set(x, y, WHITE if y < HUD_H + 2 else SNOW_S)
        s.set(x, top, SNOW_D)
        s.set(x, top + 1, FIELD_S)        # its shadow on the field
        bottom = 155 + int(math.sin(x / 5.0 + 1))
        for y in range(bottom, 160):
            s.set(x, y, WHITE if y == bottom else SNOW_S)
        s.set(x, bottom - 1, SNOW_D)
    for y in range(HUD_H, 160):
        left = 4 + int(1.2 * math.sin(y / 6.0))
        for x in range(0, left):
            s.set(x, y, WHITE if x == left - 1 else SNOW_S)
        s.set(left, y, SNOW_D)
        right = 235 + int(1.2 * math.sin(y / 5.0 + 2))
        for x in range(right, 240):
            s.set(x, y, WHITE if x == right else SNOW_S)
        s.set(right - 1, y, SNOW_D)
    # A HUD edge line, and little pines in the HUD strip, in the gaps between the HUD's hearts (left), its title
    # (middle) and its count (right), so nothing of the HUD is drawn on a tree.
    s.hline(0, 239, HUD_H, SNOW_D)
    for (px, h) in ((58, 9), (66, 7), (170, 8), (178, 10)):
        pine(s, px, HUD_H - 2, h)
    c.blit(s, SCREEN_X, SCREEN_Y)
    return c


# ============================================================================ sprites
def frames(w, h, makers):
    sheet = Canvas(w, h * len(makers))
    for i, m in enumerate(makers):
        f = Canvas(w, h)
        m(f)
        sheet.blit(f, 0, h * i)
    return sheet


def wall_maker(damage):
    """A snow-brick block seen from above at an angle: the top face, then the front."""
    def m(c):
        if damage == 3:                                   # rubble: a low heap of lumps
            for (x, y, r) in ((4, 12, 3), (9, 11, 3.5), (12, 13, 2.5), (6, 14, 2)):
                disc(c, x, y, r, SNOW_S)
            for (x, y) in ((3, 11), (8, 10), (11, 12)):
                c.set(x, y, WHITE)
            outline(c, SNOW_DD)
            return
        top = 1 + damage * 2
        for y in range(top, 15):
            for x in range(1, 15):
                if y < top + 5:
                    col = WHITE if y == top else SNOW
                else:
                    col = SNOW_S if y < 13 else SNOW_D
                    row = (y - top - 5) // 3
                    if (y - top - 5) % 3 == 2 or (x + (row % 2) * 4) % 8 == 0:
                        col = SNOW_D
                c.set(x, y, col)
        if damage >= 1:                                   # cracks and a bite out of the top corner
            for (x, y) in ((5, top + 5), (6, top + 6), (6, top + 7), (10, top + 6), (11, top + 7)):
                c.set(x, y, SNOW_DD)
            for (x, y) in ((13, top), (14, top), (14, top + 1), (12, top)):
                c.set(x, y, None)
        if damage >= 2:
            for (x, y) in ((1, top), (2, top), (1, top + 1), (1, top + 2), (8, top), (9, top)):
                c.set(x, y, None)
            for (x, y) in ((3, top + 7), (4, top + 8), (12, top + 3), (12, top + 4)):
                c.set(x, y, SNOW_DD)
        outline(c)
    return m


def ball_maker(kind):
    def m(c):
        if kind == 0:
            shaded_ball(c, 4, 4, 2.6)
            outline(c)
        elif kind == 1:
            for x in range(1, 7):
                c.set(x, 5, SNOW_D)
            for x in range(2, 6):
                c.set(x, 4, SNOW_D)
                c.set(x, 6, SNOW_D)
        else:
            shaded_ball(c, 4, 4, 1.8)
            outline(c)
    return m


def splat_maker(step):
    def m(c):
        r = 2 + step * 2
        for i in range(8):
            a = i * math.pi / 4 + step * 0.3
            d = r + 1 + (i % 2) * 2
            disc(c, 8 + math.cos(a) * d, 8 + math.sin(a) * d, 1.5 - step * 0.3, WHITE if i % 2 else SNOW_S)
        if step < 2:
            disc(c, 8, 8, r - step, WHITE)
        outline(c, SNOW_DD)
    return m


def charge_maker(level):
    def m(c):
        c.rect(1, 2, 14, 4, OUTLINE)
        c.rect(2, 3, 12, 2, SNOW_DD)
        fill = level * 3
        col = RED if level == 4 else GOLD
        if fill:
            c.rect(2, 3, fill, 2, col)
            c.hline(2, 1 + fill, 3, WHITE if level == 4 else SNOW)
    return m


def icon_maker(kind):
    def m(c):
        if kind in (0, 1):
            heart = [".hh.hh.", "hhhhhhh", "hhhhhhh", ".hhhhh.", "..hhh..", "...h..."]
            col = RED if kind == 0 else SNOW_D
            c.ascii(0, 1, heart, {"h": col})
            if kind == 0:
                c.set(1, 2, PINK)
        else:
            c.ascii(1, 0, ["..##..", "..##..", ".####.", "#.##.#", "..##..", ".#..#.", ".#..#."], {"#": WHITE})
        outline(c)
    return m


def heart_maker(kind):
    def m(c):
        if kind == 2:
            c.rect(4, 12, 8, 3, SNOW_D)
            c.rect(3, 13, 10, 1, SNOW_D)
            return
        rows = ["..hh...hh..", ".hhhh.hhhh.", "hhhhhhhhhhh", "hhhhhhhhhhh", "hhhhhhhhhhs", ".hhhhhhhhs.", "..hhhhhhs..",
                "...hhhhs...", "....hhs....", ".....s....."]
        if kind == 1:
            rows = ["..hhh...hhh..", ".hhhhh.hhhhh.", "hhhhhhhhhhhhh", "hhhhhhhhhhhhh", "hhhhhhhhhhhhh", "hhhhhhhhhhhhs",
                    ".hhhhhhhhhhs.", "..hhhhhhhhs..", "...hhhhhhs...", "....hhhhs....", ".....hhs.....", "......s......"]
        x, y = (2, 3) if kind == 0 else (1, 2)
        c.ascii(x, y, rows, {"h": RED, "s": RED_S})
        c.rect(x + 2, y + 2, 2, 2, PINK)
        c.set(x + 2, y + 2, WHITE)
        outline(c)
    return m


# Fat digits, 2 px strokes: "10" uses the narrow ones, the others are as big as 16x16 allows.
BIG_DIGITS = {
    1: ["...###...", "..####...", ".#####...", "...###...", "...###...", "...###...", "...###...", "...###...",
        "...###...", "...###...", ".#######.", ".#######."],
    2: [".#######.", "#########", "###...###", "......###", "......###", "....####.", "..####...", ".####....",
        "###......", "###......", "#########", "#########"],
    3: [".#######.", "#########", "###...###", "......###", "......###", "...#####.", "...#####.", "......###",
        "......###", "###...###", "#########", ".#######."],
    4: [".....###.", "....####.", "...#####.", "..######.", ".###.###.", "###..###.", "###..###.", "#########",
        "#########", ".....###.", ".....###.", ".....###."],
    5: ["#########", "#########", "###......", "###......", "########.", "#########", "......###", "......###",
        "......###", "###...###", "#########", ".#######."],
    6: ["..######.", ".#######.", "###......", "###......", "########.", "#########", "###...###", "###...###",
        "###...###", "###...###", "#########", ".#######."],
    7: ["#########", "#########", "......###", "......###", ".....###.", ".....###.", "....###..", "....###..",
        "...###...", "...###...", "..###....", "..###...."],
    8: [".#######.", "#########", "###...###", "###...###", "###...###", ".#######.", ".#######.", "###...###",
        "###...###", "###...###", "#########", ".#######."],
    9: [".#######.", "#########", "###...###", "###...###", "###...###", "###...###", "#########", ".########",
        "......###", "......###", ".#######.", ".######.."],
    10: [".##...#####..", "###..#######.", "###..##...##.", ".##..##...##.", ".##..##...##.", ".##..##...##.",
         ".##..##...##.", ".##..##...##.", ".##..##...##.", ".##..##...##.", "####.#######.", "####..#####.."],
}


def count_maker(n):
    def m(c):
        rows = BIG_DIGITS[n]
        c.ascii(2 if n == 10 else 3, 2, rows, {"#": RED if n <= 3 else GOLD})
        outline(c)
    return m


SPRITES = {
    "snowball_wall": (16, 16, [wall_maker(0), wall_maker(1), wall_maker(2), wall_maker(3)]),
    "snowball_ball": (8, 8, [ball_maker(0), ball_maker(1), ball_maker(2)]),
    "snowball_splat": (16, 16, [splat_maker(0), splat_maker(1), splat_maker(2)]),
    "snowball_charge": (16, 8, [charge_maker(i) for i in range(5)]),
    "snowball_icons": (8, 8, [icon_maker(0), icon_maker(1), icon_maker(2)]),
    "snowball_heart": (16, 16, [heart_maker(0), heart_maker(1), heart_maker(2)]),
    "snowball_count": (16, 16, [count_maker(n) for n in range(1, 11)]),
}


def sprite_json(h):
    return '{\n    "type": "sprite",\n    "height": %d\n}' % h


def main():
    os.makedirs(OUT, exist_ok=True)
    preview = sys.argv[1] if len(sys.argv) > 1 else None
    arena = make_arena()
    worst = max(len({arena.get(x, y) for y in range(ty, ty + 8) for x in range(tx, tx + 8)} - {None})
                for ty in range(0, 256, 8) for tx in range(0, 256, 8))
    if worst > 15:
        sys.exit(f"snowball_arena: a tile has {worst} colours (max 15)")
    print(f"snowball_arena: {len(arena.colors())} colours, at most {worst} in one tile")
    arena.save_bmp(os.path.join(OUT, "snowball_arena.bmp"), bpp=8)
    write_json(os.path.join(OUT, "snowball_arena.json"),
               '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_4_auto"\n}')
    sheets = {}
    for name, (w, h, makers) in SPRITES.items():
        sheet = frames(w, h, makers)
        extra = [col for col in sheet.colors() if col not in FX_PAL]
        if extra:
            sys.exit(f"{name}: colours not in FX_PAL: {extra}")
        sheet.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=FX_PAL)
        write_json(os.path.join(OUT, name + ".json"), sprite_json(h))
        sheets[name] = sheet
    if preview:
        os.makedirs(preview, exist_ok=True)
        scene = Canvas(240, 160)
        for y in range(160):
            for x in range(240):
                scene.set(x, y, arena.get(x + SCREEN_X, y + SCREEN_Y))
        save_png(os.path.join(preview, "snowball_arena.png"), scene, scale=3)
        w = sum(s.w + 4 for s in sheets.values())
        h = max(s.h for s in sheets.values())
        sp = Canvas(w, h)
        x = 0
        for s in sheets.values():
            sp.blit(s, x, 0)
            x += s.w + 4
        save_png(os.path.join(preview, "snowball_sprites.png"), sp, scale=4, background=SKY[3])
    print(f"Wrote Snowball Fight art to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
