"""Generates Ping Pong's secret opponent and the reward for beating him (decision 0040):

    python3 tools/art/make_pingpong_malong.py [preview_dir]

  pingpong_malong    16x384: MA LONG, the table tennis legend, as a 16x32 character sheet in the same frame order
                     as the family (sb_characters.h: down x3, up x3, side x3, sit, side sit, cheer). Our own pixel
                     art, an affectionate homage: a short black crop brushed up into a small quiff, ears showing,
                     a round face with straight brows and narrow eyes, a stocky athletic build, a red
                     national-team-style shirt with yellow trim, black shorts, white shoes, and one gold medal
                     on navy ribbons in the centre of his chest. No logos, flags or brand marks. In a match he
                     holds the golden paddle (pingpong_gpaddle) until he gives it to you (v0.6.1). Own 16-colour palette (he takes the opponent's slot).
  pingpong_gpaddle   16x16, 15 frames: the GOLDEN PADDLE. Frames 0-4 are the normal paddle's poses (see
                     make_pingpong.py: rest, swing, follow-through, wind-up, rising) in gold with a bright rim;
                     frames 5-9 and 10-14 are the same poses with a white shine sweeping across the blade.
  pingpong_gsparkle  8x8, 3 frames: a twinkle (big star, small star, dot) for the golden paddle.

The golden paddle and the sparkle are drawn only with colours of the small ping pong sprites' shared palette
(make_pingpong.py: ball, shadow, paddle, flake, light), and saved with that palette, so they cost no sprite
palette of their own. Rerun make_pingpong.py first if you change that palette.
"""
import os
import sys

from canvas import Canvas, rgb, write_json, save_png
import make_pingpong as pp

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
OUT = os.path.join(ROOT, "graphics", "pingpong")

# ---------------------------------------------------------------- Ma Long's palette
OUTLINE = rgb("#282028")
SKIN = rgb("#f0c8a0")
SKIN_S = rgb("#d0a078")
HAIR = rgb("#24202c")
HAIR_L = rgb("#484458")
RED = rgb("#e02828")
RED_S = rgb("#a81820")
WHITE = rgb("#f8f8f8")
GOLD = rgb("#f8c838")
GOLD_L = rgb("#f8f0a0")
GOLD_S = rgb("#c08820")
RIBBON = rgb("#3048a0")
SHORTS = rgb("#303040")
SHOE_S = rgb("#c8d0e0")
TRIM = rgb("#f8e050")       # the shirt's yellow trim (v0.6.1: replaces the blush, 15 colours max)


def outline(c):
    """A 1 px outline round everything drawn (as the family sheets have)."""
    marks = []
    for y in range(c.h):
        for x in range(c.w):
            if c.get(x, y) is not None:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                v = c.get(x + dx, y + dy)
                if v is not None and v != OUTLINE:
                    marks.append((x, y))
                    break
    for x, y in marks:
        c.set(x, y, OUTLINE)


# ---------------------------------------------------------------- head
# v0.6.1 (Adam: "search up what he looks like"): a short black crop, the top brushed UP and over to one side in a
# little quiff with the forehead showing, the sides cut short over visible ears; a round, full face; straight
# dark brows over calm, narrow eyes; a small, quiet smile.
HAIR_FRONT = [".......hLh......",
              ".....hhLLhh.....",
              "...hhhhhLLhhh...",
              "..hhhhhhhhLhhh..",
              "..hhhhhhhhhhhh..",
              "..hhh.....hhhh..",
              "..h..........h.."]
HAIR_BACK = [".......hLh......",
             ".....hhLLhh.....",
             "...hhhhhhhhhh...",
             "..hhhhhhhhhhhh..",
             "..hhhhhhhhhhhh..",
             "..hhhhhhhhhhhh..",
             "..hhhhhhhhhhhh..",
             "..hhhhhhhhhhhh..",
             "...hhhhhhhhhh..."]
