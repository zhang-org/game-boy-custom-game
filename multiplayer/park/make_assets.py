#!/usr/bin/env python3
"""Copies art, font, sounds and songs out of Christmas Park (gba/) into assets/. Run it again when that art changes.
Needs Pillow, ffmpeg and libxmp (Mac: brew install libxmp; Linux: the libxmp-dev package)."""
import pathlib, re, shutil, subprocess, sys
sys.dont_write_bytecode = True
import make_audio
from PIL import Image

here = pathlib.Path(__file__).resolve().parent
gba = (here / "../../gba").resolve()
g, out = gba / "graphics", here / "assets"
out.mkdir(exist_ok=True)
NAMES = "adam charly billy bo cherry lillian cheng ella aiden alyssa".split()  # character ids, in order
KEY = 0xF81F
h = ["// Made by make_assets.py from Christmas Park's art.", "#pragma once", "#include <stdint.h>",
     "typedef struct { int w, h, frames; const uint16_t *px; } Sheet; // w and h: one frame", "#define CLEAR 0xF81F"]
c = ['#include "assets.h"']


def pixels(path, box=None, opaque=False):
    im = Image.open(path)
    pal = im.getpalette()
    col = [pal[i * 3] >> 3 << 11 | pal[i * 3 + 1] >> 2 << 5 | pal[i * 3 + 2] >> 3 for i in range(len(pal) // 3)]
    im = im.crop(box or (0, 0, im.width, im.height))
    return im.width, im.height, [KEY if i == 0 and not opaque else col[i] for i in im.tobytes()]


def array(name, px):
    c.append(f"static const uint16_t {name}_px[] = {{{','.join(map(str, px))}}};")


def round_candy(w, px):
    """The shop's two hanging peppermints get rings: their four bent arms looked like a swastika."""
    for lx, ly in ((144, 98), (24, 226)):
        near = [(x, y, ((x - lx) ** 2 + (y - ly) ** 2) ** .5) for y in range(ly - 8, ly + 9) for x in range(lx - 8, lx + 9)]
        disc = [(x, y, d) for x, y, d in near if d < 7.3]
        colors = [px[y * w + x] for x, y, d in disc]
        ice = px[ly * w + lx]
        red = max(set(colors) - {ice}, key=colors.count)
        for x, y, d in disc:
            if px[y * w + x] in (ice, red):
                px[y * w + x] = red if 2 <= d < 4.2 or d > 6.2 else ice


def sheet(name, path, fh, box=None, opaque=False, extra=0, fix=None):
    w, hh, px = pixels(g / f"{path}.bmp", box, opaque)
    if fix:
        fix(w, px)
    if extra:  # fill the 20 rows the GBA doesn't have: repeat the bottom's own pattern, so a dither stays a dither (repeating one row made stripes)
        row = lambda y: px[y * w:(y + 1) * w]
        p = min(range(1, 9), key=lambda p: sum(a != b for k in range(8) for a, b in zip(row(hh - 1 - k), row(hh - 1 - k - p))))  # how often it repeats
        # each of the p rows: per pixel, what the last 4 repeats mostly have there, so a lone footprint doesn't become a long line
        tile = [[max(col, key=col.count) for col in zip(*(row(hh - p + j - k * p) for k in range(4)))] for j in range(p)]
        px += [v for i in range(extra) for v in tile[i % p]]
    array(name, px)
    n = (hh + extra) // fh
    c.append(f"const Sheet art_{name} = {{ {w}, {fh}, {n}, {name}_px }};")
    h.append(f"extern const Sheet art_{name}; // {w}x{fh}, {n} frames, {path}.bmp")


SCREEN = (8, 48, 248, 208)  # the part of a 256x256 background the GBA shows
sheet("title", "ui/title_scene", 180, SCREEN, True, 20)
sheet("logo", "ui/title_logo", 40, (8, 8, 248, 48))
sheet("arena", "snowball/snowball_arena", 180, SCREEN, True, 20)
sheet("shop", "climb/climb_bg_shop", 256, None, True, fix=round_candy)
sheet("north", "climb/climb_bg_north", 256, None, True)
sheet("hill", "sled/sled_hill", 256, (0, 0, 256, 256), True)
sheet("night", "ui/ending_sky", 180, SCREEN, True, 20)
for n, path, fh in (
        ("box", "ui/box_tiles", 8), ("select", "ui/select_frame", 64), ("buttons", "ui/controls_buttons", 32), ("medals", "ui/score_medals", 16),
        ("ring", "characters/chr_mini_ring", 16), ("arrow", "characters/chr_mini_arrow", 16),
        ("snowball", "snowball/snowball_ball", 8), ("charge", "snowball/snowball_charge", 8), ("count", "snowball/snowball_count", 16),
        ("heart", "snowball/snowball_heart", 16), ("splat", "snowball/snowball_splat", 16), ("wall", "snowball/snowball_wall", 16),
        ("present", "sled/sled_present", 16), ("obstacles", "sled/sled_obstacles", 32), ("sled", "sled/sled_sled", 32), ("stars", "sled/sled_fx", 16),
        ("puff", "sled/sled_puff", 8), ("platforms", "climb/climb_platforms", 16), ("bits", "climb/climb_bits", 8), ("sprinkles", "climb/climb_sprinkles", 8),
        ("spring", "climb/climb_spring", 16), ("gingerbread", "climb/climb_baby", 16), ("fx", "world/world_fx", 16), ("ornaments", "world/world_ornaments", 16),
        ("pp_ball", "pingpong/pingpong_ball", 8), ("pp_paddle", "pingpong/pingpong_paddle", 16), ("pp_burst", "pingpong/pingpong_burst", 16),
        ("pp_shadow", "pingpong/pingpong_shadow", 8), ("pp_digits", "pingpong/pingpong_digits", 16), ("pp_vbar", "pingpong/pingpong_vbar", 32),
        ("pp_vmark", "pingpong/pingpong_vmark", 8), ("pp_vmeter", "pingpong/pingpong_vmeter", 32), ("pp_vzone", "pingpong/pingpong_vzone", 32),
        ("pp_flake", "pingpong/pingpong_flake", 8), ("pp_light", "pingpong/pingpong_light", 8)):
    sheet(n, path, fh)
sheet("pp_hall", "pingpong/pingpong_hall", 180, (0, 0, 256, 180))
sheet("pp_table", "pingpong/pingpong_table", 180, (0, 0, 256, 180))
sheet("pp_arena", "pingpong/pingpong_arena", 180, (0, 0, 256, 180))  # Ma Long's TV hall: the room multiplayer Ping Pong is played in
sheet("pp_panel", "pingpong/pingpong_arena", 25, (0, 99, 51, 124))  # its score panel, drawn again over everyone: it's on the TV picture
for n, path, fh in (("pp_tvcam", "pingpong/pingpong_tvcam", 32), ("pp_tally", "pingpong/pingpong_tally", 8), ("pp_sparkle", "pingpong/pingpong_gsparkle", 8)):
    sheet(n, path, fh)
# The park map (0145): the multiplayer lobby is the single-player map. Its picture, the layer drawn over people (roofs, treetops),
# and which cells you can walk on and what people stand behind, read from the GBA's layout header so both stay the same
sheet("world", "world/world_map", 512, None, True)
sheet("world_top", "world/world_top", 512)
lay = (gba / "include/sb_world_layout.h").read_text()
rows = re.findall(r'^\s*"([^"]{32})",$', lay.split("world_layout[")[1].split("};")[0], re.M)
objs = re.findall(r"\{ (\d+), (\d+), (\d+), (\d+) \}", lay.split("world_objects[")[1].split("};")[0])
assert len(rows) == 32 and objs
c.append("const char park_layout[32][33] = { " + ", ".join(f'"{r}"' for r in rows) + " };")
c.append(f"const int16_t park_objects[{len(objs)}][4] = {{ " + ", ".join("{ %s, %s, %s, %s }" % o for o in objs) + " };")
c.append(f"const int park_object_count = {len(objs)};")
h.append("extern const char park_layout[32][33]; // the map's 32x32 cells of 16 px, sb_world_layout.h: T # o B H are walls, the rest you can walk on")
h.append("extern const int16_t park_objects[][4]; // x0, x1, top, base in map pixels: a person whose feet are above base (and below top) stands behind it")
h.append("extern const int park_object_count;")
for name in "benches reindeer_yard hay_cells reindeer tree_hooks tree_star tree_present_slots".split():  # what's where round the tree and the map's extras, as plain numbers
    nums = re.search(r"constexpr \w+ world_%s(?:\[\w*\])? = \{(.*?)\};" % name, lay, re.S).group(1)
    nums = re.findall(r"-?\d+", nums)
    c.append(f"const int16_t park_{name}[{len(nums)}] = {{ {', '.join(nums)} }};")
    h.append(f"extern const int16_t park_{name}[{len(nums)}]; // world_{name} of sb_world_layout.h: x, y pairs (reindeer_yard: x0, y0, x1, y1)")
sheet("reindeer", "world/world_reindeer", 32)  # the two outside the Roost: 0 head up, 1 and 2 looking round
# The Christmas tree's lights (2 px tall bulbs on the top layer): their top pixel and color, so they can twinkle
top = Image.open(g / "world/world_top.bmp")
tp, tpal = top.load(), top.getpalette()
bulbs = [(x, y, tp[x, y]) for y in range(140, 262) for x in range(210, 290) if tp[x, y] in (5, 16, 17, 56) and tp[x, y - 1] != tp[x, y]]
assert len(bulbs) >= 8
c.append(f"const int16_t park_lights[{len(bulbs)}][3] = {{ " + ", ".join("{ %d, %d, %d }" % (x, y, tpal[i * 3] >> 3 << 11 | tpal[i * 3 + 1] >> 2 << 5 | tpal[i * 3 + 2] >> 3) for x, y, i in bulbs) + " };")
c.append(f"const int park_light_count = {len(bulbs)};")
h.append("extern const int16_t park_lights[][3]; // x, y in map pixels (the top of a 1x2 bulb), color")
h.append("extern const int park_light_count;")
for kind, path, fh, n in (("people", "characters/chr_%s", 32, 12), ("mini", "characters/chr_%s_mini", 16, 26), ("crowd", "crowd/crowd_%s", 32, 3)):
    for who in NAMES:
        array(f"{kind}_{who}", pixels(g / f"{path % who}.bmp", (0, 0, 16, fh * n))[2])
    c.append(f"const Sheet art_{kind}[10] = {{ {', '.join('{ 16, %d, %d, %s_%s_px }' % (fh, n, kind, who) for who in NAMES)} }};")
    h.append(f"extern const Sheet art_{kind}[10]; // 16x{fh}, {n} frames, by character id")
c.append(f"const uint8_t art_font[] = {{{','.join(map(str, Image.open(g / 'ui/font.bmp').tobytes()))}}};")
h.append("extern const uint8_t art_font[]; // 8x16 letters from '!' on: 0 clear, 1 letter, 2 edge")
widths = [l.split(",")[0].strip() for l in (gba / "include/sb_font_widths.h").read_text().splitlines() if l.strip()[:1].isdigit()]
c.append(f"const int8_t art_font_width[] = {{{','.join(widths)}}};")
h.append("extern const int8_t art_font_width[]; // from ' ' on")

# Sounds: 8-bit, 24000 a second (half of what the core plays)
sfx = sorted(p.stem[4:] for p in (gba / "audio").glob("sfx_*.wav"))
songs = [s for s in "map pingpong sled climb_gift catch horse flappy".split()]
files = []
for s in sfx:
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", gba / f"audio/sfx_{s}.wav", "-ac", "1", "-ar", "24000", "-f", "s8", "-"], capture_output=True, check=True).stdout
    (out / f"sfx_{s}.raw").write_bytes(raw)
    files.append(("sfx_" + s, len(raw)))
def libxmp():  # where libxmp is: Homebrew's on a Mac, else the system's (Linux, like the Park server's Docker build)
    if shutil.which("brew"):
        return subprocess.run(["brew", "--prefix", "libxmp"], capture_output=True, text=True, check=True).stdout.strip()
    for p in ("/usr", "/usr/local"):
        if (pathlib.Path(p) / "include/xmp.h").exists():
            return p
    sys.exit("libxmp is missing (Mac: brew install libxmp; Linux: the libxmp-dev package)")
xmp = libxmp()
subprocess.run(["cc", "-o", out / "render_song", here / "render_song.c", f"-I{xmp}/include", f"-L{xmp}/lib", "-lxmp"], check=True)
for s in songs:
    subprocess.run([out / "render_song", gba / f"audio/{s}_song.mod", out / f"song_{s}.raw"], check=True)
    files.append(("song_" + s, (out / f"song_{s}.raw").stat().st_size))
subprocess.run([sys.executable, here / "make_audio.py", out], check=True) # our newer sounds and songs, made from code
for kind, names, new in (("sfx", sfx, make_audio.SFX), ("song", songs, make_audio.songs())):
    names += new
    files += [(f"{kind}_{n}", (out / f"{kind}_{n}.raw").stat().st_size) for n in new]
asm = ["#ifdef __APPLE__", ".section __TEXT,__const", "#define S(n) .globl _##n %% .private_extern _##n %% _##n: .incbin ", "#else", ".section .note.GNU-stack,\"\",%progbits",
       ".section .rodata", "#define S(n) .global n ; .hidden n ; n: .incbin ", "#endif"] + [f'S({n}) "assets/{n}.raw"' for n, _ in files]
(out / "sounds.S").write_text("\n".join(asm) + "\n")
h.append("enum { SFX_NONE, " + ", ".join("SFX_" + s.upper() for s in sfx) + ", SFX_COUNT };")
h.append("enum { SONG_NONE, " + ", ".join("SONG_" + s.upper() for s in songs) + ", SONG_COUNT };")
h.append("typedef struct { const int8_t *data; int length; } Sound;\nextern const Sound sounds[SFX_COUNT], songs[SONG_COUNT];")
size = dict(files)
s = ['#include "assets.h"'] + [f'extern const int8_t {n}[] __attribute__((visibility("hidden")));' for n, _ in files]
for name, kind, items in (("sounds", "sfx", sfx), ("songs", "song", songs)):
    s.append(f"const Sound {name}[] = {{ {{ 0, 0 }}, " + ", ".join(f"{{ {kind}_{n}, {size[f'{kind}_{n}']} }}" for n in items) + " };")
(out / "sounds.c").write_text("\n".join(s) + "\n")
(out / "assets.h").write_text("\n".join(h) + "\n")
(out / "assets.c").write_text("\n".join(c) + "\n")
print("songs", {n: round(l / 24000) for n, l in files if n.startswith("song")}, "total MB", round(sum(size.values()) / 1e6, 1), len(widths), "letters")
