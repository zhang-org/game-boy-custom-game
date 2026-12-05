"""Before/after contact sheet of the 10 family characters, for reviewing a redraw.

    python3 tools/art/character_sheet.py OUT.png [BEFORE_REF]

BEFORE_REF is a git ref (default origin/main). For each person (one row, in sb_characters order) it shows
the map sprite facing down, right and up plus the Snowball mini facing down: first as they were at BEFORE_REF,
then as they are now in graphics/characters/. The left part of the picture is 1x (as on the GBA), the right
part the same at 4x. Run make_characters.py and make_characters_mini.py first so "now" is up to date.
"""
import os
import struct
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from canvas import Canvas, rgb, save_png  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", ".."))
NAMES = ["adam", "charly", "billy", "bo", "cherry", "lillian", "cheng", "ella", "aiden", "alyssa"]
BIG_FRAMES = [0, 6, 3]          # down, side (facing right), up
MINI_FRAME = 0                  # down
CELL, ROW, GAP = 17, 34, 6
SNOW = rgb("#e8f0f8")


def read_bmp(data):
    """An indexed (4 or 8 bpp) BMP's bytes -> Canvas (index 0 = transparent)."""
    offset = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    bpp = struct.unpack_from("<H", data, 28)[0]
    colours = struct.unpack_from("<I", data, 46)[0] or (1 << bpp)
    pal_start = 14 + struct.unpack_from("<I", data, 14)[0]
    pal = [(data[pal_start + i * 4 + 2], data[pal_start + i * 4 + 1], data[pal_start + i * 4]) for i in range(colours)]
    stride = ((w * bpp + 7) // 8 + 3) & ~3
    c = Canvas(w, abs(h))
    for row in range(abs(h)):
        y = abs(h) - 1 - row if h > 0 else row
        base = offset + row * stride
        for x in range(w):
            if bpp == 8:
                i = data[base + x]
            else:
                b = data[base + x // 2]
                i = (b >> 4) if x % 2 == 0 else (b & 15)
            c.set(x, y, None if i == 0 else pal[i])
    return c


def load(rel, ref):
    if ref is None:
        with open(os.path.join(ROOT, rel), "rb") as fh:
            return read_bmp(fh.read())
    git_path = os.path.relpath(os.path.join(ROOT, rel), subprocess.check_output(
        ["git", "rev-parse", "--show-toplevel"], cwd=ROOT, text=True).strip())
    return read_bmp(subprocess.check_output(["git", "show", f"{ref}:{git_path}"], cwd=ROOT))


def put(dst, src, sx, sy, w, h, dx, dy):
    for y in range(h):
        for x in range(w):
            v = src.get(sx + x, sy + y)
            if v is not None:
                dst.set(dx + x, dy + y, v)


def group(dst, name, ref, x0, y0):
    big = load(f"graphics/characters/chr_{name}.bmp", ref)
    mini = load(f"graphics/characters/chr_{name}_mini.bmp", ref)
    for i, f in enumerate(BIG_FRAMES):
        put(dst, big, 0, 32 * f, 16, 32, x0 + i * CELL, y0)
    put(dst, mini, 0, 16 * MINI_FRAME, 16, 16, x0 + len(BIG_FRAMES) * CELL, y0 + 16)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    out, ref = sys.argv[1], (sys.argv[2] if len(sys.argv) > 2 else "origin/main")
    per = (len(BIG_FRAMES) + 1) * CELL
    small = Canvas(2 * per + GAP, len(NAMES) * ROW, SNOW)
    for r, name in enumerate(NAMES):
        group(small, name, ref, 0, r * ROW + 1)
        group(small, name, None, per + GAP, r * ROW + 1)
    for y in range(small.h):                     # a thin line between before and after
        small.set(per + GAP // 2 - 1, y, rgb("#a8b8d0"))
    sheet = Canvas(small.w * 5 + 8, small.h * 4, SNOW)
    put(sheet, small, 0, 0, small.w, small.h, 0, 0)
    for y in range(small.h * 4):
        for x in range(small.w * 4):
            sheet.set(small.w + 8 + x, y, small.get(x // 4, y // 4))
    save_png(out, sheet, scale=1, background=SNOW)
    print(f"Wrote {out}: before = {ref}, after = graphics/characters/ (1x left, 4x right)")


if __name__ == "__main__":
    main()
