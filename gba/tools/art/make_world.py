"""Generates the town map: gba/graphics/world/world_map.bmp (512x512) and include/sb_world_layout.h.

The town is a 32x32 grid of 16x16 cells. build_layout() decides what goes in each cell; paint()
draws it. The layout header tells the game which cells are walkable and where the seven places are.

Layout characters:
  .  snow (walk)        :  path (walk)          T  pine tree        #  fence
  ~  frozen pond (walk, but slippery: you slide until something stops you, see world_map.cpp)
  o  rock (also the rocks and the fishing hole on the ice)
  B  building/object (blocked, drawn by a painter)        H  the horse (a sprite)
  1-7  doorstep of a place (walk; see sb_games.h: 1 flappy, 2 ping pong, 3 sled, 4 catch,
       5 fishing, 6 horse, 7 snowball fight)
  N  a family member stands here (walk tile, blocked while they stand on it); includes the two guide spots
  P  where you start
The roads, the round plaza and the pond are painted pixel by pixel from shapes (ROADS, PLAZA, POND), so
their edges are smooth. To move things around, edit build_layout() and the lists below it, then run:
    python3 tools/art/make_world.py [preview.png]
It checks the pond puzzle (you can always get off the ice, the present on the ice can be reached) and
prints the tile counts: both layers are 8bpp and the map uses most of the background VRAM (see
DEVELOPMENT_NOTES.md section 10), so keep an eye on them.
"""
import os
import sys
from canvas import Canvas, rgb, write_json, save_png

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "world")
N = 32
CELL = 16

# ----------------------------------------------------------------------------- palette
OUTL = rgb("#283048")
SNOW, SNOW_S, SNOW_D, SPARK = rgb("#f0f4fc"), rgb("#d8e0f0"), rgb("#b8c8e8"), rgb("#ffffff")
PATH, PATH_D, PATH_L = rgb("#d0b898"), rgb("#a88868"), rgb("#e8d8c0")
TREE_D, TREE_M, TREE_L, TRUNK, TRUNK_D = rgb("#205838"), rgb("#307848"), rgb("#48a060"), rgb("#805030"), rgb("#583820")
ICE, ICE_L, ICE_D, ICE_DD = rgb("#a8d8f0"), rgb("#d8f0f8"), rgb("#80b8e0"), rgb("#5890c8")
WOOD, WOOD_D, WOOD_L = rgb("#b87840"), rgb("#784820"), rgb("#d8a060")
ROCK, ROCK_D = rgb("#98a0b0"), rgb("#687080")
RED, RED_D, RED_L = rgb("#d84040"), rgb("#982830"), rgb("#f07070")
BLUE, BLUE_D = rgb("#4878d0"), rgb("#304890")
GREEN, GREEN_D = rgb("#40a050"), rgb("#287038")
WALL, WALL_D = rgb("#f0e0c0"), rgb("#c8b090")
WIN, WIN_D = rgb("#f8e070"), rgb("#d8a030")
GOLD, PINK, PURPLE = rgb("#f8d040"), rgb("#f080b0"), rgb("#9060c8")
BROWN, BROWN_L = rgb("#8a5a3a"), rgb("#b88060")
CARROT = rgb("#f08030")
BLACK = rgb("#303038")


# The town square: a round cobbled plaza (an ellipse, in map pixels) with the big Christmas tree in the
# middle. Its centre sits on a tile corner so mirrored 8x8 tiles can be shared (see count_tiles).
PLAZA = (248, 256, 76, 88)                  # centre x, centre y, radius x, radius y
TREE_X, TREE_BASE = 248, 256                # the tree's middle (between pixels 247 and 248) and where its branches end
# The Frozen Pond: an ellipse in map pixels, sized so the painted ice and the ice cells agree (every ice cell
# is at least 2/3 painted ice, every snow cell at most 1/4: you stop where the ice visibly ends).
POND = (112, 391, 68, 45)
POND_ICE = 0.9                              # ... a cell is ice when ellipse_r() of its centre is at most this
ROAD_WIDTH = 24                             # how wide the roads look (you walk on the middle cell)
FISHING_HOLE = (7, 23)                      # a hole in the ice (a blocked cell, 'o'): you slide up to it


def ellipse_r(e, x, y):
    cx, cy, rx, ry = e
    return ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2


def build_layout():
    g = [["." for _ in range(N)] for _ in range(N)]

    def fill(x0, y0, x1, y1, ch):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                g[y][x] = ch

    # Forest border, and a few pines in town.
    fill(0, 0, N - 1, 1, "T")
    fill(0, N - 3, N - 1, N - 1, "T")
    fill(0, 0, 1, N - 1, "T")
    fill(N - 2, 0, N - 1, N - 1, "T")
    for x, y in PINES:
        g[y][x] = "T"
    for x, y in FOREST_GAPS:
        g[y][x] = "."
    for x, y in FOREST_CLEARED:
        g[y][x] = "B"

    # The plaza: every cell whose centre is on the cobbles.
    for y in range(N):
        for x in range(N):
            if ellipse_r(PLAZA, x * CELL + 8, y * CELL + 8) <= 1.0:
                g[y][x] = ":"
    # Straight roads (one cell wide) from the plaza out to the four sides, and a path to every door.
    for (x0, y0, x1, y1) in ROADS:
        fill(x0, y0, x1, y1, ":")

    # Places (footprints are drawn by the painters below; their doormat is the cell under the door).
    fill(3, 3, 7, 5, "B")          # Reindeer Roost barn (door in the middle cell, x=5)
    fill(8, 4, 10, 4, "B")         # reindeer yard + sleigh (the reindeer are sprites, see world_map.cpp);
    g[5][10] = "B"                 #   only the sleigh's runners reach row 5, so you can walk in front of it
    g[6][5] = "1"
    fill(12, 3, 18, 5, "B")        # Toy Workshop (door x=15)
    g[6][15] = "4"
    for y in range(2, 7):          # Big Hill: the cells the drawn hill covers (40% or more)
        for x in range(22, 29):
            if hill_cover(x, y) >= 0.4:
                g[y][x] = "B"
    g[7][25] = "3"
    fill(2, 12, 6, 14, "B")        # Stable (door x=4)
    g[15][4] = "6"
    fill(7, 12, 10, 15, "#")       # paddock fence (open at the bottom: you walk up to the horse)
    fill(8, 13, 9, 14, "H")        # the horse (a sprite, see world_map.cpp)
    g[15][8] = "."
    g[15][9] = "."
    fill(22, 12, 26, 14, "B")      # Rec Hall (door x=24)
    g[15][24] = "2"
    for y in range(N):             # Frozen Pond
        for x in range(N):
            if ellipse_r(POND, x * CELL + 8, y * CELL + 8) <= POND_ICE:
                g[y][x] = "~"
    g[21][7] = "5"
    for x, y in ICE_ROCKS + (FISHING_HOLE,):
        g[y][x] = "o"
    # The Christmas tree: the trunk, the lowest branches and the presents (people walk behind the rest).
    fill(14, 12, 16, 16, "B")
    fill(13, 15, 17, 16, "B")

    # The family houses (the Peng house takes a bite out of the eastern forest) and their signs, the Snow
    # Fort, lamps, benches, snowmen.
    for (x, y, w, h, _family) in FAMILY_HOUSES:
        fill(x, y, x + w - 1, y + h - 1, "B")
    for (x, y, _name, _shift) in FAMILY_SIGNS:
        g[y][x] = "B"
    fill(24, 23, 28, 25, "B")      # the Snow Fort (gate in the middle cell, x=26)
    g[26][26] = "7"
    for x, y in LAMPS + BENCHES + SNOWMEN:
        g[y][x] = "B"
    for x, y in ROCKS:
        g[y][x] = "o"
    for x, y in PRESENT_PILES:
        g[y][x] = "B"

    # People and start.
    for x, y, _fav in NPC_SPOTS:
        g[y][x] = "N"
    for x, y in GUIDE_SPOTS:
        g[y][x] = "N"
    g[18][15] = "P"
    return g


ROADS = (
    (5, 7, 25, 7),      # the northern lane: Roost (5,6), Workshop (15,6) and the Big Hill (25,7)
    (15, 8, 15, 10),    # north road into the plaza
    (4, 17, 10, 17),    # west road
    (4, 16, 4, 16),     #   up to the Stable door (4,15)
    (7, 18, 7, 20),     #   down to the Frozen Pond (7,21)
    (20, 17, 29, 17),   # east road, the Ping Pong path: past the Rec Hall ...
    (24, 16, 24, 16),   #   up to the Rec Hall door (24,15)
    (29, 16, 29, 16),   #   ... on to the Peng family's door (29,16)
    (15, 21, 15, 25),   # south road
    (13, 26, 26, 26),   # the southern lane: Chen house (13,26), Zhang house (18,26), Snow Fort gate (26,26)
)
# The family houses with no game inside (x, y, width, height in cells, painter); the Toy Workshop and the
# Stable are family homes too (see FAMILY_SIGNS).
FAMILY_HOUSES = ((12, 24, 3, 2, "chen"), (17, 23, 3, 3, "zhang"), (28, 13, 3, 3, "peng"))
# The woods come right up behind the Roost and the Workshop (and fill the nook behind the sleigh), so there
# is no strip of snow back there that looks walkable but can't be reached.
BACK_PINES = tuple((x, 2) for x in range(4, 19) if x != 11) + ((8, 3), (9, 3), (10, 3), (11, 3), (11, 4), (11, 5))
# (Draw order, depth_audit.py: no walkable cell may have a pine right above it and another right below it. You'd
# stand in front of the top one's trunk and behind the bottom one's crown, and one sprite can't be both.)
PINES = BACK_PINES + ((2, 2), (3, 2), (2, 3), (11, 2), (19, 2), (20, 2), (9, 9), (29, 9), (2, 20),
         (29, 22), (2, 28), (3, 28), (8, 28), (9, 28), (29, 28), (21, 21))
