"""Generates the art of Star Climb's 1000 m moment and the baby reindeer, Rudolph (decisions 0082, 0088) in gba/graphics/climb/.

    python3 tools/art/make_climb_gift.py [PREVIEW_DIR]   (PREVIEW_DIR: also write scaled PNG previews there)

All our own, drawn here with code. The sprites share one palette (PAL), so the whole moment costs one of the GBA's 16
sprite palettes (and the light rays, Ice Fishing's fishing_rays, one more).

  climb_baby       16x16 the baby reindeer during a climb, facing right (the big one, climb_reindeer, is 27 px wide):
                   0-1 flying (stubby legs paddle), 2-3 carrying you (cheeks puffed), 4-5 worn out (panting),
                   6-7 waving goodbye
  climb_baby_big   32x32 the same baby at 4/3 of the size, for the moment (the camera has moved in): 0-1 flying,
                   2 blinking, 3-4 talking, 5-6 overjoyed (eyes shut, legs kicking), 7 dizzy
  climb_wish       32x32 a shooting star falling to the lower left: 0 big, 1 small
  climb_bits       8x8 0-1 heart (big, small), 2-3 sparkle, 4 a drop of sweat
  climb_1000       64x32 "1000 m!" in big gold letters: 0 the left half, 1 the right half
  climb_perch      64x32 the safe platform the moment ends on (48 px wide, its surface is row 12, so it's placed like
                   the 16 px high platforms): a golden, snowy ledge held up by two little stars
"""
import math
import os
import sys
from canvas import Canvas, rgb, save_png, write_json
from make_climb import OUT, disc, outline, save_sprite, sheet

OUTLINE = rgb("#28182a")
FUR_D = rgb("#8a5428")
FUR = rgb("#c88a50")
FUR_L = rgb("#e8b880")
CREAM = rgb("#f8ecd0")
ANTLER = rgb("#8c6848")
NOSE = rgb("#f03848")
PINK = rgb("#f898a8")
GREEN = rgb("#38b060")
GOLD = rgb("#f8c830")
GOLD_D = rgb("#c07818")
PALE = rgb("#fff4a0")
WHITE = rgb("#f8f8f8")
ICE = rgb("#a8c8f0")
PAL = [OUTLINE, FUR_D, FUR, FUR_L, CREAM, ANTLER, NOSE, PINK, GREEN, GOLD, GOLD_D, PALE, WHITE, ICE]


def ellipse(c, cx, cy, rx, ry, col):
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1:
                c.set(x, y, col)


def baby(pose, phase):
    """16x16, facing right: a head as big as the rest of it."""
    c = Canvas(16, 16)
    tired = pose == "tired"
    hy = 1 if tired and phase else 0
    # body, belly, tail, spots
    ellipse(c, 5.5, 11, 4, 2.6, FUR)
    c.hline(3, 8, 12, CREAM)
    c.set(1, 9, CREAM)
    c.set(4, 9, CREAM)
    c.set(6, 10, CREAM)
    # legs
    if pose == "tired":
        for x in (2, 4, 7, 8):
            c.set(x, 13, FUR_D)
    elif phase == 0:
        for x, y in ((2, 13), (1, 14), (4, 13), (7, 13), (8, 14), (9, 13)):
            c.set(x, y, FUR_D)
    else:
        for x, y in ((2, 13), (3, 14), (5, 13), (7, 13), (6, 14), (9, 12)):
            c.set(x, y, FUR_D)
    if pose == "wave":                  # a front hoof up, waving
        c.set(13, 12 - phase, FUR_D)
        c.set(12, 12, FUR_D)
        c.set(14, 11 - phase * 2, FUR_D)
    # head
    disc(c, 9.5, 6 + hy, 3.9, FUR)
    ellipse(c, 12, 7.8 + hy, 2.2, 1.7, CREAM)
    c.rect(12, 6 + hy, 3, 3, NOSE)      # Rudolph's big shiny nose (decision 0088)
    c.set(13, 6 + hy, WHITE if phase else PINK)
    c.vline(10, 5 + hy, 6 + hy, OUTLINE)
    if pose in ("carry", "wave"):
        c.set(10, 5 + hy, FUR)
        c.set(9, 6 + hy, OUTLINE)
        c.set(10, 6 + hy, OUTLINE)
    if pose == "tired":
        c.set(10, 5 + hy, FUR_D)
        c.set(13, 9 + hy, PINK)
    c.set(9, 8 + hy, PINK)
    if pose == "carry":
        c.set(10, 8 + hy, PINK)
    # ear and antler stubs
    c.set(6, 3 + hy, FUR_D)
    c.set(5, 3 + hy, FUR_D)
    c.vline(8, 1 + hy, 2 + hy, ANTLER)
    c.vline(11, 1 + hy, 2 + hy, ANTLER)
    # scarf
    c.set(6, 9 + hy, GREEN)
    c.set(7, 9 + hy, GREEN)
    c.set(8, 10, GREEN)
    outline(c)
    return c


