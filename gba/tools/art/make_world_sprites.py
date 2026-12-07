"""Generates the little animated things on the town map (sprites, not part of the map picture):

  world_prints.bmp    snow footprints (8x8, 4 frames)
                        0 tall fresh, 1 wide fresh, 2 tall faded, 3 wide faded
  world_horse.bmp     the pony by the Wang house (32x32, 5 frames, then the same 5 with her jingle bells on)
                        0 head up, 1 eating, 2 chewing, 3-4 walking (ridden; decision 0051)
  world_reindeer.bmp  the reindeer outside the Roost (32x32, 3 frames)
                        0 looking, 1 eating snow, 2 ear flick
  world_fx.bmp        small effects (16x16, 71 frames)
                        0 apple, 1 heart, 2 "!" speech bubble, 3 snowball in flight, 4 snowball splat,
                        5-6 retired (the old golden present; nothing shows them), 7 snowman top hat,
                        8 snowman red scarf, 9 snowman earmuffs, 10 reindeer red glowing nose, 11 "..." thinking
                        bubble, 12-14 chimney smoke (soft puffs, like the Ice Fishing cabin's), 15 the igloo
                        fishing rod, 16-25 the 10 hidden presents (one for each of the family, index = character
                        id = world_present_spots entry, each its own wrapping and size), 26-35 the same presents
                        glinting, 36 Billy's King bait (a golden lure), 37-46 the same presents smaller, for the
                        pile under the tree (living town, decision 0039), 47-62 living town 2 (decision 0048: the
                        fisher's bobbing and biting rod, a fish, a splash, Bo's paddle and ball, the Santa hat, beanie,
                        green and blue scarves and coal and berry noses for Aiden's snowman, Ella's brush, the paddock's
                        mini rail, a snow puff, a note; see living_town_2()),
                        65-66 Billy's fish for Easton: lying down, half eaten (decision 0079)
  world_trophy.bmp    the King of the Pond trophy over the igloo's door (32x16, 1 frame)
  world_ornaments.bmp Christmas tree ornaments and stars (16x16, 24 frames)
                        frame = game_id * 3 + (tier - 1), tier 1 bronze, 2 silver, 3 gold (game ids: sb_games.h)
                          0 Jingle Flap (reindeer head), 1 Ping Pong (paddle), 2 Snow Dash (sled),
                          3 Gingerbread Jump (gingerbread man), 4 Ice Fishing (fish), 5 Winter Derby (horseshoe),
                          6 Snowball Fight (pile of snowballs)
                        21 tree-top star, 22 golden star, 23 sparkle (flash it on gold ornaments / the golden star)
  world_door_glint.bmp  the glint on every game's doormat (8x8, 6 frames: tiny, small, biggest, then the same in
                        gold for the things you can press A on, decision 0072; world_map.cpp shows
                        0, 1, 2, 1, 0 now and then, a little more often when you're near; map polish 5, decision 0031:
                        it replaced the bobbing badges over the doors)
  world_cats.bmp      Lillian's cats, Pepper and Begonia (16x16, 17 frames: 6, 6, 2 and 3; see cats())
  world_easton.bmp    Easton, a bit bigger (32x32, 14 frames, his feet on row 23; see EASTON_ART)
  world_markers.bmp   dev ROM map overlay markers (8x8, 6 frames; only christmas_park_dev.gba shows them)
                        0 solid cell (red x), 1 doormat (green box), 2 townsfolk spot (pink ring),
                        3 guide spot (gold diamond), 4 hidden present spot (gold plus),
                        5 occlusion box corner (dark and gold L on the base line; flip it for the right corner)

Snowman overlays (world_fx 7-9) are drawn for a ~16px round snowman head:
  hat (7):      brim on rows 14-15, so put the frame's bottom row 1-2 px into the top of the head.
  scarf (8):    knot band on rows 0-3, tail hanging down on the right; put row 0 on the head's bottom row.
  earmuffs (9): band arcs over rows 4-8, puffs on rows 9-15 at x 0-3 and 12-15; put the frame's bottom
                row on the head's middle row (the puffs cover the sides of the head).

Run:  python3 tools/art/make_world_sprites.py
Then redraw them in any pixel editor if you like (indexed BMP, 16 colours, first colour = transparent).
"""
import math
import os
from canvas import Canvas, rgb, write_json

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "world")

# ONE shared 15-colour palette for every sheet below. The GBA only has 16 sprite palettes in total (the ten
# characters, the snowflakes and the text colours already use most of them), and sheets with exactly the same
# palette share one slot. So: keep every colour in this list, and don't add new ones (swap one out instead).
# History: DEER, DEER_D and PINK_L were retired to make room for GOLD, GOLD_D and GREY (ornament medals); the
# reindeer now uses the horse's darker browns, and highlights use WHITE. Stage 4: BLACK (#303038, almost the same as
# OUTL) was retired for BLUE (blue presents); what was black (hooves, eyes, the snowman's top hat) is OUTL now.
OUTL = rgb("#283048")
BODY, BODY_D, BODY_L = rgb("#b88060"), rgb("#8a5a3a"), rgb("#d8a880")   # horse browns, also reindeer + bronze
MANE, WHITE, BLUE = rgb("#583820"), rgb("#f8f8f8"), rgb("#4070d8")
GREY, ANTLER = rgb("#8a8276"), rgb("#f0e0a8")                            # warm grey (silver shade, Begonia's coat); antlers + pale star
RED, GREEN, PINK = rgb("#e83838"), rgb("#50a850"), rgb("#f060a0")
GOLD, GOLD_D = rgb("#f8d030"), rgb("#c88818")
SNOW_D = rgb("#a0b4dc")
PALETTE = [OUTL, BODY, BODY_D, BODY_L, MANE, WHITE, BLUE, GREY, ANTLER, RED, GREEN, PINK, GOLD, GOLD_D, SNOW_D]
assert len(PALETTE) <= 15 and len(set(PALETTE)) == len(PALETTE)
# aliases (the same colours under the names the drawing code below uses)
DEER, DEER_D, DEER_L = BODY_D, MANE, BODY
NOSE, GRASS, LEAF, SNOW_S, RED_D = RED, GREEN, GREEN, WHITE, OUTL
BLACK = OUTL