FOREST_GAPS = ((30, 20), (30, 21))      # a little clearing in the eastern forest (a hidden present spot)
FOREST_CLEARED = ((30, 16),)            # no pine in front of the Peng house's door (blocked snow, no one stands there)
LAMPS = ((11, 11), (19, 11), (11, 20), (19, 20), (8, 18), (25, 18))
BENCHES = ((13, 21), (17, 21))
SNOWMEN = ((8, 9), (20, 10), (26, 19), (23, 28))
ROCKS = ((3, 7), (28, 10), (22, 19), (4, 27), (27, 15))
ICE_ROCKS = ((4, 23), (3, 24), (9, 24))
PRESENT_PILES = ((11, 6), (19, 6))
# Where the family stands: (cell x, cell y, favourite person or None). The game gives the people with a
# favourite their own spot (Billy loves fishing, Ella and Alyssa horses), then fills the others in this order.
# Only 4 or 5 people are left for the spots without a favourite (10 family members minus the player, the two
# guides and the three with a favourite), so there are only 5 of those, most useful line first: the SELECT
# music tip (the only place the game teaches it) and the START tip are always spoken, whoever the player is.
# The lines are npc_lines in world_map.cpp, in the same order.
NPC_SPOTS = ((22, 23, None), (3, 9, None), (24, 19, None), (24, 9, None), (7, 8, None),
             (5, 16, "Ella"), (7, 16, "Alyssa"), (9, 21, "Billy"))
# Adam (left of the tree) and Charly (right), facing south, beside the presents and off the walking line.
GUIDE_SPOTS = ((12, 16), (18, 16))
TREE_FRONT = (15, 17)            # stand here and press A facing up to "talk to the tree"
# Hidden golden presents: walkable, off the paths, not on people's spots. One is on the ice and can
# only be reached by sliding (main() checks this).
PRESENT_SPOTS = ((2, 4), (8, 24), (30, 21), (28, 27), (21, 2))

# Everything that can stand in front of or behind a person goes on the "top" layer (see paint()).
# These are its bounding boxes in map pixels: (x0, x1, top, base). "base" is the line on the ground:
# people standing lower than it are drawn in front, people standing higher are drawn behind.
OBJECTS = []


class LayerCanvas(Canvas):
    """The top layer. It remembers which object (an index in OBJECTS) drew each pixel, so depth_audit.py can
    tell, pixel by pixel, whether a person should be drawn in front of it or behind it, and it keeps nearer
    objects on top of farther ones. Every painter on this layer appends its OBJECTS box before it draws."""

    def __init__(self, w, h):
        super().__init__(w, h)
        self.owner = [-1] * (w * h)

    def set(self, x, y, c):
        """Like Canvas.set(), but a pixel of something nearer the viewer (a lower base line) is never painted
        over by something behind it, whatever order the painters run in."""
        if 0 <= x < self.w and 0 <= y < self.h:
            i = y * self.w + x
            k, j = len(OBJECTS) - 1, self.owner[i]
            if j >= 0 and j != k and OBJECTS[j][3] > OBJECTS[k][3]:
                return
            self.px[i] = c
            self.owner[i] = k


# ----------------------------------------------------------------------------- painters
def cell_hash(x, y):
    return (x * 73856093 ^ y * 19349663) & 0xFFFF


def paint_snow(c, x, y):
    """A little texture on a plain snow cell (only cells that are still all snow get one, so the edges of
    the paths and the pond don't make extra tiles)."""
    px, py = x * CELL, y * CELL
    if any(c.get(px + i, py + j) != SNOW for i in range(-1, CELL + 1) for j in range(-1, CELL + 1)
           if 0 <= px + i < N * CELL and 0 <= py + j < N * CELL):
        return
    h = cell_hash(x, y) % 6
    if h == 0:
        c.ascii(px + 3, py + 4, ["..s..", ".sSs."], {"s": SNOW_S, "S": SNOW_D})
    elif h == 1:
        c.set(px + 10, py + 9, SPARK)
        c.set(px + 4, py + 12, SNOW_S)
        c.set(px + 5, py + 12, SNOW_S)
    elif h == 2:
        c.ascii(px + 8, py + 2, ["SsS"], {"s": SNOW_S, "S": SNOW_D})


def paint_pavement(c, g):
    """The cobbled paths and the round plaza, painted from a pixel mask so the plaza's edge is a smooth curve
    and the roads join it without steps. Every edge gets 2 px of snow and a soft line, like a swept path."""
    import math
    W = N * CELL
    mask = bytearray(W * W)
    cx, cy, rx, ry = PLAZA
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            if ellipse_r(PLAZA, x + 0.5, y + 0.5) <= 1.0:
                mask[y * W + x] = 1
    cells = set()
    for (x0, y0, x1, y1) in ROADS:
        cells |= {(x, y) for x in range(x0, x1 + 1) for y in range(y0, y1 + 1)}
    cells |= {(x, y) for y in range(N) for x in range(N) if g[y][x] in "1234567"}
    # Roads are drawn ROAD_WIDTH px wide, centred on their cells (so a road is centred on the door it leads
    # to), a little wider than the one cell you walk on.
    hw = ROAD_WIDTH // 2
    for (x, y) in cells:
        for yy in range(y * CELL + 8 - hw, y * CELL + 8 + hw):
            for xx in range(x * CELL + 8 - hw, x * CELL + 8 + hw):
                mask[yy * W + xx] = 1
    for (x0, y0, x1, y1) in ROADS:
        for yy in range(y0 * CELL + 8 - hw, y1 * CELL + 8 + hw):
            for xx in range(x0 * CELL + 8 - hw, x1 * CELL + 8 + hw):
                mask[yy * W + xx] = 1
    near = sorted(((dx, dy) for dx in range(-3, 4) for dy in range(-3, 4) if 0 < dx * dx + dy * dy <= 9),
                  key=lambda d: d[0] * d[0] + d[1] * d[1])
    # Cobbles: a 16x16 pattern that is the same mirrored left-right and up-down, so the plaza (centred on a
    # tile corner) shares its mirrored edge tiles. Band A stones join the cells above and below.
    band_a, gap, band_b = "LLLdLLLLLLLLdLLL", "dddddddddddddddd", "pLLLLLLLLLLLLLLp"
    rows = [band_a] * 4 + [gap] + [band_b] * 6 + [gap] + [band_a] * 4
    cobble = [[{"p": PATH, "L": PATH_L, "d": PATH_D}[ch] for ch in row] for row in rows]
    for y in range(W):
        row = y * W
        for x in range(W):
            if not mask[row + x]:
                continue
            d = 99
            for dx, dy in near:
                xx, yy = x + dx, y + dy
                if not (0 <= xx < W and 0 <= yy < W) or not mask[yy * W + xx]:
                    d = math.sqrt(dx * dx + dy * dy)
                    break
            c.set(x, y, SNOW if d <= 2 else SNOW_S if d <= 3 else cobble[y % 16][x % 16])


def paint_doorstep(c, x, y):
    px, py = x * CELL, y * CELL
    c.rect(px + 2, py + 3, 12, 10, RED_D)
    c.rect(px + 3, py + 4, 10, 8, RED)
    c.hline(px + 4, px + 11, py + 6, GOLD)
    c.hline(px + 4, px + 11, py + 9, GOLD)


def paint_tree(c, x, y, top=0):
    """Pine tree in a cell; its crown pokes 8px into the cell above."""
    px, py = x * CELL, y * CELL - 8 + top
    OBJECTS.append((x * CELL + 1, x * CELL + 15, y * CELL - 8, y * CELL + CELL))
    rows = [
        ".......o........",
        "......oLo.......",
        ".....oLwLo......",
        ".....oMLMo......",
        "....oMwMMMo.....",
        "....oMMLMMo.....",
        "...oMMwwMMMo....",
        "...oMMMMMwMo....",
        "..owwMMMMMMDo...",
        "..oMMMwMMMMDo...",
        ".oMMMMMMwwMDDo..",
        ".oMwwMMMMMMDDo..",
        "oMMMMMMMMMMMDDo.",
        "oDDMMMMMMMMDDDo.",
        ".ooDDDDDDDDDDo..",
        "...ooooooooo....",
        "......oTTo......",
        "......oTdo......",
        "......oood......",
    ]
    rows = [r.ljust(16, ".") for r in rows]
    shifted = [r[15:] + r[:15] for r in rows]  # centre in the cell
    c.ascii(px, py, shifted, {"o": OUTL, "L": TREE_L, "M": TREE_M, "D": TREE_D, "w": SNOW, "T": TRUNK,
                              "d": TRUNK_D})
    c.ascii(px, py + 18, [".....SSSSS......".ljust(16, ".")[15:] + ".....SSSSS......"[:15]], {"S": SNOW_S})


def pond_depth(x, y):
    """How far (in pixels, roughly) the pixel is inside the pond's edge; negative outside."""
    import math
    cx, cy, rx, ry = POND
    dx, dy = x + 0.5 - cx, y + 0.5 - cy
    f = (dx / rx) ** 2 + (dy / ry) ** 2 - 1
    grad = 2 * math.sqrt((dx / (rx * rx)) ** 2 + (dy / (ry * ry)) ** 2) or 1e-6
    return -f / grad