def baby_big(pose, phase):
    """32x32, facing right: the head is over half of it. Content about 23 x 23."""
    c = Canvas(32, 32)
    # tail, body, belly, spots
    disc(c, 5, 18, 2, CREAM)
    ellipse(c, 12, 21, 6.6, 4.6, FUR)
    ellipse(c, 12.5, 23.5, 5, 2, CREAM)
    for x, y in ((8, 18), (11, 19), (8, 21)):
        c.set(x, y, CREAM)
    # legs: stubby, with dark hooves
    kicks = {0: ((7, -1), (10, 0), (15, 0), (18, 1)), 1: ((7, 1), (10, 1), (15, -1), (18, -1))}[phase]
    for x, d in kicks:
        c.rect(x, 25, 2, 2, FUR_D)
        c.rect(x + d, 27, 2, 1, FUR_D)
        c.rect(x + d, 28, 2, 1, OUTLINE)
    if pose == "joy":                   # a front hoof in the air
        c.rect(22, 20 - phase, 2, 2, FUR_D)
        c.rect(24, 18 - phase * 2, 2, 2, FUR_D)
    # head
    disc(c, 18.5, 12, 7.2, FUR)
    ellipse(c, 17, 8, 3, 1.6, FUR_L)
    ellipse(c, 23, 15, 4, 3, CREAM)
    disc(c, 26.5, 13, 2.6, NOSE)        # Rudolph's big shiny nose (decision 0088)
    c.rect(25, 11, 2, 2, PINK)
    c.set(25, 11, WHITE)
    # ears
    for x, y in ((10, 8), (9, 7), (9, 8), (8, 7), (10, 9), (11, 8), (11, 9)):
        c.set(x, y, FUR_D)
    c.set(10, 8, PINK)
    # antler stubs, fuzzy
    for x in (15, 21):
        c.rect(x, 2, 2, 4, ANTLER)
        c.set(x + (2 if x > 18 else -1), 3, ANTLER)
        c.set(x, 2, FUR_L)
    # eye
    if pose in ("fly", "talk"):
        c.rect(19, 9, 3, 4, OUTLINE)
        c.set(20, 9, WHITE)
        c.set(19, 10, WHITE)
        c.set(21, 12, ICE)
    elif pose == "blink":
        c.hline(18, 21, 11, OUTLINE)
    elif pose == "joy":
        for x, y in ((18, 12), (19, 11), (20, 10), (21, 11), (22, 12)):
            c.set(x, y, OUTLINE)
    else:                               # dizzy: a spiral-ish x
        for i in range(4):
            c.set(18 + i, 9 + i, OUTLINE)
            c.set(21 - i, 9 + i, OUTLINE)
    # cheeks, mouth
    c.hline(17, 18, 14, PINK)
    c.hline(17, 18, 15, PINK)
    if pose in ("talk", "joy") and (phase or pose == "joy"):
        c.rect(22, 16, 3, 2, OUTLINE)
        c.set(23, 17, NOSE)
    elif pose == "dizzy":
        c.set(22, 17, OUTLINE)
        c.set(23, 16, OUTLINE)
        c.set(24, 17, OUTLINE)
    else:
        c.hline(22, 24, 16, OUTLINE)
        c.set(21, 15, OUTLINE)
    # scarf with a loose end
    for x in range(12, 21):
        c.set(x, 18 + (1 if x > 14 else 0), GREEN)
        c.set(x, 19 + (1 if x > 14 else 0), GREEN if x % 3 else WHITE)
    c.rect(10, 20 + phase, 2, 4, GREEN)
    c.hline(10, 11, 23 + phase, WHITE)
    outline(c)
    return c