HAIR_SIDE = [".......hLh......",
             ".....hhhLLh.....",
             "...hhhhhhhLhh...",
             "..hhhhhhhhhhhh..",
             "..hhhhhhhhhhhh..",
             "..hhhhhhh.......",
             "..hhhhh.........",
             "...hhh..........",
             "....h..........."]
HAIR_TOP = 6        # one row higher than the family: the quiff stands up


def face_shape(c, dy, x0=3, w=10):
    c.rect(x0 + 1, 8 + dy, w - 2, 1, SKIN)
    c.rect(x0, 9 + dy, w, 9, SKIN)
    c.rect(x0 + 1, 18 + dy, w - 2, 1, SKIN)     # a round, full jaw


def head_front(c, dy=0, mouth=False):
    face_shape(c, dy)
    c.rect(2, 14 + dy, 1, 2, SKIN_S)            # ears, the sides cut short above them
    c.rect(13, 14 + dy, 1, 2, SKIN_S)
    c.set(3, 17 + dy, SKIN_S)                   # cheek shade
    c.rect(12, 16 + dy, 1, 2, SKIN_S)
    c.ascii(0, HAIR_TOP + dy, HAIR_FRONT, {"h": HAIR, "L": HAIR_L})
    # Straight, dark brows and narrow eyes.
    c.rect(4, 13 + dy, 3, 1, HAIR)
    c.rect(9, 13 + dy, 3, 1, HAIR)
    c.rect(5, 15 + dy, 2, 1, OUTLINE)
    c.rect(9, 15 + dy, 2, 1, OUTLINE)
    c.set(8, 16 + dy, SKIN_S)                   # nose
    if mouth:
        c.rect(6, 17 + dy, 4, 1, OUTLINE)       # a big grin
    else:
        c.rect(7, 17 + dy, 2, 1, SKIN_S)        # a small, quiet smile


def head_back(c, dy=0):
    face_shape(c, dy)
    c.rect(2, 14 + dy, 1, 2, SKIN_S)
    c.rect(13, 14 + dy, 1, 2, SKIN_S)
    c.ascii(0, HAIR_TOP + dy, HAIR_BACK, {"h": HAIR, "L": HAIR_L})


def head_side(c, dy=0):
    face_shape(c, dy, 4, 9)
    c.set(13, 15 + dy, SKIN)                    # nose
    c.ascii(0, HAIR_TOP + dy, HAIR_SIDE, {"h": HAIR, "L": HAIR_L})
    c.rect(6, 13 + dy, 1, 3, SKIN_S)            # the ear, below the short-cut side
    c.rect(9, 13 + dy, 3, 1, HAIR)              # brow
    c.rect(10, 15 + dy, 2, 1, OUTLINE)          # a narrow eye
    c.set(11, 17 + dy, SKIN_S)


# ---------------------------------------------------------------- body
def medal_front(c, dy=0):
    # Navy ribbons from both sides of the collar meet in a V at one gold medal in the centre of his chest
    # (Adam, round 9: one medal, not two).
    c.set(6, 20 + dy, RIBBON)
    c.set(9, 20 + dy, RIBBON)
    c.set(7, 21 + dy, RIBBON)
    c.set(8, 21 + dy, RIBBON)
    c.rect(7, 22 + dy, 2, 3, GOLD)              # a round medal: 2 wide at the top and bottom, 4 in the middle
    c.rect(6, 23 + dy, 4, 1, GOLD)
    c.set(7, 22 + dy, GOLD_L)                   # shine top left ...
    c.set(6, 23 + dy, GOLD_L)
    c.set(9, 23 + dy, GOLD_S)                   # ... shade bottom right
    c.set(8, 24 + dy, GOLD_S)


