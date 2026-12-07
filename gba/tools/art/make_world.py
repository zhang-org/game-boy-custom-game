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


# The town square round the big Christmas tree (stage 4: smaller and more natural; it was one big oval Adam found
# "big and unnerving"): two overlapping ellipses in map pixels (centre x, centre y, radius x, radius y), a wider one
# in front of the tree where the guides stand and the roads meet, and a narrower one round the back of the tree where
# the north road comes in. Its edge follows the stones (paint_pavement()), so it isn't a perfect curve. Centred on a
# tile edge (x = 248) like the tree.
PLAZA = ((248, 264, 60, 56),)
TREE_X, TREE_BASE = 248, 256                # the tree's middle (between pixels 247 and 248) and where its branches end
TRUNK_HALF = 5                              # the trunk (with its outline) is this many px either side of TREE_X
# The Frozen Pond: an ellipse in map pixels, sized so the painted ice and the ice cells agree (every ice cell
# is at least 2/3 painted ice, every snow cell at most 1/4: you stop where the ice visibly ends).
POND = (88, 392, 58, 45)
POND_ICE = 0.9                              # ... a cell is ice when ellipse_r() of its centre is at most this


def ellipse_r(e, x, y):
    cx, cy, rx, ry = e
    return ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2


def on_plaza(x, y):
    return any(ellipse_r(e, x, y) <= 1.0 for e in PLAZA)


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
            if on_plaza(x * CELL + 8, y * CELL + 8):
                g[y][x] = ":"
    # Straight roads (one cell wide) from the plaza out to the four sides, and a path to every door.
    for (x0, y0, x1, y1) in ROADS:
        fill(x0, y0, x1, y1, ":")

    # Places (footprints are drawn by the painters below; their doormat is the cell under the door).
    fill(*REINDEER_YARD, "B")      # Reindeer Roost (Jingle Flap): the hay shelter, the sleigh and the two reindeer (sprites,
    g[6][5] = "1"                  #   see world_map.cpp); the doormat is right below the sleigh
    tx, ty, tw, th = STAR_TOWER    # the Gingerbread Tower (Gingerbread Jump), door in its middle cell
    fill(tx, ty, tx + tw - 1, ty + th - 1, "B")
    g[ty + th][tx + tw // 2] = "4"
    qx, qy, qw, qh = QIU_HOUSE     # the Qiu family's house (it was the Toy Workshop until round 8)
    fill(qx, qy, qx + qw - 1, qy + qh - 1, "B")
    for y in range(2, 7):          # Cascade Mountain: the cells the drawn hill covers (40% or more)
        for x in range(22, 29):
            if hill_cover(x, y) >= 0.4:
                g[y][x] = "B"
    g[7][25] = "3"
    fill(8, 13, 10, 15, "B")       # Stable (door x=9), at the front right of the Wang family's house
    g[16][9] = "6"
    # (no paddock any more, decision 0051: the pony is ridden on open snow along RIDE_LANE; world_map.cpp blocks the
    # cells it stands on as it goes)
    fill(*REC_HALL, "B")           # Rec Hall, the Ping Pong hall (3 cells wide, 5 deep: door x=21, in its middle)
    g[REC_HALL[3] + 1][21] = "2"
    for y in range(N):             # Frozen Pond
        for x in range(N):
            if ellipse_r(POND, x * CELL + 8, y * CELL + 8) <= POND_ICE:
                g[y][x] = "~"
    g[21][7] = "5"
    for x, y in ICE_ROCKS + IGLOO_HOLE_CELLS:
        g[y][x] = "o"
    # Billy's igloo on the shore and his bucket of fish (blocked; drawn on the ground, see paint_igloo()).
    ix, iy, iw, ih = IGLOO
    fill(ix, iy, ix + iw - 1, iy + ih - 1, "B")
    g[IGLOO_BUCKET[1]][IGLOO_BUCKET[0]] = "B"
    # The Christmas tree: the trunk and the lowest branches (people walk behind the rest). The guides stand at
    # the bottom corners (GUIDE_SPOTS), in front of the tree; the presents found go under it (TREE_PRESENT_SLOTS).
    fill(14, 12, 16, 16, "B")
    fill(13, 15, 17, 15, "B")

    # The family houses (the Peng house takes a bite out of the eastern forest), the Snow Fort, lamps, benches,
    # snowmen. (No signs since stage 4, decision 0026: a game door's name shows when you step on its doormat.)
    for (x, y, w, h, _family) in FAMILY_HOUSES:
        fill(x, y, x + w - 1, y + h - 1, "B")
    for x, y in PENG_SIDE_CELLS:
        g[y][x] = "B"
    fill(24, 23, 28, 25, "B")      # the Snow Fort (gate in the middle cell, x=26)
    g[26][26] = "7"
    for x, y in LAMPS + BENCHES + SNOWMEN + (PONY_HAY, CARROT_BUCKET, EASTON_GRASS):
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


# The paths, as rectangles of cells (x0, y0, x1, y1). Adam's rule (stage 3): every path is at least 2 cells wide, so
# nothing pinches it to one. Two kinds:
#   - 2 cells thick: both rows (or columns) are the path, and they are painted with a thin snowy edge;
#   - 1 cell thick (the short paths up to a door, and the roads that line up with the big tree): painted 36 px wide
#     like the others, centred on the door, and the cells on both sides must be free (check_paths()).
# Either way every path looks the same width (PATH_WIDTH) and you can always walk two abreast.
ROADS = (
    (3, 7, 28, 8),      # the northern lane: Roost (5,6), Gingerbread Tower (10,6) and Cascade Mountain (25,7). Living town (decision
                        # 0039): it ends flush with the Roost's left side and Cascade Mountain's right foot, the way the
                        # southern lane ends under the Chen house's left wall and the Snow Fort's right tower
    (15, 9, 15, 11),    # north road into the plaza (lined up with the tree)
    (3, 17, 12, 18),    # west road: past the Stable's door (9,16) ...
    (4, 13, 4, 16),     #   ... up to the Wang family's front door (4,12)
    (7, 19, 7, 20),     #   down to the Frozen Pond: it ends at the Ice Fishing doormat (7,21), by Billy's igloo
    (18, 17, 29, 18),   # east road, the Ping Pong path: past the Rec Hall ... (round 9: on to the Peng driveway)
    (21, 16, 21, 16),   #   up to the Rec Hall door (21,15)
    (26, 15, 26, 16),   #   ... on to the Peng family's front door (26,14) (round 9, decision 0057: the house moved 8 px
                        #   left so its door is over cell 26, and the path with it; it was cells 26-27)
    (15, 19, 15, 25),   # south road (lined up with the tree)
    (10, 26, 27, 27),   # the southern lane: Chen house, Zhang house, Snow Fort gate (26,26)
)
PATH_WIDTH = 36                 # how wide every path looks, in pixels (a little over 2 cells)
# Front walks (round 9, decision 0057, Adam: a path from the driveway or road to every house's doorway): short stone
# walks from a family house's front door down to the lane in front of it, painted like the paths but narrower
# (WALK_WIDTH px, centred on the door, not on a cell). They aren't through paths, so Adam's 2-cell rule doesn't apply:
# each one is a dead end at a door (check_walks() only asks that every cell under one is walkable). The Wang and Peng
# doors already have a path of their own (ROADS). (door's middle x, top y, bottom y) in map pixels: the top is under
# the house's bottom edge, the bottom inside the lane.
WALK_WIDTH = 20
WALKS = ((202, 398, 418),       # the Chen house (door at px + 38)
         (296, 398, 418),       # the Zhang house (the arched door)
         (278, 94, 114))        # the Qiu house (the stone arch)
# Driveways (round 9, decision 0057): a concrete slab from each garage door down to the road, (x0, x1, y0, y1) in map
# pixels, end exclusive, x0 and x1 on the 8 px tile grid so every driveway is the same few tiles. The Wang house has no
# garage. paint_driveways() draws them over the snow (and the paths' snowy rims), never over the stones.
DRIVEWAYS = ((160, 192, 400, 418),      # the Chen garage (cells 10-11)
             (328, 368, 400, 418),      # the Zhang garage
             (224, 272, 96, 114),       # the Qiu garage (cells 14-16)
             (456, 488, 240, 274))      # the Peng garage, down to the east road
# The family houses with no game inside (x, y, width, height in cells, painter). The Qiu family's house is
# QIU_HOUSE (painted by paint_qiu_house(); until round 8 it was also the Toy Workshop); the Stable stands at the front right of the Wang family's house. The Chen
# house is the reference size (stage 3: Adam asked for every house to be about the same scale, the Wang house a
# little bigger). Stage 4: the Zhang house is 6 cells wide (its garage was too small next to the rest of the house) and
# so is the Peng house (the Ping Pong hall got narrower to make room, with a 2-cell walkway between them). The Chen and
# Zhang houses stand one row up from the southern lane, so each has a front yard (row 25) where Lillian stands by her
# door, like the Peng and Wang houses' yards.
FAMILY_HOUSES = ((10, 22, 4, 3, "chen"), (17, 22, 6, 3, "zhang"), (25, 12, 6, 3, "peng"), (2, 10, 6, 3, "wang"))
# Round 9 (decision 0057, Adam: at every other house you stand centred in the doorway, but not at the Peng house): the
# Peng house is drawn PENG_SHIFT px left of its cells, so its door is over the middle of cell 26 (it was over the line
# between cells 26 and 27). Its left wall now reaches 8 px into column 24, so those cells are blocked too
# (PENG_SIDE_CELLS): nobody stands half inside the wall. The walkway beside the Rec Hall is column 23 (Cheng's lane).
PENG_SHIFT = 8
PENG_SIDE_CELLS = ((24, 12), (24, 13), (24, 14))
# The family houses' front doors (town map round 8, decision 0047): face one from the cell below it and press A, and a
# message says whose house it is ("The Peng family's house."). Each is (door cell x, y, family name): the cell of the
# house's bottom row the door is drawn on (round 9: the Peng door is over one cell now, like the rest). The family names
# are the ones decision 0011 already gives these houses; never add a new one (the repo is public). The cells either
# side of a door count too (check_family_doors()), so Lillian standing right in front of the Chen door doesn't hide it.
FAMILY_DOORS = ((12, 24, "Chen"), (18, 24, "Zhang"), (26, 14, "Peng"), (4, 12, "Wang"),
                (17, 5, "Qiu"))
# The Rec Hall, the Ping Pong hall (x0, y0, x1, y1 of its cells; paint_rec_hall()). Map polish 5 (decision 0031): 3
# cells wide (it was 4, 19-22) so the way up the plaza's east side (cells 18-19) is 2 cells wide past Charly, and 5
# deep (rows 10-14; it was 3) instead: a long hall with its gable end and door facing the plaza, the door in the
# middle (21, 15) between two windows. Round 9 (decision 0057, Adam: it looked like a church): 3 deep again (rows
# 12-14), its gable 10 px lower; the door and doormat (21, 15) didn't move. Since the Peng house moved 8 px left, the
# walkway beside it is column 23 (Cheng's lane), which is open snow on both sides from row 9 to row 11.
# Decision 0083 (Adam): as tall as the Gingerbread Tower, the same cells: it grew upward over rows 9-11, which stay walkable snow
# behind it (REC_HALL_H px from the roof's top to the ground).
REC_HALL = (20, 12, 22, 14)
REC_HALL_H = 94
# The pony's riding lane (x0, x1 cells, row y): whoever stands at Alyssa's spot rides it back and forth between the two
# ends, on open snow behind the Stable. Living town 3 (decision 0051): the paddock's fence is gone (it, and Ella beside
# it, cut off the way across), and so is the mini rail. world_map.cpp blocks only the cells the pony stands on, and the
# pony waits for you like Cheng does.
RIDE_LANE = (9, 12, 11)
# Alyssa's riding things (decision 0052), in a row on the snow between the north road and the lane: two bales
# of hay and the carrot bucket. Blocked cells; press A facing one. (Nothing right above Ella, so you can walk down to
# her: the saddle rack there went in v0.7, decision 0109. Not below the lane: the Stable's roof covers the bottom half
# of the cells there.)
PONY_HAY, CARROT_BUCKET = (9, 9), (10, 9)
# Easton the cat's home (decision 0073): the 3x3 patch of snow above Aiden and his snowman, between the Wang house, its
# front path and the Stable (x0, y0, x1, y1), with his pot of cat grass in its top right corner (a blocked cell, so it's
# in nobody's way; press A facing it). He eats standing on its left, EASTON_GRASS[0] - 1.
EASTON_PATCH = (5, 13, 7, 15)
EASTON_GRASS = (7, 13)
# Billy's igloo by the pond (x, y, width, height in cells; blocked, drawn on the ground), his fish cooler, and the
# pond's one fishing hole (stage 4: there was a second one). Map polish 5 (decision 0031): he stood right beside the
# Ice Fishing doormat (7,21), so trying to talk to him often put you in the game. Now he stands at IGLOO_FISHER_SPOT
# by the igloo's doorway, two cells left of the doormat, and fishes into the hole's left end (IGLOO_HOLE, right below
# him). v0.6.1 (decision 0057): his cooler stood between him and the doormat, and the only cell you could talk to him
# from was the one behind his back (5,20), so Adam found him hard to reach. v0.6.1 round 2 (Adam): the cooler goes on
# his left, the cell right beside him (IGLOO_BUCKET, (4, 21)), and the igloo moved up a row (rows 19-20) to make room.
# That leaves the cell on his right (6,21) open: walk down the path, step left, then down, and you stand face to face
# with him (A facing left). The cell above him (5,20) still works too. The fish he catches fly left into the cooler.
# The hole is a long one, three cells wide
IGLOO = (2, 19, 3, 2)
IGLOO_BUCKET = (4, 21)
IGLOO_HOLE = (5, 22)
IGLOO_HOLE_CELLS = ((5, 22), (6, 22), (7, 22))
IGLOO_FISHER_SPOT = (5, 21)
# The King of the Pond trophy (world_map.cpp, the world_trophy sprite, 32x16; stage 4, decision 0026): once the King
# has been caught it hangs on the igloo, right over its doorway (paint_igloo(): the doorway's middle is 9 px right of
# the igloo's, its top 17 px above the igloo's base). Its centre in map pixels.
TROPHY = (IGLOO[0] * CELL + IGLOO[2] * CELL // 2 + 9, (IGLOO[1] + IGLOO[3]) * CELL - 26)
# The north row, left to right (town map round 8, decision 0047): the Reindeer Roost (Jingle Flap) is no longer a
# cabin, just its yard (x0, y0, x1, y1 of its blocked cells): a little hay shelter in the left cell (HAY_CELLS), then
# Santa's sleigh over the doormat (5, 6), then the two reindeer (sprites; REINDEER are their centres in map pixels).
# Then the Gingerbread Tower (Gingerbread Jump, x, y, w, h in cells; its door is the middle cell, its doormat right below), and the
# Qiu family's house (it was the Toy Workshop, Gingerbread Jump's old entrance; it moved two cells right to make room).
REINDEER_YARD = (3, 4, 7, 5)
HAY_CELLS = ((3, 4), (3, 5))
REINDEER = ((95, 70), (107, 83))
STAR_TOWER = (9, 3, 3, 3)
QIU_HOUSE = (14, 3, 7, 3)
# The woods come right up behind the Roost's yard, the Gingerbread Tower and the Qiu house, and fill the gaps either side of
# the tower, so there is no strip of snow back there that looks walkable but can't be reached.
BACK_PINES = (tuple((x, 2) for x in range(4, 21)) + tuple((x, 3) for x in range(3, 8)) +
              ((8, 3), (8, 4), (8, 5)) + tuple((x, y) for x in (12, 13) for y in (3, 4, 5)))
# (Draw order, depth_audit.py: no walkable cell may have a pine right above it and another right below it. You'd
# stand in front of the top one's trunk and behind the bottom one's crown, and one sprite can't be both.)
# (Stage 4: the pine on the Snow Fort's right side, (29, 22), is gone, so you can walk down that side and out.)
PINES = BACK_PINES + ((2, 2), (3, 2), (2, 3), (29, 9), (2, 28), (3, 28), (7, 28),
         (8, 28), (9, 28), (29, 28))
FOREST_GAPS = ((30, 20), (30, 21))      # a little clearing in the eastern forest (a hidden present spot)
# Forest cells turned into blocked snow: the pine at (30, 15) hid the Peng garage's bottom right corner.
FOREST_CLEARED = ((30, 15), (30, 16))
# Lamps stand in pairs (stage 4: they looked randomly placed), never on a path or beside a 1-cell one (check_paths()):
# the plaza's north entrance, and either side of the Rec Hall's and the Stable's doors (round 9, decision 0057: the
# two by the Qiu house's door are gone, Adam asked).
LAMPS = ((13, 9), (17, 9), (20, 15), (22, 15), (8, 16), (10, 16))
# Benches (v0.6.1, decision 0057, Adam: a bench should sit in front of something, not out in empty snow; the one below
# the Wang house was the only good one). Each now faces a place: below the Wang house by the woods; in front of the Qiu
# house, right of its front walk (cell 17) and left of the pile of presents (20, 6); just left of the Gingerbread Tower, in
# front of the pines beside it (8, 6). The three in open snow by the south road and the east field (11/19/27, 20) are
# gone, and so is the one on the Frozen Pond's bank (9, 22) (v0.6.1 round 2, Adam: get rid of it).
# (Tiles: the ground layer has room for 319 tiles (10 blocks; the converter adds one more); make_world.py stops past
# that. A bench beside a path's rim, a doormat or a wall makes new tiles: one right of the Gingerbread Tower's left
# cell (9, 6), beside the doormat, cost 4 more, and a fifth in the Chen house's front yard (13, 25) one more, which
# made the map run out of BG VRAM on the way into a game.)
BENCHES = ((2, 14), (19, 6), (8, 6))
# Snowmen decorate a yard: the Roost's, the Wang house's, the Zhang house's (beside the front door, clear of the
# garage door), and the snow at the foot of Cascade Mountain, just past the end of the northern lane (living town: it stood
# at (27, 8), where the lane goes now; saves keep its outfit by index).
SNOWMEN = ((11, 6), (6, 16), (17, 25), (29, 8))
# Rocks on the snow. (2, 21), on the little shore below the igloo (v0.6.1 round 2): the igloo moved up a row, and with
# that shore open you could walk round under it and slide straight down column 3, which cut the pond puzzle from 7
# slides to 5 (decision 0045 wants it hard). The rock keeps the old route the only one.
ROCKS = ((25, 10), (22, 19), (4, 27), (2, 21))
# The pond puzzle (decision 0037, Adam: bring back the slide puzzle of PR #46; made harder in decision 0045, Adam: "way
# too easy, you kind of just walk over there"): the present on the ice (PRESENT_SPOTS[1]) sits in the middle of the
# pond between two boulders, (6, 24) above it and (6, 26) below, so only a slide along row 25 can pass it, and the
# boulder at (8, 25) closes that row's east end. The only way in is from the west bank: you have to tour the pond.
# Today, at least 7 slides from any shore cell: in from the east shore (9, 23), slide left along the top row to the
# west bank (2, 23), up onto the little shore by the igloo (2, 22), right to the fishing hole (4, 22), down to (4, 26),
# stopped by the rock on the shore below it, left onto the south-west bank (2, 26), up to the boulder at (2, 24), then right along row 25
# over the present. The obvious slides from the east shore (left along rows 23 or 24, up from the south) only end on
# the far bank or back on the shore. check_ice() enforces ICE_MIN_SLIDES-ICE_MAX_SLIDES and that the present has no
# shore cell next to it.
ICE_ROCKS = ((6, 24), (2, 24), (6, 26), (8, 25))
ICE_MIN_SLIDES, ICE_MAX_SLIDES = 5, 8
PRESENT_PILES = ((13, 6), (20, 6))
# Where the family stands: (cell x, cell y, favourite person or None). Everyone stands by their own home: the
# Chen house (Lillian, in her front yard by the door), the Peng house (Bo by the door, Cheng by the garage), the Qiu house (Cherry), the Wang house (Aiden, Ella, Alyssa) and
# Billy at his igloo by the pond, fishing. Adam and Charly have their own spots by the tree (GUIDE_SPOTS). The first
# two spots carry the most useful lines, the SELECT music tip (the only place the game teaches it) and the START
# tip: when the player is the person who stands there, the nearest other person (their housemate) steps in, so
# those lines are always spoken (world_map.cpp assign_people()). The lines are npc_lines in world_map.cpp, in the
# same order.
# Living town 2 (decision 0048): Aiden kneels beside his snowman (the Wang house's, SNOWMEN[1]) and builds it with you;
# Ella stands at the riding lane's east end and brushes the pony when it stops there; Alyssa's spot is on the lane: she
# rides the pony. Everyone does their own thing at their own spot (decision 0075). Living town 3 (decision 0051): Lillian stands
# in front of the Chen garage, out of the doorway (you can read the door now).
# The SELECT tip moved from Lillian (who now sends you to her cats) to Cherry (music while she knits), so Cherry's spot
# comes first now.
NPC_SPOTS = ((15, 6, "Cherry"), (29, 16, "Cheng"), (10, 25, "Lillian"), (28, 15, "Bo"), (7, 16, "Aiden"),
             (8, 11, "Ella"), (10, 11, "Alyssa"), IGLOO_FISHER_SPOT + ("Billy",))
# Adam (left) and Charly (right) stand at the tree's bottom corners, facing south: in front of the tree, out of the
# walkway round the plaza.
GUIDE_SPOTS = ((13, 16), (17, 16))
TREE_FRONT = (15, 17)            # stand here and press A facing up to "talk to the tree"
# The living town (decision 0039): Cheng jogs round the Rec Hall, a loop of cells (corners, in order: he runs from
# one to the next in a straight line and back to the first). The north side is the northern lane's lower row (decision
# 0083: it was the snow right above the hall, row 9, where the taller hall would hide all of him but his head), the east side the walkway between the hall and the Peng house, the south side the east road, and the
# west side the snow beside the plaza's east walkway. check_jog_route() makes sure every cell is walkable, off the
# doormats, door paths, presents and people's spots, and that Cheng standing on any one of them never cuts anybody off
# from anywhere (so he can never trap you or block a door).
JOG_CORNERS = ((19, 8), (23, 8), (23, 18), (19, 18))
# Lillian's cats (Pepper and Begonia) stay within this many cells of her (world_map.cpp), on snow or paths.
CAT_HOME_RADIUS = 2
# Hidden presents (stage 4: 10, one for each of the family, index = character id in sb_characters.h, each its own
# wrapping and size, world_fx 16-25): walkable, off the paths, not on people's spots, spread over the whole town and
# tucked into corners (behind a house, beside Cascade Mountain, in a clearing in the woods). One is on the ice and can
# only be reached by sliding (check_ice(): at least ICE_MIN_SLIDES slides). The first 5 kept their stage 3 spots, so
# old saves still match, except the one on the ice, which moved for the puzzle (decision 0037: the west bay; decision
# 0045: the middle of the pond, between two boulders; a save keeps it by index, found or not) and the one in the eastern
# clearing, one cell up (decision 0109: coming down to it, you were drawn over it between its two trees).
PRESENT_SPOTS = ((2, 4), (6, 25), (30, 20), (28, 27), (21, 2),
                 (2, 9), (23, 22), (29, 3), (24, 11), (5, 27))
# Under the tree (it starts bare): where the presents found go, one slot per hidden present (world_present_spots
# order), as the centres of 16x16 sprites in map pixels. They show the smaller pile frames (world_fx 37-46,
# make_world_sprites.py pile_present(): each box stands on its sprite's row 14, its outline on row 15). Living town
# (decision 0039; it replaces map polish 5's pile, decision 0031, whose big boxes poked up between the lowest branch
# tips and read as drawn over the tree): a pile of 2 rows of 5 on the ground at the foot of the tree, ENTIRELY below
# the branches and between the guides, so nothing can ever cover a branch or a guide. The back row (0-4) stands on
# y 267, the front row (5-9, drawn in front) on y 271, the bottom of the tree's blocked cells, never in a cell anyone
# walks on. check_tree_pile() (depth_audit.py) stops the script if a box touches the top layer, a guide, or a walkable
# cell. Any number from 1 to 10 looks right, because each present has its own slot.
TREE_PRESENT_SLOTS = ((228, 260), (239, 260), (250, 260), (260, 260), (268, 260),
                      (231, 264), (241, 264), (250, 264), (259, 264), (267, 264))
# The dev ROM's camera tour (SCENARIO=looks): where the player stands for each screenshot ("SHOT look_<name>"), so
# the camera shows every house, the tree and the guides, the igloo and every path. Walkable, nobody's spot.
LOOK_SPOTS = (("roost", 7, 8), ("star_tower", 10, 8), ("north_lane", 15, 8), ("wang", 5, 13), ("pony", 13, 10), ("aiden_snowman", 7, 15),
              ("west_road", 6, 18), ("igloo", 6, 19),
              ("pond", 9, 23), ("tree_guides", 11, 14), ("chen", 14, 24), ("zhang", 23, 24), ("south_lane", 19, 26),
              ("fort", 27, 27), ("rec_hall", 21, 16), ("peng", 24, 15), ("east_road", 24, 18), ("big_hill", 26, 9))
# The same camera tour round the tree, for checking the pile of presents under it against the guides and the player
# (living town, decision 0039): build the dev ROM with USERFLAGS=-DSBT_MAP_LOOKS_TREE (and SBT_MAP_PRESENTS=<n>).
TREE_LOOK_SPOTS = (("tree_left_back", 12, 15), ("tree_left", 12, 16), ("tree_below_adam", 13, 17),
                   ("tree_front_left", 14, 17), ("tree_front", 15, 17), ("tree_front_right", 16, 17),
                   ("tree_below_charly", 17, 17), ("tree_right", 18, 16), ("tree_right_back", 18, 15),
                   ("tree_side_left", 13, 14), ("tree_side_right", 17, 14), ("tree_behind", 15, 11))
# Game doormats (world_map.cpp twinkles a glint on each now and then, the world_door_glint sprite; map polish 5,
# decision 0031: it replaced the stage 4 badges over the doors, which caught the eye too much). In game order
# (sb_games.h: doormat '1' + game id).
def doormats(g):
    """Each game's doormat cell, in game order."""
    return [next((x, y) for y in range(N) for x in range(N) if g[y][x] == str(game + 1)) for game in range(7)]


# Chimneys with smoke rising from them (world_map.cpp): the middle of each chimney's top, in map pixels. Every
# painter that draws a chimney adds its own (CHIMNEYS is filled while painting).
CHIMNEYS = []
# The horse (a sprite, world_map.cpp): the centre of the paddock's 'H' cells, in map pixels, a little higher than
# their bottom so you stand in front of it.
HORSE = ((RIDE_LANE[0] + 1) * CELL, (RIDE_LANE[2] + 1) * CELL - 16)     # (its west end; hooves on the lane's row)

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
        self.ground, self.to_ground = None, {}      # see paint(): some buildings' lower parts go on the ground

    def set(self, x, y, c):
        """Like Canvas.set(), but a pixel of something nearer the viewer (a lower base line) is never painted
        over by something behind it, whatever order the painters run in."""
        if 0 <= x < self.w and 0 <= y < self.h:
            i = y * self.w + x
            k, j = len(OBJECTS) - 1, self.owner[i]
            if j >= 0 and j != k and OBJECTS[j][3] > OBJECTS[k][3]:
                return
            if k in self.to_ground and y >= self.to_ground[k]:
                # Straight onto the ground (whole, even where a lamp in front of it covers it later, so the ground
                # keeps repeating the same tiles: VRAM), still owned here so nothing behind it paints over it.
                self.ground.set(x, y, c)
                self.px[i] = None
            else:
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


def road_box(r):
    """A path's painted box in map pixels (x0, y0, x1, y1, end exclusive): PATH_WIDTH across, centred on its cells,
    and 2 px past its cells along it (where it meets another path or a door)."""
    x0, y0, x1, y1 = r
    w, h = (x1 - x0 + 1) * CELL, (y1 - y0 + 1) * CELL
    mx = (PATH_WIDTH - w) // 2 if w < h or (w == h == CELL) else 2
    my = (PATH_WIDTH - h) // 2 if h < w or (w == h == CELL) else 2
    mx, my = max(mx, 2), max(my, 2)
    return (x0 * CELL - mx, y0 * CELL - my, (x1 + 1) * CELL + mx, (y1 + 1) * CELL + my)


def door_box(x, y):
    """A doormat's patch of path: as wide as a path, centred on the door."""
    m = (PATH_WIDTH - CELL) // 2
    return (x * CELL - m, y * CELL - 2, (x + 1) * CELL + m, (y + 1) * CELL + 2)


# The stones: one 16x16 block that repeats (a letter per stone, p a stone's rounded corner, d the gap). Two courses,
# offset like a wall: an 8 px course of a wide stone (A) and a narrower one (B), a 6 px course of a short stone (C) and
# a long one (D), each its own shade (STONE_COLS). The block reads the same backwards and upside down
# (x <-> 15 - x, y <-> 15 - y; every stone is symmetric itself), so mirrored 8x8 tiles are shared: the plaza is
# centred on a tile corner, and the paths' left and right (top and bottom) edges share tiles too (VRAM).
STONES = ("BBBdAAAAAAAAdBBB",
          "BBBdAAAAAAAAdBBB",
          "BBBdAAAAAAAAdBBB",
          "BBpdpAAAAAApdpBB",
          "dddddddddddddddd",
          "DDDDpdpCCpdpDDDD",
          "DDDDDdCCCCdDDDDD",
          "DDDDDdCCCCdDDDDD",
          "DDDDDdCCCCdDDDDD",
          "DDDDDdCCCCdDDDDD",
          "DDDDpdpCCpdpDDDD",
          "dddddddddddddddd",
          "BBpdpAAAAAApdpBB",
          "BBBdAAAAAAAAdBBB",
          "BBBdAAAAAAAAdBBB",
          "BBBdAAAAAAAAdBBB")
STONE_L, STONE_M = rgb("#e0d0b8"), rgb("#dcc8a8")       # two more shades of stone among the path's light tan
STONE_COLS = {"A": PATH_L, "B": STONE_L, "C": STONE_M, "D": PATH_L, "p": PATH, "d": PATH_D}
# The edge isn't a perfect line. Along it, each 16 px stretch is either straight or the snow reaches a little further
# in (picked by its position, the same on both sides of the tree, so the plaza's mirrored tiles are still shared).
# EDGE_SHAPES are px of extra snow at each position in the stretch (0 at both ends, so any two join up; each reads the
# same backwards). Each shape costs ~25 ground tiles (every kind of edge gets a second version), so only two.
EDGE_SHAPES = ((0,) * 16,
               (0, 0, 0, 0.4, 0.9, 1.3, 1.5, 1.6, 1.6, 1.5, 1.3, 0.9, 0.4, 0, 0, 0))
EDGE_PICK = (0, 1, 0, 0, 1, 1, 0, 1, 0, 0, 0)    # which shape each stretch takes (by a hash of its position)


def edge_bump(x, y, across):
    """The extra snow at map pixel (x, y) by an edge that runs across (else up and down): the EDGE_SHAPES of the 16 px
    stretch it's in, along the edge (mirrored round the plaza's centre, x = 248 and y = 264, so both sides match)."""
    if across:
        bx = min(x // 16, (495 - x) // 16)
        return EDGE_SHAPES[EDGE_PICK[(bx * 5 + 3) % len(EDGE_PICK)]][x % 16]
    by = min(y // 16, (527 - y) // 16)
    return EDGE_SHAPES[EDGE_PICK[(by * 7 + 1) % len(EDGE_PICK)]][y % 16]


STONE_G, STONE_GD = rgb("#d0c0a8"), rgb("#b8a080")      # a darker, worn stone, here and there
# Here and there a stone looks a little different (snow on it, a worn darker stone): (x0, y0, x1, y1) in the block, which
# look, and how often (1 in n of the blocks that are all stones, picked by position). Each costs 2 tiles.
STONE_VARIANTS = (((6, 5, 9, 10), "snow", 11), ((4, 12, 11, 15), "worn", 13), ((13, 12, 18, 15), "snow", 17))


def paint_pavement(c, g):
    """The stone paths and the plaza round the tree, painted from a pixel mask (the plaza's ellipse, every road's
    box, a patch at every doormat). Stage 4 (Adam: natural stone paths with a little variance, nothing distracting):
    rounded stones in two courses, the edge slightly uneven (the snow creeps in along the gaps), with a soft snowy rim,
    and here and there a stone with snow on it or a greyer one. The walkable cells are the same as before."""
    import math
    W = N * CELL
    mask = bytearray(W * W)
    for y in range(W):
        for x in range(W):
            if on_plaza(x + 0.5, y + 0.5):
                mask[y * W + x] = 1
    # Every path is PATH_WIDTH px wide (road_box()); a doormat gets a patch as wide as a path, centred on it.
    walks = [(mx - WALK_WIDTH // 2, y0, mx + WALK_WIDTH - WALK_WIDTH // 2, y1) for mx, y0, y1 in WALKS]
    for (x0, y0, x1, y1) in [road_box(r) for r in ROADS] + walks + [door_box(x, y) for y in range(N) for x in range(N)
                                                                     if g[y][x] in "1234567"]:
        for yy in range(y0, y1):
            for xx in range(x0, x1):
                mask[yy * W + xx] = 1
    R = 5
    near = sorted(((dx, dy) for dx in range(-R, R + 1) for dy in range(-R, R + 1) if 0 < dx * dx + dy * dy <= R * R),
                  key=lambda d: d[0] * d[0] + d[1] * d[1])
    cols = STONE_COLS
    interior = bytearray(W * W)         # 1 = all stones around here (for the odd stones, below)
    for y in range(W):
        row = y * W
        for x in range(W):
            if not mask[row + x]:
                continue
            d, across = 99, True
            for dx, dy in near:
                xx, yy = x + dx, y + dy
                if not (0 <= xx < W and 0 <= yy < W) or not mask[yy * W + xx]:
                    d, across = math.sqrt(dx * dx + dy * dy), abs(dy) >= abs(dx)
                    break
            bump = edge_bump(x, y, across)
            if d <= 1.6 + bump:
                c.set(x, y, SNOW)
            elif d <= 2.6 + bump:
                c.set(x, y, SNOW_S)
            else:
                ch = STONES[y % 16][x % 16]
                if ch not in "pd" and d <= 3.6 + bump:
                    ch = "p"            # stones right by the snow look rounder
                c.set(x, y, cols[ch])
                interior[row + x] = d > 5
    # The odd stones: whole 16x16 blocks of stones only.
    for by in range(N * 2):
        for bx in range(N * 2):
            x0, y0 = bx * 16, by * 16
            if x0 + 20 > W or y0 + 20 > W:
                continue
            if not all(interior[(y0 + yy) * W + x0 + xx] for yy in range(20) for xx in range(20)):
                continue
            h = (bx * 7919 + by * 104729) % 9973
            for (sx0, sy0, sx1, sy1), look, n in STONE_VARIANTS:
                if h % n:
                    continue
                for yy in range(sy0, sy1 + 1):
                    for xx in range(sx0, sx1 + 1):
                        ch = STONES[yy % 16][xx % 16]
                        if ch == "d":
                            continue
                        top = STONES[(yy - 1) % 16][xx % 16] == "d"
                        if look == "snow":
                            col = SNOW if top or (yy == sy0 + 1 and (xx % 3) != 1) else None
                            col = col or (SNOW_S if yy == sy0 + 2 and (xx % 2) == 0 else None)
                        else:
                            col = STONE_GD if ch == "p" else STONE_G
                        if col:
                            c.set(x0 + xx, y0 + yy, col)
                break


CONC, CONC_D = rgb("#c8c4c8"), rgb("#a8a4b0")      # the driveways' concrete and its joints


def paint_driveways(c):
    """The concrete driveways (DRIVEWAYS): grey slabs with a joint every 16 px and a soft snowy edge, over the snow and
    the paths' snowy rims (where one meets a road it runs up to the stones)."""
    for x0, x1, y0, y1 in DRIVEWAYS:
        for y in range(y0, y1):
            for x in range(x0, x1):
                if c.get(x, y) not in (SNOW, SNOW_S, SPARK, SNOW_D):
                    continue
                if x in (x0, x1 - 1):
                    col = SNOW_S
                elif y % 16 == 7:
                    col = CONC_D
                else:
                    col = CONC
                c.set(x, y, col)


PAVED = []      # paved_tiles(), for the layout header


def paved_tiles(c):
    """One 64-bit mask per row of 8 px tiles (bit x = tile x): the tiles with stone or concrete in them (more than a
    sliver along one edge), read from the paths, front walks and driveways as painted, so footprints (world_map.cpp)
    only show on snow."""
    snow = (SNOW, SNOW_S, SPARK, SNOW_D)
    return [sum(1 << x for x in range(N * 2)
                if sum(c.get(x * 8 + i, y * 8 + j) not in snow for j in range(8) for i in range(8)) > 10)
            for y in range(N * 2)]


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
    # Shine streaks and cracks on the ice (two streaks: each one costs a few 8x8 tiles of VRAM).
    for (sx, sy) in ((cx - 36, cy - 20), (cx - 10, cy + 14)):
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
    for (px0, py0) in ((cx - 70, cy - 4), (cx - 30, cy + 47)):     # (stage 4: two fewer, tidier and 2 tiles less)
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
    """A park bench (round 9, decision 0057: it was a flat plank Adam didn't like): a backrest board with snow on
    top, on iron uprights, then the seat (snow on it, the front edge in shade), iron legs and a shadow under the seat.
    All inside its own cell, on the ground layer: someone in the cell above stands behind it, and you sit on it
    (world_map.cpp sit_on_bench(): the sit frame's seat on the planks). Mirror-symmetric, the same on every bench."""
    px, py = x * CELL, y * CELL
    rows = [
        "................",
        ".oooooooooooooo.",
        ".oSSSSSSSSSSSSo.",
        ".oLLLLLLLLLLLLo.",
        ".oWWWWWWWWWWWWo.",
        ".oDDDDDDDDDDDDo.",
        ".kooooooooooook.",
        ".k............k.",
        "oooooooooooooooo",
        "oSSSSSSSSSSSSSSo",
        "oLLLLLLLLLLLLLLo",
        "oWWWWWWWWWWWWWWo",
        "oDDDDDDDDDDDDDDo",
        "okooooooooooooko",
        ".kkddddddddddkk.",
        ".oo.ssssssss.oo.",
    ]
    assert len(rows) == 16 and all(len(r) == 16 for r in rows)
    c.ascii(px, py, rows, {"o": OUTL, "S": SPARK, "L": WOOD_L, "W": WOOD, "D": WOOD_D, "k": BLACK,
                           "d": SNOW_D, "s": SNOW_S})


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
    # (blocks 16 x 8 px lined up with the map's 8x8 tile grid, so the wall is the same few tiles over and over: VRAM)
    for y in range(wall_top, base):
        row = y // 8
        for x in range(px + 6, px + pw - 6):
            edge = y % 8 == 7 or (x + (row % 2) * 8) % 16 == 0
            c.set(x, y, SNOW_D if edge else (SPARK if y % 8 == 0 else SNOW))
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
                if y % 8 == 7:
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


def paint_house(c, cx, cy, roof, roof_d, wall=WALL, wall_d=WALL_D, w=3, h=3, door=True, extra=None, windows=True,
                chimney=True, door_dx=0, window_xs=None):
    """A cottage occupying w x h cells, roof with snow, door at the bottom middle (door_dx px right of it), windows
    at window_xs (px from its left side; default one near each end). `extra` draws more on top (a paddle, barn doors)."""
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
    if chimney:
        CHIMNEYS.append((ch_x + 3, py - 6))
        c.rect(ch_x - 1, py - 6, 8, 12, OUTL)
        c.rect(ch_x, py - 4, 6, 10, RED_D if roof != RED else WALL_D)
        c.rect(ch_x, py - 5, 6, 2, SNOW)
    # walls
    wy = py + roof_h
    c.rect(px + 2, wy, pw - 4, ph - roof_h, wall)
    c.rect(px + 2, py + ph - 3, pw - 4, 3, wall_d)
    # windows (warm light)
    for wx in (tuple(px + x for x in window_xs) if window_xs else (px + 6, px + pw - 16)) if windows else ():
        c.rect(wx, wy + 4, 10, 8, OUTL)
        c.rect(wx + 1, wy + 5, 8, 6, WIN)
        c.hline(wx + 1, wx + 8, wy + 8, WIN_D)
        c.vline(wx + 5, wy + 5, wy + 10, WIN_D)
        c.rect(wx, wy + 12, 10, 2, SNOW)
    if door:
        dx = px + pw // 2 - 5 + door_dx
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
    if extra:
        extra(c, px, py, pw, ph)


def paint_lights(c, px, py, w):
    cols = [RED, GOLD, GREEN, BLUE]
    for i in range(0, w, 4):
        c.set(px + i, py + (1 if (i // 4) % 2 else 0), OUTL)
        c.set(px + i + 2, py + 2, cols[(i // 4) % 4])


HAY, HAY_D = rgb("#d8c080"), rgb("#b09870")     # the hay (the Stable's loft is the same yellow)


def hay_bale(c, x, y, w, h):
    """A bale of hay, w x h px from (x, y): straw-yellow with darker stalks and two twine bands."""
    c.rect(x, y, w, h, OUTL)
    for yy in range(y + 1, y + h - 1):
        for xx in range(x + 1, x + w - 1):
            c.set(xx, yy, HAY_D if (xx * 3 + yy * 5) % 7 == 0 or yy == y + h - 2 else HAY)
    for xx in (x + w // 3, x + w - 1 - w // 3):
        c.vline(xx, y + 1, y + h - 2, BROWN)


def paint_riding_props(c):
    """Alyssa's riding things by the pony's lane (decision 0052): two bales of hay and a wooden bucket of carrots, each
    standing on its cell's bottom edge."""
    # The hay: a big bale with a small one on top.
    px, py = PONY_HAY[0] * CELL, PONY_HAY[1] * CELL
    hay_bale(c, px + 1, py + 7, 14, 8)
    hay_bale(c, px + 3, py + 2, 10, 6)
    c.set(px + 14, py + 15, HAY_D)                    # a few loose stalks in the snow
    c.set(px + 0, py + 15, HAY)
    # The carrot bucket: a wooden tub with two hoops, carrots and their green tops sticking out.
    px, py = CARROT_BUCKET[0] * CELL + 1, CARROT_BUCKET[1] * CELL + 5
    c.ascii(px, py, [
        "....g..g.g......",
        "...gg.gg.gg.....",
        "....c.cg.c......",
        "...ocCcCcCco....",
        "..oWWWWWWWWWo...",
        "..oDDDDDDDDDo...",
        "..oWWWWWWWWWo...",
        "...oWWWWWWWo....",
        "...oDDDDDDDo....",
        "...oWWWWWWWo....",
        "....ooooooo.....",
    ], {"o": OUTL, "W": WOOD, "D": WOOD_D, "c": CARROT, "C": rgb("#c86018"), "g": GREEN})


def paint_easton_grass(c):
    """Easton's cat grass (decision 0073): fresh green blades in a clay pot. On the top layer (the ground has no tile to
    spare) and a mirror image about its middle, so the whole pot costs 2 tiles."""
    half = [
        "..g.....",
        "..g..g..",
        ".lgg.l.g",
        "..lg.lgg",
        "g.lgglgl",
        "gglglglg",
        ".gglglgl",
        "..gglglg",
        "...ggggd",
        "..oooooo",
        "..oRRRRR",
        "..oooooo",
        "...oRrrr",
        "...oRrrr",
        "...orrrr",
        "....oooo",
    ]
    c.ascii(EASTON_GRASS[0] * CELL, EASTON_GRASS[1] * CELL, [row + row[::-1] for row in half],
            {"o": OUTL, "g": GREEN, "l": rgb("#88d848"), "d": GREEN_D, "R": rgb("#d0a068"), "r": rgb("#b84830")})


def paint_roost(base):
    """The Reindeer Roost (Jingle Flap). Town map round 8 (decision 0047): no cabin any more, just the reindeer's yard
    (REINDEER_YARD): a little open hay shelter on the left (two posts, a snowy roof, plank back wall, two bales), then
    Santa's sleigh over the doormat (5, 6), then the two reindeer (sprites, world_map.cpp) harnessed to it. All on the
    ground layer: nobody can stand behind it (the woods are right behind) and it stays under everyone in front."""
    x0, y0, x1, y1 = REINDEER_YARD
    # the hay shelter, 18 px wide, in the yard's left cell
    sx, sbase = x0 * CELL - 1, (y1 + 1) * CELL - 1
    sy = sbase - 25
    c = base
    c.rect(sx + 1, sy + 7, 16, 18, OUTL)
    c.rect(sx + 2, sy + 8, 14, 16, WOOD_D)                # the back wall's planks
    for x in range(sx + 5, sx + 15, 4):
        c.vline(x, sy + 8, sbase - 2, BROWN)
    for x in (sx + 2, sx + 14):                           # the posts
        c.rect(x, sy + 7, 2, sbase - sy - 7, WOOD)
    c.rect(sx, sy + 3, 18, 5, OUTL)                       # the roof: a plank edge under a cap of snow
    c.hline(sx + 1, sx + 16, sy + 4, WOOD_L)
    c.hline(sx + 1, sx + 16, sy + 5, WOOD)
    c.hline(sx + 1, sx + 16, sy + 6, WOOD_D)
    c.rect(sx + 1, sy, 16, 4, SNOW)
    c.hline(sx + 2, sx + 15, sy - 1, OUTL)
    c.set(sx, sy + 1, OUTL); c.set(sx, sy + 2, OUTL); c.set(sx + 17, sy + 1, OUTL); c.set(sx + 17, sy + 2, OUTL)
    c.hline(sx + 1, sx + 16, sy + 3, SNOW_S)
    for x in range(sx + 3, sx + 16, 5):                   # (drips of snow off the edge)
        c.set(x, sy + 8, SNOW)
    hay_bale(c, sx + 3, sbase - 8, 12, 8)                 # two bales, the small one on top
    hay_bale(c, sx + 5, sbase - 13, 8, 6)
    c.hline(sx + 1, sx + 16, sbase, SNOW_S)
    # Santa's sleigh, facing right, full of presents, over the doormat. The two reindeer (sprites, REINDEER) stand in
    # front of it on its right, and the harness lines below join them up.
    px, py = 4 * CELL + 3, 4 * CELL + 11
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
    for (x0, y0), (rx, ry) in zip(((px + 20, py + 6), (px + 20, py + 7)), REINDEER):
        x1, y1 = rx + 5, ry
        steps = max(abs(x1 - x0), abs(y1 - y0))
        for i in range(steps + 1):
            base.set(x0 + (x1 - x0) * i // steps, y0 + (y1 - y0) * i // steps, GOLD)


# The gingerbread tower's own colours (decision 0094); the icing is SNOW, the sweets are the map's reds, greens and golds.
GINGER, GINGER_D, GINGER_L = rgb("#c07838"), rgb("#985828"), rgb("#d89850")
CHOCO, CHOCO_D = rgb("#804828"), rgb("#603420")


def paint_star_tower(c):
    """The Gingerbread Tower (Gingerbread Jump, once Gingerbread Jump's Gingerbread Tower; decisions 0047 and 0094, between the
    Reindeer Roost and the Qiu house). Tall and narrow like the climb itself: gingerbread walls with icing piped down
    the corners and round them in wavy bands, gumdrop buttons, two round windows one above the other, a chocolate door
    in a candy cane arch, and a pointed chocolate roof with rows of icing and gumdrops and a gold star cookie on top. A
    big candy cane stands on its right and a gumdrop by the door. It's a mirror image about its middle (a tile edge), so
    its two halves share tiles (VRAM). The door is the middle of STAR_TOWER's middle cell, over the doormat."""
    tx, ty, tw, th = STAR_TOWER
    px, pw, base = tx * CELL, tw * CELL, (ty + th) * CELL
    mid = px + pw // 2                                    # the middle: columns mid - 1 | mid
    bx0, bx1 = mid - 16, mid + 15                         # the walls' outline columns (32 px wide)
    eave = base - 56
    tip = 13
    OBJECTS.append((px, px + pw, 0, base))

    def both(x, y, col):                                  # x px right of the middle, and its mirror image
        c.set(mid + x, y, col)
        c.set(mid - 1 - x, y, col)

    def gumdrop(x, y, col, light):                        # 3 x 3, both sides
        for dx, dy, what in ((1, 0, light), (0, 1, col), (1, 1, col), (2, 1, col), (0, 2, col), (1, 2, col), (2, 2, col)):
            both(x + dx, y + dy, what)

    # the walls: gingerbread, a few crumbs, darker at the outside
    c.rect(bx0 + 1, eave, 30, base - eave, GINGER)
    for y in range(eave, base):
        both(14, y, SNOW)                                 # icing down the corners, in little waves
        both(13, y, SNOW if y % 4 < 2 else GINGER_D)
        both(12, y, GINGER_D if y % 4 < 2 else GINGER)
    for y in range(eave, base, 8):
        both(7, y + 5, GINGER_D)
        both(10, y + 2, GINGER_L)
    for y in (eave + 8, eave + 24):                       # two bands of icing (on the tile grid)
        for x in range(13):
            both(x, y, SNOW)
            both(x, y + 1, SNOW if x % 4 < 2 else GINGER_D)
    walls_outline(c, bx0, bx1, eave, base)
    for wy in (eave + 11, eave + 27):                     # round windows, warm light, icing round them
        c.ascii(mid - 4, wy, [".SSSSSS.", "SSooooSS", "SoYwwYoS", "SoYYYYoS", "SoYYYYoS", "SoddddoS", "SSooooSS",
                              ".SSSSSS."], {"o": OUTL, "S": SNOW, "Y": WIN, "d": WIN_D, "w": SPARK})
    gumdrop(7, eave + 13, RED, RED_L)
    gumdrop(7, eave + 29, GREEN, TREE_L)
    # the door: chocolate, in a candy cane arch
    for y in range(base - 17, base):
        i = y - (base - 17)
        hw = (4, 6)[i] if i < 2 else 7
        for x in range(hw):
            both(x, y, OUTL if i == 0 or x == hw - 1 else (RED if (x + y) % 4 < 2 else SNOW) if i < 3 or x >= 5 else CHOCO_D)
    for y in range(base - 14, base):
        both(4, y, OUTL)
        both(5, y, RED if y % 4 < 2 else SNOW)
    for x in range(4):
        both(x, base - 14, OUTL)
    c.ascii(mid - 3, base - 11, ["SS..SS", "SSSSSS", ".SSSS.", "..SS.."], {"S": SNOW})    # an icing heart
    c.set(mid + 2, base - 5, GOLD)
    # the roof: a tall chocolate cone, icing down both edges and across it in waves, gumdrops between
    for y in range(tip, eave + 4):
        hw = 1 + (y - tip) * 19 // (eave + 3 - tip)
        for x in range(hw):
            both(x, y, CHOCO if x < hw - 3 else CHOCO_D)
        both(hw, y, OUTL)
        both(hw - 1, y, SNOW)
        if y < tip + 6:                                   # the tip is all icing
            for x in range(hw):
                both(x, y, SNOW if y < tip + 5 or x % 2 else CHOCO)
    for y in (tip + 11, tip + 19):
        hw = 1 + (y - tip) * 19 // (eave + 3 - tip)
        for x in range(hw - 1):
            both(x, y, SNOW)
            both(x, y + 1, SNOW if x % 4 < 2 else CHOCO_D)
    gumdrop(2, tip + 14, RED, RED_L)
    gumdrop(1, tip + 22, GREEN, TREE_L)
    gumdrop(8, tip + 22, GOLD, SPARK)
    for x in range(20):                                   # thick icing along the eaves, dripping
        for y in range(eave + 1, eave + 4 + (2 if x % 8 in (2, 3) else 1 if x % 8 in (1, 4, 6) else 0)):
            both(x, y, SNOW)
        if x >= 16:
            both(x, eave + 4, OUTL)
    both(20, eave + 4, OUTL)
    # the star cookie on top
    c.ascii(mid - 6, tip - 11, [".....o.....", "....oYo....", "....oYo....", ".oooYYYooo.", "oYYYYwYYYYo",
                                ".oYYYYYYYo.", "..oYYYYYo..", "..oYYoYYo..", ".oYYo.oYYo.", ".ooo...ooo."],
            {"o": OUTL, "Y": GOLD, "w": SPARK})
    c.vline(mid - 1, tip - 1, tip, OUTL)
    # the big candy cane on the right (its stripes every 4 px, lined up with the map: the same tiles)
    cx = bx1 + 2
    for y in range(base - 30, base):
        c.hline(cx - 1, cx + 3, y, OUTL)
        for x in range(3):
            c.set(cx + x, y, RED if (x + y) % 4 < 2 else SNOW)
    c.ascii(cx - 1, base - 35, ["..ooooo.", ".oRRSSo.", "oRSSRRRo", "oSSRooSo", "oSRo.oRo"],
            {"o": OUTL, "R": RED, "S": SNOW})
    c.set(cx + 5, base - 30, OUTL)
    # the big gumdrop by the door
    c.ascii(bx0 - 8, base - 9, ["...oo...", "..oLRo..", ".oLRSRo.", ".oRRRRo.", "oRSRRSRo", "oRRRRRDo", "oRRSRDDo",
                                "oooooooo"], {"o": OUTL, "R": RED, "L": RED_L, "D": RED_D, "S": SNOW})


# ----------------------------------------------------------------------------- family houses
# Five families have a house in town: the Chen family by the pond (Billy's igloo is on its shore), the Zhang family
# next door, the Peng family past the Rec Hall (at the end of the Ping Pong path), the Qiu family on the northern lane (until round 8 their house was also the Toy Workshop)
# and the Wang family next to the Stable (the Stable stands at the front right of their house). Each house is drawn
# after a photo of the real one (colours, materials, roof, garage, porch, windows, and which side the garage is on); no
# street addresses or house numbers anywhere in the repo or the game. There are no signs (stage 4, decision 0026).

# House colours, picked from the photos.
SLATE, SLATE_D = rgb("#606878"), rgb("#404858")               # dark grey shingles, shutters
BRICK, BRICK_D, MORTAR = rgb("#b84830"), rgb("#883020"), rgb("#d8b8a0")
TAN, TAN_D, TAN_L = rgb("#d8c098"), rgb("#b09870"), rgb("#e8d8b8")
CREAM, CREAM_D = rgb("#ece4cc"), rgb("#c8bca0")              # pale vinyl siding
YBRICK, YBRICK_D = rgb("#d0a068"), rgb("#a87848")             # yellow-tan brick
SAGE, SAGE_D = rgb("#a0b0a0"), rgb("#7c8c80")                 # grey-green siding
STONE, STONE_D, STONE_L = rgb("#686068"), rgb("#484048"), rgb("#888090")
ROOF_BROWN, ROOF_BROWN_D = rgb("#705040"), rgb("#503428")
GARAGE, GARAGE_D = rgb("#e8e8f0"), rgb("#b8b8c8")


def siding(c, x0, x1, y0, y1, col, col_d):
    """Lap siding (or shingles) from x0..x1, rows y0..y1-1: a darker line every 4 px, lined up with the map, so a
    wall is the same 8x8 tiles over and over (VRAM)."""
    for y in range(y0, y1):
        c.hline(x0, x1, y, col_d if y % 4 == 3 else col)


def roof_rows(c, x0, x1, y0, rows, col, col_d, step=1, snow=2):
    """A roof seen from the front (a hip roof, or the long side of a gable roof): `rows` rows that grow 1 px wider
    per side every `step` rows, x0..x1 at the bottom; outlined, snow on top, an eave line under it."""
    for i in range(rows):
        y, inset = y0 + i, (rows - 1 - i) // step
        c.hline(x0 + inset, x1 - inset, y, col_d if y % 4 == 3 else col)
        c.set(x0 + inset - 1, y, OUTL)
        c.set(x1 - inset + 1, y, OUTL)
    top = (rows - 1) // step
    c.hline(x0 + top, x1 - top, y0 - 1, OUTL)
    for i in range(min(snow + 1, rows)):
        inset = (rows - 1 - i) // step
        c.hline(x0 + inset, x1 - inset, y0 + i, SNOW if i < snow else SNOW_S)
    c.hline(x0 - 1, x1 + 1, y0 + rows, OUTL)


def gable(c, x0, x1, peak, wall, wall_d, roof, roof_d, band=3):
    """A gable facing the street over x0..x1 (an even width): two roof slopes, 1 px out per row from the peak, with
    snow on them and white trim, and siding in the triangle under them. Returns the eave's row."""
    half = (x1 - x0 + 1) // 2
    ml = x0 + half - 1                                  # the left one of the two middle columns
    for i in range(half):
        y = peak + i
        l, r = ml - i, ml + 1 + i
        c.hline(l, r, y, roof_d if y % 4 == 3 else roof)
        c.set(l - 1, y, OUTL)
        c.set(r + 1, y, OUTL)
        c.set(l, y, SNOW)
        c.set(r, y, SNOW)
        j = i - band
        if j >= 0:
            c.hline(ml - j, ml + 1 + j, y, wall_d if y % 4 == 3 else wall)
            c.set(ml - j - 1, y, SNOW_S)                # white trim under the roof
            c.set(ml + 2 + j, y, SNOW_S)
    c.hline(ml, ml + 1, peak - 1, OUTL)
    return peak + half


def window(c, x, y, w=8, h=8, frame=SNOW):
    c.rect(x - 1, y - 1, w + 2, h + 2, OUTL)
    c.rect(x, y, w, h, frame)
    c.rect(x + 1, y + 1, w - 2, h - 2, WIN)
    c.hline(x + 1, x + w - 2, y + h // 2, WIN_D)
    c.vline(x + w // 2, y + 1, y + h - 2, WIN_D)


def house_window(c, x, y, shutters=False):
    """The houses' window: 8 x 10 px with its outline, a white frame and warm light. Always put it at x = a multiple
    of 8 and y = 4 more than a multiple of 8, so every window on the same wall is the same two 8x8 tiles (VRAM)."""
    assert x % 8 == 0 and y % 8 == 4, (x, y)
    c.rect(x, y, 8, 10, OUTL)
    c.rect(x + 1, y + 1, 6, 8, SNOW)
    c.rect(x + 2, y + 2, 4, 6, WIN)
    c.hline(x + 2, x + 5, y + 5, WIN_D)
    c.vline(x + 4, y + 2, y + 7, WIN_D)
    if shutters:
        c.rect(x - 2, y, 2, 10, SLATE_D)
        c.rect(x + 8, y, 2, 10, SLATE_D)


def front_door(c, x, y, h=14, col=BROWN, wreath=True):
    c.rect(x - 1, y - 1, 10, h + 1, OUTL)
    c.rect(x, y, 8, h, col)
    c.vline(x + 4, y, y + h - 1, BROWN_L if col == BROWN else OUTL)
    c.set(x + 6, y + h // 2 + 1, GOLD)
    if wreath:
        c.ascii(x + 2, y + 1, [".gg.", "g..g", "grrg", ".gg."], {"g": GREEN, "r": RED})


def garage_door(c, x, y, w, h, col=GARAGE, col_d=GARAGE_D):
    c.rect(x - 1, y - 1, w + 2, h + 1, OUTL)
    c.rect(x, y, w, h, col)
    for yy in range(y + 1, y + h):
        if yy % 4 == 3:                                 # (lined up with the map, so doors share tiles)
            c.hline(x, x + w - 1, yy, col_d)


def brick_wall(c, x0, x1, y0, y1, col=BRICK, col_d=BRICK_D, mortar=MORTAR):
    """Brick: 8 x 4 bricks lined up with the map's 8x8 tile grid (so the wall repeats the same tiles)."""
    for y in range(y0, y1):
        for x in range(x0, x1):
            row = y // 4
            joint = y % 4 == 3 or (x + (4 if row % 2 else 0)) % 8 == 0
            c.set(x, y, mortar if joint else (col_d if y % 4 == 2 else col))     # (a shaded lower edge)


# ----------------------------------------------------------------------------- Christmas decorations (round 9)
# Decision 0057 (Adam: every house gets Christmas decorations, not copy-paste): each family house has its own. Every
# pattern repeats every 8 or 16 px, counted from the map's left edge (not the house's), so a long string of lights is
# the same few 8x8 tiles over and over, and two houses with the same decoration at the same height share them (VRAM).
BULBS = (RED, GOLD, GREEN, BLUE)


def bulb_lights(c, x0, x1, y):
    """A string of coloured bulbs from x0 to x1: a dark wire sagging between hooks every 8 px (rows y, y + 1) and a
    bulb hanging from it every 4 px (rows y + 2, y + 3), red, gold, green, blue."""
    for x in range(x0, x1 + 1):
        c.set(x, y + (0 if x % 8 in (0, 7) else 1), OUTL)
        if x % 4 == 2:
            col = BULBS[(x // 4) % 4]
            c.set(x, y + 2, col)
            c.set(x, y + 3, col)


def icicle_lights(c, x0, x1, y):
    """White icicle lights hanging from an eave at row y: a white wire, and drops of 1 to 4 px below it."""
    drops = (3, 1, 2, 0, 4, 1, 2, 0)
    for x in range(x0, x1 + 1):
        c.set(x, y, SPARK)
        n = drops[x % 8]
        for i in range(n):
            c.set(x, y + 1 + i, SPARK if i < n - 1 else ICE_L)


def garland(c, x0, x1, y, bows=True):
    """An evergreen garland from x0 to x1 hanging in swags from row y (3 px thick, 2 px sag between bows every 16 px),
    with a red bow at every hook and a gold bauble at the bottom of every swag."""
    sag = (0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0)
    for x in range(x0, x1 + 1):
        top = y + sag[x % 16]
        c.set(x, top - 1, OUTL)
        c.set(x, top, TREE_L if x % 3 == 0 else TREE_M)
        c.set(x, top + 1, TREE_M if x % 4 else TREE_L)
        c.set(x, top + 2, TREE_D)
        c.set(x, top + 3, OUTL)
        if x % 16 == 8:
            c.ascii(x - 1, top + 3, ["oGo", ".o."], {"o": OUTL, "G": GOLD})
    if bows:
        for x in range(x0 + (-x0) % 16, x1 + 1, 16):
            if x0 + 2 <= x <= x1 - 2:
                c.ascii(x - 2, y - 1, ["RR.RR", "RrRrR", ".RrR.", ".r.r."], {"R": RED, "r": RED_D})


def window_wreath(c, x, y):
    """A little wreath with a red bow hung on a house_window() at (x, y)."""
    c.ascii(x + 1, y + 2, [".gg.", "gLLg", "g..g", "gRRg", ".rr."], {"g": TREE_D, "L": TREE_L, "R": RED, "r": RED_D})


def window_candle(c, x, y):
    """An electric candle standing in a house_window() at (x, y): a white stick on the sill with a little flame."""
    c.ascii(x + 3, y + 2, [".G", "GC", "ww", "ww", "ww", "ss"], {"G": GOLD, "C": CARROT, "w": SPARK, "s": SNOW_S})


def walls_outline(c, x0, x1, y0, base):
    """The dark outline down both sides of a wall and along the ground."""
    c.vline(x0, y0, base - 1, OUTL)
    c.vline(x1, y0, base - 1, OUTL)
    c.hline(x0, x1, base - 1, OUTL)


def paint_chen_house(c, cx, cy):
    """The Chen family's house (photo: two storeys of pale siding over a yellow brick ground floor, brown shingle
    roof, dark shutters). Seen from the street: on the left a front gable over the two-car garage, on the right a
    taller gable set back, with a little porch roof over the front door and a bay window; a chimney rises behind
    the right side. The pond is just behind it, where Billy fishes by his igloo. 4 x 3 cells: the reference size for
    the other houses."""
    px, pw, base = cx * CELL, 4 * CELL, (cy + 3) * CELL
    OBJECTS.append((px, px + pw, base - 70, base))
    chimney(c, px + 50, base - 70, base - 50, TAN)     # behind the right gable (drawn first: the roof hides its foot)
    # the taller gable on the right, set back
    eave = gable(c, px + 22, px + pw - 1, base - 65, CREAM, CREAM_D, ROOF_BROWN, ROOF_BROWN_D)
    siding(c, px + 22, px + pw - 2, eave, base - 18, CREAM, CREAM_D)
    house_window(c, px + 48, base - 36, shutters=True)
    walls_outline(c, px + 21, px + pw - 1, eave, base)
    # the front gable on the left, over the garage
    eave = gable(c, px, px + 35, base - 60, CREAM, CREAM_D, ROOF_BROWN, ROOF_BROWN_D)
    siding(c, px + 1, px + 34, eave, base - 17, CREAM, CREAM_D)
    house_window(c, px + 8, base - 36, shutters=True)
    house_window(c, px + 24, base - 36, shutters=True)
    walls_outline(c, px, px + 35, eave, base)
    # the brick ground floor: the garage, then the porch with the front door and the bay window
    brick_wall(c, px + 1, px + pw - 1, base - 17, base - 1, YBRICK, YBRICK_D, TAN_L)
    c.hline(px + 1, px + pw - 2, base - 17, SNOW_S)
    garage_door(c, px + 4, base - 13, 27, 13, TAN_L, TAN_D)
    roof_rows(c, px + 37, px + pw - 2, base - 24, 5, ROOF_BROWN, ROOF_BROWN_D, snow=1)
    c.vline(px + 36, base - 18, base - 2, OUTL)
    front_door(c, px + 38, base - 15, 14, BLUE_D)
    c.vline(px + 47, base - 18, base - 2, SNOW)         # porch post
    house_window(c, px + 48, base - 20)                 # the bay window
    house_window(c, px + 56, base - 20)
    walls_outline(c, px, px + pw - 1, base - 18, base)
    # Christmas (round 9): coloured lights along the trim over the garage, wreaths on the garage gable's windows
    bulb_lights(c, px + 2, px + 34, base - 18)
    for x in (px + 8, px + 24):
        window_wreath(c, x, base - 36)


def chimney(c, x, top, bottom, col):
    """A chimney 8 px wide (outline included) from `top` down to `bottom`, with snow on it; its smoke is a sprite
    (world_map.cpp), so it goes in CHIMNEYS. Draw it before the roof it stands on: the roof hides its foot."""
    CHIMNEYS.append((x + 4, top))
    c.rect(x, top, 8, bottom - top, OUTL)
    c.rect(x + 1, top + 2, 6, bottom - top - 2, col)
    c.rect(x + 1, top + 1, 6, 2, SNOW)
    c.hline(x + 1, x + 6, top + 4, OUTL)               # the cap's lip


def paint_zhang_house(c, cx, cy):
    """The Zhang family's house (photo: a red brick two-storey with a dark grey hip roof and dark shutters, an
    arched white front door left of the middle, a beige bay window, a chimney on the left slope of the roof; the
    two-car garage is on the right, under its own lower hip roof, with a dark grey door). 6 x 3 cells: stage 4 made
    the garage two cars wide and a storey tall, to scale with the rest of the house (it was a little shed)."""
    px, pw, base = cx * CELL, 6 * CELL, (cy + 3) * CELL
    mx = px + 54                                        # the two-storey part: px .. mx
    OBJECTS.append((px, px + pw, base - 72, base))
    # the garage on the right: a lower hip roof, brick, a wide dark door under a beige header
    roof_rows(c, mx + 2, px + pw - 2, base - 42, 14, SLATE, SLATE_D)
    brick_wall(c, mx + 1, px + pw - 1, base - 28, base - 1)
    walls_outline(c, mx, px + pw - 1, base - 28, base)
    c.rect(mx + 4, base - 23, px + pw - mx - 8, 4, TAN_L)
    garage_door(c, mx + 4, base - 18, px + pw - mx - 8, 18, SLATE, SLATE_D)
    # the two-storey part: the chimney stands on the left slope of the hip roof (drawn first, so the roof hides its
    # foot along the slope)
    chimney(c, px + 11, base - 72, base - 50, TAN)
    roof_rows(c, px + 1, mx - 1, base - 64, 19, SLATE, SLATE_D)
    brick_wall(c, px + 1, mx, base - 44, base - 1)
    walls_outline(c, px, mx, base - 45, base)
    for x in (px + 8, px + 24, px + 40):                # upstairs
        house_window(c, x, base - 36, shutters=True)
    house_window(c, px + 8, base - 20, shutters=True)   # downstairs, left of the door
    c.ascii(px + 19, base - 16, ["..oooooo..", ".oSSSSSSo.", "oSSkkkkSSo", "oSkbbbbkSo", "oSkbbbbkSo",
                                 "oSkbbbbkSo", "oSkbbbbkSo", "oSkbgbbkSo", "oSkbbbbkSo", "oSkbbbbkSo",
                                 "oSkbbbbkSo", "oSkbbbbkSo", "oSkbbbbkSo", "oSkkkkkkSo", "oooooooooo"],
            {"o": OUTL, "S": SNOW, "k": SNOW_S, "b": BLUE_D, "g": GOLD})          # the arched white door
    c.ascii(px + 22, base - 14, [".gg.", "g..g", "grrg", ".gg."], {"g": GREEN, "r": RED})
    roof_rows(c, px + 33, px + 50, base - 23, 3, SLATE, SLATE_D, snow=1)          # the bay window
    c.rect(px + 32, base - 19, 20, 19, OUTL)
    c.rect(px + 33, base - 19, 18, 18, TAN_L)
    for x in (px + 35, px + 40, px + 45):
        c.rect(x, base - 16, 3, 10, WIN)
        c.hline(x, x + 2, base - 11, WIN_D)
    # Christmas (round 9): white icicle lights hanging from both eaves
    icicle_lights(c, px + 1, mx - 1, base - 44)
    icicle_lights(c, mx + 1, px + pw - 2, base - 27)


def paint_peng_house(c, cx, cy):
    """The Peng family's house (photo: a red brick two-storey with a grey hip roof and a tall white entry, an arched
    window over the front door; the two-car garage is on the right, under its own front gable of pale siding, with a
    white door). At the end of the Ping Pong path; it takes a bite out of the eastern woods. 6 x 3 cells since stage 4,
    the same size as the Zhang house (the Rec Hall got narrower to make room). The front door is over the line
    between cells cx + 1 and cx + 2, at the top of its 2-cell path (ROADS). Map polish 5 (decision 0031): the brick
    part is 4 cells wide (it was 58 px), so the brick either side of the entry is the same, a mirror image (a window
    upstairs and downstairs 8 px from the middle); the garage is 2 cells. Decision 0045: the tall white entry strip is
    gone (see the middle below); it doesn't have to match the photo exactly."""
    px, pw, base = cx * CELL - PENG_SHIFT, 6 * CELL, (cy + 3) * CELL
    OBJECTS.append((px, px + pw, base - 64, base))
    mx = px + 63                                        # (the line between the brick part and the garage)
    roof_rows(c, px + 1, mx - 1, base - 62, 16, SLATE, SLATE_D)
    brick_wall(c, px + 1, mx, base - 45, base - 1)
    walls_outline(c, px, mx, base - 46, base)
    for x in (px + 8, px + 48):                         # (either side of the entry, 8 px from it)
        house_window(c, x, base - 36)                   # upstairs
        house_window(c, x, base - 20)                   # downstairs
        for i, w in enumerate((4, 8, 10)):              # brick arches over the downstairs windows
            c.hline(x + 4 - w // 2, x + 3 + w - w // 2, base - 23 + i, BRICK_D)
    # The middle (decision 0045, Adam: the tall white strip up through the roof, with a window at its top, looked
    # odd): a balanced brick front instead, three windows upstairs and a white porch round the front door. The middle
    # window upstairs is a little arched one (the photo's arched window), lined up with the other two, and the porch
    # is a flat white roof with snow on it, on two white columns, with a fanlight over the door. All of it stays inside the two tile
    # columns over the door (VRAM: the house is on the top layer).
    ex = px + 28                                        # the door's left edge; the middle is px + 24..39
    c.ascii(ex - 1, base - 38, ["...oooo...", "..oSSSSo..", ".oSWWWWSo.", ".oSWWdWSo.", ".oSWWdWSo.",
                                ".oSddddSo.", ".oSWWdWSo.", ".oSWWdWSo.", ".oSSSSSSo.", "oooooooooo"],
            {"o": OUTL, "S": SNOW, "W": WIN, "d": WIN_D})
    c.ascii(px + 24, base - 25, ["..oooooooooooo..", ".oSSSSSSSSSSSSo.", "oooooooooooooooo",   # the porch roof, with
                                 "oddddddddddddddo", "oooooooooooooooo"], {"o": OUTL, "S": SNOW, "d": SNOW_S})  # snow
    for x in (px + 24, px + 37):                        # the two columns
        c.rect(x, base - 20, 3, 20, OUTL)
        c.vline(x + 1, base - 20, base - 2, SNOW)
    c.rect(px + 27, base - 20, 10, 3, SNOW)             # the fanlight over the door, under the porch roof
    c.ascii(ex - 1, base - 20, ["...oooo...", ".ooWWWWoo.", "oWWWdWWWWo"], {"o": OUTL, "W": WIN, "d": WIN_D})
    c.rect(ex - 1, base - 17, 10, 17, OUTL)
    c.rect(ex, base - 16, 8, 15, BROWN)
    c.vline(ex + 4, base - 16, base - 2, BROWN_L)
    c.set(ex + 6, base - 8, GOLD)
    c.ascii(ex + 2, base - 15, [".gg.", "g..g", "grrg", ".gg."], {"g": GREEN, "r": RED})
    # Christmas (round 9): coloured lights under the eave, and a garland with a red bow along the porch roof, wound
    # round both columns
    bulb_lights(c, px + 2, mx - 1, base - 45)
    garland(c, px + 24, px + 39, base - 20, bows=False)
    c.ascii(px + 30, base - 22, ["RR.RR", "RrRrR", ".RrR.", ".r.r."], {"R": RED, "r": RED_D})
    for x in (px + 24, px + 37):
        for y in range(base - 17, base - 1):
            if y % 4 in (0, 1):
                c.set(x + 1, y, TREE_M if y % 4 == 0 else TREE_D)
    # the garage on the right
    eave = gable(c, mx + 1, px + pw - 1, base - 48, CREAM, CREAM_D, SLATE, SLATE_D)
    siding(c, mx + 1, px + pw - 2, eave, base - 1, CREAM, CREAM_D)
    c.ascii(mx + 15, eave - 8, [".oo.", "oSSo", "osso", "oSSo", ".oo."], {"o": OUTL, "S": SNOW, "s": CREAM_D})
    garage_door(c, mx + 4, base - 18, px + pw - mx - 8, 18)
    walls_outline(c, mx, px + pw - 1, eave, base)


def paint_wang_house(c, cx, cy):
    """The Wang family's house (photo: a Cape Cod, one storey of grey-green siding with white trim under a wide
    dark brown roof with two dormers; two windows, the front door, then a bay window and a wide window on the
    right). The Stable stands at its front right, the pony's paddock beside it. 6 x 3 cells: a little bigger than
    the others."""
    px, pw, base = cx * CELL, 6 * CELL, (cy + 3) * CELL
    OBJECTS.append((px, px + pw, base - 58, base))
    roof_rows(c, px + 1, px + pw - 2, base - 47, 21, ROOF_BROWN, ROOF_BROWN_D, step=2)
    for x0 in (px + 12, px + 60):                       # the dormers (48 px apart: the same tiles twice)
        eave = gable(c, x0, x0 + 13, base - 57, SAGE, SAGE_D, ROOF_BROWN, ROOF_BROWN_D, band=2)
        siding(c, x0 + 1, x0 + 12, eave, base - 33, SAGE, SAGE_D)
        walls_outline(c, x0, x0 + 13, eave, base - 32)
        house_window(c, x0 + 4, base - 44)
    siding(c, px + 1, px + pw - 2, base - 25, base - 1, SAGE, SAGE_D)
    c.hline(px + 1, px + pw - 2, base - 25, SNOW)       # white trim
    c.vline(px + 1, base - 25, base - 2, SNOW)
    c.vline(px + pw - 2, base - 25, base - 2, SNOW)
    walls_outline(c, px, px + pw - 1, base - 26, base)
    house_window(c, px + 8, base - 20)
    house_window(c, px + 24, base - 20)
    dx = (cx + 2) * CELL + 4                            # the front door, over the path (x = cx + 2)
    c.rect(dx - 2, base - 19, 12, 18, SNOW)             # ... in its white surround
    front_door(c, dx, base - 16, 15, RED_D)
    c.rect(px + 48, base - 24, 16, 3, ROOF_BROWN)       # the bay window, under a little roof
    c.hline(px + 48, px + 63, base - 24, SNOW)
    c.hline(px + 47, px + 64, base - 21, OUTL)
    house_window(c, px + 48, base - 20)
    house_window(c, px + 56, base - 20)
    for x in (px + 72, px + 80):                        # the wide window on the right
        house_window(c, x, base - 20)
    # Christmas (round 9): a wreath on each dormer, a candle in every downstairs window
    for x0 in (px + 12, px + 60):
        window_wreath(c, x0 + 4, base - 44)
    for x in (px + 8, px + 24, px + 48, px + 56, px + 72, px + 80):
        window_candle(c, x, base - 20)


def paint_qiu_house(c):
    """The Qiu family's house (photo: a one-storey ranch of beige siding with a grey shingle roof; on the left a front
    gable over the two-car garage, whose door has a row of little windows, then an arched entry of dark stacked stone,
    then the long low part of the house with a white trellis). Until round 8 it was also the Toy Workshop, Star
    Climb's entrance; now Gingerbread Jump has the Gingerbread Tower next door (decision 0047) and this is just the Qiu home, with
    a wreath in the garage's gable where the workshop's present was. Its door is the arch. QIU_HOUSE, 7 x 3 cells."""
    qx, qy, qw, qh = QIU_HOUSE
    px, pw, base = qx * CELL, qw * CELL, (qy + qh) * CELL
    OBJECTS.append((px, px + pw, base - 58, base))
    # the long low part on the right
    roof_rows(c, px + 40, px + pw - 2, base - 41, 15, SLATE, SLATE_D)
    siding(c, px + 41, px + pw - 2, base - 25, base - 1, TAN, TAN_D)
    walls_outline(c, px + 40, px + pw - 1, base - 26, base)
    house_window(c, px + 80, base - 20)
    house_window(c, px + 96, base - 20)
    paint_lights(c, px + 44, base - 25, pw - 48)
    # the stone entry: an arch over the door (the door is the middle of cell 15, over the doormat)
    sx0, sx1 = px + 45, px + 66
    c.rect(sx0 - 1, base - 37, sx1 - sx0 + 3, 37, OUTL)
    c.hline(sx0, sx1, base - 37, SNOW)
    brick_wall(c, sx0, sx1 + 1, base - 36, base - 1, STONE, STONE_L, STONE_D)      # stacked stone
    ax = (qx + 3) * CELL + 2                            # the arch, centred on the door
    c.ascii(ax - 2, base - 21, ["...oooooo...", ".ooKKKKKKoo.", "oKKKKKKKKKKo", "oKKSSSSSSKKo",
                                 "oKKSSSSSSKKo", "oKKSSSSSSKKo"] + ["oKKSSSkSSKKo"] * 14 + ["oooooooooooo"],
            {"o": OUTL, "K": BLUE_D, "S": SNOW, "k": SNOW_S})
    c.ascii(ax + 2, base - 17, [".gg.", "g..g", "grrg", ".gg."], {"g": GREEN, "r": RED})
    # the garage's front gable on the left, with a wreath in it
    eave = gable(c, px, px + 47, base - 59, TAN, TAN_D, SLATE, SLATE_D)
    siding(c, px + 1, px + 46, eave, base - 1, TAN, TAN_D)
    walls_outline(c, px, px + 47, eave, base)
    c.ascii(px + 18, base - 51, ["...oooooo...", "..oGgGGgGo..", ".oGgooooGGo.", ".oGo....oGo.", ".oGo....ogo.",
                                 ".ogo....oGo.", ".oGGoooogGo.", "..oGGrrGGo..", "...ooRRoo...", "....oRRo....",
                                 "....o..o...."], {"o": OUTL, "G": GREEN, "g": GREEN_D, "r": RED, "R": RED_D})
    garage_door(c, px + 5, base - 23, 38, 23, TAN_L, TAN_D)
    for x in range(px + 10, px + 42, 8):
        c.rect(x, base - 21, 4, 2, BLUE_D)
    # Christmas (round 9): a garland with red bows over the garage door (the long part already has its lights)
    garland(c, px + 4, px + 43, base - 29)


def paint_rec_hall(c):
    """The Rec Hall (Ping Pong). Decision 0083 (Adam: taller, like Gingerbread Jump's tower, and a rec center, not a house): the
    same 3 x 3 cells (REC_HALL) and the same door, but REC_HALL_H px tall, seen from the front like the Gingerbread Tower. From the
    top: a gently curved gym roof (a low barrel vault) under thick snow with a blue edge, a ribbon of tall gym windows
    with warm light, the crossed paddles and ball on a white board in a blue sign band, "REC HALL" on the canopy, and
    wide glass double doors. Tan brick, so it doesn't look like the red brick Peng house beside it.
    VRAM: everything but the paddles, the lettering and the bricks is left-right symmetric round x = mid, which is on
    the 8 px tile grid, and the windows' middle rows repeat every 8 px, so most of it is a few tiles used many times.
    The part from row 12 down is on the ground layer, the part above it (rows 9-11: people can walk behind the hall there) on
    the top layer."""
    x0, y0, x1, y1 = REC_HALL
    px, pw, base = x0 * CELL, (x1 - x0 + 1) * CELL, (y1 + 1) * CELL
    mid, end = px + pw // 2, px + pw - 1                # the middle: columns mid - 1 | mid; the right outline column
    top = base - REC_HALL_H
    OBJECTS.append((px, px + pw, top, base))
    band = base - 48                                    # the sign band's top: on the tile grid, where the ground layer starts
    # The wall: brick with a plain corner post either side.
    brick_wall(c, px + 1, end, top + 12, base, YBRICK, YBRICK_D, TAN_L)
    for x in (px + 1, px + 2, end - 2, end - 1):
        c.vline(x, top + 12, base - 1, TAN_L if x in (px + 1, end - 1) else YBRICK_D)
    walls_outline(c, px, end, top + 5, base)
    # The roof: snow, its shaded lower edge, then the blue edge of the roof with a light line, all along the curve.
    for x in range(px, px + pw):
        d = abs(x - mid + 0.5)
        y = top + int(4 * (d / (pw / 2)) ** 2 + 0.5)
        if x in (px, end):
            c.vline(x, y + 1, y + 13, OUTL)
            continue
        c.set(x, y, OUTL)
        c.vline(x, y + 1, y + 6, SNOW)
        c.set(x, y + 7, SNOW_D if int(d) % 8 < 5 else SNOW)           # (a soft, uneven lower edge)
        c.set(x, y + 8, BLUE if int(d) % 8 < 5 else SNOW_D)
        c.vline(x, y + 9, y + 10, BLUE)
        c.set(x, y + 11, BLUE_D)
        c.set(x, y + 12, OUTL)
    for x in range(px + 5, mid, 6):                      # Christmas lights under it (mirrored with the bricks below)
        y = top + 13 + int(4 * ((mid - x) / (pw / 2)) ** 2 + 0.5)
        c.set(x, y, OUTL)
        c.vline(x, y + 1, y + 2, (RED, GOLD, GREEN, BLUE)[(x - px) // 6])
    # The gym windows: one tall ribbon of glass, warm light, white frame, four bays.
    wt, wb = band - 27, band - 5
    c.rect(mid - 19, wt, 38, wb - wt + 1, OUTL)
    c.rect(mid - 18, wt + 1, 36, wb - wt - 1, SNOW)
    for bay in (-17, -8, 1, 10):
        c.rect(mid + bay, wt + 2, 7, wb - wt - 3, WIN)
        for y in range(wt + 2, wb - 1):
            if y % 8 == 4:
                c.hline(mid + bay, mid + bay + 6, y, WIN_D)
    c.hline(mid - 20, mid + 19, wb + 1, SNOW)            # snow on the sill
    for y in range(top + 5, band):                       # (the bricks' joints: the right half mirrors the left)
        for i in range(pw // 2):
            c.set(end - i, y, c.get(px + i, y))
    # The blue sign band with the paddles and the ball (they start below `band`, so they're all on the ground layer).
    c.rect(px + 1, band - 2, pw - 2, 26, BLUE)
    c.hline(px + 1, end - 1, band - 3, OUTL)
    paint_paddle_sign(c, mid, band + 13)
    # The canopy over the doors: REC HALL in white.
    cy = band + 24
    c.rect(px + 1, cy, pw - 2, 8, BLUE_D)
    c.hline(px + 1, end - 1, cy, OUTL)
    c.hline(px + 1, end - 1, cy + 7, OUTL)
    c.ascii(mid - 16, cy + 1, ["WW. WWW .WW ... W.W .W. W.. W..".replace(" ", "."),
                               "W.W W.. W.. ... W.W W.W W.. W..".replace(" ", "."),
                               "WW. WW. W.. ... WWW WWW W.. W..".replace(" ", "."),
                               "W.W W.. W.. ... W.W W.W W.. W..".replace(" ", "."),
                               "W.W WWW .WW ... W.W W.W WWW WWW".replace(" ", ".")], {"W": SPARK})
    # The doors: two wide glass ones with a light over them, long handles, warm light inside.
    dt = cy + 8
    c.rect(mid - 12, dt, 24, base - dt, OUTL)
    for x in (mid - 11, mid + 1):
        c.rect(x, dt, 10, base - dt - 1, SNOW)
        c.rect(x + 1, dt + 1, 8, base - dt - 4, WIN)
        c.hline(x + 1, x + 8, base - 5, WIN_D)
        c.hline(x + 1, x + 8, base - 4, WIN_D)
    for x in (mid - 3, mid + 2):
        c.vline(x, dt + 5, dt + 10, OUTL)


def paint_paddle_sign(c, mid, cy):
    """The Rec Hall's sign (decision 0045, it replaces 0039's one paddle with a ball): two table tennis paddles crossed
    in an X, the way a club hangs them, mounted on the front over the door. The left one has red rubber, the right
    one black, each with the wooden blade's edge showing round the rubber; the blades are at the top, leaning out,
    and the wooden handles cross below them, the red one's in front; a white ball sits in the gap between the blades.
    Centred on (mid - 0.5, cy). On the ground layer with the rest of the hall's front (nobody stands in front of it)."""
    import math
    RED_R, RED_D, RED_L = rgb("#e83838"), rgb("#b02838"), rgb("#ff8c8c")
    BLK_R, BLK_D, BLK_L = rgb("#303038"), rgb("#202028"), rgb("#707080")
    WOOD, WOOD_D, WOOD_L = rgb("#c89058"), rgb("#8a5a3a"), rgb("#e0b078")
    cx = mid - 0.5

    def paddle(side, rubber, rubber_d, rubber_l):
        bx, by = cx + 8.0 * side, cy - 3.0                  # the blade's centre
        hx, hy = cx - 1.0 * side, cy + 8.0                  # the end of the handle (round 9: a real paddle's short
        #                                                     handle, about half the blade's length past it)
        ax, ay = hx - bx, hy - by
        n = math.hypot(ax, ay)
        ax, ay = ax / n, ay / n                             # along the paddle, blade -> handle
        for y in range(int(cy) - 12, int(cy) + 10):
            for x in range(int(cx) - 16, int(cx) + 17):
                px_, py_ = x + 0.5 - bx, y + 0.5 - by
                along, across = px_ * ax + py_ * ay, px_ * -ay + py_ * ax
                # the handle: from inside the blade to its end, 4 px wide (with its outline), the grip a bit wider
                if 4.0 <= along <= n + 0.5:
                    half = 1.7 if along < n - 4 else 2.2
                    if abs(across) <= half + 1.0:
                        edge = abs(across) > half or along > n - 0.5
                        c.set(x, y, OUTL if edge else WOOD_D if across * side > 0.6 else WOOD)
                # the blade: an oval a little longer along the paddle
                d = (along / 7.2) ** 2 + (across / 6.6) ** 2
                if d <= 1.0:
                    if d > 0.80:
                        col = OUTL
                    elif d > 0.62:
                        col = WOOD_L if across * side < 0 and along < 0 else WOOD
                    elif across * side < -1.0 and along < -1.0 and d > 0.18:
                        col = rubber_l if d < 0.42 else rubber
                    elif across * side > 1.5 and d > 0.25:
                        col = rubber_d
                    else:
                        col = rubber
                    c.set(x, y, col)

    paddle(+1, BLK_R, BLK_D, BLK_L)                     # the black one first (its handle goes behind the red one's)
    paddle(-1, RED_R, RED_D, RED_L)
    c.ascii(int(cx) - 2, int(cy) - 13, [".kkk.", "kwwwk", "kwwwk", "kwwSk", ".kkk."], {"k": OUTL, "w": SPARK, "S": SNOW_S})


def paint_stable(c):
    """The Stable (Winter Derby): a red barn with big X doors and a hay loft, at the front right of the Wang house."""
    def extra(c, px, py, pw, ph):
        dx, dy = px + pw // 2 - 10, py + ph - 20         # big barn doors with a white X
        c.rect(dx, dy, 20, 20, OUTL)
        c.rect(dx + 1, dy + 1, 18, 19, RED_D)
        for i in range(18):
            c.set(dx + 1 + i, dy + 1 + i, SNOW)
            c.set(dx + 18 - i, dy + 1 + i, SNOW)
        c.vline(dx + 10, dy + 1, dy + 19, OUTL)
        c.rect(px + pw // 2 - 4, dy - 9, 8, 7, OUTL)    # the hay loft
        c.rect(px + pw // 2 - 3, dy - 8, 6, 5, rgb("#d8c080"))
    paint_house(c, 8, 13, RED_D, OUTL, wall=RED, wall_d=RED_D, w=3, h=3, door=False, extra=extra, windows=False, chimney=False)


HILL = (22 * CELL, 2 * CELL - 4, 29 * CELL - 1, 7 * CELL - 1)    # Cascade Mountain's box in map pixels


def hill_half(y):
    """Cascade Mountain's centre x and half width on pixel row y (None above or below it)."""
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
    """Cascade Mountain (Snow Dash): a round snowy hill with a groomed sled run straight down the middle, marker poles
    along it, a start gate near the top, little pines on its sides and a red sled waiting at the bottom. It is a
    mirror image about the tile edge in its middle (x = 408, the doormat's middle), so its left and right halves
    are the same 8x8 tiles flipped (VRAM)."""
    x0, y0, x1, y1 = HILL
    cx = (x0 + x1 + 1) // 2

    def mirror(u, y, col):                      # u = 0, 1, ... columns out from the middle
        c.set(cx + u, y, col)
        c.set(cx - 1 - u, y, col)
    run_top = y0 + 14
    for y in range(y0, y1 + 1):
        half = hill_half(y)[1] + 1
        for u in range(half + 1):
            d = half - u                        # how far in from the edge
            col = OUTL if d == 0 else SNOW_D if d <= 2 else SNOW_S if d <= 6 else SNOW
            if y >= run_top and u <= 6:         # the sled run: packed snow, two grooves, a lip on each side
                col = SPARK if u == 6 else SNOW_D if u == 2 else SNOW_S
            mirror(u, y, col)
    top = hill_half(y0)[1] + 1
    for u in range(top + 1):
        mirror(u, y0 - 1, OUTL)
    for y in range(run_top + 6, y1 - 4, 16):    # marker poles along the run, red and white
        for i in range(6):
            mirror(9, y + i, RED if (i // 2) % 2 == 0 else SNOW)
        mirror(9, y - 1, OUTL)
        mirror(9, y + 6, SNOW_D)
    # the start gate: two posts and a red banner across the run
    for i in range(12):
        mirror(8, run_top - 6 + i, WOOD_D)
    for u in range(9):
        mirror(u, run_top - 8, OUTL)
        for k in range(4):
            mirror(u, run_top - 7 + k, RED if (u // 2 + k // 2) % 2 == 0 else SNOW)
        mirror(u, run_top - 3, OUTL)
    # little pines on both sides
    pine = ["...oo...", "..oMMo..", "..oMMo..", ".oMLMMo.", ".oMMMDo.", "oMLMMMDo", "oMMMMDDo", ".oooooo.",
            "...TT..."]
    for (u, y) in ((30, y0 + 34), (40, y0 + 56)):
        for j, row in enumerate(pine):
            for i, ch in enumerate(row):
                if ch != ".":
                    col = {"o": OUTL, "M": TREE_M, "L": TREE_L, "D": TREE_D, "T": TRUNK}[ch]
                    c.set(cx + u + i, y + j, col)
                    c.set(cx - 1 - u - i, y + j, col)
    # a red sled waiting at the bottom, beside the run
    sx, sy = cx - 26, y1 - 8
    c.ascii(sx, sy, ["oooooooooooo..", "oRRRRRRRRRRRo.", ".oooooooooooo.", "oY.........Yo.", ".oYYYYYYYYYY.."],
            {"o": OUTL, "R": RED, "Y": GOLD})


def fishing_hole(c, x, y, rx=8):
    """A hole in the ice centred on map pixel (x, y): a snowy rim round dark water (you slide up to it and stop)."""
    c.ellipse(x, y, rx, 5.5, OUTL)                # (not ellipse's outline: that outlines the colour everywhere)
    c.ellipse(x, y, rx - 1, 4.5, SNOW_S)
    c.ellipse(x, y, rx - 3, 3, ICE_DD)
    c.ellipse(x, y + 1, rx - 4.5, 1.8, rgb("#285890"))
    c.set(int(x - rx + 6), int(y - 1), ICE_L)


def paint_igloo(c):
    """Billy's igloo on the pond shore (on the ground: nobody can stand where it would overlap them), built of snow
    blocks, its doorway facing the pond; his bucket of fish beside the spot where he fishes, and his hole in the ice
    in front of him (the fishing rod is a sprite, world_map.cpp). Our own drawing."""
    ix, iy, iw, ih = IGLOO
    x0, base = ix * CELL, (iy + ih) * CELL
    cx, rx, ry = x0 + iw * CELL // 2, iw * CELL // 2 - 1, 27
    top = base - 2 - ry
    # Snow blocks in courses 4 px tall, joints every 8 px (staggered), lined up with the map's tile grid, so the
    # inside of the dome is the same 8x8 tile over and over (VRAM).
    for y in range(top, base - 1):
        for x in range(x0, x0 + iw * CELL):
            u, v = (x + 0.5 - cx) / rx, (y + 0.5 - (base - 2)) / ry
            d = u * u + v * v
            if d > 1.0:
                continue
            if d > 0.9:
                col = OUTL
            elif d > 0.745 and u > 0.25:
                col = SNOW_S                                # the shady side
            elif d > 0.745 and u < -0.25 and v < -0.3:
                col = SPARK                                 # the sunny side
            else:
                joint = y % 4 == 3 or (x + (4 if (y // 4) % 2 else 0)) % 8 == 0
                col = SNOW_D if joint else SNOW
            c.set(x, y, col)
    # the doorway: an arch of blocks round a dark opening, on the front right (towards the pond and Billy)
    dcx, dbase = cx + 9, base - 1
    for y in range(dbase - 16, dbase):
        for x in range(dcx - 9, dcx + 9):
            u, v = (x + 0.5 - dcx) / 8.5, (y + 0.5 - dbase) / 15.5
            d = u * u + v * v
            if d <= 1.0:
                c.set(x, y, OUTL if d > 0.86 else SNOW_S if d > 0.5 else BLUE_D if d > 0.36 else OUTL)
    c.hline(x0 + 3, x0 + iw * CELL - 4, base - 1, SNOW_D)  # its shadow on the snow
    # Billy's fish cooler, like the one in the Ice Fishing game (make_fishing.py make_cooler(), its HUD): a red box
    # with a white band and a handle, its white lid open and leaning back, and fish tails sticking out over the rim
    # (stage 4: the old grey pail looked like a flower pot). Our own drawing, on the ground (its cell is blocked).
    bx, by = IGLOO_BUCKET[0] * CELL, IGLOO_BUCKET[1] * CELL
    k = Canvas(16, 16)
    for i in range(3):                                    # the lid, open, leaning back
        k.hline(2 + i, 11 + i, 1 + i, SPARK if i < 2 else SNOW_S)
    for (x, col) in ((3, ICE_D), (7, GOLD), (11, PINK)):  # fish tails over the rim
        k.rect(x, 5, 2, 2, col)
        k.hline(x - 1, x + 2, 4, col)
        k.set(x - 1, 3, col)
        k.set(x + 2, 3, col)
    k.rect(1, 7, 14, 8, RED)                              # the box
    k.rect(1, 7, 14, 2, SPARK)                            # ... its white band
    k.hline(1, 14, 9, SNOW_S)
    k.hline(2, 13, 14, RED_D)
    k.vline(14, 9, 14, RED_D)
    k.rect(6, 11, 4, 1, RED_D)                            # ... and handle
    marks = [(x, y) for y in range(16) for x in range(16) if k.get(x, y) is None and
             any(k.get(x + dx, y + dy) not in (None, OUTL) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
    for (x, y) in marks:
        k.set(x, y, OUTL)
    for y in range(16):
        for x in range(16):
            if k.get(x, y) is not None:
                c.set(bx + x, by + y, k.get(x, y))
    # The pond's one fishing hole, a long one three cells wide (IGLOO_HOLE_CELLS): its left end right at the feet of
    # whoever stands at IGLOO_FISHER_SPOT (where the rod's line drops, world_map.cpp: 4 px up from IGLOO_HOLE's cell),
    # its right end right below the Ice Fishing doormat.
    (hx0, hy), (hx1, _) = IGLOO_HOLE_CELLS[0], IGLOO_HOLE_CELLS[-1]
    fishing_hole(c, (hx0 + hx1 + 1) * CELL / 2, hy * CELL + 5, rx=(hx1 - hx0 + 1) * CELL / 2 - 3)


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
    # Draw the half, then its mirror. The trunk below the lowest branches goes on the ground layer (map polish 5,
    # decision 0031): the presents found go under the tree as sprites between the two layers (world_map.cpp), so they
    # stand in front of the trunk and the branches hang over their tops, like real presents under a tree.
    for (u, y), col in art.items():
        for x in (cx + u, cx - 1 - u):
            if u <= TRUNK_HALF and y >= base - 1:
                c.ground.set(x, y, col)
            else:
                c.set(x, y, col)
    # The empty hooks: small dark gold loops where the ornaments will hang.
    for (hx, hy) in TREE_HOOKS:
        # (the loop peeks out above a hung 12x12 ornament; the dark spot marks where it hangs)
        c.ascii(hx - 3, hy - 9, ["..kk..", ".k..k.", "..kk..", "..dd..", "..dd..", ".dddd.", "dddddd", "dddddd",
                                 "dddddd", ".dddd.", "..dd.."], {"k": WIN_D, "d": TREE_D})
    # The star mount: a little gold spike on top.
    sx, sy = TREE_STAR
    c.ascii(sx - 2, sy - 1, [".kk.", ".kk.", ".kk.", "kGGk", "kGGk", ".kk.", ".kk.", ".kk."],
            {"k": OUTL, "G": WIN_D})

    # (No presents under it: it starts bare there, and each hidden present found is put under it, a sprite at its
    # TREE_PRESENT_SLOTS spot, world_map.cpp.)


# Where the ornaments hang (centres, in map pixels), in game order (sb_games.h): Jingle Flap, Ping Pong,
# Snow Dash, Gingerbread Jump (was Gift Tower), Ice Fishing, Winter Derby, Snowball Fight. Ornament sprites are about 12x12.
TREE_HOOKS = ((238, 196), (258, 196), (230, 220), (248, 220), (266, 220), (236, 244), (260, 244))
TREE_STAR = (248, 152)            # centre of the 16x16 star sprite on top


# Top layer tiles that were one pixel away from another tile (decision 0083: room for the taller Rec Hall): (tile, the tile
# it copies), in 8x8 tiles from the map's top left corner. Ends of the lintels over the Peng house's windows, a brick
# joint here and there. share_tiles() stops the script if a pair stops being (nearly) the same: then delete or redo it.
TWIN_TILES = (((49, 27), (49, 26)), ((51, 27), (51, 26)), ((54, 27), (54, 25)), ((56, 27), (56, 26)),
              ((53, 45), (51, 45)), ((34, 47), (34, 45)), ((41, 49), (41, 48)), ((12, 23), (12, 24)))


def share_tiles(top):
    for (ax, ay), (bx, by) in TWIN_TILES:
        cells = [(x, y) for y in range(8) for x in range(8)]
        a = [top.get(ax * 8 + x, ay * 8 + y) for x, y in cells]
        best = min(([top.get(bx * 8 + (7 - x if fx else x), by * 8 + (7 - y if fy else y)) for x, y in cells]
                    for fx in (0, 1) for fy in (0, 1)), key=lambda b: sum(p != q for p, q in zip(a, b)))
        assert sum(p != q for p, q in zip(a, best)) <= 1 and [p is None for p in a] == [p is None for p in best], \
            f"TWIN_TILES: {(ax, ay)} and {(bx, by)} aren't twins any more"
        for (x, y), p in zip(cells, best):
            if p is not None:
                top.px[(ay * 8 + y) * top.w + ax * 8 + x] = p


def paint(g):
    """Returns (base, top). `base` is the ground; `top` holds everything people can walk in front of or
    behind (trees, houses, lamps, snowmen), drawn over the people who stand behind it (see world_map.cpp)."""
    c = Canvas(N * CELL, N * CELL)
    OBJECTS.clear()
    CHIMNEYS.clear()
    top = LayerCanvas(N * CELL, N * CELL)
    # 1. ground
    c.rect(0, 0, N * CELL, N * CELL, SNOW)
    paint_pavement(c, g)
    paint_driveways(c)
    PAVED[:] = paved_tiles(c)
    paint_pond(c)
    for y in range(N):
        for x in range(N):
            if g[y][x] in "1234567":
                paint_doorstep(c, x, y)
    # 2. low things on the ground layer
    paint_hill(c)
    for y in range(N):
        for x in range(N):
            ch = g[y][x]
            if ch == "#":
                paint_fence(c, g, x, y)
            elif ch == "o" and (x, y) in ICE_ROCKS:
                paint_ice_rock(c, x, y)
            elif ch == "o" and (x, y) not in IGLOO_HOLE_CELLS:
                paint_rock(c, x, y)
    paint_igloo(c)
    for x, y in BENCHES:
        paint_bench(c, x, y)
    paint_riding_props(c)
    for x, y in PRESENT_PILES:
        paint_presents(c, x, y)
    # 3. tall things on the top layer: the woods along the top first (the houses stand in front of them)
    for y in range(3):
        for x in range(N):
            if g[y][x] == "T":
                paint_tree(top, x, y)
    paint_roost(c)
    top.ground, to_ground = c, top.to_ground
    # The Gingerbread Tower's foot (round 8, decision 0047: its bottom 16 px; nobody stands beside it, and people in front
    # of it are drawn over the ground anyway). It splits the tower's tiles between the layers so both fit their blocks.
    to_ground[len(OBJECTS)] = (STAR_TOWER[1] + STAR_TOWER[3]) * CELL - 16
    paint_star_tower(top)
    paint_qiu_house(top)
    to_ground[len(OBJECTS)] = 13 * CELL         # the Stable's walls (rows 13-15) ...
    paint_stable(top)
    to_ground[len(OBJECTS)] = REC_HALL[1] * CELL    # ... and the Rec Hall below its back edge (no one stands where it
    #                                                 overlaps them there; people behind it stand in the row above it)
    paint_rec_hall(top)
    for (x, y, _w, _h, family) in FAMILY_HOUSES:
        {"chen": paint_chen_house, "zhang": paint_zhang_house, "peng": paint_peng_house,
         "wang": paint_wang_house}[family](top, x, y)
    paint_snow_fort(top, 24, 23)
    paint_christmas_tree(top)
    for x, y in LAMPS:
        paint_lamp(top, x, y)
    for x, y in SNOWMEN:
        paint_snowman(top, x, y)
    paint_easton_grass(top)
    for y in range(3, N):
        for x in range(N):
            if g[y][x] == "T":
                paint_tree(top, x, y)
    # Each object's box reaches up to its highest pixel (a chimney, the Snow
    # Fort's flags): is_behind_something() only uses the boxes when depth_audit.py's table doesn't cover a spot.
    # Some buildings' lower parts go on the ground: no one can stand where they would overlap them (people stand
    # beside a building, in their own cells, or in the row above it, behind the roof, which stays on the top layer).
    # It keeps the top layer, the fuller one, within its blocks of BG tiles (DEVELOPMENT_NOTES.md section 10).
    # (LayerCanvas.set() puts their pixels there as they are painted.)
    for i, k in enumerate(top.owner):
        if k in to_ground and i // top.w >= to_ground[k] and top.px[i] is None:
            top.owner[i] = -1
    # Ground tiles that the top layer covers completely can never be seen (the top layer is always shown): make them
    # plain snow, so they share one tile (the fence behind the Stable's roof, the paths' ends under the houses: VRAM).
    for ty in range(N * CELL // 8):
        for tx in range(N * CELL // 8):
            idx = [(ty * 8 + y) * top.w + tx * 8 + x for y in range(8) for x in range(8)]
            if all(top.px[i] is not None for i in idx):
                for i in idx:
                    c.px[i] = SNOW
    # A little texture on the cells that are still plain snow, last (so it never ends up under something else, which
    # would make extra tiles), and not where anything on the top layer reaches into the cell.
    for y in range(N):
        for x in range(N):
            if all(top.px[(y * CELL + j) * top.w + x * CELL + i] is None for j in range(CELL) for i in range(CELL)):
                paint_snow(c, x, y)
    share_tiles(top)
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


def slide_cells(g, x, y, dx, dy):
    """The cells a step from (x, y) in direction (dx, dy) passes, the last one being where it ends, with the game's
    ice rules (world_map.cpp): on ice you keep going until the next cell is blocked (stop on the ice) or not ice (step
    off and stop). People count as blocked. A present is picked up on any cell you pass, not just where you stop.
    Returns None if the first step is blocked."""
    def enterable(cx, cy):
        return 0 <= cx < N and 0 <= cy < N and (walkable(g[cy][cx]) and g[cy][cx] != "N" or g[cy][cx] == "~")
    if not enterable(x + dx, y + dy):
        return None
    x, y = x + dx, y + dy
    cells = [(x, y)]
    while g[y][x] == "~" and enterable(x + dx, y + dy):
        x, y = x + dx, y + dy
        cells.append((x, y))
    return cells


def slide(g, x, y, dx, dy):
    """Where a step from (x, y) in direction (dx, dy) ends (slide_cells()), or None if it's blocked."""
    cells = slide_cells(g, x, y, dx, dy)
    return cells[-1] if cells else None


# The fewest moves that solve the pond puzzle, filled in by check_ice() for the layout header (the dev ROM's tour and
# SCENARIO=ice): the shore cell it starts from and the directions, "L", "R", "U" or "D".
ICE_SOLUTION = None


def check_ice(g):
    """Checks the pond puzzle (decisions 0037 and 0045):
    - nobody can get stuck: from every ice cell, and from every cell you can reach at all (the little shore pockets
      you only get to over the ice too), there's a way back to the shore you can walk to from the start;
    - every present can be reached from the start;
    - the present on the ice can't be reached by walking, has no shore cell next to it, and every way to it takes at
      least ICE_MIN_SLIDES slides (a slide = a move that starts on, ends on or passes over the ice), from any shore
      cell, and the best way at most ICE_MAX_SLIDES.
    Returns the fewest slides needed to reach it."""
    import heapq
    from collections import deque
    ice = [(x, y) for y in range(N) for x in range(N) if g[y][x] == "~"]
    start = next((x, y) for y in range(N) for x in range(N) if g[y][x] == "P")
    on_ice = [p for p in PRESENT_SPOTS if g[p[1]][p[0]] == "~"]
    assert len(on_ice) == 1, "exactly one present spot must be on the ice"
    present = on_ice[0]
    # Walking only (never onto the ice): the present must be out of reach.
    walk, q = {start}, deque([start])
    while q:
        cx, cy = q.popleft()
        for dx, dy in DIRS:
            nx, ny = cx + dx, cy + dy
            if (nx, ny) not in walk and walkable(g[ny][nx]) and g[ny][nx] != "N":
                walk.add((nx, ny))
                q.append((nx, ny))
    assert present not in walk, f"the present on the ice {present} can be walked to"
    for dx, dy in DIRS:
        assert g[present[1] + dy][present[0] + dx] in "~o", \
            f"the present on the ice {present} has shore next to it at {(present[0] + dx, present[1] + dy)}: too easy"
    # Nobody gets stuck: every cell any moves can reach from the start, and every ice cell, must have a way back to
    # the shore you can walk to (decision 0045: the old check only asked for any shore, and a shore pocket reached
    # over the ice could have been a dead end).
    def ends(c):
        return [e for e in (slide(g, c[0], c[1], dx, dy) for dx, dy in DIRS) if e]
    reach, q = set(walk), deque(walk)
    for c in ice:
        if c not in reach:
            reach.add(c)
            q.append(c)
    while q:
        c = q.popleft()
        for e in ends(c):
            if e not in reach:
                reach.add(e)
                q.append(e)
    home = set(walk)
    grew = True
    while grew:
        grew = False
        for c in reach - home:
            if any(e in home for e in ends(c)):
                home.add(c)
                grew = True
    stuck = sorted(reach - home)
    assert not stuck, f"stuck: no way back to the shore from {stuck}"
    # Fewest slides (Dijkstra: walking is free, a move touching the ice costs 1), to every cell passed.
    dist, came = {start: 0}, {start: None}
    passed = {}                     # cell -> (slides, the move that passed it)
    heap = [(0, start)]
    while heap:
        d, (cx, cy) = heapq.heappop(heap)
        if d > dist[(cx, cy)]:
            continue
        for dx, dy in DIRS:
            cells = slide_cells(g, cx, cy, dx, dy)
            if not cells:
                continue
            nd = d + (g[cy][cx] == "~" or any(g[y][x] == "~" for x, y in cells))
            for c in cells:
                if c not in passed or nd < passed[c][0]:
                    passed[c] = (nd, ((cx, cy), (dx, dy)))
            end = cells[-1]
            if end not in dist or nd < dist[end]:
                dist[end] = nd
                came[end] = ((cx, cy), (dx, dy))
                heapq.heappush(heap, (nd, end))
    for p in PRESENT_SPOTS:
        assert p in passed, f"present spot {p} can't be reached"
        assert g[p[1]][p[0]] in ".~", f"present spot {p} must be on snow or ice, not {g[p[1]][p[0]]!r}"
    slides = passed[present][0]
    assert slides >= 2, f"the present on the ice {present} takes only {slides} slide from the shore: a walking shortcut"
    assert ICE_MIN_SLIDES <= slides <= ICE_MAX_SLIDES, \
        f"the present on the ice takes {slides} slides (want {ICE_MIN_SLIDES}-{ICE_MAX_SLIDES})"
    # The solution, back from the move that passes the present to the last cell reached by walking alone.
    names = {(-1, 0): "L", (1, 0): "R", (0, -1): "U", (0, 1): "D"}
    at, move = passed[present][1]
    moves = [names[move]]
    while dist[at] > 0:
        at, move = came[at]
        moves.append(names[move])
    global ICE_SOLUTION
    ICE_SOLUTION = (at, "".join(reversed(moves)))
    return slides


def jog_route():
    """JOG_CORNERS as the loop of cells Cheng runs, in order (the first corner once)."""
    cells = []
    for (x0, y0), (x1, y1) in zip(JOG_CORNERS, JOG_CORNERS[1:] + JOG_CORNERS[:1]):
        assert x0 == x1 or y0 == y1, f"jog route: {(x0, y0)} -> {(x1, y1)} isn't a straight line"
        n = max(abs(x1 - x0), abs(y1 - y0))
        for i in range(n):
            cells.append((x0 + (x1 - x0) * i // n, y0 + (y1 - y0) * i // n))
    return cells


def check_jog_route(g):
    """Cheng's jogging loop (living town, decision 0039): stops the script if a cell isn't plain walkable ground (snow
    or path: no doormat, no ice, nobody's spot, no present, not right outside a door), or if Cheng standing on it would
    cut any walkable cell off from the rest (he'd trap you, or block a door)."""
    route = jog_route()
    doors_out = {(x, y + 1) for x, y in doormats(g)}
    people = {(x, y) for x, y, _f in NPC_SPOTS} | set(GUIDE_SPOTS)
    for x, y in route:
        assert g[y][x] in ".:", f"jog route: cell {(x, y)} is {g[y][x]!r}, not snow or path"
        assert (x, y) not in people | set(PRESENT_SPOTS) | doors_out, f"jog route: cell {(x, y)} is someone's spot, " \
            "a present or right outside a door"
    walkable = {(x, y) for y in range(N) for x in range(N) if g[y][x] in ".:1234567NP~"}

    def reachable(without):
        start = next(c for c in walkable if c != without)
        seen, todo = {start}, [start]
        while todo:
            x, y = todo.pop()
            for n in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
                if n in walkable and n != without and n not in seen:
                    seen.add(n)
                    todo.append(n)
        return len(seen)
    everything = reachable(None)
    for cell in route:
        assert reachable(cell) == everything - 1, f"jog route: Cheng at {cell} would cut some cells off"
    return len(route)


def check_family_doors(g):
    """Every family door (FAMILY_DOORS) is a cell of a house (blocked) with somewhere to stand right below it or below
    the wall beside it, and is no game's door. Only the surnames decision 0011 gives the houses."""
    for x, y, family in FAMILY_DOORS:
        assert family in ("Chen", "Zhang", "Peng", "Qiu", "Wang"), family
        assert g[y][x] == "B", f"family door {(x, y)} is {g[y][x]!r}"
        assert g[y + 1][x] not in "1234567", f"family door {(x, y)} is over a game's doormat"
        assert any(g[y][xx] == "B" and walkable(g[y + 1][xx]) and g[y + 1][xx] != "N" for xx in (x - 1, x, x + 1)), \
            f"nowhere to stand in front of the {family} door {(x, y)}"
    return len({f for _x, _y, f in FAMILY_DOORS})


def check_paths(g):
    """Adam's rule (stage 3): every path is at least 2 cells wide. A 2-cell-thick path must be all walkable; a 1-cell
    one (to a door, or lined up with the tree) must have walkable cells on both sides too, so nothing (a lamp, a
    snowman, a tree, a bench, a sign or a person's spot) pinches it. Doormats, the ends of a path, count as path."""
    def free(x, y):
        return walkable(g[y][x]) and g[y][x] != "N"
    problems = []
    for (x0, y0, x1, y1) in ROADS:
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if not free(x, y):
                    problems.append(f"path cell {(x, y)} is {g[y][x]!r}")
        if x0 == x1 and y1 > y0 or (x0 == x1 and y0 == y1):         # 1 cell wide, running down
            sides = [(x0 - 1, y) for y in range(y0, y1 + 1)] + [(x0 + 1, y) for y in range(y0, y1 + 1)]
        elif y0 == y1:                                               # 1 cell tall, running across
            sides = [(x, y0 - 1) for x in range(x0, x1 + 1)] + [(x, y0 + 1) for x in range(x0, x1 + 1)]
        else:
            sides = []
        for (x, y) in sides:
            if not free(x, y):
                problems.append(f"{g[y][x]!r} at {(x, y)} pinches the path {(x0, y0, x1, y1)} to one cell")
    assert not problems, "make_world.py: paths narrower than 2 cells:\n  " + "\n  ".join(problems)
    return len(ROADS)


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


def write_layout_header(g, depth, presents, spots, splats):
    lines = ["// Generated by tools/art/make_world.py: the town map layout (32x32 cells of 16x16 px).",
             "// See that script for what each character means.",
             "#ifndef SB_WORLD_LAYOUT_H", "#define SB_WORLD_LAYOUT_H", "", "namespace sb",
             "{",
             "    constexpr int world_columns = 32;", "    constexpr int world_rows = 32;", "",
             "    constexpr const char* world_layout[world_rows] = {"]
    for row in g:
        lines.append(f'        "{"".join(row)}",')
    lines += ["    };", ""]
    lines += ["    // Where the ground is paved (paths, front walks, driveways): a row of 8x8 px tiles each, bit x = tile x.",
              "    constexpr unsigned long long world_paved[world_rows * 2] = {"]
    lines += ["        " + ", ".join(f"0x{v:016x}" for v in PAVED[i:i + 4]) + "," for i in range(0, len(PAVED), 4)]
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
        "    // Under the tree (it starts bare): where each hidden present found goes (world_present_spots order), the",
        "    // centre of its sprite. The back row first.",
        f"    constexpr world_point world_tree_present_slots[{len(TREE_PRESENT_SLOTS)}] = {{ {cells(TREE_PRESENT_SLOTS)} }};",
        "    // Each game's doormat, in game order (sb_games.h): a glint twinkles on it now and then (world_door_glint).",
        f"    constexpr world_cell world_doormats[7] = {{ {cells(doormats(g))} }};",
        "    // Chimneys with smoke rising from them: the middle of each chimney's top.",
        f"    constexpr int world_chimney_count = {len(CHIMNEYS)};",
        f"    constexpr world_point world_chimneys[world_chimney_count] = {{ {cells(CHIMNEYS)} }};",
        "    // Billy's igloo by the pond: the spot where its fisher stands (also in world_npc_spots, favourite Billy),",
        "    // facing the hole in the ice right below it.",
        f"    constexpr world_cell world_igloo_fisher_spot = {{ {IGLOO_FISHER_SPOT[0]}, {IGLOO_FISHER_SPOT[1]} }};",
        f"    constexpr world_cell world_igloo_hole = {{ {IGLOO_HOLE[0]}, {IGLOO_HOLE[1]} }};",
        "    // Billy's igloo (x, y, width, height in cells; blocked): the plaque reads from its cells (world_map.cpp).",
        f"    constexpr int world_igloo_x = {IGLOO[0]}, world_igloo_y = {IGLOO[1]}, world_igloo_w = {IGLOO[2]}, world_igloo_h = {IGLOO[3]};",
        "    // Billy's fish cooler beside the fisher (a blocked 'B' cell), below the igloo's right end.",
        f"    constexpr world_cell world_igloo_cooler = {{ {IGLOO_BUCKET[0]}, {IGLOO_BUCKET[1]} }};",
        "    // The King of the Pond trophy over the igloo's doorway (the world_trophy sprite, 32x16): its centre.",
        f"    constexpr world_point world_igloo_trophy = {{ {TROPHY[0]}, {TROPHY[1]} }};",
        "    // The living town (decision 0039): the loop Cheng jogs (cells in order; he runs it either way round), and",
        "    // how far from Lillian her cats wander.",
        f"    constexpr int world_jog_route_count = {len(jog_route())};",
        f"    constexpr world_cell world_jog_route[world_jog_route_count] = {{ {cells(jog_route())} }};",
        f"    constexpr int world_cat_home_radius = {CAT_HOME_RADIUS};",
        "    // The dev ROM's camera tour (SCENARIO=looks): where the player stands for each screenshot, and its name.",
        f"    constexpr int world_look_spot_count = {len(LOOK_SPOTS)};",
        f"    constexpr world_cell world_look_spots[world_look_spot_count] = {{ {cells([(x, y) for _n, x, y in LOOK_SPOTS])} }};",
        "    constexpr const char* world_look_names[world_look_spot_count] = { " +
        ", ".join(chr(34) + n + chr(34) for n, _x, _y in LOOK_SPOTS) + " };",
        "    // ... and round the tree (dev ROM with -DSBT_MAP_LOOKS_TREE: the pile of presents, the guides and you).",
        f"    constexpr int world_tree_look_spot_count = {len(TREE_LOOK_SPOTS)};",
        f"    constexpr world_cell world_tree_look_spots[world_tree_look_spot_count] = {{ {cells([(x, y) for _n, x, y in TREE_LOOK_SPOTS])} }};",
        "    constexpr const char* world_tree_look_names[world_tree_look_spot_count] = { " +
        ", ".join(chr(34) + n + chr(34) for n, _x, _y in TREE_LOOK_SPOTS) + " };",
        "    // The Reindeer Roost's yard (blocked cells x0, y0, x1, y1): press A facing it to pet a reindeer, or facing the",
        "    // hay shelter's cells (world_hay_cells) for a word about the hay. The two reindeer sprites' centres (round 8).",
        "    struct world_rect { int x0, y0, x1, y1; };",
        f"    constexpr world_rect world_reindeer_yard = {{ {REINDEER_YARD[0]}, {REINDEER_YARD[1]}, {REINDEER_YARD[2]}, {REINDEER_YARD[3]} }};",
        f"    constexpr world_cell world_hay_cells[{len(HAY_CELLS)}] = {{ {cells(HAY_CELLS)} }};",
        "    // Alyssa's riding things by the pony's lane (decision 0052; blocked cells): press A facing one.",
        f"    constexpr world_cell world_pony_hay = {{ {PONY_HAY[0]}, {PONY_HAY[1]} }};",
        f"    constexpr world_cell world_carrot_bucket = {{ {CARROT_BUCKET[0]}, {CARROT_BUCKET[1]} }};",
        "    // Easton the cat's patch of snow (decision 0073) and his pot of cat grass on it (a blocked cell).",
        f"    constexpr world_rect world_easton_patch = {{ {EASTON_PATCH[0]}, {EASTON_PATCH[1]}, {EASTON_PATCH[2]}, {EASTON_PATCH[3]} }};",
        f"    constexpr world_cell world_easton_grass = {{ {EASTON_GRASS[0]}, {EASTON_GRASS[1]} }};",
        f"    constexpr world_point world_reindeer[2] = {{ {cells(REINDEER)} }};",
        "    // The family houses' front doors (decision 0047): face one (or the house's wall right beside it) from below and",
        "    // press A: \"The <family> family's house.\". The cell the door is drawn on, and the family name (decision 0011).",
        "    struct world_family_door { int x, y; const char* family; };",
        f"    constexpr int world_family_door_count = {len(FAMILY_DOORS)};",
        "    constexpr world_family_door world_family_doors[world_family_door_count] = { " +
        ", ".join(f"{{ {x}, {y}, {chr(34) + f + chr(34)} }}" for x, y, f in FAMILY_DOORS) + " };",
        "    // The pony (a sprite, 32 px wide: it stands on 2 or 3 cells of the lane's row): its centre at the lane's west",
        "    // end and east end (decision 0051: ridden back and forth on open snow, no paddock).",
        f"    constexpr world_point world_horse = {{ {HORSE[0]}, {HORSE[1]} }};",
        f"    constexpr world_point world_horse_far = {{ {RIDE_LANE[1] * CELL}, {HORSE[1]} }};",
        f"    constexpr int world_ride_lane_y = {RIDE_LANE[2]};",
        "",
        "    // Hidden presents (world_fx 16 + i, each its own colour and size): walkable cells off the paths (one is on the ice).",
        f"    constexpr int world_present_count = {len(PRESENT_SPOTS)};",
        f"    constexpr world_cell world_present_spots[world_present_count] = {{ {cells(PRESENT_SPOTS)} }};",
        "    // The pond puzzle's quickest solution (make_world.py check_ice(), decisions 0037 and 0045), for the dev ROM's",
        "    // tour and SCENARIO=ice: the shore cell to start from and the moves in order ('L', 'R', 'U', 'D').",
        f"    constexpr world_cell world_ice_start = {{ {ICE_SOLUTION[0][0]}, {ICE_SOLUTION[0][1]} }};",
        f"    constexpr const char* world_ice_moves = \"{ICE_SOLUTION[1]}\";",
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
              "    // The hidden presents (world_present_spots) and the top layer (depth_audit.py), as world_depth's bits:",
              "    // 1 = drawn behind it, 2 = nothing on it overlaps the present (either is fine).",
              "    constexpr unsigned char world_present_depth[world_present_count] = { " +
              ", ".join(str(b) for b in presents) + " };", "",
              "    // Where a snowball splats on the map itself (depth_audit.py splat_spots(), decision 0109), thrown from a",
              "    // last free cell: `way` 0 down, 1 up, 2 left, 3 right, 4 up at something right above you. x, y: the",
              "    // splat's centre (map pixels). line: where the thing it hit stands (in front of everything on that line or",
              "    // higher, behind everything lower). depth: world_depth's bits, and 4 = on the back of the thing, out of sight.",
              "    struct world_splat { unsigned char cell_x, cell_y, way, depth; short x, y, line; };",
              f"    constexpr int world_splat_count = {len(splats)};",
              "    constexpr world_splat world_splats[world_splat_count] = {"]
    items = [f"{{ {x}, {y}, {way}, {bits}, {sx}, {sy}, {line} }}" for x, y, way, sx, sy, line, bits in splats]
    lines += ["        " + ", ".join(items[i:i + 4]) + "," for i in range(0, len(items), 4)]
    lines += ["    };", "",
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
    print(f"paths: all {check_paths(g)} are at least 2 cells wide, nothing pinches them")
    print(f"family doors: {check_family_doors(g)} houses, each with a door you can walk up to")
    print(f"jog route: {check_jog_route(g)} cells round the Rec Hall, walkable, and Cheng never cuts anyone off")
    print(f"pond: every ice cell can get back to the shore; the present on the ice can't be walked to and takes "
          f"{slides} slides (at least {ICE_MIN_SLIDES}): from {ICE_SOLUTION[0]}, {' '.join(ICE_SOLUTION[1])}")
    for x, y in GUIDE_SPOTS + PRESENT_SPOTS:
        assert all((x, y) != (nx, ny) for nx, ny, _f in NPC_SPOTS), (x, y)
    for name, x, y in LOOK_SPOTS + TREE_LOOK_SPOTS:
        assert g[y][x] in ".:1234567P" and (x, y) not in PRESENT_SPOTS, f"look spot {name} at {(x, y)}"
    base, top = paint(g)
    # Transparent pixels in the ground would show the backdrop: fill them with snow.
    base.px = [SNOW if p is None else p for p in base.px]
    palette = base.colors() + [col for col in top.colors() if col not in base.colors()]
    # VRAM (DEVELOPMENT_NOTES.md section 10): BG tiles go in blocks of 32 8bpp tiles, and the map may use 22 blocks for
    # its two layers (Preview 3: 8 + 14; stage 4: the paths take a 9th ground block, the top layer is down to 13).
    ground_tiles, top_tiles = count_tiles(base), count_tiles(top)
    blocks = (ground_tiles + 31) // 32 + (top_tiles + 31) // 32
    print(f"world: {len(palette)} colours; ground ~{ground_tiles} tiles ({(ground_tiles + 31) // 32} blocks), top layer "
          f"~{top_tiles} tiles ({(top_tiles + 31) // 32} blocks): {blocks} of the 22 blocks the map may use")
    assert blocks <= 22, "make_world.py: the map's BG tiles don't fit in VRAM any more (DEVELOPMENT_NOTES.md section 10)"
    # (v0.6.1: the converter adds a tile of its own, so 320 counted here is 321 in the ROM, 11 blocks: the town map then
    # ran out of BG VRAM on the way into a game. The ground may count at most 319.)
    assert ground_tiles <= 10 * 32 - 1, "make_world.py: the ground layer has more than 319 tiles (it needs 11 blocks)"
    base.save_bmp(os.path.join(OUT, "world_map.bmp"), bpp=8, palette=palette)
    top.save_bmp(os.path.join(OUT, "world_top.bmp"), bpp=8, palette=palette)
    for name in ("world_map", "world_top"):
        write_json(os.path.join(OUT, name + ".json"), '{\n    "type": "regular_bg",\n    "bpp_mode": "bpp_8"\n}')
    # The depth audit (depth_audit.py): the best draw order for a person at every place they can be, checked
    # pixel by pixel. It goes into the layout header; places where neither choice is right stop the script.
    import depth_audit
    audit = depth_audit.Map(sys.modules[__name__], g, base, top)
    depth, problems, presents = depth_audit.audit(audit)
    depth_audit.report(problems)
    spots = depth_audit.sweep_spots(audit)
    write_layout_header(g, depth, presents, spots, depth_audit.splat_spots(audit))
    if problems and "--allow-depth-problems" not in sys.argv:
        sys.exit("make_world.py: fix the draw order problems above (or pass --allow-depth-problems to look at them)")
    if len(sys.argv) > 1 and sys.argv[1].endswith(".png"):
        save_png(sys.argv[1], base, scale=1)
        save_png(sys.argv[1].replace(".png", "_top.png"), top, scale=1)


if __name__ == "__main__":
    main()
