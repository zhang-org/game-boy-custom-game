"""Generates the little animated things on the town map (sprites, not part of the map picture):

  world_prints.bmp    snow footprints (8x8, 4 frames)
                        0 tall fresh, 1 wide fresh, 2 tall faded, 3 wide faded
  world_horse.bmp     the horse in the paddock (32x32, 3 frames)
                        0 head up, 1 eating, 2 chewing
  world_reindeer.bmp  the reindeer outside the Roost (32x32, 3 frames)
                        0 looking, 1 eating snow, 2 ear flick
  world_fx.bmp        small effects (16x16, 27 frames)
                        0 apple, 1 heart, 2 "!" speech bubble, 3 snowball in flight, 4 snowball splat,
                        5-6 retired (the old golden present; nothing shows them), 7 snowman top hat,
                        8 snowman red scarf, 9 snowman earmuffs, 10 reindeer red glowing nose, 11 "..." thinking
                        bubble, 12-14 chimney smoke, 15 the igloo fishing rod,
                        16-20 the 5 hidden presents (one per world_present_spots entry, each its own colour and
                        size), 21-25 the same presents glinting, 26 Billy's King bait (a golden lure)
  world_ornaments.bmp Christmas tree ornaments and stars (16x16, 24 frames)
                        frame = game_id * 3 + (tier - 1), tier 1 bronze, 2 silver, 3 gold (game ids: sb_games.h)
                          0 Jingle Flap (reindeer head), 1 Ping Pong (paddle), 2 Sled Dash (sled),
                          3 Star Climb at the Toy Workshop (stacked presents), 4 Ice Fishing (fish), 5 Show Jumping (horseshoe),
                          6 Snowball Fight (pile of snowballs)
                        21 tree-top star, 22 golden star, 23 sparkle (flash it on gold ornaments / the golden star)
  world_doors.bmp     a marker at every game's door (16x16, 7 frames, frame = game id, sb_games.h): a round white
                        badge with a gold rim and a little point at the bottom, the game's picture in it, bobbing
                        gently over the door (world_map.cpp; stage 4, decision 0026: the signs are gone)
                          0 Jingle Flap (reindeer head), 1 Ping Pong (paddle and ball), 2 Sled Dash (sled),
                          3 Star Climb (star), 4 Ice Fishing (fish), 5 Show Jumping (horseshoe),
                          6 Snowball Fight (snowball)
  world_markers.bmp   dev ROM map overlay markers (8x8, 6 frames; only snowberry_dev.gba shows them)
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
# reindeer now uses the horse's darker browns, and highlights use WHITE.
OUTL = rgb("#283048")
BODY, BODY_D, BODY_L = rgb("#b88060"), rgb("#8a5a3a"), rgb("#d8a880")   # horse browns, also reindeer + bronze
MANE, WHITE, BLACK = rgb("#583820"), rgb("#f8f8f8"), rgb("#303038")
GREY, ANTLER = rgb("#7080a0"), rgb("#f0e0a8")                            # silver shade; antlers + pale star
RED, GREEN, PINK = rgb("#e83838"), rgb("#50a850"), rgb("#f060a0")
GOLD, GOLD_D = rgb("#f8d030"), rgb("#c88818")
SNOW_D = rgb("#a0b4dc")
PALETTE = [OUTL, BODY, BODY_D, BODY_L, MANE, WHITE, BLACK, GREY, ANTLER, RED, GREEN, PINK, GOLD, GOLD_D, SNOW_D]
assert len(PALETTE) <= 15 and len(set(PALETTE)) == len(PALETTE)
# aliases (the same colours under the names the drawing code below uses)
DEER, DEER_D, DEER_L = BODY_D, MANE, BODY
NOSE, GRASS, LEAF, SNOW_S, RED_D = RED, GREEN, GREEN, WHITE, OUTL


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
    save("world_prints", sheet(frames), 8)


# ----------------------------------------------------------------------------- the horse
def horse(frame):
    c = Canvas(32, 32)
    # tail
    line(c, 4, 12, 2, 20, 2, MANE)
    line(c, 3, 14, 3, 22, 2, MANE)
    # back legs and front legs (behind the body slightly darker)
    for x, col in ((7, BODY_D), (10, BODY), (18, BODY_D), (21, BODY)):
        c.rect(x, 20, 3, 9, col)
        c.rect(x, 28, 3, 2, BLACK)
    # body
    c.ellipse(14, 17, 10, 6.5, BODY)
    c.ellipse(14, 19, 8, 3.5, BODY_L)
    c.hline(8, 20, 22, BODY_D)
    # saddle blanket
    c.rect(11, 12, 6, 4, RED)
    c.hline(11, 16, 15, RED_D)
    # neck + head
    if frame == 0:            # head up
        line(c, 21, 14, 25, 8, 5, BODY)
        line(c, 20, 12, 24, 6, 2, MANE)
        c.rect(24, 4, 6, 5, BODY)
        c.rect(28, 7, 3, 4, BODY_L)
        c.rect(24, 2, 2, 3, BODY_D)
        c.set(27, 5, BLACK)
        c.rect(26, 4, 2, 1, WHITE)
    elif frame == 1:          # head down, eating
        line(c, 21, 14, 25, 20, 5, BODY)
        line(c, 20, 13, 23, 19, 2, MANE)
        c.rect(23, 20, 6, 5, BODY)
        c.rect(27, 23, 3, 4, BODY_L)
        c.rect(23, 19, 2, 2, BODY_D)
        c.set(26, 22, BLACK)
        for gx in (26, 28, 30):
            c.rect(gx, 27, 1, 3, GRASS)
    else:                     # head half down, chewing
        line(c, 21, 14, 25, 15, 5, BODY)
        line(c, 20, 12, 24, 13, 2, MANE)
        c.rect(24, 13, 6, 5, BODY)
        c.rect(28, 16, 3, 4, BODY_L)
        c.rect(24, 11, 2, 3, BODY_D)
        c.set(27, 15, BLACK)
        c.rect(28, 20, 1, 3, GRASS)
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

    # Chimney smoke (world_map.cpp): a puff that grows and fades as it rises, 3 frames. Fresh smoke is grey and
    # dense, then it turns paler and thins out into the white of the snow behind the roofs.
    def puff(r, body, shade, edge, holes=()):
        c = Canvas(16, 16)
        blobs = ((0, -0.25, 0.8), (-0.55, 0.3, 0.62), (0.55, 0.3, 0.66))      # three round lumps
        for (dx, dy, k) in blobs:
            c.ellipse(8 + dx * r, 8 + dy * r, r * k + 0.6, r * k + 0.6, body)
        for y in range(15, -1, -1):            # shade the underside of each lump
            for x in range(16):
                if c.get(x, y) == body and c.get(x, y + 1) is None and c.get(x + 1, y) is not None:
                    c.set(x, y, shade)
        for (x, y) in holes:                   # thinning out: gaps in the cloud
            c.set(x, y, None)
        add_outline(c, edge)
        return c
    smoke = [puff(3.2, SNOW_D, GREY, GREY), puff(4.4, WHITE, SNOW_D, SNOW_D),
             puff(5.6, WHITE, WHITE, SNOW_D, ((6, 9), (7, 9), (10, 7), (9, 11), (4, 7), (11, 10), (8, 4), (12, 8)))]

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

    # The 5 hidden presents (decision 0022): each its own colour and size, so the pile under the tree is a real
    # pile. Index = world_present_spots order = the slot under the tree (TREE_PRESENT_SLOTS: 0-1 the back row, so
    # the big ones; 2 the middle; 3-4 the front row, the small ones). The box sits on row 14 (outline on row 15), so
    # a present stands on the bottom of its cell like the old golden one.
    #        w   h  lid  box     shade   ribbon  bow     dots/stripes
    PRESENTS = ((12, 10, 3, RED,   PINK,   GREEN,  GREEN,  None),       # 0 tall red, green ribbon
                (14, 6, 2, GREY,   SNOW_D, WHITE,  WHITE,  None),       # 1 long flat blue, white ribbon
                (10, 7, 2, GREEN,  GREEN,  RED,    GOLD,   None),       # 2 green, red ribbon, gold bow
                (8, 5, 2, PINK,    PINK,   WHITE,  RED,    None),       # 3 small pink, white ribbon
                (9, 6, 2, WHITE,   SNOW_D, GREEN,  RED,    RED))        # 4 white with red stripes (candy cane)

    def new_present(spec, glint):
        w, h, lid, box, shade, ribbon, bow, stripes = spec
        c = Canvas(16, 16)
        x0 = 8 - (w + 1) // 2 + (0 if w % 2 == 0 else 1)
        y_bot = 14
        y0 = y_bot - h + 1                     # top of the box (the lid is the top `lid` rows, 1 px wider)
        c.rect(x0, y0, w, h, box)
        if stripes:                            # diagonal candy stripes
            for y in range(y0, y_bot + 1):
                for x in range(x0, x0 + w):
                    if (x + y) % 4 < 2:
                        c.set(x, y, stripes)
        c.hline(x0, x0 + w - 1, y_bot, shade if shade != box else BODY_D if box == GREEN else shade)
        c.rect(x0 - 1, y0, w + 2, lid, box)    # the lid overhangs by 1 px
        if stripes:
            for x in range(x0 - 1, x0 + w + 1):
                if (x + y0) % 4 < 2:
                    c.set(x, y0, stripes)
        c.hline(x0 - 1, x0 + w, y0 + lid - 1, shade if shade != box else OUTL)
        mid = x0 + w // 2 - 1
        c.rect(mid, y0, 2, h, ribbon)          # the ribbon down the front ...
        # ... and its bow on the lid: two loops and a knot (a smaller bow on the small boxes)
        loops = ["BB..BB", "B.BB.B", ".BBBB."] if w >= 10 else ["B..B", "BBBB"]
        bx = mid + 1 - len(loops[0]) // 2
        c.ascii(bx, y0 - len(loops), loops, {"B": bow})
        c.set(x0, y0 + lid, WHITE)             # a shine on the box
        if glint:
            c.set(x0 - 1, y0, WHITE); c.set(x0, y0, WHITE); c.set(x0, y0 + lid + 1, WHITE)
        add_outline(c)
        if glint:                              # a twinkle by the lid's right corner, outside the outline
            tx, ty = min(13, x0 + w + 1), max(2, y0 - 3)
            for (dx, dy) in ((0, -2), (0, -1), (0, 1), (0, 2), (-2, 0), (-1, 0), (1, 0), (2, 0)):
                if 0 <= tx + dx < 16 and 0 <= ty + dy < 16 and c.get(tx + dx, ty + dy) is None:
                    c.set(tx + dx, ty + dy, GOLD_D if abs(dx) + abs(dy) == 2 else GOLD)
            c.set(tx, ty, WHITE)
        return c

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
    frames += [new_present(p, False) for p in PRESENTS]     # 16-20: the hidden presents
    frames += [new_present(p, True) for p in PRESENTS]      # 21-25: ... glinting
    frames += [bait]                                        # 26: the King bait
    save("world_fx", sheet(frames), 16)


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
    [  # 2 Sled Dash: a sled with an upturned runner
        "........",
        "......#.",
        ".rrrrr.#",
        ".rrrrr.#",
        "..#..#.#",
        "#######.",
        "........",
        "........",
    ],
    [  # 3 Star Climb (the Toy Workshop; was Gift Tower): two stacked presents with ribbons
        "..#ww#..",
        "..#rr#..",
        "..#rr#..",
        ".######.",
        ".##rr##.",
        ".rrrrrr.",
        ".##rr##.",
        ".######.",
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
    [  # 5 Show Jumping: a lucky horseshoe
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


# ----------------------------------------------------------------------------- game door markers
# 9x9 pictures for the door badges (our own drawings). Legend below in door_badge().
DOOR_ICONS = [
    [  # 0 Jingle Flap: a reindeer's head, antlers and a red nose
        "a.a...a.a",
        ".aa...aa.",
        "..a...a..",
        "..bbbbb..",
        ".bwkbwkb.",
        "..bbbbb..",
        "..bBBBb..",
        "...BBB...",
        "....r....",
    ],
    [  # 1 Ping Pong: a red paddle with a wooden handle, and a ball
        ".rrrr...w",
        "rrrrrr...",
        "rrRrrr...",
        "rrrrrr...",
        ".rrrr....",
        "..ddb....",
        "...bd....",
        "....bd...",
        ".....d...",
    ],
    [  # 2 Sled Dash: a red sled on runners curling up at the front
        ".........",
        ".........",
        "..rrrrr..",
        ".rrRRRrr.",
        ".rrrrrrr.",
        "..k...k.k",
        "kkkkkkkk.",
        ".........",
        ".........",
    ],
    [  # 3 Star Climb: a gold star
        "....g....",
        "....g....",
        "...ggg...",
        "gggggGggg",
        ".ggggGgg.",
        "..gggGg..",
        "..ggGGG..",
        ".gGG.GGg.",
        ".g.....G.",
    ],
    [  # 4 Ice Fishing: a fish
        ".........",
        "..sss...s",
        ".sssss.ss",
        "sksssssss",
        "sssssss.s",
        ".lllll..l",
        "..lll....",
        ".........",
        ".........",
    ],
    [  # 5 Show Jumping: a lucky horseshoe, open end up
        ".gg...gg.",
        ".gG...Gg.",
        "gGk...kGg",
        "gG.....Gg",
        "gGk...kGg",
        "gGG...GGg",
        ".gGG.GGg.",
        "..gGGGg..",
        "...ggg...",
    ],
    [  # 6 Snowball Fight: a snowball flying, shaded so it reads on the white badge
        ".........",
        "....sss..",
        "...swwws.",
        "ll.swwwls",
        "..swwwlls",
        "ll.swllls",
        "...sllls.",
        "....sss..",
        ".........",
    ],
]


def door_badge(game):
    """A game door's marker: a round white badge with a red rim and a short point underneath (it points down at
    the door), the game's picture inside, outlined so it reads on snow, roofs and walls alike."""
    c = Canvas(16, 16)
    cx, cy, r = 8, 7, 6.9
    for y in range(16):
        for x in range(16):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if d <= r:
                c.set(x, y, RED if d > r - 1.1 else WHITE)
    for i, row in enumerate(("..rrrrr..", "...rrr...", "....r....")):  # the point under the badge
        for j, ch in enumerate(row):
            if ch != "." and c.get(4 + j, 12 + i) is None:
                c.set(4 + j, 12 + i, RED)
    legend = {"a": ANTLER, "b": BODY, "B": BODY_D, "w": WHITE, "W": WHITE, "k": OUTL, "r": RED, "R": PINK,
              "d": MANE, "g": GOLD, "G": GOLD_D, "s": GREY, "l": SNOW_D}
    for iy, row in enumerate(DOOR_ICONS[game]):
        for ix, ch in enumerate(row):
            if ch != ".":
                c.set(4 + ix, 3 + iy, legend[ch])
    add_outline(c)
    return c


def doors():
    save("world_doors", sheet([door_badge(g) for g in range(7)]), 16)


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


def main():
    os.makedirs(OUT, exist_ok=True)
    prints()
    save("world_horse", sheet([horse(i) for i in range(3)]), 32)
    save("world_reindeer", sheet([reindeer(i) for i in range(3)]), 32)
    fx()
    ornaments()
    doors()
    markers()


if __name__ == "__main__":
    main()