def torso_front(c, dy=0, arms=True, arm_swing=0):
    # Broad shoulders (short red sleeves) and a red shirt with a yellow collar and sleeve trim.
    c.rect(4, 19 + dy, 8, 6, RED)
    c.rect(3, 19 + dy, 1, 3, RED)               # sleeves
    c.rect(12, 19 + dy, 1, 3, RED_S)
    c.rect(10, 20 + dy, 2, 5, RED_S)
    c.rect(5, 19 + dy, 6, 1, TRIM)              # a yellow collar ...
    c.rect(7, 19 + dy, 2, 1, SKIN)              # ... open at the neck
    c.set(3, 21 + dy, TRIM)                     # yellow trim at the sleeve ends
    c.set(12, 21 + dy, TRIM)
    c.rect(4, 24 + dy, 8, 1, RED_S)
    medal_front(c, dy)
    if arms:
        for side, x in ((-1, 2), (1, 13)):
            off = max(0, arm_swing * side)
            c.rect(x, 20 + dy + off, 1, 4, SKIN if x == 2 else SKIN_S)   # strong bare arms
            c.set(x, 24 + dy + off, SKIN)


def torso_back(c, dy=0, arm_swing=0):
    c.rect(4, 19 + dy, 8, 6, RED)
    c.rect(3, 19 + dy, 1, 3, RED_S)
    c.rect(12, 19 + dy, 1, 3, RED)
    c.rect(4, 20 + dy, 2, 5, RED_S)
    c.rect(5, 19 + dy, 6, 1, TRIM)              # the yellow collar ...
    c.rect(6, 19 + dy, 4, 1, RIBBON)            # ... under the ribbons round the back of his neck
    c.set(3, 21 + dy, TRIM)
    c.set(12, 21 + dy, TRIM)
    c.rect(4, 24 + dy, 8, 1, RED_S)
    for side, x in ((-1, 2), (1, 13)):
        off = max(0, arm_swing * side)
        c.rect(x, 20 + dy + off, 1, 4, SKIN_S if x == 2 else SKIN)
        c.set(x, 24 + dy + off, SKIN)


def torso_side(c, dy=0, arm=0):
    c.rect(5, 19 + dy, 6, 6, RED)
    c.rect(5, 24 + dy, 6, 1, RED_S)
    c.rect(8, 19 + dy, 3, 1, TRIM)              # collar
    c.set(10, 20 + dy, RIBBON)                  # ribbon and a medal at his chest
    c.rect(10, 21 + dy, 2, 2, GOLD)
    c.set(10, 21 + dy, GOLD_L)
    c.set(11, 22 + dy, GOLD_S)
    if arm == 0:
        c.rect(7, 20 + dy, 2, 2, RED_S)         # sleeve, trimmed yellow
        c.rect(7, 22 + dy, 2, 1, TRIM)
        c.rect(7, 23 + dy, 2, 1, SKIN_S)
        c.rect(7, 24 + dy, 2, 1, SKIN)
    elif arm == 1:
        c.rect(7, 20 + dy, 2, 2, RED_S)
        c.rect(9, 22 + dy, 2, 1, SKIN_S)
        c.rect(11, 22 + dy, 1, 1, SKIN)
    else:
        c.rect(6, 20 + dy, 2, 2, RED_S)
        c.rect(4, 22 + dy, 2, 1, SKIN_S)
        c.rect(3, 22 + dy, 1, 1, SKIN)


def legs_front(c, dy=0, step=0):
    """Black shorts, bare legs and white shoes. step: 0 both down, -1 left leg up, 1 right leg up."""
    c.rect(4, 25 + dy, 8, 2, SHORTS)
    c.set(7, 26 + dy, OUTLINE)                  # the gap between the legs of the shorts
    c.set(8, 26 + dy, OUTLINE)
    for i, x in enumerate((5, 9)):
        lift = 1 if (step == -1 and i == 0) or (step == 1 and i == 1) else 0
        c.rect(x, 27 + dy, 2, 2 - lift, SKIN if i == 0 else SKIN_S)
        c.rect(x - 1 + i, 29 + dy - lift, 3, 2, WHITE)
        c.set(x - 1 + i + (0 if i == 0 else 2), 30 + dy - lift, RED)     # a red flash on each shoe


