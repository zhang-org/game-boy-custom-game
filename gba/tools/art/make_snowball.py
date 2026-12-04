"""Generates the Snowball Fight art in gba/graphics/snowball/ (the Battle Royale arena, decision 0008).

    python3 tools/art/make_snowball.py [PREVIEW_DIR]   (PREVIEW_DIR: also write scaled PNG previews there)

Background (256x256, the screen is pixels 8..247 x 48..207 of it):
  snowball_arena   one snowy field seen from above, with snow banks around it and a dark strip at the top
                   for the HUD (BG priority 3). The walls are sprites, so they can break.
Sprites that share ONE palette (FX_PAL, a single sprite palette slot):
  snowball_wall    16x16  a snow-brick block: 0 whole, 1 cracked, 2 crumbling, 3 rubble (walk-through)
  snowball_ball    8x8    0 a snowball, 1 its shadow on the snow, 2 a small snowball (held, wind-up)
  snowball_splat   16x16  0-2 a snowball bursting
  snowball_ring    16x8   the ring under your feet: 0 gold (you), 1 red, 2 blue, 3 green (teams, later)
  snowball_arrow   8x8    0, 1 the arrow over your head (it bobs)
  snowball_charge  16x8   0-4 the charge bar over your head while you hold A
  snowball_icons   8x8    0 heart, 1 empty heart, 2 a little person ("left")
Placeholder 16x16 people (until team A's chr_<name>_mini.bmp art lands, decision 0008 "Art"):
  snowball_mini_<name>  16x16, the same 12 frames as the 16x32 sheets (include/sb_characters.h), squashed
                        from graphics/characters/chr_<name>.bmp, keeping that person's palette.

The walls' places are in src/games/snowball.cpp (WALLS); only their look is drawn here.
"""
import math
import os
import struct
import sys

from canvas import Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "snowball")
CHARS = os.path.join(ROOT, "graphics", "characters")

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

# In sb::characters order (src/sb_characters.cpp).
NAMES = ["adam", "charly", "billy", "bo", "cherry", "lillian", "cheng", "ella", "aiden", "alyssa"]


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
    # A HUD edge line, and little pines in the HUD strip's corners.
    s.hline(0, 239, HUD_H, SNOW_D)
    for (px, h) in ((6, 9), (14, 7), (225, 8), (233, 10)):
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


def ring_maker(col, shade):
    def m(c):
        for y in range(8):
            for x in range(16):
                d = ((x + 0.5 - 8) / 7.5) ** 2 + ((y + 0.5 - 4) / 3.6) ** 2
                if 0.45 <= d <= 1.0:
                    c.set(x, y, col if y < 4 else shade)
    return m


def arrow_maker(step):
    def m(c):
        rows = ["#######", ".#####.", "..###..", "...#..."]
        c.ascii(0, 1 + step, rows, {"#": GOLD})
        for x in range(1, 4):
            c.set(x, 1 + step, WHITE)
        outline(c)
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


SPRITES = {
    "snowball_wall": (16, 16, [wall_maker(0), wall_maker(1), wall_maker(2), wall_maker(3)]),
    "snowball_ball": (8, 8, [ball_maker(0), ball_maker(1), ball_maker(2)]),
    "snowball_splat": (16, 16, [splat_maker(0), splat_maker(1), splat_maker(2)]),
    "snowball_ring": (16, 8, [ring_maker(GOLD, GOLD_S), ring_maker(RED, RED_S), ring_maker(BLUE, OUTLINE),
                              ring_maker(GREEN, PINE)]),
    "snowball_arrow": (8, 8, [arrow_maker(0), arrow_maker(1)]),
    "snowball_charge": (16, 8, [charge_maker(i) for i in range(5)]),
    "snowball_icons": (8, 8, [icon_maker(0), icon_maker(1), icon_maker(2)]),
}


# ============================================================================ placeholder minis
def read_bmp(path):
    """An indexed 4bpp BMP -> (width, height, palette list, rows of palette indexes)."""
    d = open(path, "rb").read()
    off = struct.unpack_from("<I", d, 10)[0]
    header = struct.unpack_from("<I", d, 14)[0]
    w, h = struct.unpack_from("<ii", d, 18)
    bpp = struct.unpack_from("<H", d, 28)[0]
    if bpp != 4:
        sys.exit(f"{path}: expected a 4bpp BMP")
    count = struct.unpack_from("<I", d, 46)[0] or 16
    pal = [(d[14 + header + i * 4 + 2], d[14 + header + i * 4 + 1], d[14 + header + i * 4]) for i in range(count)]
    stride = ((w * 4 + 7) // 8 + 3) & ~3
    rows = []
    for y in range(abs(h)):
        base = off + ((abs(h) - 1 - y) if h > 0 else y) * stride
        rows.append([(d[base + x // 2] >> 4) if x % 2 == 0 else (d[base + x // 2] & 15) for x in range(w)])
    return w, abs(h), pal, rows


def save_indexed(path, w, rows, pal):
    """Writes rows of palette indexes as a 4bpp BMP with the given 16-colour palette."""
    h = len(rows)
    stride = ((w * 4 + 7) // 8 + 3) & ~3
    pixels = bytearray()
    for y in range(h - 1, -1, -1):
        row = bytearray(stride)
        for x in range(w):
            i = rows[y][x]
            row[x // 2] |= (i << 4) if x % 2 == 0 else i
        pixels += row
    pal = (list(pal) + [(0, 0, 0)] * 16)[:16]
    pal_bytes = b"".join(struct.pack("<BBBB", c[2], c[1], c[0], 0) for c in pal)
    offset = 14 + 40 + len(pal_bytes)
    header = struct.pack("<2sIHHI", b"BM", offset + len(pixels), 0, 0, offset)
    info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 4, 0, len(pixels), 2835, 2835, 16, 0)
    with open(path, "wb") as f:
        f.write(header + info + pal_bytes + pixels)


def squash_frame(rows):
    """One 16x32 frame -> 16x16: the head keeps more rows than the body (a big-headed mini)."""
    used = [y for y in range(32) if any(rows[y])]
    if not used:
        return [[0] * 16 for _ in range(16)]
    top, bottom = used[0], used[-1]
    head = top + (bottom - top + 1) * 55 // 100            # rows top..head-1 are the head, roughly
    src = [top + i * (head - top) // 9 for i in range(9)]  # 9 rows of head
    src += [head + i * (bottom - head) // 6 for i in range(7)]   # 7 rows of body, ending on the feet
    return [list(rows[y]) for y in src]


def make_minis():
    made = {}
    for name in NAMES:
        w, h, pal, rows = read_bmp(os.path.join(CHARS, f"chr_{name}.bmp"))
        sheet = []
        for f in range(h // 32):
            sheet += squash_frame(rows[f * 32:(f + 1) * 32])
        save_indexed(os.path.join(OUT, f"snowball_mini_{name}.bmp"), 16, sheet, pal)
        write_json(os.path.join(OUT, f"snowball_mini_{name}.json"), sprite_json(16))
        made[name] = (sheet, pal)
    return made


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
    minis = make_minis()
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
        mp = Canvas(len(NAMES) * 18, 12 * 18)
        for i, name in enumerate(NAMES):
            sheet, pal = minis[name]
            for y, row in enumerate(sheet):
                for x, idx in enumerate(row):
                    if idx:
                        mp.set(i * 18 + x, (y // 16) * 18 + y % 16, pal[idx])
        save_png(os.path.join(preview, "snowball_minis.png"), mp, scale=4, background=SNOW)
    print(f"Wrote Snowball Fight art to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