def paint_pond(c):
    """The Frozen Pond, painted pixel by pixel: a smooth oval with a snowy lip, a bank on the far (north)
    side, a lighter rim of shallow ice, a few shine streaks and cracks, reeds and pebbles on the shore."""
    cx, cy, rx, ry = POND
    for y in range(cy - ry - 4, cy + ry + 4):
        for x in range(cx - rx - 4, cx + rx + 4):
            d = pond_depth(x, y)
            if d < -2.5:
                continue
            up = max(0.0, (cy - (y + 0.5)) / ry)          # 0 at the middle, 1 at the top
            bank = 3.5 * up ** 1.3                        # the snow bank's face, thickest at the far side
            if d < 0:
                col = SPARK if d < -1 else SNOW_S         # snowy lip
            elif d < bank:
                col = SNOW_S if d < bank - 1.2 else SNOW_D
            elif d < bank + 1:
                col = ICE_DD                              # where the bank meets the ice
            elif d < bank + 4 or (y > cy and d < 5):
                col = ICE_L                               # shallow rim
            else:
                col = ICE
            c.set(x, y, col)
    # Shine streaks and cracks on the ice.
    for (sx, sy) in ((cx - 36, cy - 20), (cx + 18, cy - 24), (cx - 10, cy + 14), (cx + 34, cy + 2)):
        for i in range(7):
            if pond_depth(sx + i, sy - i // 2) > 6:
                c.set(sx + i, sy - i // 2, ICE_L)
        for i in range(3):
            if pond_depth(sx + 2 + i, sy + 2 - i // 2) > 6:
                c.set(sx + 2 + i, sy + 2 - i // 2, ICE_L)
    for pts in (((cx - 52, cy + 4), (-1, 0), (-1, 1), (-1, 0), (-1, 1), (0, 1), (-1, 1)),
                ((cx + 46, cy - 10), (1, -1), (1, 0), (1, -1), (1, 0), (1, 0)),
                ((cx + 6, cy + 30), (1, 0), (1, 1), (1, 0), (1, 0), (1, 1), (1, 0)),
                ((cx - 24, cy - 2), (0, 1), (-1, 1), (0, 1), (1, 1), (0, 1))):
        x, y = pts[0]
        for (dx, dy) in pts[1:]:
            c.set(x, y, ICE_D)
            x, y = x + dx, y + dy
        c.set(x, y, ICE_D)
    # Reeds poking out of the snow on the near shore, and pebbles on the lip.
    for (rx0, ry0) in ((cx - 62, cy + 14), (cx + 60, cy + 12), (cx + 22, cy + 46)):
        c.ascii(rx0, ry0, [".b...", ".b.b.", "bkbk.", "kgkgb", ".gggk", "..g.."],
                {"b": BROWN, "k": BROWN_L, "g": GREEN_D})
    for (px0, py0) in ((cx - 70, cy - 4), (cx + 66, cy - 12), (cx - 30, cy + 47), (cx + 44, cy + 38)):
        c.ascii(px0, py0, [".oo.", "oRRo", "oDDo", ".oo."], {"o": OUTL, "R": ROCK, "D": ROCK_D})


def paint_ice_rock(c, x, y):
    """A boulder frozen into the pond (you slide up to it and stop)."""
    px, py = x * CELL, y * CELL
    c.ellipse(px + 8, py + 13, 8, 3, ICE_L)
    c.ascii(px, py + 1, [
        "................",
        ".....oooooo.....",
        "...ooSSwSSSoo...",
        "..oSSSSSSSSSSo..",
        "..oRSSSSSSSRRo..",
        ".oRRRRRRRRRRRDo.",
        ".oRRRRRRRRRRDDo.",
        ".oDRRRRRRRRDDDo.",
        ".oDDRRRRRRDDDDo.",
        "..oDDDDDDDDDDo..",
        "...oooooooooo...",
        "....dddddddd....",
    ], {"o": OUTL, "S": SNOW, "w": SPARK, "R": ROCK, "D": ROCK_D, "d": ICE_D})


def paint_fence(c, g, x, y):
    px, py = x * CELL, y * CELL

    def fence(xx, yy):
        return 0 <= xx < N and 0 <= yy < N and g[yy][xx] == "#"

    horiz = fence(x - 1, y) or fence(x + 1, y)
    vert = fence(x, y - 1) or fence(x, y + 1)
    if horiz:
        for yy in (5, 10):
            c.rect(px, py + yy, CELL, 2, WOOD)
            c.hline(px, px + CELL - 1, py + yy + 2, WOOD_D)
        c.hline(px, px + CELL - 1, py + 4, SNOW)
    if vert:
        c.rect(px + 6, py, 4, CELL, WOOD)
        c.vline(px + 10, py, py + CELL - 1, WOOD_D)
    c.rect(px + 6, py + 2, 4, 12, WOOD_L)
    c.rect(px + 6, py + 2, 4, 2, SNOW)
    c.outline_color(WOOD_L, OUTL) if False else None
    c.vline(px + 5, py + 2, py + 13, OUTL)
    c.vline(px + 10, py + 2, py + 13, OUTL)
    c.hline(px + 6, px + 9, py + 14, OUTL)


def paint_rock(c, x, y):
    px, py = x * CELL, y * CELL
    c.ascii(px, py + 2, [
        "................",
        "......oooo......",
        "....ooSSSSoo....",
        "...oSSSSSSSSo...",
        "..oSwSSSSSSSSo..",
        "..oRRSSSSSSRRo..",
        ".oRRRRRRRRRRRDo.",
        ".oRRRRRRRRRDDDo.",
        ".oDRRRRRRRDDDDo.",
        "..oDDDDDDDDDDo..",
        "...oooooooooo...",
        "....ssssssss....",
    ], {"o": OUTL, "S": SNOW, "w": SPARK, "R": ROCK, "D": ROCK_D, "s": SNOW_S})


def paint_lamp(c, x, y):
    px, py = x * CELL, y * CELL - 12
    OBJECTS.append((x * CELL + 5, x * CELL + 11, y * CELL - 12, y * CELL + CELL))
    c.ascii(px, py, [
        "......oooo......",
        ".....oYYYYo.....",
        ".....oYwYYo.....",
        ".....oYYYYo.....",
        "......oooo......",
        ".......kk.......",
        ".......kk.......",
        "......rkkr......",
        ".......kk.......",
        ".......kk.......",
        ".......kk.......",
        ".......kk.......",
        ".......kk.......",
        ".......kk.......",
        ".......kk.......",
        ".......kk.......",
        ".......kk.......",
        "......okkoo.....",
        ".....okkkkko....",
        "......SSSSS.....",
    ], {"o": OUTL, "Y": WIN, "w": SPARK, "k": BLACK, "r": RED, "S": SNOW_S})
    c.rect(px + 6, py + 7, 4, 1, GREEN)


def paint_bench(c, x, y):
    px, py = x * CELL, y * CELL
    c.ascii(px, py + 3, [
        "oooooooooooooooo",
        "oSSSSSSSSSSSSSSo",
        "oWWWWWWWWWWWWWWo",
        "oDDDDDDDDDDDDDDo",
        "oWWWWWWWWWWWWWWo",
        "oDDDDDDDDDDDDDDo",
        ".ok..........ko.",
        ".ok..........ko.",
        ".oo..........oo.",
    ], {"o": OUTL, "S": SNOW, "W": WOOD, "D": WOOD_D, "k": BLACK})


def paint_snowman(c, x, y):
    """A plain snowman (coal eyes, carrot nose, buttons, stick arms). Its outfit (hat, scarf, earmuffs) is a
    sprite drawn over it by world_map.cpp (outfit_dx/outfit_dy there are tuned to this head: 12 px wide,
    from 10 to 3 px above the top of its cell)."""
    px, py = x * CELL, y * CELL - 10
    OBJECTS.append((x * CELL + 1, x * CELL + 15, y * CELL - 10, y * CELL + CELL))
    rows = [
        ".....oooooo.....",
        "...oowwwwwwoo...",
        "..owwwwwwwwwso..",
        "..owwwkwwkwwso..",
        "..owwwwcccwwso..",
        "..owwwwwwwwsso..",
        "...owwwwwwsso...",
        "....oowwwsoo....",
        "t..owwwwwwwwo..t",
        ".towwwwkwwwwwot.",
        "..owwwwwwwwwso..",
        "..owwwwkwwwsso..",
        "...owwwwwwsso...",
        "..owwwwwwwwwso..",
        ".owwwwwwwwwwsso.",
        ".owwwwwwwwwwsso.",
        ".owwwwwwwwwssso.",
        "..owwwwwwwssso..",
        "...ooooooooooo..",
        "....SSSSSSSSS...",
    ]
    assert all(len(r) == 16 for r in rows)
    c.ascii(px, py, rows, {"o": OUTL, "k": BLACK, "w": SPARK, "c": CARROT, "s": SNOW_S, "S": SNOW_D,
                           "t": TRUNK})


def paint_snow_fort(c, cx, cy):
    """The Snow Fort (Snowball Fight), 5 x 3 cells: a wall of snow blocks with battlements, a round tower
    at each end with a red flag, an arched gate in the middle (its doormat is below it), and piles of
    snowballs. It looks like the fort you defend in the game (tools/art/make_snowball.py)."""
    px, py, pw = cx * CELL, cy * CELL - 6, 5 * CELL
    base = (cy + 3) * CELL
    OBJECTS.append((px, px + pw, py - 14, base))
    wall_top = py + 10
    # The wall: rows of snow blocks.
    for y in range(wall_top, base):
        row = (y - wall_top) // 6
        for x in range(px + 6, px + pw - 6):
            edge = (y - wall_top) % 6 == 5 or (x - px + (row % 2) * 6) % 12 == 0
            c.set(x, y, SNOW_D if edge else (SPARK if (y - wall_top) % 6 == 0 else SNOW))
    # Battlements along the top.
    for x0 in range(px + 8, px + pw - 10, 10):
        c.rect(x0, wall_top - 6, 6, 6, SNOW)
        c.hline(x0, x0 + 5, wall_top - 6, SPARK)
        c.vline(x0 + 5, wall_top - 5, wall_top - 1, SNOW_S)
    # Round towers at both ends, a little taller.
    for tx in (px + 1, px + pw - 15):         # (their outlines stay inside the fort's cells)
        top_y = py - 2
        for y in range(top_y, base):
            for x in range(tx, tx + 14):
                shade = SNOW_S if x >= tx + 10 else SPARK if x <= tx + 2 else SNOW
                if (y - top_y) % 7 == 6:
                    shade = SNOW_D
                c.set(x, y, shade)
        for x0 in (tx, tx + 5, tx + 10):        # tower battlements
            c.rect(x0, top_y - 4, 4, 4, SNOW)
        c.vline(tx + 7, top_y - 14, top_y - 4, BROWN)   # flag pole and flag
        c.ascii(tx + 8, top_y - 14, ["rrrr", "rrrrr", "rrrr", "r"], {"r": RED})
        c.rect(tx, top_y - 4, 14, 1, OUTL)
        c.vline(tx - 1, top_y - 4, base - 1, OUTL)
        c.vline(tx + 14, top_y - 4, base - 1, OUTL)
    # The gate: a dark arch in the middle.
    gx = px + pw // 2 - 7
    for y in range(base - 18, base):
        for x in range(gx, gx + 14):
            dx = x - (gx + 6.5)
            if y >= base - 12 or dx * dx + (y - (base - 12)) ** 2 * 2.2 <= 49:
                c.set(x, y, BLUE_D if y < base - 3 else OUTL)
    for x in range(gx - 1, gx + 15):            # snow lintel over the arch
        if c.get(x, base - 19) is not None:
            c.set(x, base - 19, SNOW_D)
    # Snowball piles beside the gate.
    for bx in (px + 16, px + pw - 22):
        for (dx, dy) in ((0, 0), (5, 0), (10, 0), (2, -4), (7, -4), (5, -8)):
            c.ellipse(bx + dx + 2.5, base - 4 + dy, 2.6, 2.4, SPARK, outline=None)
            c.set(bx + dx + 3, base - 3 + dy, SNOW_D)
            c.set(bx + dx + 4, base - 3 + dy, SNOW_D)
    # Shade the bottom of the wall, then outline the whole fort so it stands out from the snow.
    for x in range(px + 14, px + pw - 14):
        for y in (base - 2, base - 1):
            if c.get(x, y) in (SNOW, SPARK):
                c.set(x, y, SNOW_S)
    marks = []
    for y in range(py - 20, base):              # (inside the fort's cells: nothing pokes out at the sides or
        for x in range(px, px + pw):            # under it, where people walk beside it)
            if c.get(x, y) is None and any(c.get(x + dx, y + dy) is not None and
                                           px - 1 <= x + dx <= px + pw and py - 20 <= y + dy <= base
                                           for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                marks.append((x, y))
    for x, y in marks:
        c.set(x, y, OUTL)


def paint_presents(c, x, y):
    px, py = x * CELL, y * CELL
    def box(bx, by, w, h, col, ribbon):
        c.rect(px + bx, py + by, w, h, OUTL)
        c.rect(px + bx + 1, py + by + 1, w - 2, h - 2, col)
        c.vline(px + bx + w // 2, py + by + 1, py + by + h - 2, ribbon)
        c.hline(px + bx + 1, px + bx + w - 2, py + by + h // 2, ribbon)
    box(0, 7, 9, 9, RED, GOLD)
    box(7, 9, 9, 7, BLUE, SNOW)
    box(4, 1, 8, 8, GREEN, RED)
    c.ascii(px + 6, py, ["o.o", ".o."], {"o": RED})


def paint_house(c, cx, cy, roof, roof_d, wall=WALL, wall_d=WALL_D, w=3, h=3, door=True, sign=None):
    """A cottage occupying w x h cells, roof with snow, door at the bottom middle."""
    px, py, pw, ph = cx * CELL, cy * CELL - 8, w * CELL, h * CELL + 8
    OBJECTS.append((px, px + pw, py - 7, py + ph))
    roof_h = ph // 2 + 2
    # roof
    for i in range(roof_h):
        inset = max(0, 3 - i // 2)
        c.hline(px + inset, px + pw - 1 - inset, py + i, roof if i % 4 != 3 else roof_d)
    c.rect(px + 2, py, pw - 4, 4, SNOW)
    c.hline(px + 2, px + pw - 3, py + 4, SNOW_S)
    for i in range(0, pw - 6, 5):
        c.set(px + 4 + i, py + 5, SNOW)
        c.set(px + 5 + i, py + 5, SNOW)
        c.set(px + 4 + i, py + 6, SNOW_S)
    c.hline(px, px + pw - 1, py + roof_h - 1, roof_d)
    # chimney: it goes down through the snow on the roof into the roof's colour, so it sits on the roof
    # (the snow cap is the same white as the ground behind it), with an outline so it reads on the snow.
    ch_x = px + pw - 14
    c.rect(ch_x - 1, py - 6, 8, 12, OUTL)
    c.rect(ch_x, py - 4, 6, 10, RED_D if roof != RED else WALL_D)
    c.rect(ch_x, py - 5, 6, 2, SNOW)
    # walls
    wy = py + roof_h
    c.rect(px + 2, wy, pw - 4, ph - roof_h, wall)
    c.rect(px + 2, py + ph - 3, pw - 4, 3, wall_d)
    # windows (warm light)
    for wx in (px + 6, px + pw - 16):
        c.rect(wx, wy + 4, 10, 8, OUTL)
        c.rect(wx + 1, wy + 5, 8, 6, WIN)
        c.hline(wx + 1, wx + 8, wy + 8, WIN_D)
        c.vline(wx + 5, wy + 5, wy + 10, WIN_D)
        c.rect(wx, wy + 12, 10, 2, SNOW)
    if door:
        dx = px + pw // 2 - 5
        c.rect(dx, py + ph - 15, 10, 15, OUTL)
        c.rect(dx + 1, py + ph - 14, 8, 14, BROWN)
        c.vline(dx + 5, py + ph - 14, py + ph - 1, BROWN_L)
        c.set(dx + 7, py + ph - 8, GOLD)
        # wreath
        c.ascii(dx + 2, py + ph - 13, [".gg.", "g..g", "grrg", ".gg."], {"g": GREEN, "r": RED})
    # outline around the whole building
    c.rect(px, py + roof_h - 1, 2, ph - roof_h + 1, OUTL)
    c.rect(px + pw - 2, py + roof_h - 1, 2, ph - roof_h + 1, OUTL)
    c.hline(px, px + pw - 1, py + ph - 1, OUTL)
    if sign:
        sign(c, px, py, pw, ph)


def paint_lights(c, px, py, w):
    cols = [RED, GOLD, GREEN, BLUE]
    for i in range(0, w, 4):
        c.set(px + i, py + (1 if (i // 4) % 2 else 0), OUTL)
        c.set(px + i + 2, py + 2, cols[(i // 4) % 4])


def paint_roost(top, base):
    paint_house(top, 3, 3, WOOD, WOOD_D, wall=rgb("#c89060"), wall_d=WOOD_D, w=5, h=3)
    # Santa's sleigh, facing right, full of presents. The two reindeer (sprites, see world_map.cpp:
    # REINDEER_A/B) stand in front of it on its right, and the harness lines below join them up.
    px, py = 8 * CELL + 1, 4 * CELL + 6
    base.ascii(px, py, [
        "......................",
        "..rG.bb...............",
        "..rGgbbb..............",
        ".oooooooooooooo.......",
        "oRRRRRRRRRRRRRRo....oo",
        "oRRYRRRRRRRRRRRRo..oRo",
        "oRRRRRRRRRRRRRRRRooRRo",
        "oRRRRRRRRRRRRRRRRRRRo.",
        ".oDDDDDDDDDDDDDDDDDo..",
        "..oooooooooooooooooo..",
        "...o....o.....o.......",
        "oYYYYYYYYYYYYYYYYYYYYo",
        ".oooooooooooooooooooo.",
    ], {"o": OUTL, "R": RED, "D": RED_D, "Y": GOLD, "G": GREEN, "g": GREEN_D, "r": RED_L, "b": BLUE})
    # harness: gold lines from the front of the sleigh to the two reindeer
    for (x0, y0, x1, y1) in ((px + 20, py + 6, 166, 68), (px + 20, py + 7, 179, 82)):
        steps = max(abs(x1 - x0), abs(y1 - y0))
        for i in range(steps + 1):
            base.set(x0 + (x1 - x0) * i // steps, y0 + (y1 - y0) * i // steps, GOLD)


# ----------------------------------------------------------------------------- family houses and their signs
# Five families have a house in town, each with a small sign: the Chen family's blue ranch by the pond, the
# Zhang family's red brick house next door, the Peng family's house past the Rec Hall (at the end of the
# Ping Pong path), the Qiu family at the Toy Workshop and the Wong family at the Stable. The signs show last
# names: an exception to the first-names rule, for house signs only (docs/decisions/0010-family-house-signs.md).
# The houses are drawn after the real ones' style (no street addresses anywhere in the repo or the game).
# (cell x, cell y, name, board shift in px: a multiple of 8, so the "family" line stays the same tiles)
FAMILY_SIGNS = ((11, 25, "Chen", -8), (21, 25, "Zhang", 0), (27, 16, "Peng", 8), (17, 6, "Qiu", 0), (3, 15, "Wong", -8))

# A tiny font for the signs: capitals 6 px tall, lower case 4 px (rows 2-5), descenders down to row 7.
SIGN_FONT = {
    "C": [".###", "#...", "#...", "#...", "#...", ".###"],
    "P": ["###.", "#..#", "#..#", "###.", "#...", "#..."],
    "Q": [".##.", "#..#", "#..#", "#..#", "#.##", ".###"],
    "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", ".#.#."],
    "Z": ["####", "...#", "..#.", ".#..", "#...", "####"],
    "a": ["....", "....", ".###", "#..#", "#..#", ".###"],
    "e": ["....", "....", ".##.", "####", "#...", ".###"],
    "f": [".##", "#..", "###", "#..", "#..", "#.."],
    "g": ["....", "....", ".###", "#..#", "#..#", ".###", "...#", "###."],
    "h": ["#...", "#...", "###.", "#..#", "#..#", "#..#"],
    "i": ["#", ".", "#", "#", "#", "#"],
    "l": ["#", "#", "#", "#", "#", "#"],
    "m": [".....", ".....", "####.", "#.#.#", "#.#.#", "#.#.#"],
    "n": ["....", "....", "###.", "#..#", "#..#", "#..#"],
    "o": ["....", "....", ".##.", "#..#", "#..#", ".##."],
    "u": ["....", "....", "#..#", "#..#", "#..#", ".###"],
    "y": ["....", "....", "#..#", "#..#", "#..#", ".###", "...#", "###."],
}
SIGN_W, SIGN_H = 28, 21                     # the board, frame included


def sign_text_width(text):
    return sum(len(SIGN_FONT[ch][0]) for ch in text) + len(text) - 1


def paint_sign_text(c, x, y, text, col):
    for ch in text:
        rows = SIGN_FONT[ch]
        c.ascii(x, y, rows, {"#": col})
        x += len(rows[0]) + 1


def paint_family_sign(c, cx, cy, name, shift=0):
    """A wooden sign on two posts on cell (cx, cy): "<name>" over "family", dark letters on a light board. The
    board is wider than the cell (28 px) and pokes 11 px up into the cell above. Every sign has the same board
    at the same place in its cell, so the "family" line is the same 8x8 tiles on all of them (VRAM)."""
    x0 = cx * CELL + 8 - SIGN_W // 2 + shift
    base = (cy + 1) * CELL
    y0 = base - 5 - SIGN_H
    OBJECTS.append((x0, x0 + SIGN_W, y0, base))
    for px in (x0 + 5, x0 + SIGN_W - 7):    # posts
        c.rect(px, y0 + SIGN_H - 1, 2, 5, WOOD_D)
        c.set(px - 1, y0 + SIGN_H + 3, OUTL)
    c.rect(x0, y0, SIGN_W, SIGN_H, OUTL)
    c.rect(x0 + 1, y0 + 1, SIGN_W - 2, SIGN_H - 2, WOOD)
    c.rect(x0 + 2, y0 + 2, SIGN_W - 4, SIGN_H - 4, WALL)
    c.hline(x0 + 1, x0 + SIGN_W - 2, y0, SNOW)          # snow on the top edge
    c.hline(x0 + 2, x0 + SIGN_W - 3, y0 - 1, SNOW)
    c.set(x0 + 1, y0 - 1, OUTL)
    c.set(x0 + SIGN_W - 2, y0 - 1, OUTL)
    paint_sign_text(c, x0 + (SIGN_W - sign_text_width(name) + 1) // 2, y0 + 2, name, OUTL)
    paint_sign_text(c, x0 + (SIGN_W - sign_text_width("family") + 1) // 2, y0 + 11, "family", WOOD_D)


SIDING_BLUE, SIDING_BLUE_D, SIDING_BLUE_L = rgb("#6890d8"), rgb("#4868b0"), rgb("#90b0e8")
SLATE, SLATE_D = rgb("#606878"), rgb("#404858")
BRICK, BRICK_D, MORTAR = rgb("#b84830"), rgb("#883020"), rgb("#d8b8a0")
TAN, TAN_D, TAN_L = rgb("#d8c098"), rgb("#b09870"), rgb("#e8d8b8")
ROOF_BROWN, ROOF_BROWN_D = rgb("#705040"), rgb("#503428")
GARAGE, GARAGE_D = rgb("#e8e8f0"), rgb("#b8b8c8")


def roof_rows(c, x0, x1, y0, rows, col, col_d, slope=1):
    """A roof seen from the front: `rows` rows, each `slope` px wider per side than the one above, ending at
    x0..x1 at the bottom; snow on the top rows, an eave line at the bottom."""
    for i in range(rows):
        inset = (rows - 1 - i) * slope
        line = col_d if i % 3 == 2 else col
        c.hline(x0 + inset, x1 - inset, y0 + i, line)
        c.set(x0 + inset - 1, y0 + i, OUTL)
        c.set(x1 - inset + 1, y0 + i, OUTL)
    c.hline(x0 + (rows - 1) * slope, x1 - (rows - 1) * slope, y0 - 1, OUTL)
    for i in range(min(3, rows)):                       # snow on top
        inset = (rows - 1 - i) * slope
        c.hline(x0 + inset, x1 - inset, y0 + i, SNOW if i < 2 else SNOW_S)
    c.hline(x0 - 1, x1 + 1, y0 + rows, OUTL)


def window(c, x, y, w=8, h=8, frame=SNOW):
    c.rect(x - 1, y - 1, w + 2, h + 2, OUTL)
    c.rect(x, y, w, h, frame)
    c.rect(x + 1, y + 1, w - 2, h - 2, WIN)
    c.hline(x + 1, x + w - 2, y + h // 2, WIN_D)
    c.vline(x + w // 2, y + 1, y + h - 2, WIN_D)


def front_door(c, x, y, h=14, col=BROWN, wreath=True):
    c.rect(x - 1, y - 1, 10, h + 1, OUTL)
    c.rect(x, y, 8, h, col)
    c.vline(x + 4, y, y + h - 1, BROWN_L if col == BROWN else OUTL)
    c.set(x + 6, y + h // 2 + 1, GOLD)
    if wreath:
        c.ascii(x + 2, y + 1, [".gg.", "g..g", "grrg", ".gg."], {"g": GREEN, "r": RED})


def garage_door(c, x, y, w, h):
    c.rect(x - 1, y - 1, w + 2, h + 1, OUTL)
    c.rect(x, y, w, h, GARAGE)
    for yy in range(y + 1, y + h):
        if yy % 4 == 3:                                 # (lined up with the map, so doors share tiles)
            c.hline(x, x + w - 1, yy, GARAGE_D)


def paint_chen_house(c, cx, cy):
    """The Chen family's house: a blue one-storey ranch with a low snowy roof, an attached garage on the left,
    a covered front porch and a wreath on the door. 3 x 2 cells."""
    px, py, pw = cx * CELL, cy * CELL - 8, 3 * CELL
    base = (cy + 2) * CELL
    OBJECTS.append((px, px + pw, py - 2, base))
    roof_rows(c, px + 1, px + pw - 2, py, 14, SLATE, SLATE_D)
    wy = py + 15
    for y in range(wy, base):                           # blue siding
        c.hline(px + 1, px + pw - 2, y, SIDING_BLUE_D if y % 4 == 3 else SIDING_BLUE)
    c.vline(px, wy, base - 1, OUTL)
    c.vline(px + pw - 1, wy, base - 1, OUTL)
    c.vline(px + 1, wy, base - 1, SNOW)                 # white corner trim
    c.vline(px + pw - 2, wy, base - 1, SNOW)
    garage_door(c, px + 4, wy + 5, 16, base - wy - 5)   # garage on the left
    c.vline(px + 21, wy, base - 1, SNOW)
    # porch: a little roof on two white posts over the door and a window
    c.hline(px + 22, px + pw - 3, wy + 1, SNOW)
    c.hline(px + 22, px + pw - 3, wy + 2, SLATE_D)
    for x in (px + 23, px + pw - 4):
        c.vline(x, wy + 3, base - 2, SNOW)
    front_door(c, px + 26, base - 15)
    window(c, px + 37, wy + 6, 6, 7)
    c.hline(px + 22, px + pw - 3, base - 1, SNOW_S)     # porch step
    c.hline(px, px + pw - 1, base - 1, OUTL)


def brick_wall(c, x0, x1, y0, y1):
    """Red brick: 8 x 4 bricks lined up with the map's 8x8 tile grid (so the wall repeats the same tiles)."""
    for y in range(y0, y1):
        for x in range(x0, x1):
            row = y // 4
            joint = y % 4 == 3 or (x + (4 if row % 2 else 0)) % 8 == 0
            c.set(x, y, MORTAR if joint else (BRICK_D if y % 4 == 2 else BRICK))     # (a shaded lower edge)


def paint_zhang_house(c, cx, cy):
    """The Zhang family's house: a red brick two-storey with a steep snowy roof, an attached one-storey
    garage on the left, two upstairs windows and a wreath on the door. 3 x 3 cells."""
    px, py, pw = cx * CELL, cy * CELL - 8, 3 * CELL
    base = (cy + 3) * CELL
    mx = px + 17                                        # the two-storey part: mx .. px + pw - 1
    OBJECTS.append((px, px + pw, py - 6, base))
    # chimney
    c.rect(mx + 4, py - 6, 7, 12, OUTL)
    c.rect(mx + 5, py - 4, 5, 10, BRICK_D)
    c.rect(mx + 5, py - 5, 5, 2, SNOW)
    roof_rows(c, mx + 1, px + pw - 2, py, 14, RED_D, OUTL)
    wy = py + 15
    brick_wall(c, mx + 1, px + pw - 1, wy, base)
    c.vline(mx, wy, base - 1, OUTL)
    c.vline(px + pw - 1, wy, base - 1, OUTL)
    window(c, px + 20, wy + 4)                          # upstairs (16 px apart: the same tiles twice)
    window(c, px + 36, wy + 4)
    c.rect(px + 20, wy + 12, 8, 1, SNOW)
    c.rect(px + 36, wy + 12, 8, 1, SNOW)
    c.hline(mx + 1, px + pw - 2, wy + 16, SNOW_S)       # the line between the storeys
    front_door(c, mx + 3, base - 15)
    window(c, px + 36, base - 13, 8, 7)
    # the garage: a lower roof, then a brick front with a white door
    gy = py + 26
    roof_rows(c, px + 1, mx - 1, gy, 6, RED_D, OUTL, slope=0)
    brick_wall(c, px + 1, mx, gy + 7, base)
    c.vline(px, gy, base - 1, OUTL)
    garage_door(c, px + 3, gy + 11, 12, base - gy - 11)
    c.hline(px, px + pw - 1, base - 1, OUTL)


def paint_peng_house(c, cx, cy):
    """The Peng family's house: a big two-storey with tan siding, a wide two-car garage on the left and a brick
    front around the door under its own little gable. At the end of the Ping Pong path. 3 x 3 cells."""
    px, py, pw = cx * CELL, cy * CELL - 8, 3 * CELL
    base = (cy + 3) * CELL
    OBJECTS.append((px, px + pw, py - 1, base))
    roof_rows(c, px + 1, px + pw - 2, py, 13, ROOF_BROWN, ROOF_BROWN_D)
    wy = py + 14
    for y in range(wy, base):                           # tan siding
        c.hline(px + 1, px + pw - 2, y, TAN_D if y % 4 == 3 else TAN)
    c.vline(px, wy, base - 1, OUTL)
    c.vline(px + pw - 1, wy, base - 1, OUTL)
    window(c, px + 4, wy + 4)                           # upstairs (16 px apart: the same tiles three times)
    window(c, px + 20, wy + 4)
    window(c, px + 36, wy + 4)
    c.hline(px + 1, px + pw - 2, wy + 15, SNOW_S)
    # the two-car garage
    garage_door(c, px + 4, wy + 21, 16, base - wy - 21)
    c.hline(px + 2, px + 22, wy + 19, SNOW)
    # the entry: brick under a little gable, the door over the end of the path
    brick_wall(c, px + 25, px + pw - 2, wy + 17, base)
    c.ascii(px + 23, wy + 13, ["......oo.......", ".....oRRo......", "....oRRRRo.....",
                               "...oRRRRRRo....", "..oSSSSSSSSo...", ".oooooooooooo.."],
            {"o": OUTL, "R": ROOF_BROWN, "S": SNOW})
    front_door(c, px + 28, base - 15)
    window(c, px + 39, base - 13, 5, 7)
    c.hline(px, px + pw - 1, base - 1, OUTL)


def paint_workshop(c):
    def sign(c, px, py, pw, ph):
        # candy cane pillars + big present sign
        for x0 in (px + 2, px + pw - 6):
            for i in range(ph // 2):
                c.rect(x0, py + ph // 2 + i - 2, 4, 1, RED if (i // 2) % 2 else SNOW)
        c.rect(px + pw // 2 - 8, py + 8, 16, 12, OUTL)
        c.rect(px + pw // 2 - 7, py + 9, 14, 10, GREEN)
        c.vline(px + pw // 2, py + 9, py + 18, GOLD)
        c.hline(px + pw // 2 - 7, px + pw // 2 + 6, py + 13, GOLD)
        paint_lights(c, px + 4, py + ph // 2 - 1, pw - 8)
    paint_house(c, 12, 3, GREEN, GREEN_D, wall=rgb("#f8d8b0"), w=7, h=3, sign=sign)


def paint_big_paddle(c, cx, cy):
    """A giant table tennis bat leaning on the roof, tilted, drawn by rotating a real paddle shape:
    a round blade (red rubber, thin black edge, a visible wooden side for thickness) and a flared handle."""
    import math
    RUBBER, RUBBER_D, RUBBER_L = rgb("#e83838"), rgb("#b02838"), rgb("#ff8c8c")
    EDGE, SIDE = rgb("#303038"), rgb("#c89058")
    angle = math.radians(-28)                      # leaning to the right
    ca, sa = math.cos(angle), math.sin(angle)
    RX, RY = 12.5, 13.5                            # blade half-width / half-height
    HL = 14                                         # handle length below the blade

    def shape(u, v):
        """What is at local point (u, v)? (v grows down the handle.)"""
        d = (u / RX) ** 2 + (v / RY) ** 2
        if d <= 1.0:
            if d > 0.86:
                return "edge"
            if u < -0.25 * RX and v < -0.2 * RY and d < 0.55 and d > 0.25:
                return "shine"
            return "rubber_d" if (u * 0.7 + v) > 0.55 * RY else "rubber"
        if RY - 3 <= v <= RY + HL:
            t = (v - (RY - 3)) / (HL + 3)
            half = 2.2 + 1.6 * t * t                  # the grip flares out at the end
            if abs(u) <= half:
                if v >= RY + HL - 1.5:
                    return "cap"
                return "grip_l" if int(v) % 4 == 0 else "grip"
        return None

    def raster(ox, oy, side):
        for y in range(-26, 27):
            for x in range(-26, 27):
                u = x * ca + y * sa
                v = -x * sa + y * ca
                what = shape(u, v)
                if what is None:
                    continue
                if side:
                    col = SIDE if what in ("edge", "rubber", "rubber_d", "shine") else WOOD_D
                else:
                    col = {"edge": EDGE, "rubber": RUBBER, "rubber_d": RUBBER_D, "shine": RUBBER_L,
                           "grip": WOOD, "grip_l": WOOD_L, "cap": WOOD_D}[what]
                c.set(cx + ox + x, cy + oy + y, col)

    # shadow on the roof
    c.ellipse(cx + 6, cy + 24, 15, 3, rgb("#3868b0"))
    # the side of the bat (its thickness) first, then the face on top
    raster(2, 2, True)
    raster(1, 1, True)
    raster(0, 0, False)
    # outline everything
    marks = []
    for y in range(cy - 30, cy + 31):
        for x in range(cx - 30, cx + 31):
            if c.get(x, y) in (None, BLUE, BLUE_D, SNOW, SNOW_S, rgb("#3868b0")):
                if any(c.get(x + dx, y + dy) in (RUBBER, RUBBER_D, RUBBER_L, EDGE, SIDE, WOOD, WOOD_L, WOOD_D)
                       for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    marks.append((x, y))
    for x, y in marks:
        c.set(x, y, OUTL)
    # the ball, flying past
    bx, by = cx - 20, cy - 10
    c.ellipse(bx, by, 3.5, 3.5, SPARK, OUTL)
    c.set(bx - 1, by - 1, rgb("#ffffff"))
    c.set(bx + 1, by + 1, rgb("#c8d8f0"))
    for i in range(3):
        c.set(bx - 6 - i * 3, by + 2 + i, rgb("#c8d8f0"))


def paint_rec_hall(c):
    def sign(c, px, py, pw, ph):
        # The paddle stands on the roof, in front of anyone walking behind the hall (it is part of the hall's
        # top-layer picture, and paint() stretches the hall's box up to its top).
        paint_big_paddle(c, px + pw // 2 + 4, py - 2)
        paint_lights(c, px + 4, py + ph // 2 - 1, pw - 8)
    paint_house(c, 22, 12, BLUE, BLUE_D, wall=rgb("#e8e0f0"), w=5, h=3, sign=sign)


def paint_stable(c):
    def sign(c, px, py, pw, ph):
        # big barn doors with white X
        dx, dy = px + pw // 2 - 10, py + ph - 20
        c.rect(dx, dy, 20, 20, OUTL)
        c.rect(dx + 1, dy + 1, 18, 19, RED_D)
        for i in range(18):
            c.set(dx + 1 + i, dy + 1 + i, SNOW)
            c.set(dx + 18 - i, dy + 1 + i, SNOW)
        c.vline(dx + 10, dy + 1, dy + 19, OUTL)
    paint_house(c, 2, 12, RED_D, OUTL, wall=RED, wall_d=RED_D, w=5, h=3, door=False, sign=sign)


def paint_paddock_ground(c):
    """Trampled hay under the horse (the horse itself is a sprite)."""
    for y in range(13 * CELL, 15 * CELL):
        for x in range(8 * CELL, 10 * CELL):
            if cell_hash(x, y) % 7 == 0:
                c.set(x, y, rgb("#d8c080"))
            elif cell_hash(x, y) % 11 == 0:
                c.set(x, y, SNOW_D)


HILL = (22 * CELL, 2 * CELL - 4, 29 * CELL - 1, 7 * CELL - 1)    # the Big Hill's box in map pixels


def hill_half(y):
    """The Big Hill's centre x and half width on pixel row y (None above or below it)."""
    x0, y0, x1, y1 = HILL
    if not y0 <= y <= y1:
        return None
    cx, w = (x0 + x1) // 2, (x1 - x0) // 2
    t = (y - y0) / (y1 - y0)
    return cx, int(w * (0.35 + 0.65 * t ** 0.6))


def hill_cover(x, y):
    """How much of cell (x, y) the drawn hill covers (0..1)."""
    n = 0
    for yy in range(y * CELL, y * CELL + CELL):
        h = hill_half(yy)
        if h:
            cx, half = h
            n += max(0, min(x * CELL + CELL, cx + half + 2) - max(x * CELL, cx - half - 1))
    return n / (CELL * CELL)


def paint_hill(c):
    x0, y0, x1, y1 = HILL
    cx, w = (x0 + x1) // 2, (x1 - x0) // 2
    for y in range(y0, y1 + 1):
        half = hill_half(y)[1]
        for x in range(cx - half, cx + half + 1):
            d = (x - (cx - half)) / max(1, 2 * half)
            col = SNOW if d < 0.55 else SNOW_S if d < 0.8 else SNOW_D
            c.set(x, y, col)
        c.set(cx - half - 1, y, OUTL)
        c.set(cx + half + 1, y, OUTL)
    c.hline(cx - int(w * 0.35), cx + int(w * 0.35), y0 - 1, OUTL)
    # sled tracks down the slope
    for y in range(y0 + 10, y1 - 2, 2):
        t = (y - y0) / (y1 - y0)
        c.set(cx - 4 + int(6 * t), y, SNOW_D)
        c.set(cx + 2 + int(6 * t), y, SNOW_D)
    # flag on top
    c.vline(cx, y0 - 14, y0 + 2, OUTL)
    c.rect(cx + 1, y0 - 14, 8, 5, RED)
    c.hline(cx + 1, cx + 8, y0 - 15, OUTL)
    c.hline(cx + 1, cx + 8, y0 - 9, OUTL)
    # small pines on the hill
    for tx, ty in ((cx - 30, y0 + 40), (cx + 34, y0 + 46)):
        c.ascii(tx, ty, ["..o..", ".oMo.", ".oMo.", "oMMMo", "oMMDo", ".ooo.", "..T.."],
                {"o": OUTL, "M": TREE_M, "D": TREE_D, "T": TRUNK})
    # a red sled waiting at the bottom
    sx, sy = cx - 8, y1 - 10
    c.ascii(sx, sy, ["oooooooooooo..", "oRRRRRRRRRRRo.", "oRRRRRRRRRRRo.", ".oooooooooooo.",
                     "oY.........Yo.", ".oYYYYYYYYYY.."], {"o": OUTL, "R": RED, "Y": GOLD})


def paint_pond_extras(c):
    # The fishing hole (you slide up to it and stop), and a stool and bucket by the doormat on the shore.
    hx, hy = FISHING_HOLE
    px, py = hx * CELL, hy * CELL
    c.ellipse(px + 8, py + 9, 8, 5.5, OUTL)       # (not ellipse's outline: that outlines the colour everywhere)
    c.ellipse(px + 8, py + 9, 7, 4.5, SNOW_S)
    c.ellipse(px + 8, py + 9, 5, 3, ICE_DD)
    c.ellipse(px + 8, py + 10, 3.5, 1.8, rgb("#285890"))
    c.set(px + 6, py + 8, ICE_L)
    mx, my = 7 * CELL, 21 * CELL
    c.ascii(mx + 17, my + 2, [".oooo.", "oWWWWo", ".oDDo.", ".o..o."], {"o": OUTL, "W": WOOD, "D": WOOD_D})
    c.ascii(mx - 9, my + 5, [".ooo.", "oBBBo", "oBkBo", ".ooo."], {"o": OUTL, "B": BLUE, "k": BLUE_D})


def paint_christmas_tree(c):
    """The big Christmas tree in the plaza: about 64 px wide and 120 px tall with its star mount. It is drawn
    without ornaments: the 7 empty hooks (TREE_HOOKS) and the star mount (TREE_STAR) are where the game hangs
    the ornaments you earn, as sprites. The tree is left-right symmetric around x = TREE_X (between pixels 247
    and 248, a tile edge), so mirrored tiles are shared and it costs about half the VRAM."""
    import math
    cx, base = TREE_X, TREE_BASE
    OBJECTS.append((cx - 32, cx + 32, TREE_STAR[1] - 4, base + 12))
    # Tiers from the top: (first row, last row, half width at the top, half width at the bottom).
    tiers = ((base - 100, base - 72, 1, 15), (base - 80, base - 50, 5, 22), (base - 58, base - 26, 8, 28),
             (base - 36, base, 11, 32))
    art = {}
    P = 8.0                       # branch tips along each tier's bottom edge are this far apart

    def put(u, y, col):           # u = 0, 1, ... columns out from the middle (the left half is a mirror)
        art[(u, y)] = col

    def tipness(u):
        # 1 at the middle of a hanging branch tip, 0 between tips.
        return ((math.cos(2 * math.pi * u / P) + 1) / 2) ** 1.5

    hook_spots = {(hx - cx if hx >= cx else cx - 1 - hx, hy) for hx, hy in TREE_HOOKS}

    def near_hook(u, y):
        return any(abs(u - hu) <= 4 and abs(y - hy) <= 7 for hu, hy in hook_spots)

    for k, (y0, y1, w0, w1) in enumerate(reversed(tiers)):
        for y in range(y0, y1 + 4):
            t = min(1.0, (y - y0) / (y1 - y0))
            half = w0 + (w1 - w0) * t
            for u in range(0, int(half + 0.5)):
                tp = tipness(u)
                bottom = y1 - 3 + 4 * tp       # the tips hang lower than the gaps between them
                if y > bottom:
                    continue
                e = bottom - y                 # height above this tier's bottom edge
                side = half - u
                if e < 1:
                    col = TREE_D
                elif e < 3 and tp > 0.35:
                    col = SNOW if e >= 2 or tp > 0.7 else SNOW_S   # snow lying on the branch tips
                elif side < 1.5:
                    col = TREE_D
                elif y - y0 < 3 and k < 3:
                    col = TREE_D               # shade under the tier above
                elif (y - int(u * 0.6)) % 5 == 0 and e > 4:
                    col = TREE_L               # needles: chevrons drooping outwards
                elif e < 6 and tp > 0.5:
                    col = TREE_L
                else:
                    col = TREE_M
                put(u, y, col)
    # The trunk.
    for y in range(base - 2, base + 7):
        for u in range(0, 5):
            put(u, y, OUTL if u == 4 or y == base + 6 else (TRUNK_D if u == 3 else TRUNK))
    # Garland swags (gold beads) sagging across each tier, kept clear of the ornament hooks.
    for prev, (y0, y1, w0, w1) in zip(tiers, tiers[1:]):
        top_seen = prev[1] + 2               # where this tier shows below the tips of the one above
        for u in range(0, w1):
            f = u / w1
            y = int(top_seen + 1 + 8 * (1 - f * f))
            for yy, col in ((y, GOLD if u % 3 else WIN), (y + 1, WIN_D)):
                if art.get((u, yy)) in (TREE_M, TREE_L, TREE_D):
                    put(u, yy, col)
    # Coloured lights hanging from the branch tips.
    lights = [RED, GOLD, BLUE, PINK, GREEN]
    for k, (y0, y1, w0, w1) in enumerate(tiers):
        for i, u in enumerate(range(int(P), w1 - 1, int(P))):
            y = y1 - 3
            if (u, y + 2) in art and (u, y) in art:
                col = lights[(i + k * 2) % len(lights)]
                put(u, y, col)
                put(u, y + 1, col)
                put(u, y - 1, OUTL)
    # The outline around the whole tree.
    filled = set(art)
    for (u, y) in list(filled):
        for du, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nu, ny = u + du, y + dy
            if nu >= 0 and (nu, ny) not in filled:
                put(nu, ny, OUTL)
    # Draw the half, then its mirror.
    for (u, y), col in art.items():
        c.set(cx + u, y, col)
        c.set(cx - 1 - u, y, col)
    # The empty hooks: small dark gold loops where the ornaments will hang.
    for (hx, hy) in TREE_HOOKS:
        # (the loop peeks out above a hung 12x12 ornament; the dark spot marks where it hangs)
        c.ascii(hx - 3, hy - 9, ["..kk..", ".k..k.", "..kk..", "..dd..", "..dd..", ".dddd.", "dddddd", "dddddd",
                                 "dddddd", ".dddd.", "..dd.."], {"k": WIN_D, "d": TREE_D})
    # The star mount: a little gold spike on top.
    sx, sy = TREE_STAR
    c.ascii(sx - 2, sy - 1, [".kk.", ".kk.", ".kk.", "kGGk", "kGGk", ".kk.", ".kk.", ".kk."],
            {"k": OUTL, "G": WIN_D})

    def box(bx, by, w, h, col, ribbon):
        c.rect(bx, by, w, h, OUTL)
        c.rect(bx + 1, by + 1, w - 2, h - 2, col)
        c.vline(bx + w // 2, by + 1, by + h - 2, ribbon)
        c.hline(bx + 1, bx + w - 2, by + h // 2, ribbon)
        c.ascii(bx + w // 2 - 2, by - 2, ["o..o", ".oo."], {"o": ribbon})
    # Presents under the tree.
    box(cx - 34, base - 2, 12, 11, RED, GOLD)
    box(cx - 24, base + 2, 10, 9, GREEN, RED)
    box(cx - 14, base + 4, 8, 7, PURPLE, SNOW)
    box(cx + 7, base + 3, 9, 8, BLUE, SNOW)
    box(cx + 15, base + 1, 9, 10, GOLD, RED)
    box(cx + 24, base - 1, 11, 12, RED, GREEN)


# Where the ornaments hang (centres, in map pixels), in game order (sb_games.h): Jingle Flap, Ping Pong,
# Sled Dash, Gift Tower, Ice Fishing, Pony Gallop, Snowball Fight. Ornament sprites are about 12x12.
TREE_HOOKS = ((238, 196), (258, 196), (230, 220), (248, 220), (266, 220), (236, 244), (260, 244))
TREE_STAR = (248, 152)            # centre of the 16x16 star sprite on top


def paint(g):
    """Returns (base, top). `base` is the ground; `top` holds everything people can walk in front of or
    behind (trees, houses, lamps, snowmen), drawn over the people who stand behind it (see world_map.cpp)."""
    c = Canvas(N * CELL, N * CELL)
    OBJECTS.clear()
    top = LayerCanvas(N * CELL, N * CELL)
    # 1. ground
    c.rect(0, 0, N * CELL, N * CELL, SNOW)
    paint_pavement(c, g)
    paint_pond(c)
    for y in range(N):
        for x in range(N):
            paint_snow(c, x, y)
    for y in range(N):
        for x in range(N):
            if g[y][x] in "1234567":
                paint_doorstep(c, x, y)
    # 2. low things on the ground layer
    paint_hill(c)
    paint_paddock_ground(c)
    for y in range(N):
        for x in range(N):
            ch = g[y][x]
            if ch == "#":
                paint_fence(c, g, x, y)
            elif ch == "o" and (x, y) in ICE_ROCKS:
                paint_ice_rock(c, x, y)
            elif ch == "o" and (x, y) != FISHING_HOLE:
                paint_rock(c, x, y)
    paint_pond_extras(c)
    for x, y in BENCHES:
        paint_bench(c, x, y)
    for x, y in PRESENT_PILES:
        paint_presents(c, x, y)
    # 3. tall things on the top layer: the woods along the top first (the houses stand in front of them)
    for y in range(3):
        for x in range(N):
            if g[y][x] == "T":
                paint_tree(top, x, y)
    paint_roost(top, c)
    paint_workshop(top)
    paint_stable(top)
    paint_rec_hall(top)
    for (x, y, _w, _h, family) in FAMILY_HOUSES:
        {"chen": paint_chen_house, "zhang": paint_zhang_house, "peng": paint_peng_house}[family](top, x, y)
    for (x, y, name, shift) in FAMILY_SIGNS:
        paint_family_sign(top, x, y, name, shift)
    paint_snow_fort(top, 24, 23)
    paint_christmas_tree(top)
    for x, y in LAMPS:
        paint_lamp(top, x, y)
    for x, y in SNOWMEN:
        paint_snowman(top, x, y)
    for y in range(3, N):
        for x in range(N):
            if g[y][x] == "T":
                paint_tree(top, x, y)
    # Each object's box reaches up to its highest pixel (a chimney, the paddle on the Rec Hall's roof, the Snow
    # Fort's flags): is_behind_something() only uses the boxes when depth_audit.py's table doesn't cover a spot.
    tops = [None] * len(OBJECTS)
    for i, k in enumerate(top.owner):
        if k >= 0 and tops[k] is None:
            tops[k] = i // top.w
    for k, (x0, x1, t, b) in enumerate(OBJECTS):
        if tops[k] is not None:
            OBJECTS[k] = (x0, x1, min(t, tops[k]), b)
    return c, top


def count_tiles(c):
    seen = set()
    for ty in range(c.h // 8):
        for tx in range(c.w // 8):
            t = tuple(c.get(tx * 8 + x, ty * 8 + y) for y in range(8) for x in range(8))
            flips = [t, tuple(t[y * 8 + 7 - x] for y in range(8) for x in range(8)),
                     tuple(t[(7 - y) * 8 + x] for y in range(8) for x in range(8)),
                     tuple(t[(7 - y) * 8 + 7 - x] for y in range(8) for x in range(8))]
            seen.add(min(flips, key=lambda v: tuple(str(p) for p in v)))
    return len(seen)


def walkable(ch):
    return ch in ".:1234567NP"


DIRS = ((0, -1), (0, 1), (-1, 0), (1, 0))


def slide(g, x, y, dx, dy):
    """Where a step from (x, y) in direction (dx, dy) ends, with the game's ice rules (world_map.cpp):
    on ice you keep going until the next cell is blocked (stop on the ice) or not ice (step off and stop).
    People count as blocked. Returns None if the first step is blocked."""
    def enterable(cx, cy):
        return 0 <= cx < N and 0 <= cy < N and (walkable(g[cy][cx]) and g[cy][cx] != "N" or g[cy][cx] == "~")
    if not enterable(x + dx, y + dy):
        return None
    x, y = x + dx, y + dy
    while g[y][x] == "~" and enterable(x + dx, y + dy):
        x, y = x + dx, y + dy
    return x, y


def check_ice(g):
    """Checks the pond puzzle: you can get off the ice from every ice cell, and the present on the ice can be
    reached from the start. Returns the fewest slides needed to reach it."""
    from collections import deque
    ice = [(x, y) for y in range(N) for x in range(N) if g[y][x] == "~"]
    for (x, y) in ice:
        seen, q, ok = {(x, y)}, deque([(x, y)]), False
        while q and not ok:
            cx, cy = q.popleft()
            for dx, dy in DIRS:
                end = slide(g, cx, cy, dx, dy)
                if end and end not in seen:
                    if g[end[1]][end[0]] != "~":
                        ok = True
                    seen.add(end)
                    q.append(end)
        assert ok, f"stuck on the ice at {(x, y)}"
    start = next((x, y) for y in range(N) for x in range(N) if g[y][x] == "P")
    dist, q = {start: 0}, deque([start])
    while q:
        cx, cy = q.popleft()
        for dx, dy in DIRS:
            end = slide(g, cx, cy, dx, dy)
            if end and end not in dist:
                dist[end] = dist[(cx, cy)] + (g[end[1]][end[0]] == "~")
                q.append(end)
    on_ice = [p for p in PRESENT_SPOTS if g[p[1]][p[0]] == "~"]
    assert len(on_ice) == 1, "exactly one present spot must be on the ice"
    for p in PRESENT_SPOTS:
        assert p in dist, f"present spot {p} can't be reached"
        assert g[p[1]][p[0]] in ".~", f"present spot {p} must be on snow or ice, not {g[p[1]][p[0]]!r}"
    return dist[on_ice[0]]


def kept_objects(g):
    """The OBJECTS boxes that go in the layout header (world_objects), in the same order.
    Only objects someone can actually stand behind matter, or stand right below with their head over the
    object's base line (is_behind_something() then keeps them in front of everything: without the object,
    a pine below them could put them behind the whole top layer, under this one's trunk). A person in row r
    has their feet at (r + 1) * 16 and their head 30 px higher."""
    kept = []
    for (x0, x1, top, base) in OBJECTS:
        xa, xb = x0 // CELL, (x1 - 1) // CELL
        ya, yb = top // CELL - 1, (base + 13) // CELL
        if any(0 <= xx < N and 0 <= yy < N and walkable(g[yy][xx])
               for xx in range(xa, xb + 1) for yy in range(ya, yb + 1)):
            kept.append((x0, x1, top, base))
    return kept


def write_layout_header(g, depth, presents_behind, spots):
    lines = ["// Generated by tools/art/make_world.py: the town map layout (32x32 cells of 16x16 px).",
             "// See that script for what each character means.",
             "#ifndef SB_WORLD_LAYOUT_H", "#define SB_WORLD_LAYOUT_H", "", "namespace sb",
             "{",
             "    constexpr int world_columns = 32;", "    constexpr int world_rows = 32;", "",
             "    constexpr const char* world_layout[world_rows] = {"]
    for row in g:
        lines.append(f'        "{"".join(row)}",')
    lines += ["    };", ""]
    lines += ["    // Where the family stands, in the order the spots are filled (make_world.py NPC_SPOTS: the most",
              "    // useful lines first). `favourite` is the person who likes this spot (nullptr = anyone).",
              "    struct world_npc_spot { int x, y; const char* favourite; };",
              f"    constexpr int world_npc_spot_count = {len(NPC_SPOTS)};",
              "    constexpr world_npc_spot world_npc_spots[world_npc_spot_count] = {"]
    for x, y, fav in NPC_SPOTS:
        lines.append(f'        {{ {x}, {y}, {"nullptr" if fav is None else chr(34) + fav + chr(34)} }},')
    lines += ["    };", ""]
    kept = kept_objects(g)
    lines += ["    // Things people can stand behind, in map pixels (0..511): x0, x1, top, base (the line on the ground).",
              "    // A person whose feet are above `base` (and below `top`) is drawn behind the object.",
              "    struct world_object { short x0, x1, top, base; };",
              f"    constexpr int world_object_count = {len(kept)};",
              "    constexpr world_object world_objects[world_object_count] = {"]
    for o in kept:
        lines.append(f"        {{ {o[0]}, {o[1]}, {o[2]}, {o[3]} }},")
    lines += ["    };", ""]

    def cells(items):
        return ", ".join(f"{{ {x}, {y} }}" for x, y in items)
    lines += [
        "    struct world_cell { int x, y; };     // a map cell (0..31)",
        "    struct world_point { int x, y; };    // a point in map pixels (0..511, from the top-left)",
        "",
        "    // Where the two guides stand beside the Christmas tree, facing south: [0] left of the tree (Adam),",
        "    // [1] right of the tree (Charly). Both are marked 'N' in world_layout.",
        f"    constexpr world_cell world_guide_spots[2] = {{ {cells(GUIDE_SPOTS)} }};",
        "    // The cell right in front of the tree: face up here and press A to talk to the tree.",
        f"    constexpr world_cell world_tree_front = {{ {TREE_FRONT[0]}, {TREE_FRONT[1]} }};",
        "    // Centres of the 7 empty ornament hooks on the tree, in game order (sb_games.h), and of the star.",
        f"    constexpr world_point world_tree_hooks[7] = {{ {cells(TREE_HOOKS)} }};",
        f"    constexpr world_point world_tree_star = {{ {TREE_STAR[0]}, {TREE_STAR[1]} }};",
        "",
        "    // Hidden golden presents: walkable cells off the paths (one is on the ice, reached by sliding).",
        f"    constexpr int world_present_count = {len(PRESENT_SPOTS)};",
        f"    constexpr world_cell world_present_spots[world_present_count] = {{ {cells(PRESENT_SPOTS)} }};",
        "    // Benches and snowmen (blocked 'B' cells; stand next to one and face it).",
        f"    constexpr int world_bench_count = {len(BENCHES)};",
        f"    constexpr world_cell world_benches[world_bench_count] = {{ {cells(BENCHES)} }};",
        f"    constexpr int world_snowman_count = {len(SNOWMEN)};",
        f"    constexpr world_cell world_snowmen[world_snowman_count] = {{ {cells(SNOWMEN)} }};",
        "",
        "    // The Frozen Pond's ice, an ellipse in map pixels (centre and radii), for the reflection.",
        "    struct world_ellipse { int cx, cy, rx, ry; };",
        f"    constexpr world_ellipse world_pond = {{ {POND[0]}, {POND[1]}, {POND[2]}, {POND[3]} }};",
        ""]
    lines += [
        "    // Draw order, worked out pixel by pixel by tools/art/depth_audit.py for every character: whether a",
        "    // person is drawn behind the top layer (trees, houses, lamps...) or in front of it. People move one cell",
        "    // at a time by whole pixels, so they are always on a cell or k px (1..15) right of / below one.",
        "    // world_depth[y][x][0]: on cell (x, y) (k = 0) and k px to the right of it; [1]: k px below it.",
        "    // Two bits per k: bit 2k = behind the top layer; bit 2k + 1 = nothing on the top layer overlaps the",
        "    // person there, so either is fine (sort_people() then puts them behind if someone in front of them is).",
        "    // Both bits set: no one can be there (a solid cell, or between a cell and a solid one).",
        "    constexpr unsigned world_depth[world_rows][world_columns][2] = {"]
    for row in depth:
        lines.append("        { " + ", ".join(f"{{ 0x{a:x}, 0x{b:x} }}" for a, b in row) + " },")
    lines += ["    };", "",
              "    // Whether each hidden present (world_present_spots) is drawn behind the top layer (depth_audit.py).",
              "    constexpr bool world_present_behind[world_present_count] = { " +
              ", ".join("true" if b else "false" for b in presents_behind) + " };", "",
              "    // Dev ROM depth sweep (SCENARIO=depth): the cells where a person overlaps something on the top layer,",
              "    // visited one by one with a screenshot each.",
              f"    constexpr int world_depth_spot_count = {len(spots)};",
              f"    constexpr world_cell world_depth_spots[world_depth_spot_count] = {{ {cells(spots)} }};",
              "}", "", "#endif", ""]
    with open(os.path.join(ROOT, "include", "sb_world_layout.h"), "w", newline="\n") as f:
        f.write("\n".join(lines))


def main():
    os.makedirs(OUT, exist_ok=True)
    g = build_layout()
    slides = check_ice(g)
    print(f"pond: every ice cell can get back to the shore; the present on the ice takes {slides} slides")
    for x, y in GUIDE_SPOTS + PRESENT_SPOTS:
        assert all((x, y) != (nx, ny) for nx, ny, _f in NPC_SPOTS), (x, y)
    base, top = paint(g)
    # Transparent pixels in the ground would show the backdrop: fill them with snow.
    base.px = [SNOW if p is None else p for p in base.px]
    palette = base.colors() + [col for col in top.colors() if col not in base.colors()]
    print(f"world: {len(palette)} colours; ground ~{count_tiles(base)} tiles, top layer ~{count_tiles(top)} tiles "
          f"(was 194 + 294 before the 2026 rebuild; VRAM is tight: keep the total under ~600)")
    base.save_bmp(os.path.join(OUT, "world_map.bmp"), bpp=8, palette=palette)
    top.save_bmp(os.path.join(OUT, "world_top.bmp"), bpp=8, palette=palette)
    for name in ("world_map", "world_top"):
        write_json(os.path.join(OUT, name + ".json"), '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_8"\n}')
    # The depth audit (depth_audit.py): the best draw order for a person at every place they can be, checked
    # pixel by pixel. It goes into the layout header; places where neither choice is right stop the script.
    import depth_audit
    audit = depth_audit.Map(sys.modules[__name__], g, base, top)
    depth, problems, presents_behind = depth_audit.audit(audit)
    depth_audit.report(problems)
    spots = depth_audit.sweep_spots(audit)
    write_layout_header(g, depth, presents_behind, spots)
    if problems and "--allow-depth-problems" not in sys.argv:
        sys.exit("make_world.py: fix the draw order problems above (or pass --allow-depth-problems to look at them)")
    if len(sys.argv) > 1 and sys.argv[1].endswith(".png"):
        save_png(sys.argv[1], base, scale=1)
        save_png(sys.argv[1].replace(".png", "_top.png"), top, scale=1)


if __name__ == "__main__":
    main()
