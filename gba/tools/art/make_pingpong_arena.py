"""Generates Ma Long's arena for Ping Pong (decision 0059) in gba/graphics/pingpong/.

    python3 tools/art/make_pingpong_arena.py [preview_dir]

Background (256x256, only the top-left 240x160 is on screen; created at (8, 48) like the hall):
  pingpong_arena   a big championship hall, the way it looks on TV: a dark arena with floodlights on a truss,
                   packed far stands, a "CHRISTMAS PARK GAMES" banner with our own emblem (five snowflakes; no real
                   logo), blue barrier boards round a red court, two side stands where the family watches,
                   and the broadcast graphics (the names bar at the top, a LIVE bug, the score panel).
                                                                              (BG priority 3)
  The table is the hall's (pingpong_table, BG priority 2): same geometry, same physics.
Sprites (drawn only with colours of the small ping pong sprites' shared palette, so they cost no sprite palette):
  pingpong_tally   8x8, 2 frames: a red light, on / dim. The LIVE bug's dot.
  pingpong_tvcam   32x32: the TV camera on its tripod in the bottom-right corner, its red tally light on (decision
                   0108). A sprite, so the family member who films stands behind it.

Keep in sync with src/games/pingpong.cpp:
  NAMES_X0..NAMES_X1        the names bar: NAME_BOARD_WIDTH (110 px) fits inside, like the hall's plaque
  STEP_TOPS / STAND_*       ARENA_SPOTS: each spectator's feet are on a step of a side stand
  FLASH_AREA                ARENA_FLASH_AREA: camera flashes go off in the far stands
  LIVE_POS / CAM_POS        ARENA_LIVE_POS, ARENA_CAMERA_POS: the LIVE dot, the TV camera (centres)
  SB_X0 / SB_Y0             the score cards are exactly where the hall's are (SCORE_CARD_X / SCORE_DIGIT_Y)
"""
import os
import sys

from canvas import Canvas, rgb, save_png
import make_pingpong as pp
import make_pingpong_malong as ml

OUTLINE = pp.OUTLINE

# ---------------------------------------------------------------- layout (screen pixels)
NAMES_X0, NAMES_X1 = pp.PLAQUE_X0, pp.PLAQUE_X1     # the names bar, as wide as the hall's plaque
STAND_L = (0, 45)               # left stand, x0..x1 (the right one is its mirror image)
STAND_TOP = 46                  # the top step's top
STEP = 7                        # step height
STEP_TOPS = [STAND_TOP + STEP * i for i in range(9)]   # 46, 53, 60, ... 102
STAND_BOTTOM = STEP_TOPS[-1] + 2
FLASH_AREA = (52, 20, 188, 34)  # x0, y0, x1, y1
LIVE_POS = (9, 7)
CAM_POS = (215, 134)

# ---------------------------------------------------------------- palette
NIGHT = rgb("#101828")
NIGHT2 = rgb("#182038")
TRUSS = rgb("#485068")
TRUSS_D = rgb("#303850")
LAMP = rgb("#f8f8f8")
LAMP_GLOW = rgb("#f8f0b8")
GLOW = rgb("#283050")

SEAT = rgb("#202c48")
HEAD_A = rgb("#d8a078")
HEAD_B = rgb("#a87050")
HEAD_C = rgb("#382820")
TOP_A = rgb("#c04858")
TOP_B = rgb("#4878c0")
TOP_C = rgb("#e0d0a0")

BANNER = rgb("#203a80")
BANNER_D = rgb("#182860")
GOLD = rgb("#f8c838")
GOLD_D = rgb("#c08820")
WHITE = rgb("#f8f8f8")
SNOW_GREEN = rgb("#38a048")
SNOW_RED = rgb("#e03838")
SNOW_BLUE = rgb("#4890f0")

BOARD = rgb("#2848a8")
BOARD_L = rgb("#4868c8")
BOARD_D = rgb("#183080")

COURT = rgb("#a83830")
COURT_L = rgb("#b84838")
COURT_D = rgb("#882828")
COURT_LINE = rgb("#c86050")

STAND = rgb("#384060")
STAND_TOP_C = rgb("#58607c")
STAND_RISER = rgb("#283048")

BUG = rgb("#101838")
LIVE_RED = rgb("#e83838")

