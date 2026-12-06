"""The far-away skylines of Jingle Flap's world tour, and the candy cane pickup (decision 0070).

  flappy_city_stl   St. Louis: the Gateway Arch over the old courthouse, downtown, a riverboat, the Eads Bridge
  flappy_city_gnv   Gainesville: the brick tower, palms wrapped in lights, mossy oaks, the old theatre
  flappy_city_sea   Seattle: the Space Needle, Mount Rainier, downtown, a ferry, the big wheel on the pier
  flappy_city_sf    Bay Area: the Golden Gate Bridge, the Palace of Fine Arts, downtown, Sutro Tower in the fog
  flappy_city_mtn   Moorestown, New Jersey: colonial Main Street, a white church, the town tree, the town hall
  flappy_city_msn   Madison, Wisconsin: the State Capitol, Monona Terrace, the frozen lake, a dairy farm
  flappy_city_wlf   West Lafayette, Indiana: the campus: bell tower, fountain, brick halls, gateway arch
  flappy_candy      16x16 candy cane (bonus pickup)

Each skyline is 512x256 and wraps. The screen shows rows 34..193 (GROUND_SHIFT in flappy.cpp); the near rooftops
cover rows 182 and down, so everything stands on row 182 (GROUND) and can go up to about row 88.

How a city is built, back to front:
  1. far    a soft, hazy layer close to the sky's own blue (hills, mountain, distant woods or towers), no gaps
  2. mid    a row of varied buildings or trees that touch each other, dark, with small warm windows
  3. front  the landmarks (each with a thin dark contour), street lights, Christmas trees, the snowy ground
Everything stays darker and calmer than the chimneys, the clouds and the reindeer.

The main landmark is centred on x = 86 and again on 342, so it's on screen when a city starts (CITY_START_X and
CITY_ENTER_X in flappy.cpp); two other sights stand between (about 130-256 and 386-512).

Colours: any 8x8 tile can use one palette of 15 colours, so a city may have more than 15 in all. save()
sorts the tiles into PALETTES palettes itself (Butano's bpp_4_auto made 9-11 of them: too many); the odd pixel whose
colour isn't in its tile's palette gets the closest one.
Tiles: at most MAX_TILES different ones per city (checked here), for the GBA's BG memory.
Run:  python3 tools/art/make_flappy_cities.py [preview folder]
"""
import math
import os
import random
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
from canvas import Canvas, rgb, write_json, save_png  # noqa: E402

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "flappy")
BG_JSON = '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_4_manual",\n    "colors_count": %d\n}'
W = 512
GROUND = 182          # the near rooftops cover everything below this row
MAX_TILES = 480
PALETTES = 4
LANDMARKS = (86, 342)

# The night: the farther away, the closer to the sky's blue.
INK = rgb("#10122c")
FAR, FAR_L = rgb("#303c78"), rgb("#40508c")
FAR_WIN = rgb("#887c88")
MID, MID_L, MID_S = rgb("#282c5c"), rgb("#383e74"), rgb("#1c2048")
PANE = rgb("#3c4880")
WIN, WIN_W = rgb("#f0c868"), rgb("#b87c50")
SNOW, SNOW_S = rgb("#a8b4e0"), rgb("#6c7ab4")
STONE, STONE_S = rgb("#c4c0cc"), rgb("#8480a0")
BRICK, BRICK_S, BRICK_L = rgb("#743840"), rgb("#4c2838"), rgb("#94504c")
PINE, PINE_S = rgb("#1c4848"), rgb("#143438")
RED, GREEN, BLUE = rgb("#d85050"), rgb("#58b070"), rgb("#68a0e0")
BULBS = (RED, WIN, GREEN, BLUE)