def line(c, x0, y0, x1, y1, thick, col):
    steps = max(abs(x1 - x0), abs(y1 - y0), 1)
    for i in range(steps + 1):
        x = round(x0 + (x1 - x0) * i / steps)
        y = round(y0 + (y1 - y0) * i / steps)
        c.rect(x - thick // 2, y - thick // 2, thick, thick, col)


def add_outline(c, col=OUTL):
    marks = []
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is None and any(c.get(x + dx, y + dy) not in (None, col)
                                          for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                marks.append((x, y))
    for x, y in marks:
        c.set(x, y, col)


def polygon(c, pts, col):
    """Filled polygon (even-odd rule, sampled at pixel centres)."""
    for y in range(c.h):
        for x in range(c.w):
            px, py, inside = x + 0.5, y + 0.5, False
            for i in range(len(pts)):
                (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % len(pts)]
                if (y0 > py) != (y1 > py) and px < x0 + (py - y0) * (x1 - x0) / (y1 - y0):
                    inside = not inside
            if inside:
                c.set(x, y, col)


def star_points(cx, cy, r_out, r_in):
    pts = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        r = r_out if i % 2 == 0 else r_in
        pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def sheet(frames):
    w, h = frames[0].w, frames[0].h
    out = Canvas(w, h * len(frames))
    for i, f in enumerate(frames):
        out.blit(f, 0, i * h)
    return out


SHEETS = {}     # name -> (canvas, frame height), for previews


def save(name, canvas, frame_h):
    extra = [c for c in canvas.colors() if c not in PALETTE]
    assert not extra, f"{name}: colours {extra} are not in the shared palette"
    SHEETS[name] = (canvas, frame_h)
    canvas.save_bmp(os.path.join(OUT, name + ".bmp"), bpp=4, palette=PALETTE)
    write_json(os.path.join(OUT, name + ".json"), '{\n    "type": "sprite",\n    "height": %d\n}' % frame_h)


# ----------------------------------------------------------------------------- footprints
def prints():
    frames = []
    for fresh in (True, False):
        col = SNOW_D
        tall = Canvas(8, 8)
        tall.rect(3, 1, 3, 6, col)
        tall.rect(2, 2, 5, 4, col)
        tall.set(2, 2, None); tall.set(6, 2, None); tall.set(2, 5, None); tall.set(6, 5, None)
        wide = Canvas(8, 8)
        wide.rect(1, 3, 6, 3, col)
        wide.rect(2, 2, 4, 5, col)
        wide.set(2, 2, None); wide.set(5, 2, None); wide.set(2, 6, None); wide.set(5, 6, None)
        if not fresh:                      # a faded print: only every other pixel is left
            for f in (tall, wide):
                for y in range(8):
                    for x in range(8):
                        if (x + y) % 2:
                            f.set(x, y, None)
        frames += [tall, wide]
    # order: tall fresh, wide fresh, tall faded, wide faded
    # 4-5 (decision 0052): a hoofprint (the pony's), fresh and faded: a little horseshoe seen from above, its toe to
    # the right and open at the back (the pony walks right; world_map.cpp mirrors it when it walks left)
    for fresh in (True, False):
        hoof = Canvas(8, 8)
        hoof.ascii(2, 2, [
            "ddd.",
            "...d",
            "...d",
            "ddd.",
        ], {"d": SNOW_D})
        if not fresh:
            for y in range(8):
                for x in range(8):
                    if (x + y) % 2:
                        hoof.set(x, y, None)
        frames.append(hoof)
    save("world_prints", sheet(frames), 8)


# ----------------------------------------------------------------------------- the horse
# The pony's head and neck (living town 3, decision 0051: redrawn, the old blocky head looked bad from the side):
# a proper side view, an arched neck with the mane down its back edge, an ear, a forelock, a long face tapering to a
# pale muzzle with a nostril. Each piece is drawn from (17, y0); "." is transparent, add_outline() outlines it all.
PONY_HEADS = {
    "up": (0, [
        "......d.......",
        ".....dd.......",
        "....mmBB......",
        "...mmBBBB.....",
        "...mBBBeBB....",
        "..mmBBBBBBB...",
        "..mBBBBBBBBl..",
        ".mmBBBBBBBlll.",
        ".mBBBBB.BBllld",
        "mmBBBBB...lll.",
        "mBBBBB........",
        "mBBBBB........",
        "BBBBBB........",
        "BBBBB.........",
    ]),
    "down": (10, [
        "mm............",
        "mBBB..........",
        "mBBBBB........",
        ".mBBBBB.......",
        "..mBBBBBB.....",
        "...mBBBBBB....",
        "....mBBBBBd...",
        ".....dBeBBBB..",
        "......BBBBBBl.",
        ".......BBBlll.",
        "........llld..",
        "................",
    ]),
    "half": (5, [
        "....dd........",
        "...mmBB.......",
        "..mmBBBBB.....",
        "..mBBBBeBB....",
        ".mmBBBBBBBB...",
        ".mBBBBBBBBBl..",
        "mmBBBBB.BBlll.",
        "mBBBBBB...lld.",
        "mBBBBB........",
        "BBBBBB........",
        "BBBBB.........",
    ]),
}


def horse(frame, bells=False):
    """0 head up, 1 eating (head down, grass), 2 chewing (head half down), 3-4 walking with the head up (the legs
    swing; the ridden pony, decision 0051)."""
    c = Canvas(32, 32)
    # tail
    line(c, 5, 12, 3, 20, 2, MANE)
    line(c, 4, 14, 3, 23, 2, MANE)
    # legs (the far ones darker); walking frames swing them
    legs = {3: ((6, 4), (10, -3), (18, -4), (21, 3)), 4: ((7, -3), (9, 4), (19, 3), (20, -4))}.get(
        frame, ((7, 0), (10, 0), (18, 0), (21, 0)))
    for i, (x, lean) in enumerate(legs):
        col = BODY_D if i % 2 == 0 else BODY
        for y in range(20, 28):
            dx = (lean * (y - 20)) // 8
            c.rect(x + dx, y, 3, 1, col)
        dx = lean
        c.rect(x + dx, 28, 3, 2, BLACK)
    # body
    c.ellipse(14, 17, 10, 6.5, BODY)
    c.ellipse(14, 20, 7, 2.2, BODY_L)
    c.hline(8, 20, 22, BODY_D)
    # saddle blanket with a gold edge
    c.rect(10, 11, 7, 5, RED)
    c.hline(10, 16, 15, GOLD)
    c.rect(11, 10, 4, 1, MANE)
    # neck and head
    key = {0: "up", 1: "down", 2: "half"}.get(frame, "up")
    y0, rows = PONY_HEADS[key]
    legend = {"B": BODY, "d": BODY_D, "l": BODY_L, "m": MANE, "e": BLACK}
    c.ascii(17, y0, [r[:15] for r in rows], legend)
    if frame == 1:
        for gx in (27, 29, 31):
            c.rect(gx, 27, 1, 3, GRASS)
    elif frame == 2:
        c.rect(28, 17, 1, 3, GRASS)
    if bells:
        # The harness from Ella (decision 0113): a red collar round the neck and a strap round the rump, with gold bells.
        # O dark edge, R strap, Y / W a bell, o its shade
        x0, y0, rows = {
            "up": (16, 8, [
                "RR.....",
                "RRRRRRR",
                ".ORRRRR",
                ".WYOOWY",
                ".YoWYYo",
                "...Yo..",
            ]),
            "down": (16, 11, [
                "...RR..",
                "...RRR.",
                "..RRR..",
                "..RR.WY",
                ".RRWYYo",
                ".RRYo..",
                ".WY....",
                ".Yo....",
            ]),
            "half": (17, 10, [
                "RR....",
                "RRRRR.",
                "ORRRRR",
                "WYOOWY",
                "YoWYYo",
                "..Yo..",
            ]),
        }[key]
        legend = {"O": BODY_D, "R": RED, "Y": GOLD, "W": WHITE, "o": GOLD_D}
        c.ascii(x0, y0, rows, legend)
        c.ascii(5, 14, [
            "RRRRR",
            "WY.WY",
            "Yo.Yo",
        ], legend)
    add_outline(c)
    return c


# ----------------------------------------------------------------------------- the reindeer
def reindeer(frame):
    c = Canvas(32, 32)
    line(c, 5, 15, 3, 17, 3, WHITE)            # little tail
    for x, col in ((8, DEER_D), (11, DEER), (19, DEER_D), (22, DEER)):
        c.rect(x, 21, 2, 8, col)
        c.rect(x, 28, 2, 2, BLACK)
    c.ellipse(15, 18, 8.5, 5.5, DEER)
    c.ellipse(15, 20, 7, 3, DEER_L)
    c.ellipse(21, 16, 4, 3.5, WHITE)           # fluffy chest
    if frame == 0:            # looking ahead
        line(c, 21, 15, 24, 9, 4, DEER)
        c.rect(23, 6, 6, 5, DEER)
        c.rect(27, 8, 3, 3, DEER_L)
        c.set(30, 9, NOSE); c.set(30, 10, NOSE); c.set(29, 9, NOSE)
        c.set(26, 8, BLACK)
        line(c, 24, 6, 22, 1, 1, ANTLER); line(c, 22, 3, 19, 3, 1, ANTLER); line(c, 23, 5, 20, 5, 1, ANTLER)
        line(c, 26, 6, 27, 1, 1, ANTLER); line(c, 26, 3, 29, 2, 1, ANTLER)
    elif frame == 1:          # eating snow
        line(c, 21, 15, 25, 21, 4, DEER)
        c.rect(24, 21, 6, 5, DEER)
        c.rect(28, 24, 3, 3, DEER_L)
        c.set(30, 25, NOSE); c.set(30, 26, NOSE); c.set(29, 25, NOSE)
        c.set(27, 23, BLACK)
        line(c, 24, 21, 21, 17, 1, ANTLER); line(c, 22, 19, 19, 18, 1, ANTLER)
        line(c, 26, 21, 27, 17, 1, ANTLER); line(c, 27, 19, 30, 18, 1, ANTLER)
        c.hline(23, 31, 28, SNOW_S)
    else:                     # head tilted, ear flick
        line(c, 21, 15, 24, 10, 4, DEER)
        c.rect(23, 7, 6, 5, DEER)
        c.rect(27, 9, 3, 3, DEER_L)
        c.set(30, 10, NOSE); c.set(30, 11, NOSE); c.set(29, 10, NOSE)
        c.set(26, 9, BLACK)
        line(c, 24, 7, 21, 2, 1, ANTLER); line(c, 22, 4, 19, 5, 1, ANTLER); line(c, 22, 5, 20, 7, 1, ANTLER)
        line(c, 26, 7, 28, 2, 1, ANTLER); line(c, 27, 4, 30, 4, 1, ANTLER)
        c.rect(22, 5, 2, 2, DEER_D)             # ear
    add_outline(c)
    return c


# ----------------------------------------------------------------------------- effects
def bubble(content):
    """A white speech bubble with a dark outline and a little tail at the bottom; `content` draws inside."""
    c = Canvas(16, 16)
    c.rect(2, 1, 12, 10, WHITE)
    c.rect(1, 2, 14, 8, WHITE)
    c.rect(6, 11, 3, 1, WHITE)                 # tail
    c.rect(6, 12, 2, 1, WHITE)
    c.set(6, 13, WHITE)
    for x in range(2, 14):                     # soft shadow along the bottom edge
        c.set(x, 10, SNOW_D)
    c.set(1, 9, SNOW_D); c.set(14, 9, SNOW_D)
    content(c)
    add_outline(c)
    return c


# The 10 hidden presents (stage 4, decision 0026: one for each of the family, index = character id, sb_characters.h:
# Adam, Charly, Billy, Bo, Cherry, Lillian, Cheng, Ella, Aiden, Alyssa). Classic gift boxes seen a little from above:
# the lid's top face (a lighter row), the lid's edge overhanging by 1 px with a shadow under it, the front with a
# ribbon down it and round it, and a bow on top. Bright wrapping (red, green, blue, gold, pink, white), some with a
# pattern (dots, stripes, candy stripes). Index = the slot under the tree too (TREE_PRESENT_SLOTS in make_world.py:
# 0-3 the back row, so the big ones; 4-6 the middle; 7-9 the front row, the small ones). The box sits on row 14
# (outline on row 15), so a present stands on the bottom of its cell.
#           w   h  box     light   shade   ribbon  bow     pattern   pattern colour
PRESENTS = ((13, 9, RED,    PINK,   OUTL,   GREEN,  GOLD,   None,     None),     # 0 Adam: red, green ribbon
            (12, 10, BLUE,  SNOW_D, OUTL,   WHITE,  RED,    "dots",   WHITE),    # 1 Charly: blue, white dots
            (14, 7, GREEN,  WHITE,  OUTL,   RED,    GOLD,   None,     None),     # 2 Billy: long green, red ribbon
            (11, 9, GOLD,   ANTLER, GOLD_D, RED,    RED,    None,     None),     # 3 Bo: gold, red ribbon
            (10, 8, WHITE,  WHITE,  SNOW_D, GREEN,  RED,    "candy",  RED),      # 4 Cherry: candy cane stripes
            (11, 7, PINK,   WHITE,  RED,    WHITE,  RED,    None,     None),     # 5 Lillian: pink, white ribbon
            (10, 9, RED,    PINK,   OUTL,   GOLD,   GOLD,   "dots",   WHITE),    # 6 Cheng: red, white dots
            (9, 7, BLUE,    SNOW_D, OUTL,   GOLD,   GOLD,   "stripes", SNOW_D),  # 7 Ella: blue, pale stripes
            (9, 6, GREEN,   WHITE,  OUTL,   WHITE,  RED,    "dots",   GOLD),     # 8 Aiden: green, gold dots
            (8, 6, GOLD,    ANTLER, GOLD_D, BLUE,   BLUE,   None,     None))     # 9 Alyssa: small gold, blue


def new_present(spec, glint, small=False):
    w, h, box, light, shade, ribbon, bow, pattern, pat = spec
    c = Canvas(16, 16)
    x0 = 8 - (w + 1) // 2 + (0 if w % 2 == 0 else 1)
    x1 = x0 + w - 1
    y_bot = 14
    y0 = y_bot - h + 1                     # top of the box; the lid is its top 3 rows, 1 px wider each side
    lid = 2 if small else 3
    mid = x0 + w // 2 - 1                  # the ribbon down the front (2 px wide)
    band = y0 + lid + (h - lid) // 2 - 1   # ... and the ribbon round the box (1 px)
    c.rect(x0, y0, w, h, box)
    for y in range(y0 + lid, y_bot + 1):   # the pattern on the front
        for x in range(x0, x1 + 1):
            if pattern == "dots" and (x - x0) % 3 == 1 and (y - y0) % 3 == 1 + ((x - x0) // 3) % 2:
                c.set(x, y, pat)
            elif pattern == "candy" and (x + y) % 4 < 2:
                c.set(x, y, pat)
            elif pattern == "stripes" and (x - x0) % 3 == 2:
                c.set(x, y, pat)
    c.hline(x0, x1, y_bot, shade)          # the bottom edge in shade
    c.vline(x1, y0 + lid, y_bot, shade)    # ... and the right side
    c.rect(x0 - 1, y0, w + 2, lid, box)    # the lid
    c.hline(x0 - 1, x1 + 1, y0, light)     # its top face catches the light
    c.hline(x0 - 1, x1 + 1, y0 + lid - 1, shade)    # its edge's shadow on the box
    c.rect(mid, y0, 2, h, ribbon)
    c.hline(x0, x1, band, ribbon)
    c.set(mid + 1, y_bot, shade if ribbon != shade else OUTL)
    # The bow on the lid: two loops either side of a knot and two short tails (a smaller bow on small boxes).
    loops = ["BB..BB", "BkBBkB", ".BBBB.", "B.BB.B"] if w >= 11 else ["B..B", "BBBB", ".BB."]
    if small:
        loops = ["B..B", ".BB."] if w % 2 == 0 else ["B.B", ".B."]
    bx = mid + 1 - len(loops[0]) // 2
    c.ascii(bx, y0 - len(loops) + 1, loops, {"B": bow, "k": OUTL if bow != OUTL else GREY})
    c.set(x0, y0 + lid, WHITE if box != WHITE else SNOW_D)     # a shine on the box's corner
    if glint:
        c.set(x0 - 1, y0, WHITE); c.set(x0, y0, WHITE); c.set(x0, y0 + lid + 1, WHITE)
    add_outline(c)
    if glint:                              # a twinkle by the lid's right corner, outside the outline
        tx, ty = min(13, x1 + 2), max(2, y0 - 3)
        for (dx, dy) in ((0, -2), (0, -1), (0, 1), (0, 2), (-2, 0), (-1, 0), (1, 0), (2, 0)):
            if 0 <= tx + dx < 16 and 0 <= ty + dy < 16 and c.get(tx + dx, ty + dy) is None:
                c.set(tx + dx, ty + dy, GOLD_D if abs(dx) + abs(dy) == 2 else GOLD)
        c.set(tx, ty, WHITE)
    return c


# The pile under the tree (living town, decision 0039): the same 10 presents, smaller (a 2-row lid and a little 2-row
# bow), so the whole pile fits on the ground between the guides and BELOW the tree's lowest branches. Adam saw the
# big boxes (14 px tall) poke up between the branch tips, which read as drawn over the tree. make_world.py places
# them (TREE_PRESENT_SLOTS) and check_tree_pile() makes sure no pixel reaches the branches or the guides.
#              w  h
PILE_SIZES = ((9, 5), (8, 5), (9, 5), (8, 5), (8, 5), (8, 4), (7, 4), (8, 4), (7, 4), (7, 4))


def pile_present(i):
    w, h = PILE_SIZES[i]
    return new_present((w, h) + PRESENTS[i][2:], False, small=True)


def carrot():
    """world_fx 63 (decision 0052): a carrot for the pony, lying slanted, with its green top."""
    c = Canvas(16, 16)
    c.ascii(0, 0, [
        "................",
        "................",
        "..........g.g...",
        "...........gg...",
        ".........gggg...",
        "........yYg.....",
        ".......yYYY.....",
        "......yYYY......",
        ".....yYYY.......",
        "....yYYY........",
        "...YYYY.........",
        "...YYY..........",
        "...YY...........",
        "................",
    ], {"g": GREEN, "y": GOLD, "Y": GOLD_D})
    add_outline(c)
    return c


def jingle_bells():
    """world_fx 71 (decision 0113): the pony's harness from Ella (it rises over your head on the map): a red strap in a
    loop with gold jingle bells. A white rim round the dark outline: it mostly shows in front of the red Stable."""
    c = Canvas(16, 16)
    c.ascii(2, 3, [
        "..RRRRRRRR..",
        ".RRRRRRRRRR.",
        ".RR......RR.",
        ".RR......RR.",
        "WYYR....RWYY",
        "YYYRR..RRYYY",
        "YoYRRWYYRYoY",
        "....RYYYR...",
        ".....YoY....",
    ], {"R": RED, "Y": GOLD, "W": WHITE, "o": OUTL})
    add_outline(c)
    add_outline(c, WHITE)
    return c


def skis():
    """world_fx 64 (decision 0065): the pair of red skis Cherry gives you after the Snow Dash Gold (they rise over your
    head on the map), side by side and slanted, each with a white stripe and a turned-up tip."""
    c = Canvas(16, 16)
    c.ascii(0, 0, [
        "................",
        "................",
        "..........RR....",
        ".........RwR.RR.",
        "........RwR.RwR.",
        ".......RwR.RwR..",
        "......RwR.RwR...",
        ".....RwR.RwR....",
        "....RwR.RwR.....",
        "...RwR.RwR......",
        "..RwR.RwR.......",
        ".RwR.RwR........",
        "....RwR.........",
        "................",
        "................",
        "................",
    ], {"R": RED, "w": WHITE})
    add_outline(c)
    return c


def crumb_at_window():
    """world_fx 67-69 (decision 0102): Crumb leaning out of the Gingerbread Tower's upper window (the window is columns
    4-11, rows 4-11): looking, waving with the arm up, waving with the arm out."""
    crumb = [
        "..BBBB..",
        ".BBBBBB.",
        ".BoBBoB.",
        ".BBBBBB.",
        ".BwBBwB.",
        "..BwwB..",
        ".GGGGGG.",
        ".BBBBBB.",
        ".BBrrBB.",
    ]
    result = []
    for arm in ((), ((11, 10), (12, 9), (12, 8), (13, 7), (13, 6), (13, 5)), ((11, 10), (12, 10), (13, 9), (14, 8), (15, 7))):
        c = Canvas(16, 16)
        c.ellipse(8, 8, 7, 7, WHITE)            # the window: icing, frame, warm light
        c.ellipse(8, 8, 5.7, 5.7, OUTL)
        c.ellipse(8, 8, 4.8, 4.8, GOLD)
        c.ascii(4, 4, crumb, {"B": BODY, "o": OUTL, "w": WHITE, "G": GREEN, "r": RED})
        for x, y in arm:                        # the arm, outlined, with an icing cuff
            for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                if 0 <= x + dx < 16 and (x + dx, y + dy) not in arm and x + dx > 10:
                    c.set(x + dx, y + dy, OUTL)
        for n, (x, y) in enumerate(arm):
            c.set(x, y, WHITE if n == len(arm) - 2 else BODY_L)
        result.append(c)
    return result


def bo_paddle(blade, shine):
    """world_fx 51 and 70: the paddle Bo bounces his ball with, red, and golden once you've given him Ma Long's
    (decision 0108)."""
    paddle = Canvas(16, 16)
    paddle.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "........RRR.....",
        ".......RRRRR....",
        ".......RwRRR....",
        ".......RRRRR....",
        "........RRR.....",
        ".........k......",
        ".........k......",
        "................",
    ], {"R": blade, "w": shine, "k": BODY})
    add_outline(paddle)
    return paddle


def living_town_2():
    """world_fx 47-62 (living town 2, decision 0048):
    47 the rod with the bobber bobbing low, 48 the rod bent with a bite (line taut, the bobber pulled under),
    49 a little fish flipping out of the hole, 50 a splash at the hole,
    51 Bo's paddle, 52 a ping pong ball,
    53 Santa hat, 54 green bobble beanie (Aiden's snowman's hats, with 7 the top hat), 55 green striped scarf, 56 blue
    striped scarf (with 8 the red scarf), 57 coal-button nose, 58 red berry nose (each paints over the drawn carrot;
    the carrot is the third nose), 59 Ella's pony brush, 60 the mini jump rail in the paddock, 61 a little snow puff
    (Aiden pats his snowman), 62 a musical note (the pony is happy)."""
    legend = {"k": BODY, "K": BODY_D, "o": BLACK, "R": RED, "g": GREY, "w": WHITE}
    bob = Canvas(16, 16)                       # like 15, the bobber one pixel lower (alternate the two: it bobs)
    bob.ascii(0, 0, [
        ".....kk.........",
        ".....kkK........",
        "......KKo.......",
        "........oo......",
        "..........o.....",
        "...........o....",
        "............o...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "...........RRR..",
        "............R...",
    ], legend)

    bite = Canvas(16, 16)                      # the rod bends down, the line is taut, the bobber is under: ripples
    bite.ascii(0, 0, [
        "................",
        ".....kk.........",
        ".....kkK........",
        "......KKoo......",
        "..........oo....",
        "............o...",
        "............o...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "..........w.w.w.",
        "...........www..",
    ], legend)

    fish = Canvas(16, 16)                      # a little blue fish, bent mid-flip
    fish.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        "................",
        ".........BB.....",
        "...B...BBBBB....",
        "...BB.BBBBwkB...",
        "....BBBBBBBBB...",
        "...BBGGGGGGG....",
        "...B...GGGG.....",
        "................",
    ], {"B": BLUE, "G": SNOW_D, "w": WHITE, "k": OUTL})
    add_outline(fish)

    splash = Canvas(16, 16)
    splash.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "......w...w.....",
        "...w.........w..",
        ".....w.....w....",
        "..w..s.....s..w.",
        "....sswwwwwss...",
        "......sssss.....",
    ], {"w": WHITE, "s": SNOW_D})

    ball = Canvas(16, 16)
    ball.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        ".......oo.......",
        "......owwo......",
        "......owso......",
        ".......oo.......",
    ], {"o": OUTL, "w": WHITE, "s": SNOW_D})

    santa = Canvas(16, 16)                     # the bottom rows sit on the head, like the top hat (7)
    santa.ascii(0, 0, [
        "................",
        "................",
        "................",
        "...........ww...",
        "..........wwww..",
        "........RRRwww..",
        ".......RRRRR....",
        "......RRRRRR....",
        ".....RRRRRRR....",
        ".....RRRRRRRR...",
        "....RRRRRRRRR...",
        "....RRRRRRRRRR..",
        "..wwwwwwwwwwwww.",
        ".wwwwwwwwwwwwwww",
        ".wGwwwwwwwwwwGww",
        "................",
    ], {"R": RED, "w": WHITE, "G": SNOW_D})
    add_outline(santa)

    beanie = Canvas(16, 16)
    beanie.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        ".......ww.......",
        "......wwww......",
        "......wwww......",
        ".......ww.......",
        ".....GGGGGG.....",
        "....GGwGGwGG....",
        "...GGwGGwGGwG...",
        "...GGGGGGGGGG...",
        "..GwGwGwGwGwGw..",
        "..wGwGwGwGwGwG..",
        "..GwGwGwGwGwGw..",
        "................",
    ], {"G": GREEN, "w": WHITE})
    add_outline(beanie)

    def scarf_in(col, stripe):
        s = Canvas(16, 16)
        s.rect(2, 1, 12, 3, col)
        s.set(1, 1, col); s.set(14, 1, col); s.hline(4, 11, 4, col)
        for x in (4, 8, 12):
            s.vline(x, 1, 3, stripe)
        s.set(8, 4, stripe)
        s.rect(9, 4, 3, 8, col)                # hanging tail
        s.hline(9, 11, 7, stripe)
        s.hline(9, 11, 10, stripe)
        s.set(9, 12, col); s.set(11, 12, col)  # fringe
        s.rect(9, 2, 3, 3, col)                # the knot
        add_outline(s)
        return s

    # The carrot is 3 px on row 4 of the snowman's head (make_world.py paint_snowman()): these frames put their
    # (8, 8) on the carrot's middle pixel. White paints over the carrot, then the new nose goes on.
    coal_nose = Canvas(16, 16)
    coal_nose.hline(7, 9, 8, WHITE)
    coal_nose.set(8, 8, OUTL)
    berry_nose = Canvas(16, 16)
    berry_nose.hline(7, 9, 8, WHITE)
    berry_nose.rect(7, 7, 2, 2, RED)
    berry_nose.set(7, 7, PINK)

    brush = Canvas(16, 16)                     # a red brush with white bristles (it shows on the brown pony)
    brush.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "....rrrrrr......",
        "...rRRRRRRr.....",
        "...rrrrrrrr.....",
        "....wwwwww......",
        "................",
    ], {"r": RED, "R": PINK, "w": WHITE})
    add_outline(brush)

    rail = Canvas(16, 16)                      # two little posts and a red-and-white pole, for a pony hop
    rail.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "..k..........k..",
        ".kkk........kkk.",
        ".kRRRwwwRRRwwwk.",
        ".kRRRwwwRRRwwwk.",
        "..k..........k..",
        "..k..........k..",
        "..k..........k..",
        ".kkk........kkk.",
        "................",
    ], {"k": BODY, "R": RED, "w": WHITE})
    add_outline(rail)

    puff = Canvas(16, 16)
    puff.ascii(0, 0, [
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "................",
        "......w...w.....",
        "....w..ww...w...",
        "......wwww......",
        "...w..wsww..w...",
        "......ssss......",
    ], {"w": WHITE, "s": SNOW_D})

    note = Canvas(16, 16)                      # a pair of quavers
    note.ascii(0, 0, [
        "................",
        "................",
        "................",
        "......kkkkkk....",
        "......kkkkkk....",
        "......k....k....",
        "......k....k....",
        "......k....k....",
        "....kkk..kkk....",
        "...kkkk.kkkk....",
        "...kkk..kkk.....",
        "................",
    ], {"k": OUTL})

    return [bob, bite, fish, splash, bo_paddle(RED, PINK), ball, santa, beanie, scarf_in(GREEN, WHITE), scarf_in(BLUE, WHITE),
            coal_nose, berry_nose, brush, rail, puff, note]