def legs_side(c, dy=0, step=0):
    c.rect(5, 25 + dy, 6, 2, SHORTS)
    if step == 0:
        c.rect(6, 27 + dy, 3, 2, SKIN)
        c.rect(6, 27 + dy, 1, 2, SKIN_S)
        c.rect(6, 29 + dy, 5, 2, WHITE)
        c.set(9, 30 + dy, RED)
    elif step == 1:
        c.rect(8, 27 + dy, 2, 2, SKIN)
        c.rect(9, 29 + dy, 4, 2, WHITE)
        c.set(11, 30 + dy, RED)
        c.rect(5, 27 + dy, 2, 2, SKIN_S)
        c.rect(3, 28 + dy, 3, 2, SHOE_S)
    else:
        c.rect(5, 27 + dy, 2, 2, SKIN_S)
        c.rect(4, 29 + dy, 4, 2, SHOE_S)
        c.rect(8, 27 + dy, 2, 1, SKIN)
        c.rect(9, 28 + dy, 3, 2, WHITE)
        c.set(11, 29 + dy, RED)


# ---------------------------------------------------------------- frames
KINDS = ["down", "down_a", "down_b", "up", "up_a", "up_b", "side", "side_a", "side_b", "sit", "side_sit", "cheer"]


def frame(kind):
    c = Canvas(16, 32)
    if kind in ("down", "down_a", "down_b", "sit"):
        step = {"down": 0, "down_a": -1, "down_b": 1, "sit": 0}[kind]
        bob = 0 if step == 0 else 1
        legs_front(c, 0, step)
        torso_front(c, bob, arm_swing=step)
        head_front(c, bob)
    elif kind in ("up", "up_a", "up_b"):
        step = {"up": 0, "up_a": -1, "up_b": 1}[kind]
        bob = 0 if step == 0 else 1
        legs_front(c, 0, step)
        torso_back(c, bob, arm_swing=step)
        head_back(c, bob)
    elif kind in ("side", "side_a", "side_b", "side_sit"):
        step = {"side": 0, "side_a": 1, "side_b": -1, "side_sit": 0}[kind]
        bob = 0 if step == 0 else 1
        legs_side(c, 0, step)
        torso_side(c, bob, arm=-step)
        head_side(c, bob)
    elif kind == "cheer":
        legs_front(c, 0, 0)
        torso_front(c, 0, arms=False)
        c.rect(2, 13, 1, 6, SKIN)               # both fists up
        c.rect(13, 13, 1, 6, SKIN_S)
        c.rect(2, 19, 1, 2, RED)
        c.rect(13, 19, 1, 2, RED_S)
        c.rect(2, 11, 1, 2, SKIN)
        c.rect(13, 11, 1, 2, SKIN)
        head_front(c, 0, mouth=True)
    outline(c)
    return c


def make_malong():
    s = Canvas(16, 32 * len(KINDS))
    for i, k in enumerate(KINDS):
        s.blit(frame(k), 0, 32 * i)
    return s


# ---------------------------------------------------------------- the golden paddle
# Shared small-sprite colours (make_pingpong.py): outline, white, gold, pale gold, dark gold, wood.
G_OUT = pp.OUTLINE if hasattr(pp, "OUTLINE") else OUTLINE
G_BODY = rgb("#f8b830")        # (248, 184, 48), the light's gold
G_LIGHT = rgb("#f8f080")        # the tree light's pale yellow (248, 240, 128)
G_DARK = rgb("#c08820")        # (192, 136, 32)
G_SHINE = pp.WHITE
G_HANDLE = pp.HANDLE
G_HANDLE_D = pp.HANDLE_DARK