class Sky:
    """A wrapping canvas with helpers. `y` values are canvas rows; heights are measured up from GROUND."""

    def __init__(self):
        self.c = Canvas(W, 256)
        self.stack = []

    def put(self, x, y, col):
        self.c.set(int(x) % W, int(y), col)

    def get(self, x, y):
        return self.c.get(int(x) % W, int(y))

    def rect(self, x, y, w, h, col):
        for yy in range(int(y), int(y) + int(h)):
            for xx in range(int(x), int(x) + int(w)):
                self.put(xx, yy, col)

    def line(self, x0, y0, x1, y1, col):
        n = int(max(abs(x1 - x0), abs(y1 - y0), 1))
        for i in range(n + 1):
            self.put(round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), col)

    def begin(self):
        """Draw what follows on its own layer; end() puts it on the picture with a dark contour."""
        self.stack.append(self.c)
        self.c = Canvas(W, 256)

    def end(self, contour=INK):
        top, self.c = self.c, self.stack.pop()
        for y in range(60, 256):
            for x in range(W):
                col = top.get(x, y)
                if col is not None:
                    self.c.set(x, y, col)
                elif contour and any(top.get((x + dx) % W, y + dy) is not None
                                     for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= y + dy < 256):
                    self.c.set(x, y, contour)

    # ---- shapes
    def ridge(self, height, col, edge=None, base=GROUND):
        """A continuous far layer: height(x) pixels above `base` all the way round (make it wrap at 512)."""
        for x in range(W):
            top = round(base - height(x))
            for y in range(top, base):
                self.put(x, y, edge if edge and y == top else col)

    def dome(self, cx, base, half, h, light, dark, rib=0):
        for i in range(h):
            r = round(half * math.sqrt(max(0.0, 1 - ((i + 0.3) / h) ** 2)))
            for x in range(cx - r, cx + r + 1):
                ribbed = rib and (x - cx) % rib == 0 and 1 < i < h - 2
                self.put(x, base - 1 - i, dark if x > cx + r * 0.35 or ribbed else light)

    def pediment(self, cx, base, half, light, dark, steep=2):
        i = 0
        while half - steep * i >= 0:
            r = half - steep * i
            self.rect(cx - r, base - 1 - i, 2 * r + 1, 1, light)
            if r > 4 and i:
                self.rect(cx - r + 3, base - 1 - i, 2 * r - 5, 1, dark)
            i += 1
        return i

    def hip_roof(self, x, w, base, h, col, shade, inset=1.0, snow=True):
        """A hipped or gabled roof. Snow lies on the top half, the roof shows along the eaves."""
        for i in range(h):
            a = round(i * inset)
            if w - 2 * a <= 0:
                break
            for xx in range(x + a, x + w - a):
                c = col if xx < x + w * 0.7 else shade
                if snow and i >= h * 0.4 + (1 if (xx // 3) % 3 == 0 else 0):
                    c = SNOW if xx < x + w * 0.7 else SNOW_S
                self.put(xx, base - 1 - i, c)

    def conifer(self, x, h, base=GROUND, snow=True, col=PINE, shade=PINE_S):
        for i in range(h):
            r = max(0, round((i % 5) * 0.5 + i * 0.22))
            for xx in range(x - r, x + r + 1):
                lit = snow and xx < x and i % 5 in (3, 4) and xx < x - r + 2
                self.put(xx, base - h + i, SNOW_S if lit else col if xx <= x else shade)

    def xmas_tree(self, x, h, base=GROUND):
        """A lit Christmas tree with a gold star."""
        self.begin()
        for i in range(h):
            r = round(1 + i * 0.30 - (1.5 if i % 7 > 5 else 0))
            for xx in range(x - r, x + r + 1):
                self.put(xx, base - 2 - h + i, PINE if xx <= x + r // 3 else PINE_S)
        for i in range(3, h, 4):
            r = round(1 + i * 0.30) - 1
            for k, xx in enumerate(range(x - r + (i // 4) % 2, x + r + 1, 4)):
                self.put(xx, base - 2 - h + i + (k % 2), BULBS[(k + i // 4) % 4])
        self.rect(x - 1, base - 2, 3, 2, BRICK_S)
        self.end()
        self.rect(x - 1, base - 4 - h, 3, 1, WIN)
        self.rect(x, base - 5 - h, 1, 4, WIN)

    def lamp(self, x, h=13, base=GROUND, wreath=True):
        self.rect(x, base - h, 1, h, INK)
        self.rect(x - 1, base - h - 2, 3, 2, WIN)
        self.put(x, base - h - 3, SNOW)
        if wreath:
            self.put(x - 1, base - h + 3, GREEN)
            self.put(x + 1, base - h + 3, GREEN)
            self.put(x, base - h + 2, GREEN)
            self.put(x, base - h + 4, RED)

    def lights(self, x0, y0, x1, y1, sag=4, step=3, cols=BULBS):
        """A string of Christmas lights."""
        for x in range(x0, x1 + 1):
            t = (x - x0) / (x1 - x0)
            y = round(y0 + (y1 - y0) * t + sag * 4 * t * (1 - t))
            self.put(x, y, cols[((x - x0) // step) % len(cols)] if (x - x0) % step == 0 else INK)

    def tower(self, x, w, h, rnd, roof="flat", wins="grid", tone=(MID, MID_L, MID_S), lit=0.45, base=GROUND):
        """A downtown building: a lit left edge, a shaded side, small windows and one of many roofs."""
        wall, light, shade = tone
        top = base - h
        side = max(2, w // 4)
        self.rect(x, top, w, h, wall)
        self.rect(x + w - side, top, side, h, shade)
        self.rect(x, top, 1, h, light)
        if wins == "grid":
            for wy in range(top + 4, base - 2, 4):
                for wx in range(x + 2, x + w - 1, 3):
                    r = rnd.random()
                    self.rect(wx, wy, 1, 2, WIN if r < lit * 0.6 else WIN_W if r < lit else
                              PANE if wx < x + w - side else wall)
        elif wins == "bands":
            for wy in range(top + 4, base - 2, 3):
                start, stop = x + 2, x + w - side
                for wx in range(start, stop):
                    self.put(wx, wy, PANE)
                if rnd.random() < lit:
                    a = rnd.randint(start, max(start, stop - 4))
                    self.rect(a, wy, min(stop - a, rnd.randint(2, 6)), 1, WIN if rnd.random() < 0.5 else WIN_W)
        elif wins == "strips":
            for wx in range(x + 2, x + w - side, 2):
                for wy in range(top + 3, base - 2):
                    self.put(wx, wy, PANE if wy % 5 else wall)
                for _ in range(1 + h // 16):
                    if rnd.random() < lit:
                        self.rect(wx, rnd.randint(top + 4, base - 5), 1, 2, WIN if rnd.random() < 0.5 else WIN_W)
        elif wins == "pairs":
            for wy in range(top + 4, base - 3, 6):
                for wx in range(x + 2, x + w - 3, 5):
                    c = WIN if rnd.random() < lit else WIN_W if rnd.random() < 0.3 else PANE
                    self.rect(wx, wy, 2, 3, c)
        cx = x + w // 2
        if roof in ("flat", "tank", "antenna", "garland"):
            self.rect(x, top, w, 1, SNOW)
            self.rect(x + w - side, top, side, 1, SNOW_S)
        if roof == "garland":
            for k, xx in enumerate(range(x, x + w, 2)):
                self.put(xx, top + 2, BULBS[(k // 1) % 4])
        elif roof == "tank":                                 # a wooden water tank on legs
            self.rect(cx - 3, top - 2, 1, 2, shade)
            self.rect(cx + 1, top - 2, 1, 2, shade)
            self.rect(cx - 3, top - 6, 5, 4, wall)
            self.rect(cx + 1, top - 6, 1, 4, shade)
            self.rect(cx - 3, top - 7, 5, 1, SNOW_S)
            self.put(cx - 1, top - 8, SNOW_S)
        elif roof == "antenna":
            self.rect(x + 3, top - 3, w - 6, 3, wall)
            self.rect(x + 3, top - 4, w - 6, 1, SNOW_S)
            self.rect(cx, top - 13, 1, 9, light)
            self.put(cx, top - 14, RED)
        elif roof == "steps":                                # an Art Deco crown
            for k in (1, 2, 3):
                ww = w - 4 * k
                if ww < 2:
                    break
                self.rect(x + 2 * k, top - 4 * k, ww, 4, wall)
                self.rect(x + 2 * k + ww - max(1, ww // 4), top - 4 * k, max(1, ww // 4), 4, shade)
                self.rect(x + 2 * k, top - 4 * k, ww, 1, SNOW)
            self.rect(x, top, 2, 1, SNOW)
            self.rect(x + w - 2, top, 2, 1, SNOW_S)
        elif roof == "slant":
            for i in range(w // 2):
                self.rect(x + 2 * i, top - 1 - i, w - 2 * i, 1, wall)
                self.rect(x + 2 * i, top - 1 - i, 2, 1, SNOW)
        elif roof == "peak":
            for i in range(w // 2 + 1):
                self.rect(x + i, top - 1 - i, w - 2 * i, 1, SNOW_S)
                self.rect(x + i, top - 1 - i, max(1, (w - 2 * i) // 2), 1, SNOW)
        elif roof == "round":
            for i in range(5):
                r = round((w // 2) * math.sqrt(1 - (i / 5) ** 2))
                self.rect(cx - r, top - 1 - i, 2 * r, 1, SNOW if i > 2 else wall)

    def house(self, x, w, h, rnd, wall=BRICK, shade=BRICK_S, trim=STONE, roof=7, kind="side", lit=0.75, shop=False):
        """A small-town house: sash windows, a wreath on the door, snow on the roof, a chimney, eave lights."""
        top = GROUND - h
        self.begin()
        if kind == "side":
            self.rect(x + w - 7, top - roof - 3, 4, roof + 3, BRICK_S)
            self.rect(x + w - 8, top - roof - 4, 6, 1, SNOW)
            self.hip_roof(x - 1, w + 2, top, roof, MID_L, MID, 0.5)
            if w >= 28:
                for dx in (w // 4, w // 2, w - w // 4):      # dormers
                    self.rect(x + dx - 2, top - 5, 4, 4, trim)
                    self.rect(x + dx - 1, top - 4, 2, 3, WIN if rnd.random() < lit else PANE)
                    self.rect(x + dx - 2, top - 6, 4, 1, SNOW)
        elif kind == "gable":
            r = w // 2
            for i in range(r + 1):
                self.rect(x + i, top - 1 - round(i * 0.8), w - 2 * i, 1, wall)
            for i in range(r + 1):
                yy = top - 2 - round(i * 0.8)
                self.rect(x - 1 + i, yy, 2, 2, SNOW)
                self.rect(x + w - 1 - i, yy, 2, 2, SNOW_S)
            self.rect(x + r - 1, top - 4, 2, 3, WIN)
        else:                                                # a shop front with a cornice
            self.rect(x - 1, top - 2, w + 2, 2, trim)
            self.rect(x - 1, top - 3, w + 2, 1, SNOW)
        self.rect(x, top, w, h, wall)
        self.rect(x + w - 3, top, 3, h, shade)
        self.rect(x, top, w, 1, STONE_S)
        ground_floor = 9
        for wy in range(top + 3, GROUND - ground_floor - 3, 7):
            n = max(2, w // 8)
            for k in range(n):
                wx = x + round((k + 0.5) * w / n) - 1
                self.rect(wx - 1, wy, 4, 4, PANE if wall is not BRICK else BRICK_S)   # shutters
                self.rect(wx, wy, 2, 4, WIN if rnd.random() < lit else PANE)
                self.rect(wx, wy + 4, 2, 1, SNOW_S)
        if shop:
            self.rect(x + 2, GROUND - 7, w - 8, 5, WIN)
            for xx in range(x + 4, x + w - 7, 4):
                self.rect(xx, GROUND - 7, 1, 5, WIN_W)
            self.rect(x + w - 5, GROUND - 7, 3, 7, INK)
            for xx in range(x + 1, x + w - 5):
                self.rect(xx, GROUND - 9, 1, 2, (RED if shop == 1 else GREEN) if (xx // 2) % 2 else STONE)
        else:
            dx = x + w // 2 - 1
            self.rect(dx - 1, GROUND - 8, 5, 8, trim)
            self.rect(dx, GROUND - 7, 3, 7, PINE_S)
            self.put(dx + 1, GROUND - 5, RED)
            for wx in (x + 3, x + w - 6):
                if abs(wx - dx) > 4:
                    self.rect(wx, GROUND - 7, 3, 4, WIN if rnd.random() < lit else WIN_W)
        self.end()
        if rnd.random() < 0.7:
            for k, xx in enumerate(range(x, x + w, 3)):
                self.put(xx, top + 1, BULBS[k % 4])

    def snow_ground(self, h=3):
        """The snowy ground in front, down behind the near rooftops."""
        for x in range(W):
            top = GROUND - h + round(0.8 * math.sin(x * math.tau * 9 / W) + 0.7 * math.sin(x * math.tau * 23 / W))
            for y in range(top, GROUND + 26):
                self.put(x, y, SNOW_S if y < top + 2 else MID_L if y < GROUND + 3 else MID)

    def water(self, top, lights=()):
        """Dark water with a few calm glints; `lights` are columns whose lights shimmer on it."""
        deep, glint = rgb("#1a2250"), rgb("#34427c")
        for x in range(W):
            for y in range(top, GROUND + 26):
                wave = (y - top) % 3 == 1 and (x // 2 * 7 + y * 13) % 32 < 7
                self.put(x, y, glint if y == top or wave else deep)
        for lx, col in lights:
            for y in range(top + 1, GROUND + 2, 2):
                self.rect(lx - (y // 2) % 2, y, 2, 1, col)

    def pack(self):
        """Sort the 8x8 tiles into PALETTES palettes of 15 (k-means). Returns the palettes and each tile's palette."""
        near = {}

        def dist(a, b):
            if (a, b) not in near:
                near[a, b] = sum((p - q) ** 2 for p, q in zip(a, b))
            return near[a, b]

        def cost(tile, pal):
            return sum(n * min(dist(c, p) for p in pal) for c, n in tile if c not in pal)

        def best_15(tiles):
            count = {}
            for t in tiles:
                for c, n in t:
                    count[c] = count.get(c, 0) + n
            pal = sorted(count)
            while len(pal) > 15:                             # drop the colour that is missed least
                pal.remove(min(pal, key=lambda c: count[c] * min(dist(c, o) for o in pal if o != c)))
            return pal

        used = {}
        for ty in range(0, 256, 8):
            for tx in range(0, W, 8):
                count = {}
                for i in range(64):
                    c = self.c.get(tx + i % 8, ty + i // 8)
                    if c is not None:
                        count[c] = count.get(c, 0) + 1
                used[tx, ty] = tuple(sorted(count.items()))
        tiles = [t for t in used.values() if t]
        best = None
        for seed in range(6):
            rnd = random.Random(seed)
            pals = [best_15(rnd.sample(tiles, 6)) for _ in range(PALETTES)]
            for _ in range(12):
                groups = [[] for _ in pals]
                for t in tiles:
                    groups[min(range(PALETTES), key=lambda i: cost(t, pals[i]))].append(t)
                pals = [best_15(g) if g else p for g, p in zip(groups, pals)]
            error = sum(min(cost(t, p) for p in pals) for t in tiles)
            if best is None or error < best[0]:
                best = error, pals
        error, pals = best
        bank = {k: min(range(PALETTES), key=lambda i: cost(t, pals[i])) if t else 0 for k, t in used.items()}
        changed = 0
        for (tx, ty), b in bank.items():
            for i in range(64):
                c = self.c.get(tx + i % 8, ty + i // 8)
                if c is not None and c not in pals[b]:
                    self.c.set(tx + i % 8, ty + i // 8, min(pals[b], key=lambda p: dist(c, p)))
                    changed += 1
        return pals, bank, changed

    def count_tiles(self):
        shapes = set()
        for ty in range(0, 256, 8):
            for tx in range(0, W, 8):
                rows = [tuple(self.c.get(tx + i, ty + j) for i in range(8)) for j in range(8)]
                mirror = [r[::-1] for r in rows]
                shapes.add(min((tuple(t) for t in (rows, rows[::-1], mirror, mirror[::-1])), key=repr))
        return len(shapes)

    def save(self, name, preview=None):
        colours = len(self.c.colors())
        pals, bank, changed = self.pack()
        tiles = self.count_tiles()
        print(f"{name}: {colours} colours ({changed} pixels moved to a close one), about {tiles} tiles")
        assert tiles <= MAX_TILES, f"{name}: {tiles} tiles (max {MAX_TILES})"
        rows = bytearray()
        for y in range(255, -1, -1):
            for x in range(W):
                col, b = self.c.get(x, y), bank[x // 8 * 8, y // 8 * 8]
                rows.append(0 if col is None else b * 16 + 1 + pals[b].index(col))
        table = b""
        for p in pals:
            for c in [(255, 0, 255)] + p + [(0, 0, 0)] * (15 - len(p)):
                table += struct.pack("<BBBB", c[2], c[1], c[0], 0)
        table += bytes(1024 - len(table))
        with open(os.path.join(OUT, name + ".bmp"), "wb") as f:
            f.write(struct.pack("<2sIHHI", b"BM", 54 + 1024 + len(rows), 0, 0, 54 + 1024) +
                    struct.pack("<IiiHHIIiiII", 40, W, 256, 1, 8, 0, len(rows), 2835, 2835, 256, 0) + table + rows)
        write_json(os.path.join(OUT, name + ".json"), BG_JSON % (16 * len(pals)))
        if preview:
            save_png(os.path.join(preview, name + ".png"), self.c, scale=2, background=(40, 48, 104))


def waves(*parts):
    """height(x) made of sines that wrap at 512: base, then (height, cycles, phase)."""
    base, rest = parts[0], parts[1:]
    return lambda x: base + sum(a * math.sin(x * math.tau * n / W + p) for a, n, p in rest)


def woods(s, rnd, lo, hi, col=FAR, edge=None, step=4):
    """A far line of pointed trees, no gaps."""
    for x in range(0, W, step):
        h = rnd.randint(lo, hi)
        for i in range(h):
            r = min(step, i // 2)
            for xx in range(x - r, x + r + 1):
                s.put(xx, GROUND - h + i, edge if edge and xx == x - r and i % 4 else col)


def far_city(s, rnd, lo, hi):
    """Distant blocks in the haze, with a few dim lights."""
    x = 0
    while x < W:
        w = min(W - x, rnd.randint(5, 13))
        h = rnd.randint(lo, hi)
        s.rect(x, GROUND - h, w, h, FAR)
        s.rect(x, GROUND - h, w, 1, FAR_L)
        for _ in range(h // 7):
            s.put(x + rnd.randint(1, w - 1) if w > 1 else x, GROUND - rnd.randint(4, h - 1), FAR_WIN)
        x += w


def downtown(s, rnd, x0, x1, lo, hi, widths=(9, 17)):
    """A row of varied buildings that touch each other from x0 to x1."""
    roofs = ["flat", "tank", "steps", "flat", "slant", "garland", "peak", "antenna", "flat", "round"]
    wins = ["grid", "strips", "bands", "pairs"]
    x, k, last = x0, rnd.randint(0, 9), 0
    while x < x1:
        w = min(rnd.randint(*widths), x1 - x)
        if x1 - x - w < 7:
            w = x1 - x
        h = rnd.randint(lo, hi)
        if abs(h - last) < 5:
            h = h + 7 if h + 7 <= hi else h - 7
        last = h
        s.tower(x, w, h, rnd, roofs[k % 10] if 8 < w < 24 else "flat", wins[(k * 3 + k // 4) % 4],
                (MID, MID_L, MID_S) if k % 2 else (MID_S, MID, INK))
        x += w
        k += 1


def bare_tree(s, x, h, rnd, bulbs=(WIN,), base=GROUND):
    """A bare winter tree with lights wound along its branches."""
    bark = INK
    s.rect(x, base - h // 2, 2, h // 2, bark)

    def branch(x0, y0, ang, n, depth):
        x1, y1 = x0 + n * math.cos(ang), y0 - n * math.sin(ang)
        s.line(x0, y0, x1, y1, bark)
        s.put(x1, y1, bulbs[rnd.randrange(len(bulbs))])
        s.put((x0 + x1) / 2, (y0 + y1) / 2, bulbs[rnd.randrange(len(bulbs))])
        if depth:
            for d in (-0.5, 0.45):
                branch(x1, y1, ang + d + rnd.uniform(-0.15, 0.15), n * 0.72, depth - 1)

    for ang in (0.75, 1.25, 1.75, 2.35):
        branch(x + 0.5, base - h // 2, ang, h * 0.26, 2)


# ----------------------------------------------------------------------------- St. Louis
def arch(s, ax, steel_l, steel, steel_d):
    """The Gateway Arch: a weighted catenary as wide as it is tall (cosh with a = acosh(3.6), the ratio of its
    foot and top sections), thick at the feet and thin at the top. Lit from the left."""
    half_w, height = 41, 94
    a = math.acosh(3.6)
    span = math.cosh(a) - 1
    line = []
    for i in range(-half_w * 16, half_w * 16 + 1):
        x = i / 16
        line.append((x, GROUND + 4 - (height + 4) * (1 - (math.cosh(a * x / half_w) - 1) / span)))
    arc = [0.0]
    for (x0, y0), (x1, y1) in zip(line, line[1:]):
        arc.append(arc[-1] + math.hypot(x1 - x0, y1 - y0))
    total = arc[-1]
    for py in range(GROUND - height - 4, GROUND + 4):
        for px in range(ax - half_w - 6, ax + half_w + 7):
            best, bi = 1e9, 0
            for i in range(0, len(line), 4):
                x, y = line[i]
                d = (ax + x - px) ** 2 + (y - py) ** 2
                if d < best:
                    best, bi = d, i
            x = line[bi][0]
            along = abs(arc[bi] - total / 2) / (total / 2)     # 0 at the top, 1 at the feet
            thick = 3.4 + 6.2 * along ** 1.3
            dist = math.sqrt(best)
            if dist > thick / 2:
                continue
            rx = (px - ax) / half_w
            inner = abs(rx) < 1 and py > GROUND + 4 - (height + 4) * (1 - (math.cosh(a * rx) - 1) / span)
            u = dist / (thick / 2) * (-1 if inner else 1)
            b = 0.6 - 0.35 * max(-1.0, min(1.0, x / half_w)) - 0.35 * u
            s.put(px, py, steel_l if b > 0.78 else steel if b > 0.38 else steel_d)


def stl(preview):
    s = Sky()
    rnd = random.Random(2)
    steel_l, steel, steel_d = rgb("#d4dcf0"), rgb("#98a4c8"), rgb("#5c6898")
    copper, copper_d = rgb("#4c907c"), rgb("#2c6058")
    far_city(s, random.Random(21), 30, 58)
    downtown(s, rnd, 130, 256, 20, 50)
    downtown(s, rnd, 386, 512, 14, 40)
    for ax in LANDMARKS:
        # Downtown through and around the arch, low in the middle to frame the courthouse.
        r2 = random.Random(5)
        for x0, w, h, roof, wins in ((-86, 12, 24, "flat", "pairs"), (-74, 14, 40, "steps", "grid"),
                                     (-60, 11, 28, "tank", "bands"), (-49, 15, 46, "flat", "strips"),
                                     (-34, 13, 30, "garland", "grid"), (-21, 10, 22, "flat", "bands"),
                                     (-11, 22, 15, "flat", "grid"), (11, 11, 24, "peak", "pairs"),
                                     (22, 14, 42, "steps", "strips"), (36, 14, 32, "flat", "grid")):
            s.tower(ax + x0, w, h, r2, roof, wins, (MID, MID_L, MID_S) if x0 % 2 else (MID_S, MID, INK))
        # The old courthouse under the arch: two wings, a columned porch, a green dome on a round drum.
        s.begin()
        s.rect(ax - 19, GROUND - 17, 39, 17, STONE)
        s.rect(ax + 12, GROUND - 17, 8, 17, STONE_S)
        for x in list(range(ax - 17, ax - 8, 3)) + list(range(ax + 9, ax + 18, 3)):
            s.rect(x, GROUND - 13, 1, 4, WIN)
            s.rect(x, GROUND - 7, 1, 3, WIN_W)
        s.rect(ax - 20, GROUND - 18, 41, 1, SNOW)
        s.rect(ax - 7, GROUND - 15, 15, 15, MID_S)
        for x in range(ax - 7, ax + 8, 3):
            s.rect(x, GROUND - 15, 2, 12, STONE)
        s.pediment(ax, GROUND - 15, 8, STONE, STONE_S)
        s.rect(ax - 7, GROUND - 27, 15, 7, STONE)
        for x in range(ax - 6, ax + 8, 3):
            s.rect(x, GROUND - 26, 1, 5, WIN_W)
        s.rect(ax - 8, GROUND - 28, 17, 1, SNOW)
        s.dome(ax, GROUND - 28, 7, 10, copper, copper_d, 3)
        s.rect(ax - 1, GROUND - 42, 3, 4, STONE)
        s.put(ax, GROUND - 40, WIN)
        s.rect(ax, GROUND - 46, 1, 4, STONE_S)
        s.end()
        s.begin()
        arch(s, ax, steel_l, steel, steel_d)
        s.end()
        s.xmas_tree(ax - 27, 17)
        s.xmas_tree(ax + 28, 17)
    # The Eads Bridge: three steel arches on stone piers.
    deck = GROUND - 19
    s.begin()
    for k in range(3):
        x0 = 398 + k * 34
        for x in range(x0, x0 + 35):
            t = (x - x0) / 34
            y = GROUND - 2 - round(13 * 4 * t * (1 - t))
            s.rect(x, y - 1, 1, 2, steel)
            if x % 4 == 0:
                s.rect(x, deck, 1, y - deck, steel_d)
    s.rect(388, deck - 2, 124, 2, STONE_S)
    for k, x in enumerate(range(389, 512, 4)):
        s.put(x, deck - 3, WIN if k % 2 else RED)
    for x in (396, 430, 464, 498):
        s.rect(x, deck, 5, 21, STONE_S)
        s.rect(x, deck, 2, 21, STONE)
        s.rect(x - 1, deck - 3, 7, 1, SNOW)
    s.end()
    # The river, and a riverboat dressed up for Christmas.
    s.water(GROUND - 5, [(x, WIN_W) for x in (54, 118, 150, 182, 214, 310, 374, 410, 446, 478)])
    bx = 178
    s.begin()
    s.rect(bx, GROUND - 6, 50, 5, STONE)
    s.rect(bx + 2, GROUND - 13, 42, 6, STONE)
    s.rect(bx + 5, GROUND - 20, 34, 6, STONE)
    for y, a, b in ((GROUND - 12, 4, 42), (GROUND - 19, 7, 37)):
        for x in range(bx + a, bx + b, 3):
            s.rect(x, y + 1, 2, 3, WIN)
    s.rect(bx + 1, GROUND - 7, 46, 1, RED)
    s.rect(bx + 4, GROUND - 14, 37, 1, RED)
    s.rect(bx + 4, GROUND - 21, 37, 1, SNOW)
    s.rect(bx + 12, GROUND - 25, 7, 4, STONE)
    s.rect(bx + 13, GROUND - 24, 5, 2, WIN)
    for x in (bx + 23, bx + 29):                              # its two black funnels
        s.rect(x, GROUND - 33, 2, 12, MID_L)
        s.rect(x - 1, GROUND - 34, 4, 1, RED)
    for k in range(4):                                       # the paddle wheel
        s.line(bx + 44, GROUND - 2 - k * 4, bx + 53, GROUND - 2 - k * 4, RED)
    for x in (bx + 45, bx + 49, bx + 53):
        s.rect(x, GROUND - 15, 1, 14, BRICK_L)
    s.end()
    s.lights(bx + 1, GROUND - 22, bx + 23, GROUND - 32, 2)
    s.lights(bx + 30, GROUND - 32, bx + 52, GROUND - 16, 2)
    s.save("flappy_city_stl", preview)


# ----------------------------------------------------------------------------- Gainesville
def palm(s, x, h, lean=1, base=GROUND):
    """A palm with its trunk wrapped in Christmas lights."""
    leaf, leaf_d, trunk = rgb("#3c8068"), rgb("#205048"), rgb("#78604c")
    s.begin()
    tx = x
    for i in range(h):
        tx = x + round(lean * 4 * (i / h) ** 2)
        s.rect(tx, base - i, 2, 1, trunk if i % 3 else BRICK_S)
    ty = base - h
    for dx, dy, n in ((-1, -0.5, 13), (1, -0.5, 13), (-1, -0.05, 14), (1, -0.05, 14), (-0.5, -1.0, 11), (0.5, -1.0, 11),
                      (-0.8, 0.4, 10), (0.8, 0.4, 10)):
        for i in range(n):
            xx = tx + 0.5 + dx * i
            yy = ty + dy * i + i * i * 0.065
            s.put(xx, yy, leaf)
            s.put(xx, yy + 1, leaf if i < n // 2 and dy < 0 else leaf_d)
            if i > 2 and i % 2 == 0:
                s.put(xx, yy + 2, leaf_d)
    s.end()
    for i in range(3, h - 2, 4):
        xx = x + round(lean * 4 * (i / h) ** 2)
        s.put(xx, base - i, BULBS[(i // 4) % 4])
        s.put(xx + 1, base - i - 1, BULBS[(i // 4) % 4])


def oak(s, x, w, h, rnd):
    """A wide live oak: round clumps of leaves, hanging moss, a few lights."""
    leaf, leaf_d, leaf_l = rgb("#24504c"), rgb("#183838"), rgb("#34685c")
    moss = rgb("#687c88")
    s.begin()
    s.rect(x - 2, GROUND - h // 2, 4, h // 2, BRICK_S)
    s.line(x, GROUND - h // 3, x - w // 3, GROUND - h // 2 - 3, BRICK_S)
    s.line(x, GROUND - h // 3, x + w // 3, GROUND - h // 2 - 3, BRICK_S)
    for cx, cy, r in ((0.02, 0.86, 0.15), (-0.22, 0.80, 0.16), (0.24, 0.78, 0.17), (-0.06, 0.70, 0.18), (-0.40, 0.62, 0.15),
                      (0.42, 0.60, 0.15), (0.16, 0.62, 0.17), (-0.22, 0.58, 0.17)):
        ox, oy, rx, ry = x + cx * w, GROUND - cy * h, r * w, r * h * 0.95
        for y in range(int(oy - ry), int(oy + ry) + 1):
            for xx in range(int(ox - rx), int(ox + rx) + 1):
                d = ((xx - ox) / rx) ** 2 + ((y - oy) / ry) ** 2
                if d <= 1:
                    up = (y - oy) / ry + 0.4 * (xx - ox) / rx
                    s.put(xx, y, leaf_l if up < -0.45 else leaf if up < 0.3 else leaf_d)
    for xx in range(int(x - w * 0.5), int(x + w * 0.5), 5):
        y0 = GROUND - int(h * 0.45)
        for y in range(y0, y0 + rnd.randint(4, 9)):
            s.put(xx + (y // 3) % 2, y, moss)
    s.end()
    for k in range(9):
        s.put(x - w * 0.42 + k * w * 0.105, GROUND - h * (0.56 + 0.16 * ((k * 5) % 4) / 2), BULBS[k % 4])


def gnv(preview):
    s = Sky()
    rnd = random.Random(3)
    # Flat pine country far away, then low brick halls and shops under big trees.
    s.ridge(waves(36, (3, 3, 0), (2, 7, 1)), FAR)
    woods(s, random.Random(31), 38, 50, FAR)
    woods(s, random.Random(32), 24, 34, MID)
    for a, b in ((120, 182), (236, 296), (376, 400), (476, 552)):
        x = a
        k = 0
        while x < b:
            w = min(b - x, rnd.choice([18, 22, 26]))
            if b - x - w < 12:
                w = b - x
            s.house(x, w, rnd.choice([18, 22, 26]), rnd, kind=("shop", "side", "gable")[k % 3] if w < 34 else "side",
                    shop=1 + k % 2 if k % 3 == 0 else False)
            x += w
            k += 1
    for tx in LANDMARKS:
        # The long brick hall behind the tower.
        s.begin()
        s.rect(tx - 46, GROUND - 22, 80, 22, BRICK)
        s.rect(tx + 28, GROUND - 22, 6, 22, BRICK_S)
        s.hip_roof(tx - 47, 82, GROUND - 22, 9, MID_L, MID, 1.0)
        for k, x in enumerate(range(tx - 42, tx + 28, 7)):
            s.rect(x, GROUND - 18, 3, 13, STONE_S)
            s.rect(x, GROUND - 17, 3, 5, WIN if k % 3 else WIN_W)
            s.rect(x, GROUND - 10, 3, 5, WIN if k % 4 else WIN_W)
        s.end()
        # The tall brick tower: a slim shaft with stone corners, long louvred openings, a clock, a stone crown.
        s.begin()
        s.rect(tx - 9, GROUND - 14, 19, 14, BRICK)
        s.rect(tx - 10, GROUND - 15, 21, 1, SNOW)
        s.rect(tx - 7, GROUND - 82, 15, 68, BRICK)
        s.rect(tx + 4, GROUND - 82, 4, 68, BRICK_S)
        s.rect(tx - 7, GROUND - 82, 2, 68, BRICK_L)
        for x in (tx - 4, tx, tx + 3):                       # three tall slits, lit from inside at the belfry
            s.rect(x, GROUND - 56, 1, 40, BRICK_S if x < tx + 2 else INK)
            s.rect(x - (x == tx), GROUND - 76, 2, 13, WIN)
        s.rect(tx - 8, GROUND - 60, 17, 1, STONE)
        s.rect(tx - 4, GROUND - 52, 8, 8, STONE)             # the clock
        s.rect(tx - 3, GROUND - 53, 6, 10, STONE)
        s.rect(tx - 1, GROUND - 51, 1, 4, INK)
        s.rect(tx - 1, GROUND - 48, 3, 1, INK)
        s.rect(tx - 8, GROUND - 79, 17, 2, STONE)
        for x in range(tx - 8, tx + 9, 4):                   # battlements
            s.rect(x, GROUND - 85, 2, 6, STONE if x < tx + 4 else STONE_S)
        s.rect(tx - 7, GROUND - 83, 15, 2, STONE_S)
        s.rect(tx - 7, GROUND - 84, 15, 1, SNOW)
        s.rect(tx - 2, GROUND - 9, 5, 9, STONE)
        s.rect(tx - 1, GROUND - 8, 3, 8, WIN)
        s.end()
        palm(s, tx - 28, 46, -1)
        palm(s, tx + 26, 40, 1)
        palm(s, tx + 44, 54, 1)
        s.xmas_tree(tx - 47, 20)
    # The old theatre: a grand stone front with tall columns.
    cx = 208
    s.begin()
    s.rect(cx - 27, GROUND - 34, 55, 34, STONE)
    s.rect(cx + 20, GROUND - 34, 8, 34, STONE_S)
    s.rect(cx - 28, GROUND - 37, 57, 3, STONE)
    s.rect(cx - 28, GROUND - 38, 57, 1, SNOW)
    s.rect(cx - 19, GROUND - 30, 39, 24, BRICK_S)
    for k, x in enumerate(range(cx - 16, cx + 18, 7)):
        s.rect(x, GROUND - 27, 4, 9, WIN)
        s.rect(x, GROUND - 14, 4, 8, WIN_W if k % 2 else WIN)
    for x in range(cx - 20, cx + 20, 7):
        s.rect(x, GROUND - 31, 3, 25, STONE)
        s.rect(x + 2, GROUND - 30, 1, 24, STONE_S)
        s.rect(x - 1, GROUND - 31, 5, 1, STONE)
    for i in range(3):
        s.rect(cx - 22 - i, GROUND - 6 + 2 * i, 45 + 2 * i, 2, STONE if i % 2 == 0 else STONE_S)
    s.end()
    s.lights(cx - 27, GROUND - 35, cx, GROUND - 35, 3)
    s.lights(cx, GROUND - 35, cx + 27, GROUND - 35, 3)
    palm(s, cx - 34, 34, -1)
    palm(s, cx + 36, 38, 1)
    oak(s, 152, 46, 38, rnd)
    oak(s, 424, 56, 46, rnd)
    oak(s, 474, 50, 40, rnd)
    palm(s, 450, 58, 1)
    palm(s, 502, 50, -1)
    for x in (130, 176, 262, 400, 444, 490):
        s.lamp(x)
    s.snow_ground(2)
    s.save("flappy_city_gnv", preview)


# ----------------------------------------------------------------------------- Seattle
def sea(preview):
    s = Sky()
    rnd = random.Random(4)
    steel_l, steel, steel_d = rgb("#dcdcec"), rgb("#a0a4c4"), rgb("#646c98")
    # Mount Rainier: a broad snowy cone with blue ridges, hazy at the foot.
    ice_l, ice, rock = rgb("#8c9ccc"), rgb("#6474ac"), rgb("#485890")
    for px in (182, 438):
        for x in range(px - 124, px + 125):
            d = x - px
            h = 84 - abs(d) * 0.66 - 9 * math.sin(min(abs(d), 60) / 60 * math.pi) + 1.5 * math.sin(x / 3.0)
            if abs(d) < 8:
                h = 78 + 1.2 * math.sin(x)
            top = round(GROUND - h)
            for y in range(top, GROUND):
                down = y - top
                snowline = 30 - abs(d) * 0.22 + 7 * math.sin(d / 4.2) + 4 * math.sin(d / 1.9)
                gully = math.sin(d / 3.1 + down * 0.16 * (1 if d > 0 else -1)) > 0.45 and down > 3
                if down < snowline:
                    col = (ice if gully else ice_l) if d < 3 else (rock if gully else ice)
                else:
                    col = FAR_L if down < snowline + 8 and (gully or d < 0) else FAR
                s.put(x, y, col)
    woods(s, random.Random(41), 16, 26, FAR)
    downtown(s, rnd, 118, 280, 24, 52, (10, 16))
    downtown(s, rnd, 374, 536, 16, 40, (10, 16))
    s.tower(204, 17, 72, rnd, "flat", "strips", (MID_S, MID, INK))                    # the tallest: dark, three steps
    s.tower(198, 8, 62, rnd, "flat", "strips", (MID_S, MID, INK))
    s.tower(220, 8, 54, rnd, "flat", "strips", (MID_S, MID, INK))
    s.begin()                                                                          # the old white pointed tower
    s.rect(152, GROUND - 40, 13, 40, STONE_S)
    s.rect(152, GROUND - 40, 9, 40, STONE)
    for y in range(GROUND - 37, GROUND - 8, 5):
        for x in (154, 157, 161):
            s.rect(x, y, 1, 2, WIN if rnd.random() < 0.6 else PANE)
    for i in range(16):
        r = (16 - i) * 6 // 16
        s.rect(158 - r, GROUND - 41 - i, 2 * r + 1, 1, STONE_S if i % 5 == 4 else STONE)
    s.put(158, GROUND - 58, BLUE)
    s.end()
    for nx in LANDMARKS:
        r2 = random.Random(9)
        for x0, w, h, roof, wins in ((-64, 14, 34, "flat", "bands"), (-50, 12, 24, "garland", "pairs"), (-38, 12, 30, "slant", "grid"),
                                     (-26, 11, 18, "flat", "pairs"), (12, 10, 16, "flat", "grid"), (22, 13, 28, "steps", "strips"),
                                     (-15, 27, 12, "flat", "grid")):
            s.tower(nx + x0, w, h, r2, roof, wins, (MID, MID_L, MID_S) if h % 4 else (MID_S, MID, INK))
        # The Space Needle: splayed legs pinched to a waist, the saucer with its lit ring, the spire strung as a tree.
        s.begin()
        for y in range(GROUND - 70, GROUND):
            t = (y - (GROUND - 70)) / 70
            half = round(2.2 + 1.8 * (max(0, 0.32 - t) / 0.32) ** 2 + 7.5 * (max(0, t - 0.32) / 0.68) ** 1.5)
            s.rect(nx - half, y, 2, 1, steel_l)
            s.rect(nx + half - 1, y, 2, 1, steel)
            s.put(nx, y, steel_d)
            if half <= 3:
                s.rect(nx - 1, y, 3, 1, steel)
        for y in (GROUND - 26, GROUND - 14):
            half = round(2.2 + 7.5 * (max(0, (y - GROUND + 70) / 70 - 0.32) / 0.68) ** 1.5)
            s.rect(nx - half, y, 2 * half + 1, 1, steel)
        for i, (half, col) in enumerate(((4, steel_d), (6, steel_d), (9, steel), (13, steel), (15, WIN), (15, WIN),
                                         (16, steel_l), (13, steel_l), (9, steel), (6, WIN_W), (6, steel), (3, steel_l),
                                         (2, steel), (1, steel_l))):
            s.rect(nx - half, GROUND - 71 - i, 2 * half + 1, 1, col)
            if half > 5 and col != WIN:
                s.rect(nx + half // 2, GROUND - 71 - i, half - half // 2 + 1, 1, steel_d if col != steel_l else steel)
        for x in range(nx - 13, nx + 15, 4):
            s.rect(x, GROUND - 76, 1, 2, WIN_W)
        s.rect(nx, GROUND - 98, 1, 14, steel_l)
        s.end()
        for i, half in ((0, 1), (3, 2), (6, 3), (9, 4), (11, 5)):                    # the tree of lights on the spire
            s.put(nx - half, GROUND - 96 + i, BULBS[i % 4])
            s.put(nx + half, GROUND - 96 + i, BULBS[(i + 1) % 4])
        s.put(nx, GROUND - 99, WIN)
        s.xmas_tree(nx + 19, 14)
        s.conifer(nx - 20, 16)
        s.conifer(nx - 27, 12)
        s.conifer(nx + 30, 13)
    # The big wheel on the pier.
    wx, wy, r = 448, GROUND - 33, 23
    s.begin()
    s.line(wx, wy, wx - 10, GROUND - 5, steel)
    s.line(wx, wy, wx + 10, GROUND - 5, steel_d)
    s.rect(414, GROUND - 8, 70, 3, BRICK_S)
    s.rect(414, GROUND - 9, 70, 1, SNOW_S)
    s.end()
    for k in range(12):
        ang = k * math.tau / 12
        s.line(wx, wy, round(wx + r * math.cos(ang)), round(wy + r * math.sin(ang)), steel_d)
    for k in range(180):
        ang = k * math.tau / 180
        s.put(round(wx + r * math.cos(ang)), round(wy + r * math.sin(ang)), (RED, WIN, GREEN, WIN)[k // 15 % 4])
        s.put(round(wx + (r - 3) * math.cos(ang)), round(wy + (r - 3) * math.sin(ang)), steel_d)
    for k in range(12):
        ang = k * math.tau / 12
        s.rect(round(wx + r * math.cos(ang)) - 1, round(wy + r * math.sin(ang)), 3, 2, STONE)
    s.rect(wx - 1, wy - 1, 3, 3, WIN)
    # The bay and a ferry.
    s.water(GROUND - 5, [(x, WIN_W) for x in (40, 70, 86, 102, 126, 250, 296, 326, 342, 358, 388, 480)] +
            [(438, RED), (448, WIN), (458, GREEN)])
    bx = 168
    s.begin()
    s.rect(bx, GROUND - 7, 58, 5, STONE)
    s.rect(bx + 2, GROUND - 2, 54, 2, PINE)
    s.rect(bx + 5, GROUND - 13, 48, 6, STONE)
    s.rect(bx + 5, GROUND - 14, 48, 1, SNOW)
    for x in range(bx + 7, bx + 51, 3):
        s.rect(x, GROUND - 11, 2, 2, WIN)
    for x in range(bx + 4, bx + 54, 5):
        s.rect(x, GROUND - 5, 3, 2, WIN_W)
    for x in (bx + 10, bx + 42):
        s.rect(x, GROUND - 18, 7, 4, STONE)
        s.rect(x + 1, GROUND - 17, 5, 2, WIN)
    s.rect(bx + 26, GROUND - 20, 6, 6, PINE)
    s.rect(bx + 26, GROUND - 20, 6, 1, STONE)
    s.end()
    s.save("flappy_city_sea", preview)


# ----------------------------------------------------------------------------- Bay Area
def sf(preview):
    s = Sky()
    hill, hill_d, hill_l = rgb("#283c5c"), rgb("#1c2c48"), rgb("#3c5474")
    red, red_d, red_l = rgb("#b84c38"), rgb("#7c3434"), rgb("#dc7450")
    fog, fog_s = rgb("#707cb0"), rgb("#54609c")
    ochre, ochre_d = rgb("#c89470"), rgb("#885c58")
    sea_y = GROUND - 8
    deck = GROUND - 28
    tower_top = GROUND - 92
    rnd = random.Random(8)

    def fog_bank(x0, x1, y, seed, high=6):
        """A soft roll of fog: puffy on top, thinning out underneath."""
        for x in range(x0, x1):
            t = (x - x0) / (x1 - x0)
            h = round((high + 1.6 * math.sin(x / 3.7 + seed) + 1.2 * math.sin(x / 7.9)) * math.sin(math.pi * t) ** 0.6)
            for yy in range(y - h, y + 3):
                if yy < y or (x + yy) % 2 == 0 and yy < y + h // 2:
                    s.put(x, yy, fog if yy < y - h + 2 else fog_s)

    # The East Bay hills with their scattered lights.
    s.ridge(waves(26, (6, 3, 0.4), (3, 8, 2), (1.5, 17, 0)), FAR, FAR_L)
    for _ in range(130):
        s.put(rnd.randrange(W), GROUND - rnd.randint(9, 22), FAR_WIN)

    # San Francisco's downtown: the white pyramid and the tall rounded tower, stepping up its hill.
    downtown(s, rnd, 186, 280, 20, 38, (8, 13))
    s.begin()
    for i in range(50):
        r = (50 - i) * 13 // 100
        s.rect(246 - r, GROUND - 24 - i, 2 * r + 1, 1, STONE if i % 4 else STONE_S)
        s.rect(246 + r // 2, GROUND - 24 - i, r - r // 2 + 1, 1, STONE_S)
        if i % 4 == 2 and r > 2:
            s.put(246 - r + 1 + (i // 4) % r, GROUND - 24 - i, WIN)
    s.put(246, GROUND - 75, WIN)
    s.rect(239, GROUND - 24, 14, 24, STONE_S)
    s.end()
    s.begin()
    for i in range(64):
        r = 5 if i < 44 else round(5 * math.sqrt(1 - ((i - 43) / 21) ** 2))
        s.rect(264 - r, GROUND - 1 - i, 2 * r + 1, 1, MID_L if i % 3 else MID)
        s.rect(264 + r // 2, GROUND - 1 - i, r - r // 2 + 1, 1, MID_S)
    for k, i in enumerate(range(47, 62, 3)):
        s.rect(262, GROUND - 1 - i, 3, 1, BULBS[k % 4])
    for i in range(8, 44, 4):
        s.rect(260 + (i // 4 * 3) % 4, GROUND - 1 - i, 2, 1, WIN if i % 8 else WIN_W)
    s.end()

    # Twin Peaks with Sutro Tower, houses climbing the slope.
    for x in range(436, 540):
        h = max(0, 44 - abs(x - 474) * 0.95, 40 - abs(x - 500) * 1.05) + 1.2 * math.sin(x / 2.7)
        for y in range(round(GROUND - h), GROUND):
            s.put(x, y, hill_l if y < GROUND - h + 1 else hill if x < 486 else hill_d)
    sx, foot, h = 487, GROUND - 32, 58
    waist, top = foot - 36, foot - h
    for y in range(top, foot + 1):
        band = red if ((foot - y) // 6) % 2 == 0 else STONE
        half = round(8 - 5 * (foot - y) / 36) if y >= waist else round(3 + 4 * (waist - y) / (h - 36))
        for x in (sx - half, sx, sx + half):
            s.put(x, y, band)
    for y, half in ((foot - 17, 6), (waist, 4), (waist - 1, 4), (top + 10, 6)):
        s.rect(sx - half, y, 2 * half + 1, 1, red_d)
    for x in (sx - 7, sx, sx + 7):
        s.put(x, top - 1, RED)
    fog_bank(446, 532, foot + 8, 3, 9)

    for k, base in enumerate((0, 256)):
        # The Marin Headlands on the left, the wooded Presidio on the right.
        for x in range(base - 18, base + 50):
            d = x - (base + 8)
            h = 46 - (d * d * 0.028 if d > 0 else d * d * 0.09) + 1.6 * math.sin(x / 2.3) + 2 * math.sin(x / 6.1)
            for y in range(round(GROUND - h), GROUND):
                s.put(x, y, hill_l if y < GROUND - h + 2 and d < 12 else hill if (x - base) * 1.2 + (y - GROUND) * 0.5 < 0 else hill_d)
        fog_bank(base - 14, base + 44, GROUND - 24, 1, 8)

    # The bay.
    s.water(sea_y, [(x, red_d) for x in (53, 55, 149, 151, 309, 311, 405, 407)] +
            [(x, WIN_W) for x in (76, 92, 108, 124, 332, 348, 364, 380)])
    for base in (0, 256):
        for x in range(base + 150, base + 290):              # the shore: rises to the woods, then a lawn
            h = min(14, (x - base - 162) * 0.6, 6 if x > base + 196 else 14, (base + 278 - x) * 0.35)
            h += 1.5 * math.sin(x / 1.9) if h > 6 else 0
            for y in range(round(GROUND - h), GROUND + 26):
                s.put(x, y, PINE if (x // 3 + y // 2) % 4 else PINE_S)

        # The Golden Gate Bridge: stepped towers, a deep truss, cables with lights, fog at the foot.
        t1, t2 = base + 54, base + 150
        a1, a2 = base + 24, base + 180
        s.begin()
        for tx in (t1, t2):
            s.rect(tx - 6, sea_y - 3, 13, 6, STONE_S)
            for y in range(tower_top, sea_y - 3):
                up = (sea_y - y) / (sea_y - tower_top)
                half = 5 if up < 0.34 else 4 if up < 0.72 else 3
                s.rect(tx - half, y, 2, 1, red_l)
                s.put(tx - half + 1, y, red)
                s.rect(tx + half - 1, y, 2, 1, red)
                s.put(tx + half, y, red_d)
            for y, half in ((tower_top, 3), (tower_top + 16, 3), (tower_top + 32, 4), (tower_top + 48, 4)):
                s.rect(tx - half, y, 2 * half + 1, 4, red)
                s.rect(tx - half + 1, y + 1, 2 * half - 1, 2, red_d)
            for y in range(deck + 8, sea_y - 8, 8):
                s.line(tx - 4, y, tx + 4, y + 7, red_d)
                s.line(tx + 4, y, tx - 4, y + 7, red_d)
        s.rect(base + 12, deck, 182, 1, red_l)
        s.rect(base + 12, deck + 1, 182, 1, red)
        for x in range(base + 12, base + 194):
            s.put(x, deck + 2 + abs((x - base) % 6 - 3) // 1, red)
            s.put(x, deck + 5, red_d)
        for px in (base + 24, base + 38, base + 166, base + 180):
            s.rect(px - 1, deck + 6, 3, 18, red_d)
        s.end()
        ctop = tower_top + 1
        for x in range(a1, a2 + 1):
            if t1 <= x <= t2:
                t = (x - t1) / (t2 - t1)
                y = ctop + (deck - 4 - ctop) * 4 * t * (1 - t)
            else:
                t = (t1 - x) / (t1 - a1) if x < t1 else (x - t2) / (a2 - t2)
                y = ctop + (deck - 2 - ctop) * (t * 1.25 - t * t * 0.25)
            y = round(y)
            if min(abs(x - t1), abs(x - t2)) > 4:
                if (x - base) % 4 == 0:
                    s.rect(x, y + 1, 1, deck - y - 1, red_d)
                s.put(x, y, red_l)
                s.put(x, y + 1, red)
                if (x - base) % 8 == 2:
                    s.put(x, y - 1, WIN)
        for tx in (t1, t2):
            s.rect(tx - 1, tower_top - 2, 3, 2, red)
            s.put(tx, tower_top - 3, RED)
        for x in range(base + 14, base + 192, 12):
            s.put(x, deck - 1, WIN)

    # The Palace of Fine Arts by its lagoon: a domed rotunda, colonnades curving away.
    px, ground = 222, GROUND - 3
    s.begin()
    for step in (-1, 1):
        for i in range(19):
            hh = 14 - i // 4
            x = px + step * (13 + i)
            if i % 3 == 0:
                s.rect(x, ground - hh, 1, hh, ochre if step < 0 else ochre_d)
            s.rect(x, ground - hh - 2, 1, 2, ochre if i % 2 else ochre_d)
            if i % 6 == 0:
                s.rect(x, ground - hh - 4, 2, 2, ochre)
    s.rect(px - 12, ground - 20, 25, 20, ochre)
    s.rect(px + 7, ground - 20, 6, 20, ochre_d)
    for ax, aw in ((px - 4, 9), (px - 10, 4), (px + 7, 4)):
        for x in range(ax, ax + aw):
            r = abs(x - ax - (aw - 1) / 2) / (aw / 2)
            s.rect(x, ground - 15 + round(3 * r * r), 1, 15 - round(3 * r * r), WIN_W if aw > 4 else MID_S)
    s.rect(px - 1, ground - 9, 3, 9, WIN)
    s.rect(px - 13, ground - 22, 27, 2, ochre)
    s.rect(px - 13, ground - 20, 27, 1, ochre_d)
    s.rect(px - 9, ground - 27, 19, 5, ochre)
    s.rect(px + 5, ground - 27, 5, 5, ochre_d)
    for x in range(px - 8, px + 9, 3):
        s.put(x, ground - 25, ochre_d)
    s.dome(px, ground - 27, 9, 10, ochre, ochre_d, 4)
    s.rect(px - 1, ground - 39, 3, 2, ochre_d)
    s.end()
    s.lights(px - 13, ground - 21, px + 13, ground - 21, 2)

    # A row of painted Victorian houses.
    paint = ((rgb("#6c7cac"), rgb("#485488")), (rgb("#a87878"), rgb("#70506c")), (rgb("#68948c"), rgb("#446470")),
             (rgb("#b09c78"), rgb("#786868")))
    for k in range(5):
        x, (wall, shade) = 443 + k * 14, paint[k % 4]
        hy = GROUND - 20 - k % 2
        s.begin()
        s.rect(x, hy, 13, 21, wall)
        s.rect(x + 10, hy, 3, 21, shade)
        for i in range(7):
            s.rect(x + i, hy - 1 - i, 13 - 2 * i, 1, wall)
            s.put(x + i, hy - 2 - i, SNOW)
            s.put(x + 12 - i, hy - 2 - i, SNOW_S)
        s.rect(x + 5, hy - 4, 3, 3, WIN)
        s.rect(x, hy, 13, 1, STONE)
        for wy in (hy + 3, hy + 10):
            s.rect(x + 1, wy - 1, 7, 6, STONE)
            for wx in (x + 2, x + 4, x + 6):
                s.rect(wx, wy, 1, 4, WIN if (k + wx) % 5 else WIN_W)
        s.rect(x + 9, hy + 10, 3, 11, INK)
        s.put(x + 10, hy + 13, GREEN)
        s.end()
    s.xmas_tree(437, 18)
    s.xmas_tree(190, 18)
    s.save("flappy_city_sf", preview)


# ----------------------------------------------------------------------------- Moorestown, New Jersey
def mtn(preview):
    s = Sky()
    rnd = random.Random(6)
    cream, cream_d = rgb("#a89c98"), rgb("#70688c")
    blue, blue_d = rgb("#54648c"), rgb("#384468")
    # Low wooded hills, then bare trees and roofs of the next street.
    s.ridge(waves(46, (7, 2, 0), (3, 5, 1), (1.5, 19, 0)), FAR, FAR_L)
    woods(s, random.Random(61), 34, 46, FAR)
    for k, x in enumerate(range(0, W, 16)):
        h = 26 + (k * 7) % 11
        s.rect(x, GROUND - h, 16, h, MID if k % 2 else MID_S)
        s.hip_roof(x, 16, GROUND - h, 6, SNOW_S, MID_L, 1.2, snow=False)
        s.rect(x + 4, GROUND - h + 2, 2, 3, WIN_W)
        s.rect(x + 10, GROUND - h + 2, 2, 3, WIN if k % 3 else PANE)
    # Main Street: brick, cream and blue fronts side by side.
    streets = ((-2, ((26, 26, "side", 0), (22, 30, "shop", 1), (18, 22, "gable", 0))),
               (128, ((24, 28, "shop", 2), (20, 23, "gable", 0), (30, 27, "side", 0))),
               (236, ((22, 28, "shop", 1), (32, 25, "side", 0), (30, 30, "shop", 2))),
               (384, ((20, 24, "gable", 0), (32, 28, "side", 0), (22, 24, "shop", 1), (30, 31, "shop", 2), (22, 23, "gable", 0))))
    n = 0
    for x, row in streets:
        for w, h, kind, shop in row:
            wall, shade = ((BRICK, BRICK_S), (cream, cream_d), (BRICK, BRICK_S), (blue, blue_d))[n % 4]
            s.house(x, w, h, rnd, wall, shade, kind=kind, shop=shop)
            x += w
            n += 1
    for lm in LANDMARKS:
        # The white church with its tall steeple.
        cx = lm - 10
        s.begin()
        s.rect(cx - 15, GROUND - 24, 31, 24, STONE)
        s.rect(cx + 10, GROUND - 24, 6, 24, STONE_S)
        for i in range(13):
            s.rect(cx - 16 + i, GROUND - 25 - i, 33 - 2 * i, 1, STONE)
            s.rect(cx - 17 + i, GROUND - 26 - i, 2, 2, SNOW)
            s.rect(cx + 16 - i, GROUND - 26 - i, 2, 2, SNOW_S)
        for x in (cx - 11, cx + 8):
            s.rect(x, GROUND - 18, 4, 12, WIN)
            s.rect(x + 1, GROUND - 19, 2, 1, WIN)
            s.rect(x, GROUND - 13, 4, 1, WIN_W)
        s.rect(cx - 5, GROUND - 48, 11, 48, STONE)           # the square tower
        s.rect(cx + 3, GROUND - 48, 3, 48, STONE_S)
        s.rect(cx - 2, GROUND - 10, 5, 10, BRICK)
        s.rect(cx - 2, GROUND - 25, 5, 5, SNOW_S)            # the clock
        s.rect(cx - 1, GROUND - 26, 3, 7, SNOW_S)
        s.rect(cx, GROUND - 25, 1, 3, INK)
        s.rect(cx - 6, GROUND - 49, 13, 2, STONE)
        s.rect(cx - 6, GROUND - 50, 13, 1, SNOW)
        s.rect(cx - 2, GROUND - 44, 5, 10, WIN)              # the bell, lit up
        s.rect(cx - 1, GROUND - 41, 3, 4, WIN_W)
        s.rect(cx - 4, GROUND - 58, 9, 8, STONE)
        s.rect(cx + 2, GROUND - 58, 3, 8, STONE_S)
        s.rect(cx, GROUND - 56, 1, 5, WIN)
        for i in range(26):
            r = (26 - i) * 4 // 26
            s.rect(cx - r, GROUND - 59 - i, 2 * r + 1, 1, SNOW_S if i % 2 == 0 and r else STONE_S)
            s.rect(cx - r, GROUND - 59 - i, r + 1, 1, STONE)
        s.rect(cx, GROUND - 89, 1, 5, WIN)
        s.end()
        s.put(cx - 1, GROUND - 14, GREEN); s.put(cx + 1, GROUND - 14, GREEN)
        s.put(cx, GROUND - 15, GREEN); s.put(cx, GROUND - 13, RED)
        # The big town Christmas tree.
        s.xmas_tree(lm + 27, 54)
    # The brick town hall with its white cupola.
    cx = 219
    s.begin()
    s.rect(cx - 17, GROUND - 30, 35, 30, BRICK)
    s.rect(cx + 12, GROUND - 30, 6, 30, BRICK_S)
    s.hip_roof(cx - 18, 37, GROUND - 31, 9, MID_L, MID, 1.2)
    s.rect(cx - 18, GROUND - 31, 37, 1, STONE)
    for y in (GROUND - 26, GROUND - 15):
        for x in range(cx - 14, cx + 16, 7):
            s.rect(x - 1, y, 4, 7, STONE)
            s.rect(x, y + 1, 2, 5, WIN)
    s.rect(cx - 5, GROUND - 12, 11, 12, STONE)
    s.rect(cx - 2, GROUND - 9, 5, 9, PINE)
    s.rect(cx - 5, GROUND - 48, 11, 9, STONE)
    s.rect(cx + 3, GROUND - 48, 3, 9, STONE_S)
    s.rect(cx - 2, GROUND - 46, 2, 5, WIN)
    s.rect(cx + 1, GROUND - 46, 2, 5, WIN)
    s.rect(cx - 6, GROUND - 49, 13, 1, SNOW)
    s.dome(cx, GROUND - 49, 5, 7, SNOW, SNOW_S)
    s.rect(cx, GROUND - 62, 1, 6, WIN)
    s.end()
    # Lamp posts, with strings of lights over the street.
    posts = (2, 34, 130, 162, 194, 244, 276, 306, 388, 418, 448, 478, 506)
    for x in posts:
        s.lamp(x, 15)
    for a, b in ((2, 34), (130, 162), (162, 194), (244, 276), (276, 306), (388, 418), (418, 448), (448, 478), (478, 506)):
        s.lights(a, GROUND - 14, b, GROUND - 14, 3)
    s.snow_ground(2)
    s.save("flappy_city_mtn", preview)


# ----------------------------------------------------------------------------- Madison, Wisconsin
def msn(preview):
    s = Sky()
    rnd = random.Random(7)
    white, white_s, white_d = rgb("#bcc0dc"), rgb("#8c94bc"), rgb("#606894")
    gold = rgb("#e8bc50")
    ice, ice_l, ice_d = rgb("#5068a0"), rgb("#7890c4"), rgb("#40548c")
    barn, barn_d = rgb("#8c3c40"), rgb("#5c2c38")
    lake = GROUND - 8
    s.ridge(waves(40, (6, 2, 0.5), (3, 5, 2), (1, 21, 0)), FAR, FAR_L)
    woods(s, random.Random(71), 28, 40, FAR)
    # Downtown on the isthmus: nothing is allowed to be taller than the Capitol.
    downtown(s, rnd, 128, 302, 18, 34, (10, 17))
    downtown(s, rnd, 384, 412, 16, 28, (10, 14))
    downtown(s, rnd, 0, 46, 16, 32, (10, 15))
    for cx in LANDMARKS:
        # The State Capitol: long wings, porches with columns, a ring of columns, the tall white dome, a gold statue.
        s.begin()
        s.rect(cx - 42, GROUND - 28, 85, 24, white)
        s.rect(cx + 32, GROUND - 28, 11, 24, white_s)
        for wy in (GROUND - 23, GROUND - 16):
            for wx in range(cx - 38, cx + 40, 4):
                if 14 < abs(wx - cx) < 30:
                    s.rect(wx, wy, 2, 4, WIN if rnd.random() < 0.85 else WIN_W)
        for ex in (cx - 37, cx + 37):                        # the end porches
            s.rect(ex - 5, GROUND - 24, 11, 18, white_d)
            for x in range(ex - 5, ex + 6, 3):
                s.rect(x, GROUND - 24, 2, 18, white if ex < cx else white_s)
            s.pediment(ex, GROUND - 28, 6, white, white_d)
        s.rect(cx - 12, GROUND - 25, 25, 20, MID)
        for x in range(cx - 12, cx + 12, 4):
            s.rect(x, GROUND - 25, 2, 20, white)
            s.rect(x + 2, GROUND - 17, 2, 8, WIN_W)
        s.rect(cx + 12, GROUND - 25, 1, 20, white)
        s.rect(cx - 30, GROUND - 29, 61, 1, SNOW)
        s.rect(cx - 18, GROUND - 38, 37, 10, white)
        s.rect(cx + 11, GROUND - 38, 8, 10, white_s)
        s.pediment(cx, GROUND - 27, 14, white, white_s)
        s.rect(cx - 19, GROUND - 39, 39, 1, SNOW)
        s.rect(cx - 14, GROUND - 54, 29, 15, MID)            # the drum
        for x in range(cx - 14, cx + 15, 4):
            s.rect(x, GROUND - 54, 2, 15, white if x < cx + 6 else white_s)
            if x < cx + 12:
                s.rect(x + 2, GROUND - 50, 2, 7, WIN_W if x > cx + 4 else WIN)
        s.rect(cx - 15, GROUND - 56, 31, 2, white)
        s.rect(cx - 13, GROUND - 60, 27, 4, white_s)
        s.rect(cx - 13, GROUND - 60, 18, 4, white)
        s.dome(cx, GROUND - 60, 13, 20, white, white_s, 5)
        for i in range(17):                                  # the dome's dark side
            r = round(13 * math.sqrt(1 - ((i + 0.3) / 20) ** 2))
            s.rect(cx + round(r * 0.75), GROUND - 61 - i, r - round(r * 0.75) + 1, 1, white_d)
        s.rect(cx - 3, GROUND - 85, 7, 5, white)
        s.put(cx - 1, GROUND - 83, WIN); s.put(cx + 1, GROUND - 83, WIN)
        s.rect(cx - 2, GROUND - 86, 5, 1, white_s)
        s.rect(cx, GROUND - 92, 1, 6, gold)
        s.rect(cx - 1, GROUND - 90, 3, 2, gold)
        s.put(cx + 2, GROUND - 92, gold); s.put(cx + 2, GROUND - 91, gold)
        s.end()
        for x in (cx - 24, cx + 24):
            s.xmas_tree(x, 16, GROUND - 6)
        for x in (cx - 52, cx - 46, cx + 46, cx + 51):
            s.conifer(x, 15 + x % 5, GROUND - 6)
    # Monona Terrace on the shore: long curved white levels with lit arches.
    mx = 168
    s.begin()
    for x in range(mx, mx + 76):
        t = (x - mx) / 75 * 2 - 1
        top = lake - 17 + round(4 * t * t)
        s.rect(x, top, 1, lake - top, white_s if x > mx + 62 else white)
        s.rect(x, top - 1, 1, 1, SNOW)
        s.rect(x, top + 5, 1, 1, white_d)
        if x % 3 and abs(t) < 0.93:
            s.rect(x, top + 2, 1, 2, WIN_W)
    for ax in range(mx + 4, mx + 70, 7):
        for i, dx in enumerate((2, 1, 1, 1, 2)):
            s.rect(ax + i, lake - 8 + dx, 1, 8 - dx, WIN)
    for x in (mx + 24, mx + 38, mx + 52):
        s.dome(x, lake - 18, 3, 3, white, white_s)
    s.end()
    s.lights(mx + 2, lake - 15, mx + 38, lake - 19, 2)
    s.lights(mx + 38, lake - 19, mx + 74, lake - 15, 2)
    # A dairy farm on the far shore: a red barn with a lit star, silos, a farmhouse.
    for x in range(402, 516, 6):
        s.conifer(x, 18 + (x * 7) % 11, lake + 1, snow=False, col=MID, shade=MID_S)
    s.begin()
    bx = 438
    for x, h in ((bx + 33, 40), (bx + 43, 34)):
        s.rect(x, lake - h, 8, h, white_s)
        s.rect(x + 5, lake - h, 3, h, white_d)
        for y in range(lake - h + 4, lake, 6):
            s.rect(x, y, 8, 1, white_d)
        s.dome(x + 4, lake - h, 4, 5, SNOW, SNOW_S)
    s.rect(bx, lake - 19, 34, 19, barn)
    s.rect(bx + 27, lake - 19, 7, 19, barn_d)
    for i in range(15):                                      # the barn's bent roof
        a = round(i * 0.5) if i < 8 else round(4 + (i - 8) * 2.0)
        if 34 - 2 * a > 0:
            s.rect(bx + a, lake - 20 - i, 34 - 2 * a, 1, barn)
            s.rect(bx + a - 1, lake - 20 - i, 3, 1, SNOW)
            s.rect(bx + 32 - a, lake - 20 - i, 3, 1, SNOW_S)
    s.rect(bx + 11, lake - 12, 12, 12, white_s)
    s.rect(bx + 12, lake - 11, 10, 11, barn_d)
    s.line(bx + 12, lake - 11, bx + 21, lake - 1, white_s)
    s.line(bx + 21, lake - 11, bx + 12, lake - 1, white_s)
    s.rect(bx + 4, lake - 11, 3, 4, WIN)
    s.rect(bx + 26, lake - 11, 3, 4, WIN)
    s.end()
    sx, sy = bx + 17, lake - 22
    s.rect(sx - 3, sy, 7, 1, WIN); s.rect(sx, sy - 3, 1, 7, WIN); s.rect(sx - 1, sy - 1, 3, 3, WIN)
    s.xmas_tree(426, 22, lake + 1)
    s.conifer(497, 22, lake + 1); s.conifer(505, 16, lake + 1)
    # The frozen lake: dark ice, long light streaks, fishing shanties.
    for x in range(W):
        for y in range(lake, GROUND + 26):
            streak = (y - lake) % 4 == 2 and (x + y * 11) % 64 < 22
            s.put(x, y, SNOW_S if y == lake else ice_l if streak and (x + y * 11) % 64 < 10 else ice if streak or y > lake + 5 else ice_d)
    for k, hx in enumerate((20, 132, 254, 286, 396, 412, 500)):
        col, side = ((barn, barn_d), (PINE, PINE_S), (rgb("#54648c"), MID))[k % 3]
        hy = lake + 5 + k % 2
        s.begin()
        s.rect(hx, hy - 8, 9, 8, col)
        s.rect(hx + 6, hy - 8, 3, 8, side)
        s.rect(hx - 1, hy - 9, 11, 1, SNOW)
        s.rect(hx + 2, hy - 6, 3, 3, WIN)
        s.rect(hx + 7, hy - 12, 1, 3, white_d)
        s.end()
    s.save("flappy_city_msn", preview)


# ----------------------------------------------------------------------------- West Lafayette, Indiana
def wlf(preview):
    s = Sky()
    rnd = random.Random(12)
    gold, gold_d = rgb("#d8b468"), rgb("#8c7448")
    tile, tile_d = rgb("#6c3c48"), rgb("#4c2c40")            # the red tile and metal roofs
    slate = rgb("#34385c")

    def brick_hall(x, w, h, roof=8, step=6, seed=0):
        """A long red-brick hall: stone bands, rows of windows, a hipped tile roof under snow."""
        r2 = random.Random(seed)
        s.begin()
        s.rect(x, GROUND - h, w, h, BRICK)
        s.rect(x + w - 5, GROUND - h, 5, h, BRICK_S)
        s.hip_roof(x - 2, w + 4, GROUND - h, roof, tile, tile_d, 1.3)
        s.rect(x - 1, GROUND - h, w + 2, 1, STONE)
        s.rect(x, GROUND - 5, w, 1, STONE_S)
        for wy in range(GROUND - h + 4, GROUND - 8, 8):
            for wx in range(x + 3, x + w - 3, step):
                s.rect(wx, wy, 2, 4, WIN if r2.random() < 0.7 else WIN_W)
                s.rect(wx, wy + 4, 2, 1, STONE_S)
        s.end()

    # Far away: woods along the river, the power plant's tall brick stack, the water tower.
    s.ridge(waves(42, (6, 2, 1), (3, 5, 0), (1, 19, 0)), FAR, FAR_L)
    woods(s, random.Random(121), 32, 44, FAR)
    for x in range(0, W, 7):
        s.conifer(x, 26 + (x * 5) % 12, snow=False, col=MID, shade=MID_S)
    for i in range(72):                                      # the stack: hazy blue, so it's never taken for a chimney
        r = 4 if i < 24 else 3 if i < 60 else 4
        s.rect(172 - r, GROUND - 1 - i, 2 * r, 1, MID_L if i % 12 else PANE)
        s.rect(172 + r - 3, GROUND - 1 - i, 3, 1, MID)
    s.rect(168, GROUND - 73, 8, 1, SNOW_S)
    s.put(171, GROUND - 75, RED)
    s.begin()                                                # the water tower
    wx, wy = 500, GROUND - 58
    for dx in (-8, 8):
        s.line(wx + dx * 0.7, wy + 5, wx + dx, GROUND, SNOW_S)
    s.rect(wx, wy + 5, 2, 53, SNOW_S)
    for y in (GROUND - 36, GROUND - 20):
        s.rect(wx - 7, y, 15, 1, PANE)
    for i in range(16):
        r = round(11 * math.sqrt(max(0, 1 - ((i - 8) / 8.5) ** 2)))
        s.rect(wx - r, wy - 10 + i, 2 * r + 1, 1, SNOW if i < 3 else STONE_S)
        if i >= 3:
            s.rect(wx - r, wy - 10 + i, r, 1, STONE)
    s.rect(wx - 11, wy - 2, 23, 2, gold)
    s.rect(wx + 5, wy - 2, 7, 2, gold_d)
    s.end()
    s.put(wx, wy - 12, RED)

    # Brick halls all along.
    brick_hall(116, 50, 24, seed=1)
    brick_hall(242, 40, 28, seed=2)
    brick_hall(376, 44, 24, seed=3)
    brick_hall(470, 68, 22, seed=4)

    # The old hall: three floors of arched windows, a dark mansard roof, a pointed turret.
    hx = 180
    s.begin()
    s.rect(hx, GROUND - 32, 58, 32, BRICK)
    s.rect(hx + 50, GROUND - 32, 8, 32, BRICK_S)
    for i in range(9):
        a = i // 3
        s.rect(hx + a, GROUND - 35 - i, 58 - 2 * a, 1, slate if i < 7 else SNOW)
    s.rect(hx - 1, GROUND - 34, 60, 2, STONE)
    for x in range(hx + 18, hx + 56, 10):                    # dormers
        s.rect(x - 2, GROUND - 41, 5, 6, STONE)
        s.rect(x - 1, GROUND - 40, 3, 5, WIN)
        s.rect(x - 2, GROUND - 42, 5, 1, SNOW)
    s.rect(hx + 28, GROUND - 52, 16, 18, slate)              # the middle pavilion
    s.rect(hx + 39, GROUND - 52, 5, 18, MID_S)
    s.rect(hx + 27, GROUND - 53, 18, 1, SNOW)
    s.rect(hx + 33, GROUND - 48, 6, 10, STONE)
    s.rect(hx + 34, GROUND - 47, 4, 9, WIN)
    for wy in (GROUND - 29, GROUND - 19, GROUND - 9):
        for x in range(hx + 15, hx + 54, 6):
            s.rect(x, wy, 2, 6, WIN if rnd.random() < 0.75 else WIN_W)
            s.rect(x - 1, wy - 1, 4, 1, STONE)
    s.rect(hx + 2, GROUND - 46, 10, 46, BRICK)               # the turret
    s.rect(hx + 2, GROUND - 46, 2, 46, BRICK_L)
    s.rect(hx + 9, GROUND - 46, 3, 46, BRICK_S)
    for wy in (GROUND - 42, GROUND - 30, GROUND - 19):
        s.rect(hx + 6, wy, 2, 7, WIN)
    s.rect(hx + 1, GROUND - 47, 12, 1, STONE)
    for i in range(24):
        r = (24 - i) * 6 // 24
        s.rect(hx + 7 - r, GROUND - 48 - i, 2 * r, 1, slate)
        s.put(hx + 7 - r, GROUND - 48 - i, SNOW)
    s.rect(hx + 6, GROUND - 75, 1, 4, gold)
    s.rect(hx + 33, GROUND - 8, 6, 8, STONE)
    s.rect(hx + 34, GROUND - 7, 4, 7, INK)
    s.end()

    for tx in LANDMARKS:
        # The hall with the stone porch, across the mall from the tower.
        brick_hall(tx - 62, 52, 22, seed=5)
        px = tx - 36
        s.begin()
        s.rect(px - 13, GROUND - 25, 27, 25, STONE)
        s.rect(px - 11, GROUND - 23, 23, 19, BRICK_S)
        for x in range(px - 9, px + 10, 5):
            s.rect(x, GROUND - 18, 2, 13, WIN)
        for x in range(px - 12, px + 13, 5):
            s.rect(x, GROUND - 23, 2, 20, STONE)
        s.rect(px - 13, GROUND - 4, 27, 1, STONE_S)
        s.rect(px - 14, GROUND - 2, 29, 1, STONE_S)
        s.pediment(px, GROUND - 25, 14, STONE, STONE_S)
        s.end()
        brick_hall(tx + 9, 46, 20, seed=6)
        # The bell tower: a tall brick shaft, a white stone clock stage, the open belfry all lit up with its bells,
        # and a pointed dark red roof with a spire.
        s.begin()
        s.rect(tx - 8, GROUND - 4, 17, 4, STONE_S)
        s.rect(tx - 7, GROUND - 50, 15, 46, BRICK)
        s.rect(tx - 7, GROUND - 50, 2, 46, BRICK_L)
        s.rect(tx + 4, GROUND - 50, 4, 46, BRICK_S)
        for y in range(GROUND - 47, GROUND - 6, 4):
            s.rect(tx - 3 + (y // 4) % 2 * 3, y, 2, 1, BRICK_L)
        s.rect(tx - 7, GROUND - 28, 15, 1, STONE)
        s.rect(tx - 2, GROUND - 13, 5, 9, STONE)
        s.rect(tx - 1, GROUND - 12, 3, 8, INK)
        s.rect(tx - 8, GROUND - 51, 17, 1, SNOW)
        s.rect(tx - 7, GROUND - 64, 15, 13, STONE)           # the clock stage
        s.rect(tx + 5, GROUND - 64, 3, 13, STONE_S)
        for y, r in ((0, 1), (1, 3), (2, 3), (3, 4), (4, 4), (5, 4), (6, 3), (7, 3), (8, 1)):
            s.rect(tx - r - 1, GROUND - 62 + y, 2 * r + 1, 1, WIN)
        s.rect(tx - 1, GROUND - 61, 1, 4, INK)
        s.rect(tx - 1, GROUND - 58, 3, 1, INK)
        s.rect(tx - 8, GROUND - 65, 17, 1, SNOW)
        s.rect(tx - 7, GROUND - 79, 15, 14, WIN)             # the belfry: warm light behind the pillars
        s.rect(tx - 7, GROUND - 79, 2, 14, STONE)
        s.rect(tx + 6, GROUND - 79, 2, 14, STONE_S)
        s.rect(tx, GROUND - 79, 1, 14, STONE)
        for x in (tx - 5, tx - 1, tx + 1, tx + 5):
            s.rect(x, GROUND - 79, 1, 2, STONE)
        for x in (tx - 3, tx + 3):                           # two bells
            s.rect(x, GROUND - 75, 1, 4, INK)
            s.rect(x - 1, GROUND - 73, 3, 3, INK)
        s.rect(tx - 7, GROUND - 66, 15, 1, STONE_S)
        s.rect(tx - 9, GROUND - 81, 19, 2, STONE)
        s.rect(tx + 5, GROUND - 81, 5, 2, STONE_S)
        for i in range(13):
            r = round((13 - i) * 9 / 13)
            s.rect(tx - r, GROUND - 82 - i, 2 * r + 1, 1, tile)
            s.rect(tx + r // 3, GROUND - 82 - i, r - r // 3 + 1, 1, tile_d)
            s.rect(tx - r, GROUND - 82 - i, 2, 1, SNOW)
        s.rect(tx, GROUND - 99, 1, 5, gold)
        s.end()
        for k, y in enumerate(range(GROUND - 48, GROUND - 8, 4)):     # gold lights down its corners
            s.put(tx - 8, y, gold)
            s.put(tx + 8, y, gold)
        # The fountain: tall pale stone fins round a jet of lit water.
        fx = tx + 31
        s.begin()
        for x, h in ((fx - 9, 27), (fx - 6, 33), (fx + 5, 32), (fx + 8, 26)):
            s.rect(x, GROUND - h, 2, h, STONE)
            s.rect(x + 1, GROUND - h + 2, 1, h - 2, STONE_S)
        for i in range(9):
            s.rect(fx - 11 - i // 2, GROUND - 13 + i, 4, 1, STONE)
            s.rect(fx + 9 + i // 2, GROUND - 13 + i, 4, 1, STONE_S)
        s.rect(fx - 17, GROUND - 5, 36, 5, STONE)
        s.rect(fx + 10, GROUND - 5, 9, 5, STONE_S)
        s.rect(fx - 17, GROUND - 6, 36, 1, SNOW)
        s.end()
        for i in range(25):
            s.rect(fx - 1 + (i // 3) % 2, GROUND - 6 - i, 2 if i < 18 else 1, 1, SNOW if i % 3 else BLUE)
        for dx, dy in ((-3, 24), (3, 23), (-4, 20), (4, 19), (-4, 15), (4, 14)):
            s.put(fx + dx, GROUND - dy, SNOW)
        bare_tree(s, tx - 14, 26, random.Random(17), (gold, WIN))
        s.xmas_tree(tx + 55, 24)

    # The gateway: two stone gate pillars with lamps and a black iron arch strung with gold lights.
    gx = 441
    s.begin()
    for x in (gx - 24, gx + 17):
        s.rect(x, GROUND - 34, 8, 34, STONE)
        s.rect(x + 5, GROUND - 34, 3, 34, STONE_S)
        for y in range(GROUND - 28, GROUND, 6):
            s.rect(x, y, 8, 1, STONE_S)
        s.rect(x - 1, GROUND - 35, 10, 2, STONE)
        s.rect(x - 1, GROUND - 36, 10, 1, SNOW)
        s.rect(x + 2, GROUND - 41, 4, 5, WIN)
        s.rect(x + 1, GROUND - 42, 6, 1, INK)
    s.end()
    for x in range(gx - 17, gx + 18):
        t = (x - gx) / 17
        y = round(GROUND - 33 - 13 * math.sqrt(max(0, 1 - t * t * 0.96)))
        s.rect(x, y, 1, 5, INK)
        if x % 3 == 0:
            s.put(x, y - 1, gold)
            s.put(x, y + 5, gold)
        else:
            s.put(x, y + 2, slate)
    s.conifer(gx - 31, 20); s.conifer(gx + 31, 22)
    s.xmas_tree(gx, 20)
    # Black lamp posts with gold and black banners along the paths.
    for x in (6, 150, 246, 270, 472, 496):
        s.lamp(x, 17, wreath=False)
        s.rect(x + 1, GROUND - 15, 3, 7, gold)
        s.rect(x + 1, GROUND - 12, 3, 2, INK)
    for x, seed in ((160, 3), (256, 4), (405, 5), (482, 6)):
        bare_tree(s, x, 26, random.Random(seed), (gold, WIN))
    s.snow_ground(2)
    s.save("flappy_city_wlf", preview)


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
    for city in (stl, gnv, sea, sf, mtn, msn, wlf):
        city(preview)
    candy(preview)
    print("Wrote the Jingle Flap cities to", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