# A 3x5 pixel font for the LIVE bug and the TV camera.
TINY = {
    "E": ["###", "#..", "##.", "#..", "###"],
    "L": ["#..", "#..", "#..", "#..", "###"],
    "I": ["###", ".#.", ".#.", ".#.", "###"],
    "V": ["#.#", "#.#", "#.#", "#.#", ".#."],
    "T": ["###", ".#.", ".#.", ".#.", ".#."],
}

# The banner's letters: 5 px high, mostly 4 px wide, so the name reads at a glance.
BANNER_FONT = {
    "A": [".##.", "#..#", "####", "#..#", "#..#"],
    "C": [".###", "#...", "#...", "#...", ".###"],
    "E": ["####", "#...", "###.", "#...", "####"],
    "G": [".###", "#...", "#.##", "#..#", ".###"],
    "H": ["#..#", "#..#", "####", "#..#", "#..#"],
    "I": ["#", "#", "#", "#", "#"],
    "K": ["#..#", "#.#.", "##..", "#.#.", "#..#"],
    "M": ["#...#", "##.##", "#.#.#", "#...#", "#...#"],
    "P": ["###.", "#..#", "###.", "#...", "#..."],
    "R": ["###.", "#..#", "###.", "#.#.", "#..#"],
    "S": [".###", "#...", ".##.", "...#", "###."],
    "T": ["###", ".#.", ".#.", ".#.", ".#."],
    " ": ["...", "...", "...", "...", "..."],
}


def banner_width(text):
    return sum(len(BANNER_FONT[ch][0]) + 1 for ch in text) - 1


def banner_text(c, x, y, text, col):
    for ch in text:
        c.ascii(x, y, BANNER_FONT[ch], {"#": col})
        x += len(BANNER_FONT[ch][0]) + 1


def tiny_text(c, x, y, text, col):
    for i, ch in enumerate(text):
        c.ascii(x + i * 4, y, TINY[ch], {"#": col})


def snowflake(c, x, y, col):
    """Our emblem's snowflake: 7x7, centred on (x, y)."""
    for d in range(-3, 4):
        c.set(x + d, y, col)
        c.set(x, y + d, col)
    for d in (-2, 2):
        c.set(x + d, y + d, col)
        c.set(x + d, y - d, col)


def emblem(c, x, y):
    """Five snowflakes in a little arch: the Christmas Park Games emblem (our own design)."""
    for i, (col, dy) in enumerate(((SNOW_BLUE, 1), (GOLD, -1), (WHITE, -2), (SNOW_GREEN, -1), (SNOW_RED, 1))):
        snowflake(c, x + i * 8, y + dy, col)


# ---------------------------------------------------------------- the room
def draw_ceiling(c):
    c.rect(0, 0, 256, 48, NIGHT)
    # The lighting truss across the top, with floodlights hanging from it.
    c.hline(0, 255, 1, TRUSS)
    c.hline(0, 255, 4, TRUSS)
    for x in range(0, 256, 4):
        c.set(x, 2, TRUSS_D)
        c.set(x + 1, 3, TRUSS_D)
        c.set(x + 2, 2, TRUSS_D)
        c.set(x + 3, 3, TRUSS_D)
    for lx in range(8, 256, 32):
        c.rect(lx, 5, 8, 3, TRUSS_D)
        c.rect(lx + 1, 6, 6, 2, LAMP)
        c.hline(lx + 1, lx + 6, 8, LAMP_GLOW)
        c.hline(lx - 1, lx + 8, 9, GLOW)
        c.hline(lx + 1, lx + 6, 10, GLOW)


