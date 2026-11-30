"""The far-away skylines of Jingle Flap's world tour, and the candy cane pickup.

  flappy_city_stl   St. Louis: the Gateway Arch, the old courthouse dome, downtown
  flappy_city_gnv   Gainesville: a brick clock tower, palm trees with lights, mossy oaks
  flappy_city_sea   Seattle: Mount Rainier, the Space Needle, towers
  flappy_city_sf    Bay Area: the Golden Gate Bridge, the Palace of Fine Arts, Sutro Tower in the fog
  flappy_city_mtn   Moorestown, New Jersey: colonial brick Main Street, a white church, the town tree
  flappy_city_msn   Madison, Wisconsin: the State Capitol dome, Monona Terrace, a frozen lake with ice shanties
  flappy_candy      16x16 candy cane (bonus pickup)

Each skyline is 512x256 and wraps. The screen shows rows 48..207; the near rooftops cover rows 182..207, so
everything stands on row 182 and can go up to about row 100. The landmark appears twice (x and x+256) so it's
on screen soon after a city starts. Run:  python3 tools/art/make_flappy_cities.py
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(__file__))
from canvas import Canvas, rgb, write_json, save_png  # noqa: E402

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "flappy")
BG_JSON = '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_4_auto"\n}'
W = 512
GROUND = 182          # the near rooftops cover everything below this row

OUT_C = rgb("#141430")
WALL, WALL_S = rgb("#34346c"), rgb("#28285a")
WIN, WIN_W = rgb("#f8d870"), rgb("#e09848")
SNOW, SNOW_S = rgb("#c8d0f0"), rgb("#8890c8")


class Sky:
    """A wrapping canvas with helpers."""

    def __init__(self):
        self.c = Canvas(W, 256)

    def put(self, x, y, col):
        self.c.set(int(x) % W, int(y), col)

    def get(self, x, y):
        return self.c.get(int(x) % W, int(y))

    def rect(self, x, y, w, h, col):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.put(xx, yy, col)

    def building(self, x, w, h, rnd, wall=WALL, wall_s=WALL_S, snow_top=True):
        top = GROUND - h
        self.rect(x, top, w, h + 26, wall)
        self.rect(x + w - 3, top, 3, h + 26, wall_s)
        if snow_top:
            self.rect(x, top, w, 2, SNOW)
        for wy in range(top + 5, GROUND - 2, 6):
            for wx in range(x + 3, x + w - 4, 5):
                if rnd.random() < 0.6:
                    self.rect(wx, wy, 2, 3, WIN if rnd.random() < 0.75 else WIN_W)

    def outline(self):
        marks = []
        for y in range(256):
            for x in range(W):
                if self.c.get(x, y) is None and any(self.get(x + dx, y + dy) not in (None, OUT_C)
                                                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    marks.append((x, y))
        for x, y in marks:
            self.c.set(x, y, OUT_C)

    def save(self, name, preview=None):
        cols = len(self.c.colors())
        assert cols <= 15, f"{name}: {cols} colours (max 15)"
        self.c.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4)
        write_json(os.path.join(OUT, name + ".json"), BG_JSON)
        if preview:
            save_png(os.path.join(preview, name + ".png"), self.c, scale=2)


def skyline_filler(s, rnd, skip, heights=(16, 40), widths=(14, 26)):
    """Plain buildings everywhere except the ranges in `skip` (where landmarks stand)."""
    x = 0
    while x < W:
        w = rnd.randint(*widths)
        if not any(a - 4 <= x + w and x <= b + 4 for a, b in skip):
            s.building(x, w, rnd.randint(*heights), rnd)
        x += w + rnd.choice([0, 2, 3])


# ----------------------------------------------------------------------------- St. Louis
def stl(preview):
    s = Sky()
    rnd = random.Random(1)
    steel, steel_l, steel_d = rgb("#b8c0d8"), rgb("#e8ecf8"), rgb("#7880a0")
    dome, dome_d = rgb("#4c9a78"), rgb("#2e6c54")
    skyline_filler(s, random.Random(2), [(30, 156), (286, 412)])
    for base in (40, 296):
        ax, half_w, height = base + 46, 38, 92
        # Downtown seen through and around the arch: a few towers between the legs, and the Old Cathedral's
        # white steeple (all drawn first, so the arch's legs stand in front of them).
        for dx, w, h in ((-40, 16, 30), (-24, 13, 36), (-1, 12, 24), (12, 16, 42), (29, 14, 30)):
            s.building(ax + dx, w, h, rnd)
        sx = ax - 6
        s.rect(sx - 2, GROUND - 14, 5, 14, SNOW)
        s.rect(sx - 1, GROUND - 20, 3, 6, SNOW)
        for i in range(6):
            s.put(sx, GROUND - 21 - i, SNOW if i < 5 else SNOW_S)
        s.put(sx, GROUND - 10, WIN)
        # Old courthouse: a building with a green dome, in front of the arch's right foot.
        cx = ax + half_w + 8
        s.building(cx - 14, 28, 20, rnd, snow_top=False)
        for i in range(12):
            half = int(math.sqrt(max(0, 144 - (i - 12) ** 2)) * 0.8)
            for x in range(cx - half, cx + half + 1):
                s.put(x, GROUND - 20 - 12 + i, dome if x < cx + half // 2 else dome_d)
        s.rect(cx - 1, GROUND - 20 - 16, 2, 4, dome_d)
        s.rect(cx - 16, GROUND - 21, 32, 2, SNOW)
        # The Gateway Arch: a weighted catenary as wide as it is tall (the real one's shape: cosh with
        # a = acosh(3.6), the ratio of its foot and top sections). Thick at the feet, thin at the top, the
        # thickness tapering along the curve. Lit from the left: a bright inner face, a shaded outer edge,
        # the right leg darker overall. Each pixel is tested against the centre line, so the edges are clean.
        a = math.acosh(3.6)
        span = math.cosh(a) - 1
        line = []
        for i in range(-half_w * 16, half_w * 16 + 1):
            x = i / 16
            y = GROUND + 4 - (height + 4) * (1 - (math.cosh(a * x / half_w) - 1) / span)
            line.append((x, y))
        arc = [0.0]
        for (x0, y0), (x1, y1) in zip(line, line[1:]):
            arc.append(arc[-1] + math.hypot(x1 - x0, y1 - y0))
        total = arc[-1]
        for py in range(GROUND - height - 4, GROUND + 4):
            for px in range(ax - half_w - 6, ax + half_w + 7):
                best, bi = 1e9, 0
                for i in range(0, len(line), 2):
                    x, y = line[i]
                    d = (ax + x - px) ** 2 + (y - py) ** 2
                    if d < best:
                        best, bi = d, i
                x, y = line[bi]
                along = abs(arc[bi] - total / 2) / (total / 2)     # 0 at the top, 1 at the feet
                thick = 3.2 + 6.4 * along ** 1.3
                dist = math.sqrt(best)
                if dist > thick / 2:
                    continue
                # which side of the centre line: + the outer edge, - the inner face (the curve is convex, so
                # "inside" is simply below the curve at the pixel's own x)
                rx = (px - ax) / half_w
                inner = abs(rx) < 1 and py > GROUND + 4 - (height + 4) * (1 - (math.cosh(a * rx) - 1) / span)
                u = dist / (thick / 2) * (-1 if inner else 1)
                lean = max(-1.0, min(1.0, x / half_w))
                b = 0.6 - 0.35 * lean - 0.35 * u
                col = steel_l if b > 0.78 else steel if b > 0.38 else steel_d
                s.put(px, py, col)
    s.outline()
    s.save("flappy_city_stl", preview)


# ----------------------------------------------------------------------------- Gainesville
def gnv(preview):
    s = Sky()
    rnd = random.Random(3)
    brick, brick_d = rgb("#b05038"), rgb("#7c3428")
    trunk = rgb("#8a6a48")
    leaf, leaf_d = rgb("#3a8a4a"), rgb("#246034")
    moss = rgb("#8a9490")
    bulbs = [rgb("#f05050"), WIN, rgb("#60a0f8")]
    skyline_filler(s, rnd, [(30, 150), (286, 406)], heights=(12, 26))
    for base in (30, 286):
        # Brick clock tower with a pointed roof.
        tx = base + 60
        s.rect(tx - 6, GROUND - 64, 12, 64 + 26, brick)
        s.rect(tx + 3, GROUND - 64, 3, 64 + 26, brick_d)
        for y in range(GROUND - 60, GROUND, 8):
            s.rect(tx - 4, y, 2, 4, WIN_W)
            s.rect(tx + 1, y, 2, 4, WIN_W)
        s.rect(tx - 4, GROUND - 56, 8, 8, SNOW)                # the clock face
        s.put(tx, GROUND - 53, OUT_C); s.put(tx, GROUND - 52, OUT_C); s.put(tx + 1, GROUND - 52, OUT_C)
        for i in range(16):
            half = max(0, 7 - i // 2)
            for x in range(tx - half, tx + half + 1):
                s.put(x, GROUND - 65 - i, brick_d if x > tx else brick)
        # Palm trees with Christmas lights, and big oaks with hanging moss.
        for k, px in enumerate((base + 18, base + 100, base + 116)):
            h = 40 + (k * 7) % 12
            for i in range(h):
                s.put(px + int(3 * math.sin(i / 14)), GROUND - i, trunk)
                s.put(px + 1 + int(3 * math.sin(i / 14)), GROUND - i, trunk)
                if i % 5 == 2:
                    s.put(px + 2 + int(3 * math.sin(i / 14)), GROUND - i, bulbs[(i // 5) % 3])
            topx, topy = px + int(3 * math.sin(h / 14)), GROUND - h
            for ang in range(0, 360, 40):
                for r in range(1, 12):
                    xx = topx + r * math.cos(math.radians(ang))
                    yy = topy + r * 0.6 * math.sin(math.radians(ang)) + (r * r) / 30
                    s.put(xx, yy, leaf if r < 8 else leaf_d)
        for ox in (base - 10, base + 140):
            for y in range(GROUND - 30, GROUND):
                for x in range(ox - 16, ox + 17):
                    dx, dy = (x - ox) / 16, (y - (GROUND - 22)) / 10
                    if dx * dx + dy * dy <= 1 and rnd.random() < 0.9:
                        s.put(x, y, leaf_d if dy > 0.2 else leaf)
            for x in range(ox - 12, ox + 13, 4):
                for y in range(GROUND - 16, GROUND - 16 + rnd.randint(4, 9)):
                    s.put(x, y, moss)
            s.rect(ox - 1, GROUND - 12, 3, 12, trunk)
    s.outline()
    s.save("flappy_city_gnv", preview)


# ----------------------------------------------------------------------------- Seattle
def sea(preview):
    s = Sky()
    rnd = random.Random(4)
    mount, mount_s = rgb("#5a6aa8"), rgb("#46528c")
    needle, needle_l, needle_d = rgb("#c8cce0"), rgb("#f0f0f8"), rgb("#8a90b0")
    halo = rgb("#f8a040")
    # Mount Rainier far behind (one wide snowy mountain per 256 px).
    for base in (0, 256):
        peak_x = base + 180
        for x in range(base, base + 256):
            d = abs(x - peak_x)
            top = int(GROUND - 70 + d * 0.55 + 4 * math.sin(x / 9))
            for y in range(max(top, 0), GROUND):
                col = mount if x < peak_x else mount_s
                if y < GROUND - 70 + 18 + 4 * math.sin(x / 5) and d < 30:
                    col = SNOW if x < peak_x else SNOW_S
                s.put(x, y, col)
    skyline_filler(s, rnd, [(36, 70), (292, 326)], heights=(18, 48), widths=(10, 20))
    for base in (36, 292):
        nx = base + 17
        # Legs: narrow at the waist, wider at the ground and under the saucer.
        for y in range(GROUND - 66, GROUND):
            t = (y - (GROUND - 66)) / 66
            half = int(2 + 5 * abs(t - 0.3) ** 1.3 * 2.2)
            s.put(nx - half, y, needle)
            s.put(nx + half, y, needle_d)
            s.put(nx, y, needle if y % 6 else needle_l)
        # The saucer with its lit band, then the roof and the spire.
        for i in range(8):
            half = 12 - abs(i - 3) * (1 if i < 3 else 2)
            for x in range(nx - half, nx + half + 1):
                s.put(x, GROUND - 74 + i, needle_l if i < 3 else needle if i != 4 else halo)
        for i in range(5):
            for x in range(nx - 6 + i, nx + 7 - i):
                s.put(x, GROUND - 78 + i, needle_d)
        for y in range(GROUND - 92, GROUND - 78):
            s.put(nx, y, needle_l)
        s.put(nx, GROUND - 93, rgb("#f05050"))
    s.outline()
    s.save("flappy_city_sea", preview)


# ----------------------------------------------------------------------------- Bay Area
def sf(preview):
    s = Sky()
    hill, hill_d = rgb("#2e4a5a"), rgb("#223a48")
    tree = rgb("#2a5a48")
    red, red_d = rgb("#e05a30"), rgb("#a03a20")
    fog, fog_s = rgb("#a8b0d0"), rgb("#8890b8")
    ochre, ochre_d = rgb("#d8a070"), rgb("#a87048")
    water, water_l = rgb("#1c2c58"), rgb("#3a5090")
    light = rgb("#ff4848")
    sea = GROUND - 14             # the bay starts here
    deck = GROUND - 30            # the bridge's roadway
    tower_top = GROUND - 88

    def fog_bank(x0, x1, y, rnd):
        """A soft roll of fog: puffy on top, flat underneath."""
        for x in range(x0, x1):
            t = (x - x0) / (x1 - x0)
            h = int(2 + 5 * math.sin(math.pi * t) + 1.5 * math.sin(x / 3.1) + rnd.random())
            for yy in range(y - h, y + 2):
                s.put(x, yy, fog if yy < y - 1 or (x + yy) % 3 else fog_s)

    # ---- far away: the East Bay hills, low, all along; Twin Peaks with Sutro Tower on the San Francisco side
    for x in range(W):
        top = sea - 7 + 3 * math.sin(x / 23) + 2 * math.sin(x / 7)
        for y in range(int(top), sea):
            s.put(x, y, hill_d)
    for base in (0, 256):
        for x in range(base + 196, base + 252):
            d1, d2 = abs(x - (base + 216)), abs(x - (base + 236))
            top = sea - max(0, 34 - d1 * 1.3, 30 - d2 * 1.4, 18 - abs(x - (base + 226)) * 0.3)
            for y in range(int(top), sea):
                s.put(x, y, hill_d if x > base + 226 else hill)
        # Sutro Tower: three legs that lean in to a waist, then splay out into three masts (red and white).
        sx, foot, h = base + 226, sea - 24, 70
        waist = foot - int(h * 0.62)
        top = foot - h

        def band(y):
            return red if ((foot - y) // 6) % 2 == 0 else SNOW

        for y in range(top, foot + 1):
            if y >= waist:
                u = (foot - y) / (foot - waist)
                half = round(9 - 6 * u)
            else:
                u = (waist - y) / (waist - top)
                half = round(3 + 4 * u)
            s.put(sx - half, y, band(y))
            s.put(sx + half, y, band(y))
            s.put(sx, y, band(y))
        for y, half in ((foot - int(h * 0.3), 6), (waist, 4), (waist - 1, 4), (top + 12, 6)):
            for x in range(sx - half, sx + half + 1):
                s.put(x, y, red)
        for x in (sx - 7, sx, sx + 7):
            s.put(x, top - 1, band(top))
            s.put(x, top - 2, light)
        fog_bank(base + 198, base + 252, foot + 3, random.Random(base + 9))

    # ---- the bay
    for x in range(W):
        for y in range(sea, GROUND + 26):
            ripple = y % 3 == 1 and (x * 7 + y * 13) % 23 < 4
            s.put(x, y, water_l if ripple else water)

    for base in (0, 256):
        # ---- the Marin Headlands (left) and the Presidio (right): the bridge runs from one to the other
        for x in range(base - 16, base + 52):
            d = x - (base + 8)
            top = sea - 48 + (d * 1.15 if d > 0 else -d * 2.0) + 1.5 * math.sin(x / 2.3)
            top = min(top, sea)
            for y in range(int(top), GROUND + 26):
                s.put(x, y, hill if x < base + 10 else hill_d)
        fog_bank(base - 8, base + 34, sea - 40, random.Random(base + 1))
        for x in range(base + 168, base + 214):
            top = sea - 10 - min(x - (base + 168), 20) * 0.45 + 1.2 * math.sin(x / 1.7)
            for y in range(int(top), sea + 2):
                s.put(x, y, tree if (x // 3 + y // 2) % 4 else hill_d)

        # ---- the Golden Gate Bridge
        t1, t2 = base + 54, base + 150          # the two towers
        a1, a2 = base + 26, base + 178          # where the cables come down (the anchorages)
        # the roadway, from land to land: red on top, a dark truss with a red lattice below
        for x in range(base + 14, base + 192):
            s.put(x, deck, red)
            s.put(x, deck + 1, red_d)
            s.put(x, deck + 2, red_d if x % 4 else red)
            s.put(x, deck + 3, red_d if x % 4 in (1, 2) else OUT_C)
        for px in (base + 20, base + 36, base + 166, base + 182):      # approach piers on land
            s.rect(px - 1, deck + 4, 3, sea - deck - 3, red_d)
        # the towers: stepped Art Deco columns on stone piers, with crossbars and a light on top
        for tx in (t1, t2):
            s.rect(tx - 5, sea - 3, 11, 5, fog_s)
            for y in range(tower_top, sea - 3):
                up = (sea - y) / (sea - tower_top)
                half = 3 if up < 0.45 else 2 if up < 0.8 else 2
                lean = 0 if up < 0.8 else 1
                for x in range(tx - half + lean, tx + half + 1 - lean):
                    s.put(x, y, red if x <= tx else red_d)
                s.put(tx + half - lean, y, red_d)
            for y in (tower_top + 4, tower_top + 16, tower_top + 30, tower_top + 44):
                s.rect(tx - 3, y, 7, 2, red_d)
                s.put(tx, y + 3, OUT_C)
                s.put(tx, y + 4, OUT_C)
            s.rect(tx - 2, tower_top - 1, 5, 1, red_d)
            s.put(tx, tower_top - 2, light)
        # the main cable, hanging between the towers, with suspender ropes every 3 px
        ctop = tower_top + 2
        for x in range(t1, t2 + 1):
            t = (x - t1) / (t2 - t1)
            y = ctop + (deck - 4 - ctop) * 4 * t * (1 - t)
            s.put(x, y, red)
            s.put(x, y + 1, red_d)
            if (x - t1) % 3 == 0 and 0 < x - t1 < t2 - t1:
                for yy in range(int(y) + 2, deck):
                    s.put(x, yy, red_d)
        # the side spans: from the tower tops down to the anchorages
        for xa, xb in ((a1, t1), (t2, a2)):
            for x in range(xa, xb + 1):
                t = (x - xa) / (xb - xa)
                if xa == a1:
                    y = deck - 2 + (ctop - deck + 2) * t ** 1.4
                else:
                    y = ctop + (deck - 2 - ctop) * t ** 0.71
                s.put(x, y, red)
                s.put(x, y + 1, red_d)
                if (x - xa) % 3 == 0:
                    for yy in range(int(y) + 2, deck):
                        s.put(x, yy, red_d)
            ax = xa if xa == a1 else xb
            s.rect(ax - 2, deck - 3, 5, 3, fog_s)                     # the anchorage block

        # ---- the Palace of Fine Arts by its lagoon: a domed rotunda on paired columns, colonnades curving away
        px, ground = base + 202, GROUND - 6
        for x in range(base + 160, base + 256):                      # the shore it stands on, all the way to Marin
            slope = max(0, (base + 170) - x)
            for y in range(sea - 2 + slope, GROUND + 26):
                s.put(x, y, tree if y < sea + 1 or (x * 3 + y) % 9 else hill_d)
        for y in range(ground, GROUND + 1):                          # the lagoon
            for x in range(px - 32 + (y - ground), px + 33 - (y - ground)):
                s.put(x, y, water_l if y == ground or (y % 2 == 0 and (x * 3 + y) % 11 < 5) else water)

        def colonnade(x0, x1, h0, h1):
            step = 1 if x1 > x0 else -1
            for i, x in enumerate(range(x0, x1, step)):
                t = i / abs(x1 - x0)
                hh = round(h0 + (h1 - h0) * t)
                if i % 3 == 0:
                    for y in range(ground - hh, ground):
                        s.put(x, y, ochre if step < 0 else ochre_d)
                s.put(x, ground - hh - 1, ochre)
                s.put(x, ground - hh - 2, ochre_d)
                if i % 6 == 0:                                       # the planter boxes on top
                    s.rect(x - 1 if step < 0 else x, ground - hh - 4, 2, 2, ochre)

        colonnade(px - 13, px - 31, 14, 9)
        colonnade(px + 13, px + 29, 14, 9)
        # the rotunda: a big arch in the middle, narrower ones on the slanted faces
        s.rect(px - 12, ground - 20, 25, 20, ochre)
        s.rect(px + 7, ground - 20, 6, 20, ochre_d)
        for ax, aw in ((px - 4, 9), (px - 10, 3), (px + 8, 3)):
            for y in range(ground - 15, ground):
                for x in range(ax, ax + aw):
                    r = (x - ax - (aw - 1) / 2) / (aw / 2)
                    if y > ground - 15 + 3 * (1 - math.sqrt(max(0.0, 1 - r * r))) * (aw > 3) or aw == 3:
                        s.put(x, y, OUT_C)
        for cx in (px - 12, px - 6, px + 5, px + 11):                # paired columns
            s.put(cx + 1, ground - 1, ochre_d)
        s.rect(px - 13, ground - 22, 27, 2, ochre)                   # the cornice
        s.rect(px - 13, ground - 20, 27, 1, ochre_d)
        for cx in (px - 13, px + 12):                                # corner planters
            s.rect(cx, ground - 25, 2, 3, ochre_d)
        s.rect(px - 9, ground - 27, 19, 5, ochre)                    # the drum, with panels
        for x in range(px - 8, px + 9, 3):
            s.put(x, ground - 25, ochre_d)
        s.rect(px + 6, ground - 27, 4, 5, ochre_d)
        for i in range(12):                                          # the dome, with ribs
            half = int(9.5 * math.sqrt(max(0.0, 1 - ((12 - i) / 12.5) ** 2)))
            for x in range(px - half, px + half + 1):
                col = ochre_d if x > px + half // 3 or (x - px) % 4 == 0 and i > 3 else ochre
                s.put(x, ground - 39 + i, col)
        s.rect(px - 1, ground - 42, 3, 3, ochre_d)
        for y in range(1, 6):                                        # its reflection in the lagoon
            for x in range(px - 12, px + 13):
                src = s.get(x, ground - y)
                if src in (ochre, ochre_d) and (x + y) % 2:
                    s.put(x, ground + y - 1, ochre_d)
    s.outline()
    s.save("flappy_city_sf", preview)


# ----------------------------------------------------------------------------- Moorestown, New Jersey
def mtn(preview):
    s = Sky()
    rnd = random.Random(6)
    brick, brick_d = rgb("#a84838"), rgb("#7a3028")
    white, white_d = rgb("#e8e8f0"), rgb("#a8a8c0")
    tree, tree_d = rgb("#2e7a40"), rgb("#1e5a30")
    bulbs = [rgb("#f05050"), WIN, rgb("#60a0f8")]
    x = 0
    while x < W:
        local = x % 256
        if 92 <= local < 168:                               # leave room for the church and the big tree
            x = (x // 256) * 256 + 168
            continue
        # Colonial brick houses along Main Street: white trim, shutters, a fanlight door, a wreath.
        w = rnd.choice([30, 34, 38])
        h = rnd.choice([22, 26, 30])
        top = GROUND - h
        s.rect(x, top, w, h + 26, brick)
        s.rect(x + w - 3, top, 3, h + 26, brick_d)
        for i in range(8):                                  # roof with snow
            inset = i
            s.rect(x - 1 + inset, top - 1 - i, w + 2 - 2 * inset, 1, SNOW if i > 0 else white_d)
        s.rect(x, top, w, 1, white)
        for wy in range(top + 4, GROUND - 6, 9):
            for wx in range(x + 4, x + w - 6, 9):
                s.rect(wx - 1, wy, 1, 5, OUT_C)              # shutters
                s.rect(wx + 4, wy, 1, 5, OUT_C)
                s.rect(wx, wy, 4, 5, WIN if rnd.random() < 0.8 else WIN_W)
        dx = x + w // 2 - 2
        s.rect(dx, GROUND - 7, 5, 7, white)
        s.rect(dx + 1, GROUND - 6, 3, 6, OUT_C)
        s.put(dx + 2, GROUND - 4, tree)                     # wreath on the door
        x += w + rnd.choice([2, 4])
    for base in (0, 256):
        # The white church with its tall steeple.
        cx = base + 110
        s.rect(cx - 12, GROUND - 26, 24, 26 + 26, white)
        s.rect(cx + 8, GROUND - 26, 4, 26 + 26, white_d)
        for i in range(10):
            s.rect(cx - 13 + i, GROUND - 27 - i, 26 - 2 * i, 1, SNOW if i else white_d)
        s.rect(cx - 4, GROUND - 52, 8, 16, white)
        s.rect(cx + 2, GROUND - 52, 2, 16, white_d)
        s.rect(cx - 2, GROUND - 48, 4, 5, WIN)               # the bell window
        for i in range(16):
            half = max(0, 4 - i // 4)
            s.rect(cx - half, GROUND - 53 - i, 2 * half + 1, 1, white if i % 4 else white_d)
        s.rect(cx, GROUND - 72, 1, 4, WIN)
        for wy in (GROUND - 20, GROUND - 12):
            s.rect(cx - 8, wy, 3, 5, WIN)
            s.rect(cx + 5, wy, 3, 5, WIN)
        # The big town Christmas tree, all lit up.
        tx = base + 148
        for i in range(52):
            half = 1 + i * 13 // 52
            if i % 13 > 10:
                half -= 2
            s.rect(tx - half, GROUND - 56 + i, 2 * half + 1, 1, tree if (i // 3) % 3 else tree_d)
        for i in range(6, 52, 5):
            half = 1 + i * 13 // 52
            for k, lx in enumerate(range(tx - half + 1, tx + half, 3)):
                s.put(lx, GROUND - 56 + i + (k % 2), bulbs[(k + i) % 3])
        s.rect(tx - 1, GROUND - 59, 3, 3, WIN)
        s.rect(tx - 2, GROUND - 4, 5, 4, brick_d)
    s.outline()
    s.save("flappy_city_mtn", preview)


# ----------------------------------------------------------------------------- Madison, Wisconsin
def msn(preview):
    s = Sky()
    rnd = random.Random(7)
    white, white_d = rgb("#f0f0f8"), rgb("#a0a4c8")
    gold = rgb("#f0c040")
    ice, ice_d = rgb("#a8bce8"), rgb("#7890c8")
    shanties = [rgb("#c84040"), rgb("#3a8a4a")]
    lake = GROUND - 11            # the frozen lake in front starts here
    # Downtown on the isthmus: nothing is allowed to be taller than the Capitol.
    skyline_filler(s, rnd, [(58, 142), (314, 398)], heights=(12, 34), widths=(12, 22))
    for base in (0, 256):
        cx = base + 100
        # ---- the State Capitol: wings with porticoes, a ring of columns, a tall white dome, a gold statue
        wing_top = GROUND - 26
        s.rect(cx - 38, wing_top, 77, 26 + 26, white)
        s.rect(cx + 30, wing_top, 9, 26 + 26, white_d)
        s.rect(cx - 38, wing_top, 77, 1, white_d)
        for wy in range(wing_top + 4, GROUND, 6):                     # rows of lit windows
            for wx in range(cx - 35, cx + 36, 4):
                if abs(wx - cx) > 10:
                    s.rect(wx, wy, 2, 3, WIN if rnd.random() < 0.8 else WIN_W)
        for px in (cx - 38, cx + 31):                                 # end pavilions
            s.rect(px, wing_top - 3, 8, 3, white)
        # the portico: columns under a triangular pediment
        for x in range(cx - 10, cx + 11, 3):
            s.rect(x, wing_top + 2, 1, GROUND - wing_top, white_d)
        s.rect(cx - 11, wing_top, 23, 2, white)
        for i in range(6):
            s.rect(cx - 11 + 2 * i, wing_top - 1 - i, 23 - 4 * i, 1, white if i else white_d)
        # the square base of the dome, then the drum with its ring of columns
        s.rect(cx - 17, GROUND - 36, 35, 10, white)
        s.rect(cx + 12, GROUND - 36, 6, 10, white_d)
        s.rect(cx - 14, GROUND - 52, 29, 16, OUT_C)
        for x in range(cx - 14, cx + 15, 3):
            s.rect(x, GROUND - 52, 2, 16, white if x < cx + 8 else white_d)
        for x in range(cx - 12, cx + 13, 6):
            s.rect(x, GROUND - 47, 1, 6, WIN)
        s.rect(cx - 15, GROUND - 53, 31, 2, white)
        s.rect(cx - 13, GROUND - 57, 27, 4, white)                    # the attic band
        s.rect(cx + 9, GROUND - 57, 5, 4, white_d)
        # the dome: a bit taller than a half circle, with ribs
        dome_h = 18
        for i in range(dome_h):
            half = int(12.5 * math.sqrt(max(0.0, 1 - ((dome_h - i) / (dome_h + 0.5)) ** 2)))
            for x in range(cx - half, cx + half + 1):
                rib = (x - cx) % 4 == 0 and i > 4
                s.put(x, GROUND - 57 - dome_h + i, white_d if x > cx + half // 2 or rib else white)
        # the lantern and the gold statue on top
        lantern = GROUND - 57 - dome_h
        s.rect(cx - 3, lantern - 5, 7, 5, white)
        s.put(cx - 1, lantern - 3, WIN)
        s.put(cx + 1, lantern - 3, WIN)
        s.rect(cx - 2, lantern - 6, 5, 1, white_d)
        s.rect(cx, lantern - 11, 1, 5, gold)
        s.put(cx - 1, lantern - 9, gold)
        s.put(cx + 1, lantern - 10, gold)
        s.put(cx + 1, lantern - 11, gold)

        # ---- Monona Terrace on the lakeshore: a long low curve of white arches
        mx = base + 176
        for x in range(mx, mx + 56):
            t = (x - mx) / 56
            top = lake - 10 + int(3 * math.sin(math.pi * t))
            for y in range(top, lake + 1):
                s.put(x, y, white if x < mx + 48 else white_d)
        for ax in range(mx + 3, mx + 52, 6):
            for y in range(lake - 6, lake):
                for x in range(ax, ax + 4):
                    if y > lake - 6 or x in (ax + 1, ax + 2):
                        s.put(x, y, WIN)
        for x in (mx + 14, mx + 28, mx + 42):                         # the little domes on its roof garden
            s.rect(x - 1, lake - 12, 3, 2, white_d)

    # ---- the frozen lake, with snow drifts and ice fishing shanties
    for x in range(W):
        for y in range(lake, GROUND + 26):
            s.put(x, y, ice_d if (y - lake) % 4 == 2 and (x * 5 + y) % 17 < 6 else ice)
        if math.sin(x / 9) + math.sin(x / 4.3) > 1.2:
            s.put(x, lake, SNOW)
            s.put(x, lake + 1, SNOW)
    for k, hx in enumerate((22, 70, 150, 236, 290, 340, 420, 470)):
        hy = lake + 4 + (k * 3) % 5
        col = shanties[k % 2]
        s.rect(hx, hy - 5, 7, 5, col)
        s.rect(hx - 1, hy - 6, 9, 1, SNOW)
        s.rect(hx + 2, hy - 3, 2, 2, WIN)
        s.put(hx + 5, hy - 7, SNOW_S)                                 # a little chimney pipe
        s.put(hx + 5, hy - 8, SNOW_S)
    s.outline()
    s.save("flappy_city_msn", preview)


# ----------------------------------------------------------------------------- candy cane
def candy(preview):
    red, white, out = rgb("#e83838"), rgb("#f8f8f8"), rgb("#401828")
    c = Canvas(16, 16)
    # the hook
    for ang in range(0, 181, 6):
        for r in (3, 4):
            x = 8 + r * math.cos(math.radians(180 + ang))
            y = 5 + r * math.sin(math.radians(180 + ang))
            c.set(int(round(x)), int(round(y)), red if (ang // 30) % 2 else white)
    for y in range(5, 15):
        for x in (4, 5):
            c.set(x, y, red if ((y + x) // 2) % 2 else white)
    marks = [(x, y) for y in range(16) for x in range(16) if c.get(x, y) is None and
             any(c.get(x + dx, y + dy) not in (None, out) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
    for x, y in marks:
        c.set(x, y, out)
    c.save_bmp(os.path.join(OUT, "flappy_candy.bmp"), bpp=4)
    write_json(os.path.join(OUT, "flappy_candy.json"), '{\n    "type": "sprite",\n    "height": 16\n}')
    if preview:
        save_png(os.path.join(preview, "flappy_candy.png"), c, scale=6)


def main():
    preview = sys.argv[1] if len(sys.argv) > 1 else None
    stl(preview)
    gnv(preview)
    sea(preview)
    sf(preview)
    mtn(preview)
    msn(preview)
    candy(preview)
    print("Wrote the Jingle Flap cities to", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