def eastons_fish():
    """world_fx 65-66 (decision 0079): the fish Billy gives Easton, lying down (its middle in the middle of the frame), and
    half eaten (the tail end)."""
    legend = {"B": BLUE, "G": SNOW_D, "w": WHITE, "k": OUTL}
    frames = []

    for rows in (["....BBBBB...", "B..BBBBBBwB.", "BBBBBBBBBkBB", "BBBGGGGGGGG.", "B..GGGGGG..."],
                 ["............", "B..BBw......", "BBBBBBwww...", "BBBGGw......", "B..G........"]):
        c = Canvas(16, 16)
        c.ascii(2, 6, rows, legend)
        add_outline(c)
        frames.append(c)

    return frames


def fx():
    apple = Canvas(16, 16)
    apple.ellipse(8, 9, 5, 5, RED)
    apple.rect(5, 7, 2, 2, WHITE)
    apple.set(6, 8, PINK)
    apple.rect(8, 3, 1, 3, MANE)
    apple.rect(9, 3, 3, 2, LEAF)
    add_outline(apple)

    heart = Canvas(16, 16)
    for (cx, cy) in ((5, 6), (10, 6)):
        heart.ellipse(cx, cy, 3.3, 3.3, PINK)
    for i in range(7):
        heart.hline(2 + i, 13 - i, 8 + i, PINK)
    heart.set(4, 4, WHITE); heart.set(5, 4, WHITE); heart.set(4, 5, WHITE)
    add_outline(heart)

    def exclaim(c):
        c.rect(7, 2, 2, 5, OUTL)
        c.rect(7, 8, 2, 2, OUTL)
    bang = bubble(exclaim)

    def dots(c):
        for x in (3, 7, 11):
            c.rect(x, 5, 2, 2, OUTL)
    think = bubble(dots)

    snowball = Canvas(16, 16)
    snowball.ellipse(8, 8, 3.5, 3.5, WHITE)
    snowball.set(9, 10, SNOW_D); snowball.set(10, 9, SNOW_D); snowball.set(8, 10, SNOW_D); snowball.set(10, 8, SNOW_D)
    add_outline(snowball)

    splat = Canvas(16, 16)
    splat.ascii(0, 0, [
        "................",
        "................",
        "...W............",
        "..........W.....",
        "......W.........",
        "....W.....W..W..",
        "...WW.WWWWW.WW..",
        "....WWWWWWWWW...",
        "..WWWWWWWWWWWW..",
        ".WWWWWWWWWWWWWW.",
        "..ssWWWWWWWWss..",
        "....ssssssss....",
    ], {"W": WHITE, "s": SNOW_D})
    add_outline(splat)

    def present(glint):
        c = Canvas(16, 16)
        c.rect(3, 8, 10, 6, GOLD)              # box
        c.rect(3, 12, 10, 2, GOLD_D)
        c.rect(2, 6, 12, 3, GOLD)              # lid
        c.hline(2, 13, 8, GOLD_D)
        c.rect(7, 6, 2, 8, RED)                # ribbon
        c.rect(4, 3, 3, 3, RED); c.rect(9, 3, 3, 3, RED)     # bow
        c.set(5, 4, OUTL); c.set(10, 4, OUTL)
        c.rect(7, 4, 2, 2, RED)
        c.set(4, 9, WHITE)
        if glint:
            c.set(4, 7, WHITE); c.set(5, 7, WHITE); c.set(3, 9, WHITE); c.set(11, 10, WHITE)
        add_outline(c)
        if glint:                              # a twinkle by the lid corner, outside the outline
            for (x, y) in ((13, 0), (13, 1), (13, 3), (13, 4), (11, 2), (12, 2), (14, 2), (15, 2)):
                c.set(x, y, GOLD_D if (x, y) in ((13, 0), (13, 4), (11, 2), (15, 2)) else GOLD)
            c.set(13, 2, WHITE)
        return c

    hat = Canvas(16, 16)
    hat.rect(1, 13, 14, 2, BLACK)              # brim
    hat.rect(4, 5, 8, 8, BLACK)                # crown
    hat.rect(4, 10, 8, 2, RED)                 # band
    hat.rect(5, 6, 1, 4, GREY)                 # shine
    hat.set(10, 10, GREEN); hat.set(11, 9, GREEN); hat.set(10, 9, RED)   # holly sprig on the band
    add_outline(hat)

    scarf = Canvas(16, 16)
    scarf.rect(2, 1, 12, 3, RED)               # band round the neck, drooping a little in the middle
    scarf.set(1, 1, RED); scarf.set(14, 1, RED); scarf.hline(4, 11, 4, RED)
    for x in (4, 8, 12):                       # white stripes
        scarf.vline(x, 1, 3, WHITE)
    scarf.set(8, 4, WHITE)
    scarf.rect(9, 4, 3, 8, RED)                # hanging tail
    scarf.hline(9, 11, 7, WHITE)
    scarf.hline(9, 11, 10, WHITE)
    scarf.set(9, 12, RED); scarf.set(11, 12, RED)            # fringe
    scarf.rect(9, 2, 3, 3, RED); scarf.set(10, 3, PINK)       # the knot
    add_outline(scarf)

    muffs = Canvas(16, 16)
    for x in range(2, 14):                     # the band, an arc over the top of the head
        t = (x + 0.5 - 8) / 6.0
        y = int(round(10 - 5.2 * math.sqrt(max(0.0, 1 - t * t))))
        muffs.set(x, y, GREY)
        muffs.set(x, y + 1, BLACK)
    for cx in (2.5, 13.5):
        muffs.ellipse(cx, 12.5, 2.6, 3.0, PINK)
    muffs.set(1, 11, WHITE); muffs.set(12, 11, WHITE); muffs.set(2, 10, WHITE); muffs.set(13, 10, WHITE)
    add_outline(muffs)

    nose = Canvas(16, 16)
    nose.ellipse(8, 8, 3.6, 3.6, PINK)
    nose.ellipse(8, 8, 2.3, 2.3, RED)
    nose.set(7, 7, WHITE)

    # Chimney smoke (world_map.cpp): soft round puffs like the Ice Fishing cabin's (make_fishing.py make_smoke()), 3
    # frames, growing and thinning out as they rise: white with a pale blue-grey rim (no dark outline: they read on the
    # roofs and on the snow behind them alike), the last one broken up so it fades away.
    def puff(r, thin):
        c = Canvas(16, 16)
        c.ellipse(8, 8.5, r, r * 0.8, WHITE)
        rim = [(x, y) for y in range(16) for x in range(16) if c.get(x, y) is None and
               any(c.get(x + dx, y + dy) == WHITE for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
        for (x, y) in rim:
            c.set(x, y, SNOW_D)
        for y in range(16):                    # a little shade on the underside
            for x in range(16):
                if c.get(x, y) == WHITE and c.get(x, y + 1) == SNOW_D and x > 8:
                    c.set(x, y, SNOW_D)
        if thin:                               # thinning out: an even scatter of holes
            for y in range(16):
                for x in range(16):
                    if c.get(x, y) is not None and (x + y) % 3 == 0:
                        c.set(x, y, None)
        return c
    smoke = [puff(2.6, False), puff(4.0, False), puff(5.2, True)]

    # Billy's short ice-fishing rod (world_map.cpp: held by whoever fishes at the igloo, facing the hole below them):
    # a cork grip at the top (in their hands), the rod reaching down to the right, and the line dropping into the hole.
    rod = Canvas(16, 16)
    rod.ascii(0, 0, [
        ".....kk.........",
        ".....kkK........",
        "......KKo.......",
        "........oo......",
        "..........o.....",
        "...........o....",
        "............o...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "............g...",
        "...........RRR..",
        "............R...",
        "................",
    ], {"k": BODY, "K": BODY_D, "o": BLACK, "R": RED, "g": GREY})

    # Billy's King bait (world_map.cpp: it rises over your head when he hands it over): a fat golden lure with a red
    # eye, a fin tail and a hook under its belly, on a line.
    bait = Canvas(16, 16)
    bait.ascii(0, 0, [
        "................",
        "................",
        "....g...........",
        "....g...........",
        "....o...........",
        "...YYYYy........",
        "..YwRYYYYy...y..",
        ".YYYYYYYYYYyyy..",
        "..yYYYYYYYyyyy..",
        "...yyyYyyy...y..",
        "......o.........",
        "......o..o......",
        ".......oo.......",
        "................",
        "................",
        "................",
    ], {"Y": GOLD, "y": GOLD_D, "w": WHITE, "R": RED, "o": GREY, "g": SNOW_D})
    add_outline(bait)

    frames = [apple, heart, bang, snowball, splat, present(False), present(True), hat, scarf, muffs, nose, think]
    frames += smoke + [rod]                    # 12, 13, 14: smoke; 15: the fishing rod
    frames += [new_present(p, False) for p in PRESENTS]     # 16-25: the hidden presents
    frames += [new_present(p, True) for p in PRESENTS]      # 26-35: ... glinting
    frames += [bait]                                        # 36: the King bait
    frames += [pile_present(i) for i in range(len(PRESENTS))]   # 37-46: the pile under the tree (smaller)
    frames += living_town_2()                                   # 47-62: living town 2 (decision 0048)
    frames.append(carrot())                                     # 63: a carrot for the pony (decision 0052)
    frames.append(skis())                                       # 64: the skis Cherry gives you (decision 0065)
    frames += eastons_fish()                                    # 65-66: Billy's fish for Easton (decision 0079)
    frames += crumb_at_window()                                 # 67-69: Crumb at the tower's window (decision 0102)
    frames.append(bo_paddle(GOLD, WHITE))                       # 70: Bo's golden paddle (decision 0108)
    frames.append(jingle_bells())                               # 71: the pony's jingle bells from Ella (decision 0113)
    assert len(frames) == 72
    save("world_fx", sheet(frames), 16)


def trophy():
    """The King of the Pond trophy (world_map.cpp: over the igloo's door once the King has been caught; stage 4,
    decision 0026), 32x16: the King mounted on a dark wooden plaque with a little gold name plate. He matches the
    King you catch in Ice Fishing (king_picture() in make_fishing.py; round 6, decision 0039): facing right, a green
    body with a pale belly and gold-rimmed scales, a red tail and back fin with golden stripes, a gold pectoral fin,
    white whiskers and a small golden crown ON HIS HEAD with red and blue jewels, sunk in with a dark rim. Hand-drawn
    at this size (a scaled-down king_picture() turns to mush), in the shared palette: GREEN stands in for his teal."""
    c = Canvas(32, 16)
    # the plaque: a dark frame, a bevel and the wood, with rounded corners
    for y in range(4, 15):
        for x in range(4, 29):
            if (x in (4, 28)) and (y in (4, 14)):
                continue
            edge = x in (4, 28) or y in (4, 14)
            bevel = x in (5, 27) or y in (5, 13)
            c.set(x, y, MANE if edge else BODY_D if bevel else BODY)
    c.rect(16, 13, 6, 1, GOLD)                 # the name plate, under his belly
    # the King, on his own canvas (outlined all round, then mounted on the plaque). g green (his teal), p pale belly,
    # r red and Y gold (tail, back fin, crown), D gold scale rims and the pectoral fin's shade, W shine, B blue jewel
    k = Canvas(32, 16)
    k.ascii(0, 0, [
        "................................",
        "...................Y.Y.Y........",     # the crown's three points ...
        "............YrYr...WYYYY........",     # ... and its band, with a shine,
        "...........rYrYrY..rYBYr........",     # ... red and blue jewels;
        "..........YrYrYrYr.YYYYY........",     # the red back fin with golden stripes
        "..........ggggggggggggggg.......",
        ".......ggYggYggYggYgggggggg.....",     # gold-rimmed scales along his back
        ".......gggggggggggggggggWWggg...",     # a big round eye
        ".......ggDggDggDggDgggggWoggg...",
        ".......ggggggggggggDYgggggooo...",     # a golden pectoral fin, a wide proud mouth
        "........ppppppppppppDYpppppp....",
        "..........pppppppppppppppp......",     # the pale belly
        ".............rr.................",     # a red belly fin
        ".............r..................",
        "................................",
        "................................",
    ], {"g": GREEN, "p": ANTLER, "r": RED, "Y": GOLD, "D": GOLD_D, "W": WHITE, "B": BLUE, "o": OUTL})
    k.ascii(0, 4, [".Yr", ".rYr", ".rrYr", "..rrYrr", "...YYYr", "..rrYrr", ".rrYr", ".rYr", ".Yr"],
            {"r": RED, "Y": GOLD})             # the forked red tail fan with golden rays
    add_outline(k)
    k.hline(19, 23, 5, OUTL)                   # the crown sinks into his forehead, with a dark rim
    k.set(21, 0, WHITE)                        # a glint on the middle point
    for x, y in ((28, 11), (28, 12), (28, 13), (27, 14), (26, 12), (26, 13), (25, 14)):
        k.set(x, y, WHITE)                     # his long white beard of whiskers
    c.blit(k, 0, 0)
    add_outline(c)
    return c


# ----------------------------------------------------------------------------- ornaments
#                light     mid      dark     icon     shine
TIERS = [(BODY_L, BODY, BODY_D, MANE, BODY_L),     # bronze
         (WHITE, SNOW_D, GREY, OUTL, WHITE),        # silver
         (WHITE, GOLD, GOLD_D, MANE, WHITE)]        # gold

# 8x8 icons drawn on the ornament's ball. '#' icon colour, 'w' white, 'r' red, 'l' tier light, 'd' tier dark.
ICONS = [
    [  # 0 Jingle Flap: a reindeer head with antlers and a red nose
        "#.#..#.#",
        ".##..##.",
        "..####..",
        ".######.",
        "..#ll#..",
        "..####..",
        "...##...",
        "...rr...",
    ],
    [  # 1 Ping Pong: a red paddle and a white ball
        "..rrr...",
        ".rrrrr..",
        ".rrrrr.w",
        ".rrrrr..",
        "..rrr...",
        "...#....",
        "...#....",
        "...#....",
    ],
    [  # 2 Snow Dash: a sled with an upturned runner
        "........",
        "......#.",
        ".rrrrr.#",
        ".rrrrr.#",
        "..#..#.#",
        "#######.",
        "........",
        "........",
    ],
    [  # 3 Gingerbread Jump: a gingerbread man (decision 0102; was two stacked presents)
        "..####..",
        "..w##w..",
        "..####..",
        "########",
        "w##rr##w",
        "..####..",
        "..#rr#..",
        ".ww..ww.",
    ],
    [  # 4 Ice Fishing: a fish
        "........",
        ".###...#",
        "#####.##",
        "#w######",
        "#####.##",
        ".###...#",
        "........",
        "........",
    ],
    [  # 5 Winter Derby: a lucky horseshoe
        ".##..##.",
        "##....##",
        "#w....w#",
        "##....##",
        "##....##",
        ".#w..w#.",
        ".######.",
        "..####..",
    ],
    [  # 6 Snowball Fight: a pile of three snowballs
        "...##...",
        "..#ww#..",
        "..#ww#..",
        ".######.",
        "#ww##ww#",
        "#ww##ww#",
        ".##..##.",
        "........",
    ],
]


def ornament(game, tier):
    light, mid, dark, icon, shine = TIERS[tier]
    c = Canvas(16, 16)
    cx, cy, r = 8, 9.5, 5.6
    c.ellipse(cx, cy, r, r, mid)
    # shading: dark crescent bottom-right, light top-left
    for y in range(16):
        for x in range(16):
            if c.get(x, y) != mid:
                continue
            dx, dy = (x + 0.5 - cx) / r, (y + 0.5 - cy) / r
            if dx + dy > 0.95:
                c.set(x, y, dark)
            elif dx + dy < -1.0:
                c.set(x, y, light)
    # icon (8x8, centred on the ball)
    legend = {"#": icon, "w": WHITE, "r": RED, "l": light, "d": dark}
    for iy, row in enumerate(ICONS[game]):
        for ix, ch in enumerate(row[:8]):
            if ch in legend:
                c.set(4 + ix, 6 + iy, legend[ch])
    # shine spot top-left
    if c.get(4, 6) in (light, mid):
        c.set(4, 6, shine)
    if tier == 2:      # gold: a bigger, brighter shine
        for (x, y) in ((4, 5), (3, 7), (4, 6)):
            if c.get(x, y) in (light, mid, dark):
                c.set(x, y, WHITE)
    add_outline(c)
    # cap and loop
    c.rect(6, 2, 4, 2, GREY if tier != 2 else GOLD_D)
    c.hline(6, 9, 2, SNOW_D if tier != 2 else GOLD)
    c.hline(5, 10, 1, None)
    c.set(5, 2, OUTL); c.set(10, 2, OUTL); c.set(5, 3, OUTL); c.set(10, 3, OUTL)
    c.hline(6, 9, 1, OUTL)
    c.set(7, 0, OUTL); c.set(8, 0, OUTL); c.set(6, 0, None); c.set(9, 0, None)
    c.set(7, 1, None); c.set(8, 1, None)
    c.set(6, 1, OUTL); c.set(9, 1, OUTL)
    return c


def star(golden):
    c = Canvas(16, 16)
    if golden:
        polygon(c, star_points(8, 8.6, 7.4, 3.1), GOLD)
        # shade the lower-right half
        for y in range(16):
            for x in range(16):
                if c.get(x, y) == GOLD and (x - 8) * 0.6 + (y - 9) > 1.5:
                    c.set(x, y, GOLD_D)
        c.rect(7, 6, 2, 3, WHITE)
        c.set(6, 7, WHITE); c.set(9, 7, ANTLER); c.set(8, 3, ANTLER); c.set(7, 4, ANTLER)
        add_outline(c, GOLD_D)
        # glow rays in the corners
        for (x, y) in ((1, 1), (14, 1), (0, 9), (15, 9), (2, 14), (13, 14)):
            if c.get(x, y) is None:
                c.set(x, y, WHITE)
        for (x, y) in ((2, 2), (13, 2)):
            if c.get(x, y) is None:
                c.set(x, y, ANTLER)
    else:
        # Bright and high contrast, so it reads against the dark green tree top and the snowy sky: a big pale
        # star with a white middle, a gold shade on the lower right and a dark outline all round.
        polygon(c, star_points(8, 8.6, 7.2, 3.0), ANTLER)
        for y in range(16):
            for x in range(16):
                if c.get(x, y) == ANTLER and (x - 8) * 0.6 + (y - 9) > 1.8:
                    c.set(x, y, GOLD)
        c.rect(7, 6, 2, 4, WHITE)
        c.rect(6, 7, 4, 2, WHITE)
        c.set(8, 3, WHITE); c.set(8, 4, WHITE)
        add_outline(c, OUTL)
    return c


def sparkle():
    c = Canvas(16, 16)
    c.vline(8, 3, 13, ANTLER)
    c.hline(3, 13, 8, ANTLER)
    c.vline(8, 5, 11, WHITE)
    c.hline(5, 11, 8, WHITE)
    for (x, y) in ((7, 7), (9, 7), (7, 9), (9, 9)):
        c.set(x, y, WHITE)
    c.set(8, 2, GOLD); c.set(8, 14, GOLD); c.set(2, 8, GOLD); c.set(14, 8, GOLD)
    return c


def ornaments():
    frames = [ornament(g, t) for g in range(7) for t in range(3)]
    frames += [star(False), star(True), sparkle()]
    save("world_ornaments", sheet(frames), 16)


# ----------------------------------------------------------------------------- game doormat glints
def door_glints():
    """The glint that twinkles on every game's doormat now and then (world_map.cpp; map polish 5, decision 0031: it
    replaced the bobbing badges over the doors, which caught the eye too much). 8x8 frames, centred on pixel (3, 3):
    0 a tiny spark, 1 a small four-pointed one, 2 the biggest, with short diagonal rays. The game shows 0, 1, 2, 1, 0:
    a sparkle that comes and fades, white with pale gold tips, so it reads on the red doormat.
    3-5: the same in gold, for the things in town you can press A on (decision 0072): it reads on snow and snowmen
    too, and you can't mistake it for a snowflake."""
    frames = []
    for size, ray, tip in [(size, *cols) for cols in ((WHITE, ANTLER), (GOLD, GOLD_D)) for size in range(3)]:
        c = Canvas(8, 8)
        arm = size + 1 if size < 2 else 3
        for d in range(1, arm + 1):
            col = tip if d == arm else ray
            for (dx, dy) in ((0, -d), (0, d), (-d, 0), (d, 0)):
                c.set(3 + dx, 3 + dy, col)
        if size == 2:
            for (dx, dy) in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
                c.set(3 + dx, 3 + dy, tip)
        c.set(3, 3, WHITE)
        frames.append(c)
    save("world_door_glint", sheet(frames), 8)


# ----------------------------------------------------------------------------- dev overlay markers
def markers():
    """Small 8x8 markers for the dev ROM's map overlay (world_map.cpp). Same shared palette, so no new slot."""
    def frame(rows, legend):
        c = Canvas(8, 8)
        c.ascii(0, 0, rows, legend)
        return c

    solid = frame(["XX....XX", "XXX..XXX", ".XXXXXX.", "..XXXX..", "..XXXX..", ".XXXXXX.", "XXX..XXX", "XX....XX"],
                  {"X": RED})
    door = frame(["oooooooo", "oGGGGGGo", "oG....Go", "oG....Go", "oG....Go", "oG....Go", "oGGGGGGo", "oooooooo"],
                 {"o": OUTL, "G": GREEN})
    npc = frame(["..oooo..", ".oPPPPo.", "oPP..PPo", "oP....Po", "oP....Po", "oPP..PPo", ".oPPPPo.", "..oooo.."],
                {"o": OUTL, "P": PINK})
    guide = frame(["...oo...", "..oYYo..", ".oYYYYo.", "oYYWWYYo", "oYYWWYYo", ".oYYYYo.", "..oYYo..", "...oo..."],
                  {"o": OUTL, "Y": GOLD, "W": WHITE})
    present = frame(["..oooo..", "..oYYo..", "oooYYooo", "oYYYYYYo", "oYYYYYYo", "oooYYooo", "..oYYo..", "..oooo.."],
                    {"o": OUTL, "Y": GOLD_D})
    corner = frame(["oY......", "oY......", "oY......", "oY......", "oY......", "oY......", "oYYYYYYY", "oooooooo"],
                   {"o": OUTL, "Y": GOLD})
    save("world_markers", sheet([solid, door, npc, guide, present, corner]), 8)


# Lillian's cats on the map (living town, decision 0039), our own pixel art: PEPPER, a fat white cat with grey and orange
# calico patches, and BEGONIA, a short-haired tortoiseshell tabby (decision 0049, from her photo: tan tabby with
# dark brown broken stripes and blended caramel patches, sleepy half-lidded green eyes, pink ears, a white chin and
# white front toes; she sits as a "loaf", paws tucked, head turned right and tipped down). 16x16, in the shared world palette, feet on row 14 (outline on 15)
# like the presents, so a cat stands on the bottom of its cell. Per cat: 0 sitting (facing you), 1-2 walking (facing
# right; flip for left), 3 grooming (a paw up to its face), 4 asleep (curled up), 5 sitting with its eyes shut (purring).
# Letters: b fur, s fur shade, p q patches / stripes, w light (muzzle, chest), e eye, l eyelid, k shut eye, n nose.
CAT_LEGENDS = {
    "pepper": {"b": WHITE, "s": SNOW_D, "p": GREY, "q": GOLD_D, "w": WHITE, "e": OUTL, "k": OUTL, "n": PINK},
    "begonia": {"b": GREY, "s": BODY_D, "p": MANE, "q": BODY, "w": WHITE, "e": OUTL, "l": GREY, "k": OUTL,
                "n": BODY},
}
CAT_ART = {
    "pepper": {
        "sit": ["....q.....p.....", "....qq...pp.....", "...qqqbbbppp....", "...bebbbbbeb....", "...bbbwnwbbb....",
                "....bbbbbbb.....", "...ppbbbbbbpp...", "..pppbbbbbbppp..", "..ppbbbbbbbbpp..", "..sbbbbbbbbbbsp.",
                "...bbb.bb.bbbpp."],
        "walk_a": ["..........p..q..", "..........ppqq..", ".p........bbbeb.", ".p.......bbbwwn.", "..ppppppppbbbb..",
                   "..ppppppbbbbbb..", "..sbbbbbbbbbbb..", "..sbbbbbbbbbbs..", ".bb..b....b..bb."],
        "walk_b": ["..........p..q..", "..........ppqq..", "..p.......bbbeb.", ".p.......bbbwwn.", "..ppppppppbbbb..",
                   "..ppppppbbbbbb..", "..sbbbbbbbbbbb..", "..sbbbbbbbbbbs..", "...bb.....bb...."],
        "groom": ["..........p..q..", "..........ppqq..", "..........bbbkb.", "...pppp...bbbwn.", "..pppppp.bbbbww.",
                  "..pppppbbbbbbww.", "..sbbbbbbbbbbb..", "..sbbbbbbbbbbb..", ".pp.bbb...bbb..."],
        "sleep": ["..........p.q...", "....pppp..ppqq..", "...pppppppbbbbb.", "..ppppppbbbkbkb.", "..pbbbbbbbbbwnb.",
                  "..sbbbbbbbbbbbb.", "...ppppppppppb.."],
        "purr": ["....q.....p.....", "....qq...pp.....", "...qqqbbbppp....", "...bkkbbbkkb....", "...bbbwnwbbb....",
                 "....bbbbbbb.....", "...ppbbbbbbpp...", "..pppbbbbbbppp..", "..ppbbbbbbbbpp..", "..sbbbbbbbbbbsp.",
                 "...bbb.bb.bbbpp."],
    },
    "begonia": {
        "sit": [".........b...b..", "........bnb.bnb.", "...sbbbbpbpbpbs.", "..bpbbpblbbblbb.", ".spbqqpbebbbeb..", ".bpbqqbpbbnbbp..", ".ppbbpbbpbwbp...", ".bbbpbbbbbbbb...", ".ppbpbswwbww...."],
        "walk_a": [".........b..b...", ".........bnbnb..", ".p......bpbplb..", ".b......bbbbebn.", ".p......pbbbbw..", "..bpbbpbbqqbb...", "..pbqqbpbqbbb...", "..sbbbsbbbbbs...", "..p.s....p.p....", ".s...s..w...w..."],
        "walk_b": [".........b..b...", ".........bnbnb..", "..p.....bpbplb..", ".b......bbbbebn.", "..p.....pbbbbw..", "..bpbbpbbqqbb...", "..pbqqbpbqbbb...", "..sbbbsbbbbbs...", "...ps....pp.....", "...ss....ww....."],
        "groom": [".........b..b...", ".........bnbnb..", "........bpbpbb..", "........bbbblbn.", "..bpbb..pbbbbw..", "..pbqqbpbbbbw...", "..bpqbpbqbbbb...", "..sbbbsbbbbbs...", ".pb.ps...pw....."],
        "sleep": ["..........b..b..", "....bpbb..bnbnb.", "...bpqqbpbbpbpb.", "..pbqqpbbbblblb.", "..bpbbbpbbbbnbb.", "..sbpbbpbbpbwb..", "...pbpbpbpbww..."],
        "purr": [".........b...b..", "........bnb.bnb.", "...sbbbbpbpbpbs.", "..bpbbpbbbbbbbb.", ".spbqqpblbbblb..", ".bpbqqbpbbnbbp..", ".ppbbpbbpbwbp...", ".bbbpbbbbbbbb...", ".ppbpbswwbww...."],
    },
}
CAT_POSES = ("sit", "walk_a", "walk_b", "groom", "sleep", "purr")
# Frames 12-13: Pepper and Begonia sitting up, side on, staring at the fishing hole
# (decision 0075: there when you're Billy). Facing right, like the walk.
CAT_ART["pepper"]["hole"] = [
    "..........p..q..", "..........ppqq..", ".........pbbbeb.", ".........bbbwwn.", "........bbbbbb..", ".......ppbbbbb..",
    "......pppbbbbb..", ".....ppppbbbbb..", "....pppbbbbbbb..", "....sbbbbbbbbb..", ".pp.sbbbbbbsbb..", "..ppsbbbbb.bbb.."]
CAT_ART["begonia"]["hole"] = [
    ".........b..b...", ".........bnbnb..", "........bpbplb..", "........bbbbebn.", "........pbbbbw..", ".......bpbbbw...",
    "......bqqbpbb...", ".....pbqqbbbb...", "....bpbbpbbbb...", "....sbpbbpbbb...", ".p..bbbpbbbpb...", "..pbsbbpb.www..."]

# Frames 14-16: Begonia getting her butt patted (decision 0079): front down, butt and tail up, a wiggle (14-15), and 16 the
# hand's on it (her butt gives a little).
BUTT_POSES = ("butt_a", "butt_b", "butt_c")
CAT_ART["begonia"]["butt_a"] = [
    "....pb..........", ".....b..........", ".....pb.........", ".....bb.........", "..bbpbb.........", ".bpbbpbb........",
    ".bbpqqbb........", ".sbbqqpbbb..b...", ".sbpbbbpbbbnbnb.", "..bbpbbbbpbpbpb.", "..pb.bbbbbblblb.", "..bb..bbqqbbbbbn",
    "..pb..wwwwbbbw.."]
CAT_ART["begonia"]["butt_b"] = [
    "......bp........", "......b.........", ".....pb.........", ".....bb.........", "...bbpbb........", "..bpbbpbb.......",
    "..bbpqqbb.......", "..sbbqqpbb..b...", "..sbpbbbpbbnbnb.", "..bbpbbbbpbpbpb.", "..pb.bbbbbblblb.", "..bb..bbqqbbbbbn",
    "..pb..wwwwbbbw.."]
CAT_ART["begonia"]["butt_c"] = [
    "....pb..........", ".....b..........", ".....pb.........", "...bbbb.........", ".bpbbpbb........", ".bbpqqbbb.......",
    ".sbbqqpbbb..b...", ".sbpbbbpbbbnbnb.", "..bbpbbbbpbpbpb.", "..pb.bbbbbblblb.", "..bb..bbqqbbbbbn", "..pb..wwwwbbbw.."]


def cat_frame(name, pose):
    rows = CAT_ART[name][pose]
    c = Canvas(16, 16)
    c.ascii(0, 15 - len(rows), rows, CAT_LEGENDS[name])     # (the last row is row 14: the feet)
    add_outline(c)
    return c


# EASTON (decision 0073, redrawn bigger in 0079), the family's black cat, our own pixel art: a sturdy round black cat (the
# outline colour, so he has no outline of his own) with a big round head, plain white eyes, a white spot on his chest and
# a white patch on his belly, short thick legs and a soft thick tail. 32x32 so he can be a bit bigger than the other two;
# his feet are on row 23, so his sprite is placed exactly like their 16x16 ones (feet 8 px under the middle).
# Frames: 0 sitting, 1-2 walking, 3 sitting tall and staring at nothing, 4 asleep in a ball, 5 sitting with his eyes
# shut, 6-7 flopped over (belly and paws up), 8-9 eating his grass (front paws on the pot's rim, mouth in the blades; then tugging one), 10 sniffing, 11 headbutt, 12 hiss,
# 13 bite. All but 0 and 5 face right. Letters: k coat, m soft dark line, z shut eye, w white, t nose, tongue, toe beans.
EASTON_LEGEND = {"k": OUTL, "g": GREEN, "m": MANE, "z": SNOW_D, "w": WHITE, "t": PINK}
EASTON_ART = {
    "sit": """
......k.......k.......
......kk.....kk.......
......kkkkkkkkk.......
......kkkkkkkkk.......
......kkwkkkwkk.......
......kkwkkkwkk.......
......kkkktkkkk.......
.......kkkkkkk........
........kkkkk.........
.......kkkkkkk........
......kkkwwwkkk...k...
......kkkkwkkkk...kk..
.....kkkkkkkkkkk...kk.
.....kkkkkkkkkkk..kkk.
.....kkkkmkmkkkkkkkk..
......kkkkkkkkkkkkk...
""",
    "walk_a": """
.............k....k...
.kk..........kk..kk...
kkkk.........kkkkkkk..
kkk.........kkkkkkkkk.
kkk.........kkkkkwwkk.
kkkk........kkkkkwkkkk
.kkkkkkkkkkkkkkkkkkktk
..kkkkkkkkkkkkkkkkkkk.
..kkkkkkkkkkkkkkkkk...
..kkkkkkkkkkkkkwwk....
..kkkkkkkkkkkkkwkk....
..kkkkkkkkkkkkkkk.....
..kkkkkk...kkkkkk.....
.kkk.kkk..kkk.kkk.....
""",
    "walk_b": """
.............k....k...
kkk..........kk..kk...
kkkk.........kkkkkkk..
.kkk........kkkkkkkkk.
.kkk........kkkkkwwkk.
.kkk........kkkkkwkkkk
.kkkkkkkkkkkkkkkkkkktk
..kkkkkkkkkkkkkkkkkkk.
..kkkkkkkkkkkkkkkkk...
..kkkkkkkkkkkkkwwk....
..kkkkkkkkkkkkkwkk....
..kkkkkkkkkkkkkkk.....
...kkkkk....kkkk......
...kkkkk....kkkk......
""",
    "stare": """
...........k....k.....
...........kk..kk.....
...........kkkkkkk....
..........kkkkkkkkk...
..........kkkkkwwkk...
..........kkkkkwkkkk..
..........kkkkkkkktk..
...........kkkkkkkk...
...........kkkkkk.....
.........kkkkkwwk.....
........kkkkkkwwk.....
.......kkkkkkkwkk.....
.kk...kkkkkkkkkkk.....
.kkk.kkkkkkkkkkkk.....
..kkkkkkkkkkmkkkk.....
...kkkkkkkkkmkkkk.....
....kkkkkkkkkkkkkk....
""",
    "sleep": """
............k....k....
....kkkkkk..kk..kk....
..kkkkkkkkkkkkkkkkk...
.kkkkkkkkkkkkkkkkkkk..
.kkkkkkkkkkkkkkkkkkk..
kkkkkkkkkkkkzzkkkzzk..
kkkkkkkkkkkkkkkkkkkk..
kkkkkkkkkkkkkkktkkk...
kkkkmmmmmmkkkkkkkkk...
.kkkkkkkkkkkkkkkkk....
..kkkkkkkkkkkkkkk.....
""",
    "purr": """
......k.......k.......
......kk.....kk.......
......kkkkkkkkk.......
......kkkkkkkkk.......
......kkkkkkkkk.......
......kzzkkkzzk.......
......kkkktkkkk.......
.......kkkkkkk........
........kkkkk.........
.......kkkkkkk........
......kkkwwwkkk...k...
......kkkkwkkkk...kk..
.....kkkkkkkkkkk...kk.
.....kkkkkkkkkkk..kkk.
.....kkkkmkmkkkkkkkk..
......kkkkkkkkkkkkk...
""",
    "flop_a": """
................k.....k.
......kk...kk...kk...kk.
......kkk..kkk..kkkkkkk.
.......kk...kk.kkkkkkkkk
.....kkkkkkkkkkkkwkkkwkk
...kkkkwwwwwwkkkkwkkkwkk
..kkkkwwwwwwwwkkkkktkkkk
kkkkkkwwwwwwwwkkkkkkkkk.
kkkkkkkwwwwwwkkkkkkkkk..
.kkkkkkkkkkkkkkkkkk.....
""",
    "flop_b": """
................k.....k.
.....kk......kk.kk...kk.
.....kkk....kkk.kkkkkkk.
......kkk...kk.kkkkkkkkk
.....kkkkkkkkkkkkwkkkwkk
...kkkkwwwwwwkkkkwkkkwkk
kkkkkkwwwwwwwwkkkkktkkkk
kkkkkkwwwwwwwwkkkkkkkkk.
..kkkkkwwwwwwkkkkkkkkk..
..kkkkkkkkkkkkkkkkk.....
""",
    "nibble_a": """
...............k....k......
...............kk..kk......
...............kkkkkk......
..............kkkkkkkkk....
..............kkkkkkkkkk...
..............kkkkkzzkkk...
..............kkkkkkkkkkk..
..............kkkkkkkkkktk.
...........kkkkkkkkkkkkkk..
.........kkkkkkkkkkkkkk....
.......kkkkkkkkkkkwk.......
.kk...kkkkkkkkkkkkkkkkkk...
kkk..kkkkkkkkkkkkkkkkkkk...
kk...kkkkkkkkkkkk..........
kkk.kkkkkkkkkkkk...........
.kkkkkkkkkkkkkk............
..kkkkkkkkkkkkk............
...kkkkkkkkkkk.............
...kkkkk.kkkkkk............
""",
    "nibble_b": """
..............k....k.......
..............kk..kk.......
..............kkkkkk.......
.............kkkkkkkkk.....
.............kkkkkkkkkk....
.............kkkkkzzkkk....
.............kkkkkkkkkkk...
.............kkkkkkkkkktkg.
............kkkkkkkkkkkkg..
...........kkkkkkkkkkkk.g..
.........kkkkkkkkkkk.......
.......kkkkkkkkkkkwk.......
......kkkkkkkkkkkkkkkkkk...
kk...kkkkkkkkkkkkkkkkkkk...
kkk..kkkkkkkkkkkk..........
.kk.kkkkkkkkkkkk...........
.kkkkkkkkkkkkkk............
..kkkkkkkkkkkkk............
...kkkkkkkkkkk.............
...kkkkk.kkkkkk............
""",
    "sniff": """
.kk...................
kkkk..........k....k..
kkk...........kk..kk..
kkk...........kkkkkkk.
kkkkkkkkkkkk.kkkkkkkk.
.kkkkkkkkkkkkkkkkkwwkk
..kkkkkkkkkkkkkkkkwkkk
..kkkkkkkkkkkkkkkkkktk
..kkkkkkkkkkkkkkkkkkk.
..kkkkkkkkkkkkwwkk....
..kkkkkkkkkkkkkwk.....
..kkkkk....kkkkk......
..kkkkkk...kkkkkk.....
""",
    "butt": """
..kk..................
.kkkk.................
.kkk..................
.kkk.........k....k...
.kkkkkkkkkk..kk..kk...
..kkkkkkkkkkkkkkkkkkk.
...kkkkkkkkkkkkkkkkkkk
...kkkkkkkkkkkkkkkkkkk
...kkkkkkkkkkkkkkzzzkk
...kkkkkkkkkkkkkkkkkkk
...kkkkkkkkkkkkkkkkkk.
...kkkkk...kkkkk......
..kkkkkk..kkkkkk......
""",
    "hiss": """
.kkk..................
kkkkk...kkkkk.........
kkkkk.kkkkkkkkk.......
.kkkkkkkkkkkkkkk......
..kkkkkkkkkkkkkkkkkkkk
..kkkkkkkkkkkkkkkkkkkk
..kkkkkkkkkkkwkkkkkwkk
..kkkkkkkkkkkwwkkkwwkk
..kkkkkkkkkkkkkkkkkkkk
..kkkkkkkkkkkkwttttwkk
..kkkkk..kkkkkkttttkk.
..kkkk...kkkk.kkkkkk..
..kkkk...kkkk.........
.kkkkk...kkkkk........
""",
    "bite": """
............k.....k...
............kk...kk...
...........kkkkkkkkk..
...........kkkkkwwkkk.
kk...kkkkkkkkkkkwkkkkk
kkk.kkkkkkkkkkkkkkkktk
kkkkkkkkkkkkkkkkkwttwk
.kkkkkkkkkkkkkkkkttt..
..kkkkkkkkwwkkkkkttww.
..kkkkkkkkkwkkkkkkkkk.
.kkkkkkkkkkkkkkk......
.kkkk.....kkkkkkk.....
kkkk..........kkk.....
""",
}


def easton_frame(pose):
    rows = EASTON_ART[pose].split()
    c = Canvas(32, 32)
    c.ascii(5, 24 - len(rows), rows, EASTON_LEGEND)
    return c


def cats():
    frames = [cat_frame(name, pose) for name in ("pepper", "begonia") for pose in CAT_POSES]
    frames += [cat_frame(name, "hole") for name in ("pepper", "begonia")]
    frames += [cat_frame("begonia", pose) for pose in BUTT_POSES]
    save("world_cats", sheet(frames), 16)
    save("world_easton", sheet([easton_frame(pose) for pose in EASTON_ART]), 32)


def main():
    os.makedirs(OUT, exist_ok=True)
    prints()
    save("world_horse", sheet([horse(i) for i in range(5)] + [horse(i, bells=True) for i in range(5)]), 32)
    save("world_reindeer", sheet([reindeer(i) for i in range(3)]), 32)
    fx()
    save("world_trophy", trophy(), 16)
    ornaments()
    door_glints()
    cats()
    markers()


if __name__ == "__main__":
    main()
