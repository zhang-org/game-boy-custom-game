"""Generates the art of Gingerbread Jump's 1000 m moment and Crumb, the little gingerbread man (decisions 0082, 0093; he was a baby reindeer) in gba/graphics/climb/.

    python3 tools/art/make_climb_gift.py [PREVIEW_DIR]   (PREVIEW_DIR: also write scaled PNG previews there)

All our own, drawn here with code. The sprites share one palette (PAL), so the whole moment costs one of the GBA's 16
sprite palettes (and the light rays, Ice Fishing's fishing_rays, one more).

  climb_baby       16x16 the gingerbread man during a climb, from the front:
                   0-1 flying (arms and legs paddle), 2-3 carrying you (arms up, cheeks puffed), 4-5 worn out (panting),
                   6-7 waving goodbye
  climb_baby_big   32x32 the same man at 4/3 of the size, for the moment (the camera has moved in): 0-1 flying,
                   2 blinking, 3-4 talking, 5-6 overjoyed (eyes shut, arms up), 7 dizzy
  climb_wish       32x32 a shooting star falling to the lower left: 0 big, 1 small
  climb_bits       8x8 0-1 heart (big, small), 2-3 sparkle, 4 crumbs, 5 the crumb he offers you on the results (decision 0101)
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
NOSE = rgb("#f03848")
PINK = rgb("#f898a8")
GREEN = rgb("#38b060")
GOLD = rgb("#f8c830")
GOLD_D = rgb("#c07818")
PALE = rgb("#fff4a0")
WHITE = rgb("#f8f8f8")
ICE = rgb("#a8c8f0")
PAL = [OUTLINE, FUR_D, FUR, FUR_L, CREAM, NOSE, PINK, GREEN, GOLD, GOLD_D, PALE, WHITE, ICE]


def ellipse(c, cx, cy, rx, ry, col):
    for y in range(int(cy - ry) - 1, int(cy + ry) + 2):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            if ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2 <= 1:
                c.set(x, y, col)


# The gingerbread man (decision 0093), from the front: F cookie, D its darker edge, L lighter, W icing, O eyes, P cheeks,
# R and G the buttons and the scarf. outline() adds the rim, so the outermost rows and columns stay empty.
MAN = {"F": FUR, "D": FUR_D, "L": FUR_L, "W": WHITE, "O": OUTLINE, "P": PINK, "R": NOSE, "G": GREEN}
SMALL_HEADS = {
    "fly":   ["..LFFF..", ".LFFFFF.", ".FOFFOF.", ".PFFFFP.", ".FOFFOF.", "..FOOF.."],
    "carry": ["..LFFF..", ".LFFFFF.", ".OOFFOO.", "PPFFFFPP", "PPFOOFPP", "..FFFF.."],
    "tired": ["..LFFF..", ".LFFFFF.", ".FDFFDF.", ".FOFFOF.", ".PFOOFP.", "..FPPF.."],
    "wave":  ["..LFFF..", ".LFFFFF.", ".FOFFOF.", ".PFFFFP.", ".FOOOOF.", "..FRRF.."],
}


def baby(pose, phase):
    """16x16, the gingerbread man: a big round head, icing cuffs, two buttons and a green scarf that flaps behind him."""
    c = Canvas(16, 16)
    hy = 2 if pose == "carry" else 1 + (1 if pose == "tired" and phase else 0)
    # legs: they paddle
    for side, x in ((0, 5), (1, 9)):
        up = pose != "tired" and side == phase
        c.rect(x, 12, 2, 2 if up else 3, FUR)
        c.hline(x, x + 1, 13 if up else 14, WHITE)
    # body
    c.rect(5, 8, 6, 5, FUR)
    c.vline(10, 8, 12, FUR_D)
    c.set(7, 10, NOSE)
    c.set(8, 10, NOSE)
    c.set(7, 12, GREEN)
    c.set(8, 12, GREEN)
    # arms, with icing cuffs
    if pose == "carry":                 # both up, holding you (your feet are on row 2)
        for x, d in ((2, 0), (12, 0)):
            c.rect(x, 4, 2, 5, FUR)
            c.hline(x, x + 1, 3, WHITE)
        c.rect(3, 8, 10, 2, FUR)
    elif pose == "tired":               # hanging
        for x in (3, 11):
            c.rect(x, 9, 2, 3, FUR)
            c.hline(x, x + 1, 12, WHITE)
    else:
        c.rect(2, 9 + phase, 3, 2, FUR)
        c.vline(1, 9 + phase, 10 + phase, WHITE)
        if pose == "wave":
            c.rect(11, 8, 2, 2, FUR)
            c.rect(12 + phase, 5, 2, 4, FUR)
            c.hline(12 + phase, 13 + phase, 4, WHITE)
        else:
            c.rect(11, 10 - phase, 3, 2, FUR)
            c.vline(14, 10 - phase, 11 - phase, WHITE)
    c.ascii(4, hy, SMALL_HEADS[pose], MAN)
    # scarf
    c.hline(5, 10, hy + 6, GREEN)
    if pose != "carry":
        c.set(4, hy + 6 + phase, GREEN)
        c.set(3, hy + 6, GREEN)
    outline(c)
    return c


def baby_big(pose, phase):
    """32x32, the same man at 4/3 of the size: about 24 x 26."""
    c = Canvas(32, 32)
    # legs, with icing cuffs
    for side, x in ((0, 11), (1, 17)):
        lift = 2 if side == phase else 0
        out = (-1 if side == 0 else 1) * (1 if lift else 0)
        c.rect(x + out, 23, 4, 6 - lift, FUR)
        c.hline(x + out, x + out + 3, 27 - lift, WHITE)
    # body
    ellipse(c, 16, 20, 5.6, 5, FUR)
    c.vline(20, 18, 22, FUR_D)
    for y, col in ((19, NOSE), (22, GREEN)):
        c.rect(15, y, 2, 2, col)
    # arms
    if pose == "joy":                   # both in the air
        for x, d in ((5, 1 - phase), (24, phase)):
            c.rect(x, 12 - d * 2, 3, 6 + d * 2, FUR)
            c.hline(x, x + 2, 12 - d * 2, WHITE)
        c.rect(6, 16, 6, 3, FUR)
        c.rect(20, 16, 6, 3, FUR)
    else:
        for left in (True, False):
            lift = phase if left else 1 - phase
            x = 5 if left else 21
            c.rect(x, 18 - lift, 6, 3, FUR)
            c.vline(6 if left else 25, 18 - lift, 20 - lift, WHITE)
    # head: a round cookie with an icing curl
    disc(c, 16, 9.5, 7.4, FUR)
    for x, y in ((11, 7), (11, 6), (12, 5), (13, 4), (12, 6)):
        c.set(x, y, FUR_L)
    for x, y in ((21, 12), (22, 11), (22, 10), (20, 14), (21, 13), (19, 15)):
        c.set(x, y, FUR_D)
    for x, y in ((14, 3), (15, 4), (16, 3), (17, 4), (18, 3)):
        c.set(x, y, WHITE)
    # eyes
    for ex in (12, 18):
        if pose in ("fly", "talk"):
            c.rect(ex, 7, 2, 4, OUTLINE)
            c.set(ex, 7, WHITE)
        elif pose == "blink":
            c.hline(ex - 1, ex + 2, 9, OUTLINE)
        elif pose == "joy":
            for dx, y in ((-1, 9), (0, 8), (1, 8), (2, 9)):
                c.set(ex + dx, y, OUTLINE)
        else:                           # dizzy
            for i in range(3):
                c.set(ex - 1 + i, 7 + i, OUTLINE)
                c.set(ex + 1 - i, 7 + i, OUTLINE)
    # cheeks and the icing smile
    for x in (10, 20):
        c.rect(x, 11, 2, 2, PINK)
    if pose == "joy" or (pose == "talk" and phase):
        c.rect(14, 12, 4, 3, OUTLINE)
        c.hline(15, 16, 14, NOSE)
    elif pose == "dizzy":
        for x, y in ((13, 13), (14, 12), (15, 13), (16, 12), (17, 13), (18, 12)):
            c.set(x, y, WHITE)
    else:
        for x, y in ((13, 12), (14, 13), (15, 13), (16, 13), (17, 13), (18, 12)):
            c.set(x, y, WHITE)
    # scarf with a loose end that flaps
    c.rect(11, 16, 10, 2, GREEN)
    for x in (13, 16, 19):
        c.vline(x, 16, 17, WHITE)
    c.rect(8, 16 + phase, 3, 2, GREEN)
    c.rect(6, 15 + phase * 2, 2, 2, GREEN)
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
    legend = {"R": NOSE, "P": PINK, "W": WHITE, "Y": PALE, "G": GOLD, "I": ICE, "F": FUR, "L": FUR_L, "D": FUR_D, "O": OUTLINE}
    arts = [
        [".RR.RR..", "RPWRRRR.", "RWRRRRR.", "RRRRRRR.", ".RRRRR..", "..RRR...", "...R....", "........"],
        ["........", ".R.R....", "RWRRR...", "RRRRR...", ".RRR....", "..R.....", "........", "........"],
        ["...Y....", "...Y....", "..YWY...", "YYWWWYY.", "..YWY...", "...Y....", "...Y....", "........"],
        ["........", "........", "...G....", "..GWG...", "...G....", "........", "........", "........"],
        ["........", ".F...L..", "....F...", "..L.....", ".....F..", "..F.....", "....L...", "........"],
        ["..OOO...", ".OLLFO..", "OLFFRFO.", "OFFFFFDO", "OFGFFDDO", ".OFFDDO.", "..OOOO..", "........"],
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
    print(f"Wrote Gingerbread Jump's 1000 m art to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    main()
