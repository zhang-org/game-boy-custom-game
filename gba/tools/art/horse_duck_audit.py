#!/usr/bin/env python3
"""Winter Derby's duck audit (decision 0060): finds holes in the rider and the horse in the duck sheet's shots.

Build the dev ROM with the duck sheet and run it in the harness:
    make DEV=1 USERFLAGS="-DSBT_CORE_GAME=5 -DSBT_HORSE_DUCK_SHEET"
    gbaharness christmas_park_dev.gba duck.txt OUTDIR --shot-on-log      (duck.txt: waitlog horse duck sheet done 30000)
then:
    python3 tools/art/horse_duck_audit.py OUTDIR

The `horse_duckm_*` shots (ducking) and `horse_rider_*` shots (each rider alone, crouched and sitting, full size and
at the controls pages' 3/4) show only the sprites, on magenta. A hole is a magenta pixel inside the rider (one that
can't reach the edge of the picture through other magenta pixels). The search is limited to the rider's box, so the
gaps between the garland's posts and strand (which are meant to be there) don't count. Prints every hole and exits 1
if there are any. Standard library only (no PIL): it reads the harness's 8-bit RGB / RGBA PNGs itself.
"""
import glob
import os
import struct
import sys
import zlib


def read_png(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path}: not a PNG")
    pos, idat, plte = 8, b"", None
    w = h = ct = 0
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b"IHDR":
            w, h, _depth, ct = struct.unpack(">IIBB", body[:10])
        elif kind == b"IDAT":
            idat += body
        elif kind == b"PLTE":
            plte = body
    raw = zlib.decompress(idat)
    bpp = {0: 1, 2: 3, 3: 1, 6: 4}[ct]
    stride = w * bpp
    prev = bytearray(stride)
    rows, i = [], 0
    for _ in range(h):
        f = raw[i]
        line = bytearray(raw[i + 1:i + 1 + stride])
        i += 1 + stride
        for x in range(stride):
            a = line[x - bpp] if x >= bpp else 0
            b = prev[x]
            c = prev[x - bpp] if x >= bpp else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        prev = line
        if ct == 3:
            rows.append([tuple(plte[v * 3:v * 3 + 3]) for v in line])
        else:
            rows.append([tuple(line[x * bpp:x * bpp + 3]) for x in range(w)])
    return rows


def magenta(p):
    return p[0] > 200 and p[1] < 40 and p[2] > 200


def holes(rows, box):
    h, w = len(rows), len(rows[0])
    seen = set()
    stack = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    while stack:
        x, y = stack.pop()
        if (x, y) in seen or not (0 <= x < w and 0 <= y < h) or not magenta(rows[y][x]):
            continue
        seen.add((x, y))
        stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    x0, y0, x1, y1 = box
    return [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)
            if magenta(rows[y][x]) and (x, y) not in seen]


# The rider's box on the screen (pixels): horse_ride.h PLAYER_X / GROUND_Y with horse_ride.cpp RIDER_DX / RIDER_DY,
# from the hat to the saddle (the horse's back and neck around it too).
RIDE_BOX = (50, 88, 84, 122)
# horse.cpp duck_sheet(): the lone riders at x -40, 0, 40, 80 and y 0 (screen centre 120, 80).
RIDER_BOX = (60, 56, 215, 104)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    shots = sorted(glob.glob(os.path.join(sys.argv[1], "horse_duckm_*.png"))) + \
        sorted(glob.glob(os.path.join(sys.argv[1], "horse_rider_*.png")))
    if not shots:
        sys.exit(f"no horse_duckm_* / horse_rider_* shots in {sys.argv[1]}")
    bad = 0
    for path in shots:
        name = os.path.basename(path)
        found = holes(read_png(path), RIDER_BOX if name.startswith("horse_rider_") else RIDE_BOX)
        if found:
            bad += 1
            print(f"{name}: {len(found)} hole pixel(s), e.g. {found[:6]}")
    print(f"{len(shots)} shots, {bad} with holes")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