def wish(small):
    """A shooting star falling to the lower left, its tail up to the right."""
    c = Canvas(32, 32)
    n = 13 if small else 22
    hx, hy = (9, 22) if small else (6, 25)
    for i in range(n):
        x, y = hx + i, hy - i
        f = i / n
        col = WHITE if f < 0.3 else PALE if f < 0.6 else ICE
        if f < 0.75 or i % 2:
            c.set(x, y, col)
        if f < 0.45 and not small:
            c.set(x + 1, y, PALE)
            c.set(x, y - 1, PALE)
    r = 2 if small else 4
    for i in range(-r, r + 1):
        c.set(hx + i, hy, WHITE if abs(i) < r else PALE)
        c.set(hx, hy + i, WHITE if abs(i) < r else PALE)
    if not small:
        c.rect(hx - 1, hy - 1, 3, 3, WHITE)
        for dx, dy in ((-2, -2), (2, 2), (-2, 2)):
            c.set(hx + dx, hy + dy, GOLD)
    return c


def bits():
    legend = {"R": NOSE, "P": PINK, "W": WHITE, "Y": PALE, "G": GOLD, "I": ICE, "O": OUTLINE}
    arts = [
        [".RR.RR..", "RPWRRRR.", "RWRRRRR.", "RRRRRRR.", ".RRRRR..", "..RRR...", "...R....", "........"],
        ["........", ".R.R....", "RWRRR...", "RRRRR...", ".RRR....", "..R.....", "........", "........"],
        ["...Y....", "...Y....", "..YWY...", "YYWWWYY.", "..YWY...", "...Y....", "...Y....", "........"],
        ["........", "........", "...G....", "..GWG...", "...G....", "........", "........", "........"],
        ["........", "...I....", "...I....", "..IWI...", "..WII...", "...I....", "........", "........"],
    ]
    frames = []
    for art in arts:
        c = Canvas(8, 8)
        c.ascii(0, 0, art, legend)
        frames.append(c)
    return sheet(frames, 8, 8)


# Our own chunky digits, 9x13, in cells that the game never uses for anything else.
GLYPHS = {
    "1": ["..XXX..", ".XXXX..", "XXXXX..", "..XXX..", "..XXX..", "..XXX..", "..XXX..", "..XXX..", "..XXX..",
          "..XXX..", "XXXXXXX", "XXXXXXX"],
    "0": ["..XXXXX..", ".XXXXXXX.", "XXXX.XXXX", "XXX...XXX", "XXX...XXX", "XXX...XXX", "XXX...XXX", "XXX...XXX",
          "XXX...XXX", "XXXX.XXXX", ".XXXXXXX.", "..XXXXX.."],
    "m": ["...........", "...........", "...........", "XXXXXX.XXX.", "XXXXXXXXXXX", "XXX.XXX.XXX", "XXX.XXX.XXX",
          "XXX.XXX.XXX", "XXX.XXX.XXX", "XXX.XXX.XXX", "XXX.XXX.XXX", "XXX.XXX.XXX"],
    "!": ["XXXX", "XXXX", "XXXX", "XXXX", ".XXX", ".XX.", ".XX.", ".XX.", "....", ".XX.", "XXXX", ".XX."],
}


