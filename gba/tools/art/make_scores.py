"""Generates the High Scores medals (decision 0090) and its mode marker (0110) in gba/graphics/ui/.

    python3 tools/art/make_scores.py [PREVIEW.png]

  score_medals   16x16: gold 1, silver 2, bronze 3, then the blue bar behind the level or mode you are looking at: its
                 left end (flipped: its right end) and its middle (one palette for all). All our own, drawn here with code.
"""
import os
import sys
from canvas import Canvas, rgb, save_png, write_json
from make_ui import OUT

EDGE = rgb("#38283c")
RIBBON, RIBBON_D = rgb("#e03848"), rgb("#a01c38")
METALS = [(rgb("#f8c830"), rgb("#fff0a0"), rgb("#c07818")), (rgb("#b8c4d8"), rgb("#f0f4fc"), rgb("#7c88a4")),
          (rgb("#d08848"), rgb("#f4c088"), rgb("#945024"))]
BAR = rgb("#2858b8")
BAR_TOP, BAR_ROWS = 1, 13
PAL = [EDGE, RIBBON, RIBBON_D] + [c for m in METALS for c in m] + [BAR]
DIGITS = {1: (".#.", "##.", ".#.", ".#.", "###"), 2: ("##.", "..#", ".#.", "#..", "###"),
          3: ("##.", "..#", ".#.", "..#", "##.")}


def medal(c, ox, place):
    mid, light, dark = METALS[place - 1]
    for y in range(0, 5):                       # the ribbon's two tails, meeting at the medal
        for x in range(3):
            c.set(ox + 3 + y // 2 + x, y, RIBBON)
            c.set(ox + 12 - y // 2 - x, y, RIBBON_D)
    for y in range(16):
        for x in range(16):
            d = (x - 7.5) ** 2 + (y - 9.5) ** 2
            if d <= 38:
                c.set(ox + x, y, EDGE)
            if d <= 27:
                c.set(ox + x, y, light if x + y < 13 and d > 14 else dark if x + y > 21 and d > 14 else mid)
    for y, row in enumerate(DIGITS[place]):
        for x, on in enumerate(row):
            if on == "#":
                c.set(ox + 6 + x, 7 + y, EDGE)


def bar(c, oy, end):
    for y in range(BAR_ROWS):
        edge = min(y, BAR_ROWS - 1 - y)
        for x in range((2, 1)[edge] if end and edge < 2 else 0, 16):
            c.set(x, oy + BAR_TOP + y, BAR)


def main():
    c = Canvas(16, 80)
    for i in range(3):
        one = Canvas(16, 16)
        medal(one, 0, i + 1)
        c.blit(one, 0, i * 16)
    bar(c, 48, True)
    bar(c, 64, False)
    c.save_bmp(os.path.join(OUT, "score_medals.bmp"), palette=PAL)
    write_json(os.path.join(OUT, "score_medals.json"), '{\n    "type": "sprite",\n    "height": 16\n}')
    if len(sys.argv) > 1:
        save_png(sys.argv[1], c, scale=6)


if __name__ == "__main__":
    main()