def make_gpaddle():
    """The normal paddle's 5 poses, recoloured gold: the red rubber becomes gold, its light edge pale gold,
    its dark edge deep gold. Then twice more with a white shine across the blade."""
    base = pp.make_paddle()
    recolour = {pp.PAD: G_BODY, pp.PAD_LIGHT: G_LIGHT, pp.PAD_DARK: G_DARK}
    c = Canvas(16, 16 * 15)
    for f in range(5):
        for y in range(16):
            for x in range(16):
                v = base.get(x, f * 16 + y)
                if v is None:
                    continue
                v = recolour.get(v, v)
                for copy in range(3):
                    c.set(x, copy * 80 + f * 16 + y, v)
    # The shine: a short white diagonal streak over the gold, a little further along in the second set.
    for copy, offset in ((1, -2), (2, 2)):
        for f in range(5):
            y0 = copy * 80 + f * 16
            for y in range(16):
                for x in range(16):
                    v = c.get(x, y0 + y)
                    if v in (G_BODY, G_LIGHT) and (x + y + offset) in (13, 14):
                        c.set(x, y0 + y, G_SHINE)
    return c


def make_gsparkle():
    c = Canvas(8, 24)
    c.ascii(0, 0, ["...w....", "...w....", "..wyw...", "wwyyyww.", "..wyw...", "...w....", "...w....", "........"],
            {"w": G_SHINE, "y": G_LIGHT})
    c.ascii(0, 8, ["........", "........", "...w....", "..wyw...", "...w....", "........", "........", "........"],
            {"w": G_SHINE, "y": G_LIGHT})
    c.ascii(0, 16, ["........", "........", "........", "...y....", "........", "........", "........", "........"],
            {"y": G_LIGHT})
    return c


def shared_palette():
    """The small ping pong sprites' palette, in the same order make_pingpong.py saves it."""
    shared = []
    for canvas in (pp.make_ball(), pp.make_shadow(), pp.make_paddle(), pp.make_flake(), pp.make_light()):
        for col in canvas.colors():
            if col not in shared:
                shared.append(col)
    return shared


def save_sprite(name, canvas, height, palette=None):
    canvas.save_bmp(os.path.join(OUT, name + ".bmp"), palette=palette)
    write_json(os.path.join(OUT, name + ".json"), '{\n    "type": "sprite",\n    "height": %d\n}' % height)


def main():
    os.makedirs(OUT, exist_ok=True)
    malong = make_malong()
    n = len(malong.colors())
    if n > 15:
        sys.exit(f"Ma Long: {n} colours, max 15")
    save_sprite("pingpong_malong", malong, 32)

    shared = shared_palette()
    gpaddle, gsparkle = make_gpaddle(), make_gsparkle()
    for name, canvas in (("gpaddle", gpaddle), ("gsparkle", gsparkle)):
        extra = [col for col in canvas.colors() if col not in shared]
        if extra:
            sys.exit(f"{name}: colours outside the shared ping pong palette: {extra}")
    save_sprite("pingpong_gpaddle", gpaddle, 16, shared)
    save_sprite("pingpong_gsparkle", gsparkle, 8, shared)

    if len(sys.argv) > 1:
        d = sys.argv[1]
        os.makedirs(d, exist_ok=True)
        sheet = Canvas(17 * len(KINDS), 32)
        for i in range(len(KINDS)):
            for y in range(32):
                for x in range(16):
                    sheet.set(i * 17 + x, y, malong.get(x, 32 * i + y))
        save_png(os.path.join(d, "malong_sheet.png"), sheet, scale=6)
        ps = Canvas(17 * 15 + 30, 16)
        for f in range(15):
            for y in range(16):
                for x in range(16):
                    ps.set(f * 17 + x, y, gpaddle.get(x, f * 16 + y))
        for f in range(3):
            for y in range(8):
                for x in range(8):
                    ps.set(17 * 15 + f * 10 + x, y, gsparkle.get(x, f * 8 + y))
        save_png(os.path.join(d, "gpaddle_sheet.png"), ps, scale=6)
    print(f"Wrote Ma Long ({n} colours), the golden paddle and its sparkle to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