def draw_far_stands(c):
    """Rows of fans in the dark far stands (a pattern that repeats every 16 px, so it costs few tiles)."""
    tops = (TOP_A, TOP_B, TOP_C, TOP_B)
    heads = (HEAD_A, HEAD_B, HEAD_C, HEAD_A)
    for r, y in enumerate(range(12, 36, 4)):
        c.hline(0, 255, y + 3, SEAT)
        off = (r % 2) * 2
        for x in range(off, 256, 4):
            k = (x // 4 + r) % 4
            if (x // 4 * 3 + r) % 7 == 0:
                continue                    # an empty seat now and then
            c.set(x, y + 1, heads[k])
            c.set(x, y + 2, tops[(k + r) % 4])
            c.set(x + 1, y + 2, tops[(k + r) % 4])


def draw_banner(c):
    """The banner along the front of the far stands: the event's name and our emblem, twice."""
    y0 = 36
    c.rect(0, y0, 256, 8, BANNER)
    c.hline(0, 255, y0, GOLD)
    c.hline(0, 255, y0 + 7, BANNER_D)
    for x0 in (4, 196):
        emblem(c, x0 + 3, y0 + 4)
    # The name in two halves round a gold snowflake, centred as a whole: Ma Long's head is in front of the middle most of
    # the time, so it hides the snowflake and not the letters.
    left, right, gap = "CHRISTMAS", "PARK GAMES", 27
    x = 120 - (banner_width(left) + gap + banner_width(right)) // 2
    banner_text(c, x, y0 + 2, left, WHITE)
    x += banner_width(left)
    snowflake(c, x + gap // 2, y0 + 4, GOLD)
    banner_text(c, x + gap, y0 + 2, right, WHITE)


def draw_boards(c):
    """The blue barrier boards round the court, behind the table."""
    y0 = 44
    c.rect(STAND_L[1] + 1, y0, 240 - 2 * (STAND_L[1] + 1), 6, BOARD)
    c.hline(STAND_L[1] + 1, 239 - STAND_L[1] - 1, y0, BOARD_L)
    c.hline(STAND_L[1] + 1, 239 - STAND_L[1] - 1, y0 + 5, BOARD_D)
    for x in range(STAND_L[1] + 1, 240 - STAND_L[1] - 1, 24):
        c.vline(x, y0, y0 + 5, BOARD_D)
        c.hline(x + 4, x + 18, y0 + 2, BOARD_L)    # the boards' lettering, too small to read on TV
        c.hline(x + 6, x + 14, y0 + 3, BOARD_L)


def draw_court(c):
    """The red court floor, with a lighter band round its edge (the area lit by the floodlights)."""
    x0, x1 = STAND_L[1] + 1, 239 - STAND_L[1] - 1
    c.rect(0, 50, 256, 206, COURT_D)
    c.rect(x0, 50, x1 - x0 + 1, 206, COURT)
    for y in range(50, 256, 4):
        c.hline(x0, x1, y, COURT_L) if y % 8 == 2 else None
    c.vline(x0 + 3, 50, 159, COURT_LINE)
    c.vline(x1 - 3, 50, 159, COURT_LINE)


def draw_stand(c, x0, x1):
    """A side stand seen from the court: steps going down towards the court; the family stands on them."""
    c.rect(x0, STAND_TOP - 2, x1 - x0 + 1, STAND_BOTTOM - STAND_TOP + 3, STAND)
    for top in STEP_TOPS:
        c.hline(x0, x1, top, STAND_TOP_C)
        c.hline(x0, x1, top + 1, STAND_TOP_C)
        c.hline(x0, x1, top + STEP - 1, STAND_RISER)
        if top == STEP_TOPS[-1]:
            continue
        for sx in range(x0 + 2, x1 - 3, 8):     # folding seats (blue), every 8 px so they repeat whole tiles
            c.rect(sx, top + 2, 5, 3, BOARD)
            c.hline(sx, sx + 4, top + 2, BOARD_L)
            c.hline(sx, sx + 4, top + 5, BOARD_D)
    # a rail along the court side
    edge = x1 if x0 == 0 else x0
    c.vline(edge, STAND_TOP - 2, STAND_BOTTOM, GOLD_D)
    c.hline(x0, x1, STAND_BOTTOM + 1, OUTLINE)


def draw_live_bug(c):
    """Top left: a dark box with a red dot (a sprite: it blinks) and LIVE."""
    c.rect(1, 1, 31, 13, BUG)
    c.hline(1, 31, 13, GOLD)
    tiny_text(c, 15, 5, "LIVE", WHITE)


def draw_names_bar(c):
    """Top middle: the broadcast's names bar (the game writes "<you> vs <him>" on it)."""
    x0, x1 = NAMES_X0, NAMES_X1
    c.rect(x0, 0, x1 - x0 + 1, 18, BUG)
    c.hline(x0, x1, 17, GOLD)
    c.hline(x0, x1, 16, GOLD_D)
    c.vline(x0, 0, 17, GOLD)
    c.vline(x1, 0, 17, GOLD)
    for x in (x0 + 2, x1 - 2):          # little red tabs at the ends, like a TV score bar
        c.vline(x, 2, 13, LIVE_RED)


def draw_score_panel(c):
    """Bottom left: the score cards where the hall's are (the digit sprites go on them), on a broadcast panel."""
    x0, y0 = pp.SB_X0, pp.SB_Y0
    c.rect(x0 - 3, y0 - 5, 50, 25, BUG)
    c.hline(x0 - 3, x0 + 46, y0 - 5, GOLD)
    c.hline(x0 - 3, x0 + 46, y0 + 19, GOLD)
    c.vline(x0 - 4, y0 - 5, y0 + 19, OUTLINE)
    c.vline(x0 + 47, y0 - 5, y0 + 19, OUTLINE)
    for cx in pp.SCORE_CARDS_X:
        pp.draw_score_card(c, cx, y0)
    c.vline(x0 + 21, y0 - 2, y0 + 16, GOLD_D)   # between the two players' cards


def draw_arena():
    c = Canvas(256, 256)
    draw_ceiling(c)
    draw_far_stands(c)
    draw_banner(c)
    draw_court(c)
    draw_boards(c)
    draw_stand(c, STAND_L[0], STAND_L[1])
    draw_stand(c, 239 - STAND_L[1], 239)
    draw_live_bug(c)
    draw_names_bar(c)
    draw_score_panel(c)
    return c


def make_tally():
    shared = ml.shared_palette()
    red, dark, pink = rgb("#e83838"), rgb("#a02028"), rgb("#f88080")
    for col in (red, dark, pink, OUTLINE):
        assert col in shared, "the tally light must use the shared ping pong sprite palette"
    c = Canvas(8, 16)
    for f, (rim, core) in enumerate(((red, pink), (dark, dark))):
        y = f * 8
        c.rect(2, y + 2, 4, 4, rim)
        c.rect(3, y + 1, 2, 6, rim)
        c.rect(1, y + 3, 6, 2, rim)
        c.rect(3, y + 3, 2, 2, core)
    return c, shared


def make_tvcam():
    """The TV camera on its tripod, seen from its side, filming to the left. The eyepiece on top ends at the operator's
    eye, the body covers their chest and the pan handle ends at their hand."""
    shared = ml.shared_palette()
    body, dark, black, light = rgb("#384058"), rgb("#282030"), OUTLINE, rgb("#d0d8e8")
    red, pink = rgb("#e83838"), rgb("#f88080")
    c = Canvas(32, 32)
    # tripod
    for y in range(20, 32):
        i = (y - 20) * 2 // 3
        c.rect(14 - i, y, 2, 1, black)
        c.rect(19 + i, y, 2, 1, black)
        c.set(17, y, black)
    c.rect(13, 18, 9, 2, black)
    # lens and its hood
    c.rect(3, 9, 5, 7, dark)
    c.rect(0, 8, 3, 9, black)
    c.vline(0, 10, 14, light)
    # body
    c.rect(7, 7, 21, 11, black)
    c.rect(8, 8, 19, 9, body)
    c.hline(8, 26, 8, light)
    tiny_text(c, 14, 11, "TV", WHITE)
    # the eyepiece, on a short post
    c.rect(20, 6, 3, 1, black)
    c.rect(16, 1, 9, 5, black)
    c.hline(17, 23, 2, body)
    c.rect(25, 2, 2, 4, dark)
    # the tally light: on
    c.rect(9, 4, 4, 3, red)
    c.hline(10, 11, 4, pink)
    # the pan handle
    for i in range(4):
        c.rect(28 + i, 15 + i // 2, 1, 2, black)
    for col in c.colors():
        assert col in shared, "the TV camera must use the shared ping pong sprite palette"
    return c, shared


def main():
    arena = draw_arena()
    pp.save_bg("pingpong_arena", arena)
    tally, shared = make_tally()
    pp.save_sprite("pingpong_tally", tally, 8, shared)
    tvcam, _ = make_tvcam()
    pp.save_sprite("pingpong_tvcam", tvcam, 32, shared)
    tiles = pp.count_tiles(arena)
    print("arena: %d colours, %d unique tiles" % (len(arena.colors()), tiles))
    assert tiles <= 230, "the arena must stay within the hall's VRAM budget (about 230 tiles)"

    if len(sys.argv) > 1:
        d = sys.argv[1]
        os.makedirs(d, exist_ok=True)
        combo = Canvas(240, 160)
        combo.blit(arena, 0, 0)
        combo.blit(pp.draw_table(), 0, 0)
        frame = Canvas(8, 8)
        frame.blit(tally, 0, 0)
        combo.blit(frame, LIVE_POS[0] - 4, LIVE_POS[1] - 4)
        combo.blit(tvcam, CAM_POS[0] - 16, CAM_POS[1] - 16)
        save_png(os.path.join(d, "pp_arena.png"), combo, scale=3)
    print("Wrote the arena art to", os.path.normpath(pp.OUT))


if __name__ == "__main__":
    main()
