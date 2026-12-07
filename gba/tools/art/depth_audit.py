"""Depth audit of the town map: is every person drawn in front of / behind the right things, everywhere?

    python3 tools/art/depth_audit.py [--shots DIR] [--all]

The map has two pictures: the ground, and a "top" layer with everything a person can stand in front of or
behind (trees, houses, lamps, snowmen, the Christmas tree). A person sprite can only be in front of the
whole top layer or behind all of it (world_map.cpp: is_behind_something() picks one from the world_objects
boxes). This script checks that choice pixel by pixel, for every character, at every place a person can
stand or walk through (every walkable cell, and every 2 px of every step between two cells, ice included):

  - make_world.py records which object drew each top-layer pixel, and each object's base line (where it
    stands on the ground). A person whose feet are on or below an object's base line is in front of that
    object; above it, behind it.
  - A pixel is drawn WRONG when the person's sprite covers a top-layer pixel they are behind, or a top-layer
    pixel covers the person where they are in front of it. (Anything that can be in front of a person must be
    on the top layer: the ground is always drawn under them.)
  - It also checks the other sprites sorted the same way: the hidden presents (small 16x16 boxes,
    not a 30 px person; against a person walking right by them too), the horse and the reindeer, and the snowman
    outfits.
  - Where a snowball splats (splat_spots(), decision 0109): on the face of the thing it hit, in front of that and
    behind everything that stands in front of it.

A wrong pixel where the other choice (in front / behind) would have been right is a bug in the boxes
(world_objects) or in is_behind_something(). A position where both choices are wrong is a layout problem
(the person overlaps two things that need opposite answers): move something or change the art.

make_world.py runs this audit every time and stops if anything is wrong (so the map can't get worse
without anyone noticing). It also writes world_depth_cells in sb_world_layout.h: for every cell, what a
person standing there must get ('f' in front, 'b' behind, '-' either, nothing overlaps). The dev ROM checks
the game's choice against it every time someone stands on a cell (CHECK FAIL draw_order_map), and uses the
'-' cells to close the draw_order_gap (world_map.cpp sort_people()).

--shots DIR writes a close-up PNG of the map around each wrong spot (before/after pictures for a PR);
--all also lists positions that are right (with how many top-layer pixels each overlaps).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(__file__))
import make_world as mw                     # noqa: E402
from canvas import Canvas, save_png         # noqa: E402

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
CELL, N, W = mw.CELL, mw.N, mw.N * mw.CELL
CHARACTERS = ("adam", "charly", "billy", "lillian", "cheng", "bo", "cherry", "ella", "aiden", "alyssa")
HEAD = 30                                   # world_map.cpp is_behind_something(): head = feet - 30
WALK_FRAMES = range(9)                      # FRAME_DOWN .. FRAME_SIDE_WALK_B (sb_characters.h)


def read_bmp(path):
    """An indexed (4 or 8 bpp) BMP -> (w, h, rows of palette indices); index 0 is transparent."""
    d = open(path, "rb").read()
    offset = struct.unpack("<I", d[10:14])[0]
    w, h, _planes, bpp = struct.unpack("<iiHH", d[18:30])
    stride = ((w * bpp + 7) // 8 + 3) & ~3
    rows = []
    for y in range(abs(h)):
        src = (abs(h) - 1 - y) if h > 0 else y
        row = d[offset + src * stride: offset + (src + 1) * stride]
        if bpp == 8:
            rows.append(list(row[:w]))
        else:
            rows.append([(row[x // 2] >> 4) if x % 2 == 0 else (row[x // 2] & 15) for x in range(w)])
    return w, abs(h), rows


def sprite_masks(path, frame_h, frames, flip_too=False):
    """The union of the opaque pixels of some frames of a sprite sheet: a set of (dx, dy) from the top-left."""
    w, _h, rows = read_bmp(path)
    mask = set()
    for f in frames:
        for y in range(frame_h):
            for x in range(w):
                if rows[f * frame_h + y][x]:
                    mask.add((x, y))
                    if flip_too:
                        mask.add((w - 1 - x, y))
    return mask


def is_behind(kept, cx, feet, height=HEAD):
    """world_map.cpp is_behind_something(), line for line (cx = centre x, feet = feet line, map pixels)."""
    x0, x1, head = cx - 5, cx + 5, feet - height
    behind = False
    for (ox0, ox1, top, base) in kept:
        if x0 < ox1 and x1 > ox0 and top < feet < base:
            behind = True
        elif feet >= base and head < base and cx - 7 < ox1 and cx + 7 > ox0:
            return False
    return behind


class Map:
    """The painted map (make_world.py paint()) with what the audit needs. Pass what make_world.py already
    painted, or nothing to build and paint it here."""

    def __init__(self, world=None, g=None, base=None, top=None):
        world = world or mw     # make_world.py passes itself (run as a script, it isn't the `make_world` module)
        if g is None:
            g = world.build_layout()
            base, top = world.paint(g)
        self.g, self.base, self.top = g, base, top
        self.objects = list(world.OBJECTS)
        self.kept = world.kept_objects(g)
        self.bases = [o[3] for o in self.objects]

    def score(self, mask, left, top_y, feet):
        """For a sprite with these opaque pixels at (left, top_y) whose feet are on line `feet`: the wrong
        pixels if it is drawn in front of the top layer, if it is drawn behind it, and the objects involved."""
        wrong_front = wrong_behind = 0
        owners = set()
        top_px, owner, bases = self.top.px, self.top.owner, self.bases
        for (dx, dy) in mask:
            x, y = left + dx, top_y + dy
            if not (0 <= x < W and 0 <= y < W):
                continue
            i = y * W + x
            if top_px[i] is not None:
                k = owner[i]
                owners.add(k)
                if feet >= bases[k]:
                    wrong_behind += 1       # in front of this object: hidden by mistake if drawn behind
                else:
                    wrong_front += 1        # behind this object: drawn over it by mistake if in front
        return wrong_front, wrong_behind, owners

    def name(self, k):
        x0, x1, top, base = self.objects[k]
        w = x1 - x0
        kind = ("lamp" if w == 6 else "pine" if w == 14 and top % CELL == 8 else "snowman" if w == 14 else
                "christmas_tree" if w == 64 else "building")
        return f"{kind}@{(x0 + x1) // 2 // CELL},{(base - 1) // CELL}"


def enterable(g, x, y):
    return 0 <= x < N and 0 <= y < N and g[y][x] in ".:1234567NP~"


def lattice(g):
    """Every place a person can be: (cell x, cell y, direction 0 = right / 1 = down, offset 0..15). People
    move one cell at a time, straight, by whole pixels (2 walking, 4 running, 3 sliding), so they are always
    on a cell or between two neighbouring cells."""
    for y in range(N):
        for x in range(N):
            if not enterable(g, x, y):
                continue
            yield x, y, 0, 0
            for d, (dx, dy) in enumerate(((1, 0), (0, 1))):
                if enterable(g, x + dx, y + dy):
                    for k in range(1, CELL):
                        yield x, y, d, k


def person_masks():
    chars = {c: sprite_masks(os.path.join(ROOT, "graphics", "characters", f"chr_{c}.bmp"), 32, WALK_FRAMES,
                             flip_too=True) for c in CHARACTERS}
    return chars, set().union(*chars.values())


def audit(m):
    """Works out the best draw order everywhere and every remaining problem.

    Returns (depth, problems, presents):
      depth[y][x][d] = 32 bits, 2 per offset k (0..15) from cell (x, y) to the right (d = 0) or down (d = 1):
                       bit 2k = draw behind the top layer, bit 2k + 1 = nothing on the top layer overlaps
                       (either is fine); both bits set = no one can be there;
      problems       = places where neither choice is right (dicts, for report());
      presents[i]    = hidden present i: bit 0 = drawn behind the top layer, bit 1 = nothing on it overlaps the present
                       (either is fine)."""
    chars, union = person_masks()
    depth = [[[0xFFFFFFFF, 0xFFFFFFFF] for _x in range(N)] for _y in range(N)]     # 3 = nowhere a person can be
    problems = []
    for (x, y, d, k) in lattice(m.g):
        cx = x * CELL + 8 + (k if d == 0 else 0)
        feet = (y + 1) * CELL + (k if d == 1 else 0)
        wf, wb, owners = m.score(union, cx - 8, feet - 32, feet)
        behind = wb < wf
        bits = (1 if behind else 0) | (2 if wf == 0 and wb == 0 else 0)
        for dd in ((0, 1) if k == 0 else (d,)):
            depth[y][x][dd] = (depth[y][x][dd] & ~(3 << (2 * k))) | (bits << (2 * k))
        if min(wf, wb) > 0:
            who = [c for c, mask in chars.items() if min(m.score(mask, cx - 8, feet - 32, feet)[:2]) > 0]
            label = f"cell {x},{y}" if k == 0 else \
                f"step {x},{y}->{x + (d == 0)},{y + (d == 1)} +{k}px"
            problems.append({"label": label, "cx": cx, "feet": feet, "behind": behind, "wrong": min(wf, wb),
                             "objects": sorted(m.name(o) for o in owners), "who": who, "what": "person"})
    # The hidden presents (present i: world_fx frame 16 + i, glinting 16 + count + i, 16x16, feet on the bottom of
    # their cell). Each has its own size, so each is checked with its own shape.
    fx = os.path.join(ROOT, "graphics", "world", "world_fx.bmp")
    presents = []
    for i, (x, y) in enumerate(mw.PRESENT_SPOTS):
        present = sprite_masks(fx, 16, (16 + i, 16 + len(mw.PRESENT_SPOTS) + i))
        cx, feet = x * CELL + 8, (y + 1) * CELL
        wf, wb, owners = m.score(present, cx - 8, feet - 16, feet)
        presents.append((1 if wb < wf else 0) | (2 if wf == 0 and wb == 0 else 0))
        problems += present_neighbours(m, depth, union, present, i, presents[i])
        if min(wf, wb) > 0:
            problems.append({"label": f"present {x},{y}", "cx": cx, "feet": feet, "behind": wb < wf,
                             "wrong": min(wf, wb), "objects": sorted(m.name(o) for o in owners),
                             "who": ["present"], "what": "present"})
    # The pile under the tree (living town, decision 0039: world_fx 37 + i at TREE_PRESENT_SLOTS[i], between the two
    # layers): no box may touch the top layer (Adam: boxes peeking between the lowest branch tips looked drawn over the
    # tree), a guide (Adam's or Charly's standing, walking or cheering frames at their spots) or a walkable cell other
    # than the guides' spots (a box's edge may reach into those cells, beside the guide, never under them).
    guide_mask = set()
    for c in ("adam", "charly"):
        guide_mask |= sprite_masks(os.path.join(ROOT, "graphics", "characters", f"chr_{c}.bmp"), 32, range(12),
                                   flip_too=True)
    guide_px = {(gx * CELL + dx, (gy + 1) * CELL - 32 + dy) for gx, gy in mw.GUIDE_SPOTS for dx, dy in guide_mask}
    for i, (cx, cy) in enumerate(mw.TREE_PRESENT_SLOTS):
        for dx, dy in sprite_masks(fx, 16, (37 + i,)):
            x, y = cx - 8 + dx, cy - 8 + dy
            what = ("the top layer" if m.top.px[y * W + x] is not None else "a guide" if (x, y) in guide_px else
                    "a walkable cell" if enterable(m.g, x // CELL, y // CELL) and
                    (x // CELL, y // CELL) not in mw.GUIDE_SPOTS else None)
            if what:
                problems.append({"label": f"tree pile present {i} at {x},{y}", "cx": cx, "feet": cy + 8,
                                 "behind": True, "wrong": 1, "objects": [what], "who": ["present"],
                                 "what": "tree pile"})
                break
    # The horse and the reindeer are always in front of the top layer (world_map.cpp: sort_sprite(.., false)).
    animals = (("horse", "world_horse.bmp", mw.HORSE[0], mw.HORSE[1] + 16),
               ("reindeer_a", "world_reindeer.bmp", mw.REINDEER[0][0], mw.REINDEER[0][1] + 16),
               ("reindeer_b", "world_reindeer.bmp", mw.REINDEER[1][0], mw.REINDEER[1][1] + 16))
    for name, bmp, cx, feet in animals:
        mask = sprite_masks(os.path.join(ROOT, "graphics", "world", bmp), 32, (0, 1, 2))
        wf, _wb, owners = m.score(mask, cx - 16, feet - 32, feet)
        if wf:
            problems.append({"label": name, "cx": cx, "feet": feet, "behind": False, "wrong": wf,
                             "objects": sorted(m.name(o) for o in owners), "who": [name], "what": "animal"})
    # Snowman outfits are always over the top layer (z 2): nothing standing in front of the snowman may overlap.
    for (x, y) in mw.SNOWMEN:
        cx, feet = x * CELL + 8, (y + 1) * CELL
        for frame, dy in ((7, -16), (8, 3), (9, -10)):     # world_fx frame, world_map.cpp outfit_dy
            wf, _wb, owners = m.score(sprite_masks(fx, 16, (frame,)), cx - 8, y * CELL + dy - 8, feet)
            if wf:
                problems.append({"label": f"snowman outfit {x},{y}", "cx": cx, "feet": feet, "behind": False,
                                 "wrong": wf, "objects": sorted(m.name(o) for o in owners), "who": ["outfit"],
                                 "what": "outfit"})
                break
    return depth, problems, presents


def present_neighbours(m, depth, union, present, i, bits):
    """You and a hidden present (decision 0109): wherever your sprite covers it, on a cell or mid-step, whoever stands
    lower on the screen must be in front. On different BG priorities that only works the right way round (the lower one
    in front of the top layer, the higher one behind it); world_map.cpp sort_people() moves the one where "either" is
    fine. Returns the places where neither can move."""
    px, py = mw.PRESENT_SPOTS[i]
    boxes = {(px * CELL + dx, py * CELL + dy) for dx, dy in present}
    feet_p = (py + 1) * CELL
    out = []
    for (x, y, d, k) in lattice(m.g):
        if abs(x - px) > 2 or not -2 <= y - py <= 3:
            continue
        left, feet = x * CELL + (k if d == 0 else 0), (y + 1) * CELL + (k if d == 1 else 0)
        both = sum((left + dx, feet - 32 + dy) in boxes for dx, dy in union)
        you = depth[y][x][d] >> (2 * k) & 3
        if both and not (you & 2 or bits & 2) and (you & 1) != (bits & 1) and (feet < feet_p) != bool(you & 1):
            out.append({"label": f"present {px},{py} and you at {x},{y} +{k}px", "cx": left + 8, "feet": feet,
                        "behind": bool(you & 1), "wrong": both, "objects": ["present"], "who": ["you"],
                        "what": "present"})
    return out


SOLID = "T#oBH"                             # world_map.cpp solid_tile()
SPLAT_DIRS = ((0, 1), (0, -1), (-1, 0), (1, 0), (0, -1))    # down, up, left, right, and up at something right above you


def splat_spots(m):
    """Where a snowball splats on the map itself (decision 0109), for every free cell next to something solid, thrown each
    way: [(cell x, cell y, case, splat x, splat y, line, bits)], cases as SPLAT_DIRS, sorted.

      line: the base line of the thing hit. The splat is on its face, so it's in front of everything standing on that line
            or higher, people too, and behind everything lower.
      bits: as in `depth`: 1 = behind the top layer, 2 = either. 4 = it hit the BACK of something that hides you (the
            big tree, from behind): it splats there, out of sight.

    The splat may move a few pixels from where it would land, to a spot where one of the two is right for every pixel
    (the next tree's tip isn't under it), it's on the thing it hit, and your own head doesn't hide it."""
    splat = sprite_masks(os.path.join(ROOT, "graphics", "world", "world_fx.bmp"), 16, (4,))
    _chars, union = person_masks()
    out = []
    for y in range(N):
        for x in range(N):
            for case, (dx, dy) in enumerate(SPLAT_DIRS):
                hx, hy = x + dx, y + dy
                if not enterable(m.g, x, y) or not (0 <= hx < N and 0 <= hy < N) or m.g[hy][hx] not in SOLID:
                    continue
                out.append((x, y, case) + splat_spot(m, splat, union, x, y, case, hx, hy))
    return out


def splat_spot(m, splat, union, x, y, case, hx, hy):
    top_px, owner, bases = m.top.px, m.top.owner, m.bases
    bottom = (hy + 1) * CELL
    # The thing hit: of everything drawn in that cell that stands on its bottom edge or lower, the one furthest back.
    seen = {owner[i] for yy in range(hy * CELL, bottom) for i in range(yy * W + hx * CELL, yy * W + hx * CELL + CELL)
            if top_px[i] is not None and bases[owner[i]] >= bottom - 6}
    # (The lower part of a big house is on the ground layer: then the house whose box the cell is in.)
    seen = seen or {k for k, (x0, x1, top, base) in enumerate(m.objects)
                    if x0 <= hx * CELL + 8 < x1 and top <= hy * CELL and base >= bottom}
    hit = min(seen, key=lambda k: (bases[k], k)) if seen else None
    x0, x1, box_top, _base = m.objects[hit] if seen else (hx * CELL, (hx + 1) * CELL, hy * CELL, bottom)
    line = max(bottom, bases[hit]) if seen else bottom
    cx = hx * CELL + 8
    cy = y * CELL + (4 if dy_of(case) == 0 else 20 if dy_of(case) > 0 else -4 if case == 1 else -21)
    if case == 0 and hit is not None:
        tall = min(yy for yy in range(W) if any(owner[yy * W + xx] == hit and top_px[yy * W + xx] is not None
                                                for xx in range(hx * CELL + 4, hx * CELL + 12)))
        if hy * CELL - tall > 28:
            return cx, hy * CELL - 8, hy * CELL + 1, 1 | 4
    you = {(x * CELL + dx, (y + 1) * CELL - 32 + dy) for dx, dy in union} if case == 4 else ()
    best = None
    for oy in range(-10, 18 if case == 4 else 11):
        for ox in range(-6, 7):
            front = back = off = hidden = 0
            for dx, dy in splat:
                xx, yy = cx + ox - 8 + dx, cy + oy - 8 + dy
                if not (0 <= xx < W and 0 <= yy < W):
                    off += 1
                    continue
                i = yy * W + xx
                k = owner[i] if top_px[i] is not None else None
                if k is not None and bases[k] > line:
                    front += 1
                elif k is not None:
                    back += 1
                if k != hit and not (k is None and x0 <= xx < x1 and box_top <= yy < line):
                    off += 1
                if (xx, yy) in you:
                    hidden += 1
            cost = 40 * min(front, back) + 6 * front + 3 * hidden + 2 * off + 3 * (abs(ox) + abs(oy))
            if best is None or cost < best[0]:
                best = (cost, cx + ox, cy + oy, (1 if back < front else 0) | (2 if not front and not back else 0),
                        min(front, back))
    if best[4]:
        print(f"depth audit: a splat at {hx},{hy} from {x},{y} is {best[4]} px wrong at best")
    return best[1], best[2], line, best[3]


def dy_of(case):
    return SPLAT_DIRS[case][1]


def sweep_spots(m):
    """The cells for the dev ROM's depth sweep: where a person standing there overlaps the top layer (row by
    row, top to bottom)."""
    _chars, union = person_masks()
    spots = []
    for y in range(N):
        for x in range(N):
            if enterable(m.g, x, y) and m.g[y][x] != "~":
                cx, feet = x * CELL + 8, (y + 1) * CELL
                wf, wb, owners = m.score(union, cx - 8, feet - 32, feet)
                if owners:
                    spots.append((x, y))
    return spots


def compose(m, cx, feet, behind, sheet, out, frame=0, scale=3, radius=40):
    """A close-up PNG of the map around (cx, feet) with a character drawn the way the game draws it."""
    w, _h, rows = read_bmp(sheet)
    d = open(sheet, "rb").read()
    offset = struct.unpack("<I", d[10:14])[0]
    pal = [(d[54 + i * 4 + 2], d[54 + i * 4 + 1], d[54 + i * 4]) for i in range((offset - 54) // 4)]
    x0, y0 = max(0, cx - radius * 2), max(0, feet - radius * 2)
    x1, y1 = min(W, cx + radius * 2), min(W, feet + radius)
    c = Canvas(x1 - x0, y1 - y0)
    left, top_y = cx - 8, feet - 32

    def sprite_at(x, y):
        if left <= x < left + 16 and top_y <= y < top_y + 32:
            v = rows[frame * 32 + y - top_y][x - left]
            return pal[v] if v else None
        return None
    for y in range(y0, y1):
        for x in range(x0, x1):
            i = y * W + x
            col = m.base.px[i] if m.base.px[i] is not None else mw.SNOW
            s, t = sprite_at(x, y), m.top.px[i]
            for layer in ((s, t) if behind else (t, s)):      # drawn in this order, the last one on top
                if layer is not None:
                    col = layer
            c.px[(y - y0) * c.w + (x - x0)] = col
    save_png(out, c, scale=scale)


def report(problems):
    if not problems:
        print("depth audit: every character, on every cell and every pixel of every step, is drawn right "
              "(and the presents, animals and snowman outfits)")
        return
    print(f"depth audit: {len(problems)} place(s) where neither in front nor behind is right "
          "(move something or change the art):")
    for p in problems:
        print(f"  {p['label']}: {p['wrong']} px wrong at best ({', '.join(p['objects'])}; "
              f"{', '.join(p['who'][:4])}{'...' if len(p['who']) > 4 else ''})")


def main():
    shots = None
    if "--shots" in sys.argv:
        shots = sys.argv[sys.argv.index("--shots") + 1]
        os.makedirs(shots, exist_ok=True)
    m = Map()
    _depth, problems, _presents = audit(m)
    report(problems)
    if shots:
        seen = set()
        for p in problems:
            key = (p["cx"] // CELL, (p["feet"] - 1) // CELL)
            if key in seen or p["what"] != "person":
                continue
            seen.add(key)
            compose(m, p["cx"], p["feet"], p["behind"],
                    os.path.join(ROOT, "graphics", "characters", f"chr_{p['who'][0]}.bmp"),
                    os.path.join(shots, f"depth_{key[0]}_{key[1]}.png"), frame=3)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