def title():
    """"1000 m!" 128x32: each letter twice as tall as it's drawn here by half (12 rows become 22), gold with a light
    top, a dark rim and a red shadow, hopping a little."""
    c = Canvas(128, 32)
    text = [("1", 0), ("0", -1), ("0", 1), ("0", -1), ("m", 1), ("!", 0)]
    scale_x, scale_y = 1.55, 1.85
    widths = [round(len(GLYPHS[ch][0]) * scale_x) for ch, _ in text]
    gaps = [4, 4, 4, 9, 4]
    x0 = (128 - sum(widths) - sum(gaps)) // 2
    for i, (ch, hop) in enumerate(text):
        g = GLYPHS[ch]
        h = round(12 * scale_y)
        for y in range(h):
            for x in range(widths[i]):
                if g[min(11, int(y / scale_y))][min(len(g[0]) - 1, int(x / scale_x))] == "X":
                    f = y / h
                    col = PALE if f < 0.3 else GOLD if f < 0.72 else GOLD_D
                    c.set(x0 + x, 4 + hop + y, col)
        x0 += widths[i] + (gaps[i] if i < len(gaps) else 0)
    outline(c, diagonal=True)
    shadow = [(x + 1, y + 2) for y in range(30) for x in range(127)
              if c.get(x, y) == OUTLINE and c.get(x + 1, y + 2) is None]
    for x, y in shadow:
        c.set(x, y, NOSE)
    halves = []
    for part in range(2):
        hc = Canvas(64, 32)
        for y in range(32):
            for x in range(64):
                hc.set(x, y, c.get(part * 64 + x, y))
        halves.append(hc)
    return sheet(halves, 64, 32)


def perch():
    """The safe platform: 48 px wide (columns 8-55), drawn with the surface at row 4, then moved down 8."""
    c = Canvas(64, 16)
    c.rect(8, 4, 48, 5, GOLD)
    c.hline(8, 55, 8, GOLD_D)
    c.hline(10, 53, 9, GOLD_D)
    c.hline(8, 55, 4, WHITE)
    for x in range(8, 56):
        if math.sin(x * 0.7) > -0.5:
            c.set(x, 5, WHITE)
        if math.sin(x * 0.7) > 0.6:
            c.set(x, 6, ICE)
    for cx in (16, 47):                 # the little stars underneath
        for dy, half in ((0, 0), (1, 1), (2, 3), (3, 2), (4, 1)):
            c.hline(cx - half, cx + half, 9 + dy, PALE)
        c.set(cx, 11, WHITE)
    outline(c)
    tall = Canvas(64, 32)
    tall.blit(c, 0, 8)
    return tall


def main():
    os.makedirs(OUT, exist_ok=True)
    previews = []
    small = [baby(p, i) for p in ("fly", "carry", "tired", "wave") for i in (0, 1)]
    save_sprite(sheet(small, 16, 16), "climb_baby", PAL, previews)
    big = [baby_big("fly", 0), baby_big("fly", 1), baby_big("blink", 0), baby_big("talk", 0), baby_big("talk", 1),
           baby_big("joy", 0), baby_big("joy", 1), baby_big("dizzy", 1)]
    save_sprite(sheet(big, 32, 32), "climb_baby_big", PAL, previews)
    save_sprite(sheet([wish(False), wish(True)], 32, 32), "climb_wish", PAL, previews)
    save_sprite(bits(), "climb_bits", PAL, previews)
    save_sprite(title(), "climb_1000", PAL, previews)
    save_sprite(sheet([perch()], 64, 32), "climb_perch", PAL, previews)
    if len(sys.argv) > 1:
        os.makedirs(sys.argv[1], exist_ok=True)
        over = Canvas(264, sum(cv.frame_h + 2 for _, cv in previews))
        oy = 0
        for _, cv in previews:
            for i in range(cv.h // cv.frame_h):
                for y in range(cv.frame_h):
                    for x in range(cv.w):
                        over.set(i * (cv.w + 1) + x, oy + y, cv.get(x, i * cv.frame_h + y))
            oy += cv.frame_h + 2
        save_png(os.path.join(sys.argv[1], "climb_gift.png"), over, scale=4)
    print(f"Wrote Star Climb's 1000 m art to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
