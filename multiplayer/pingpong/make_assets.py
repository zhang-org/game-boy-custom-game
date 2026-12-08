#!/usr/bin/env python3
"""Copies the Ping Pong art, font and sounds out of Christmas Park into assets/ (reads that folder, never
writes to it). Only needed again when that art changes. Needs Pillow, ffmpeg, and Docker for the song."""
import pathlib, subprocess, sys, wave
from PIL import Image

here = pathlib.Path(__file__).resolve().parent
gba = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else here / "../../gba").resolve()
out = here / "assets"
out.mkdir(exist_ok=True)
NAMES = "adam charly billy bo cherry lillian cheng ella aiden alyssa".split()
KEY = 0xF81F  # transparent
h = ["// Made by make_assets.py from Christmas Park's art.", "#pragma once", "#include <stdint.h>",
     "typedef struct { int w, h; const uint16_t *px; } Sheet; // h: one frame", "#define CLEAR 0xF81F"]
c = ['#include "assets.h"']


def rgb(p):
    return p[0] >> 3 << 11 | p[1] >> 2 << 5 | p[2] >> 3


def pixels(path, rows=None, opaque=False):
    im = Image.open(path)
    pal = im.getpalette()
    col = [rgb(pal[i * 3:i * 3 + 3]) for i in range(len(pal) // 3)]
    data = im.crop((0, 0, im.width, rows or im.height)).tobytes()
    return im.width, [KEY if i == 0 and not opaque else col[i] for i in data]


def array(name, px):
    c.append(f"static const uint16_t {name}_px[] = {{{','.join(map(str, px))}}};")


def sheet(name, path, frame_h, rows=None):
    w, px = pixels(path, rows)
    array(name, px)
    c.append(f"const Sheet {name} = {{ {w}, {frame_h}, {name}_px }};")
    h.append(f"extern const Sheet {name};")


g = gba / "graphics"
for n, fh, rows in (("hall", 180, 180), ("table", 180, 180), ("ball", 8, None), ("paddle", 16, None), ("burst", 16, None), ("shadow", 8, None),
                    ("digits", 16, None), ("vbar", 32, None), ("vmark", 8, None), ("vmeter", 32, None), ("vzone", 32, None), ("flake", 8, None), ("light", 8, None)):
    sheet("art_" + n, g / f"pingpong/pingpong_{n}.bmp", fh, rows)
sheet("art_select", g / "ui/select_frame.bmp", 64)
for kind, folder, prefix, rows in (("people", "characters", "chr", 384), ("crowd", "crowd", "crowd", 96)):
    for n in NAMES:
        _, px = pixels(g / folder / f"{prefix}_{n}.bmp", rows)
        array(f"{kind}_{n}", px)
    c.append(f"const Sheet art_{kind}[10] = {{ {', '.join('{ 16, 32, %s_%s_px }' % (kind, n) for n in NAMES)} }};")
    h.append(f"extern const Sheet art_{kind}[10];")
font = Image.open(g / "ui/font.bmp")
c.append(f"const uint8_t art_font[] = {{{','.join(map(str, font.tobytes()))}}};")
h.append("extern const uint8_t art_font[]; // 8x16 letters from '!' on: 0 clear, 1 letter, 2 edge")
widths = [l.split(",")[0].strip() for l in (gba / "include/sb_font_widths.h").read_text().splitlines() if l.strip()[:1].isdigit()]
assert len(widths) >= 95, len(widths)
c.append(f"const int8_t art_font_width[] = {{{','.join(widths)}}};")
h.append("extern const int8_t art_font_width[]; // from ' ' on")

# Sounds: 8-bit, 24000 a second (half of what the core plays)
def sound(name, path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "1", "-ar", "24000", "-f", "s8", "-"], capture_output=True, check=True).stdout
    (out / f"{name}.raw").write_bytes(raw)
    return len(raw)


SFX = "paddle smash pp_perfect pp_charged whoosh bounce bump point miss record select confirm back".split()
h.append("enum { SFX_NONE, " + ", ".join("SFX_" + s.upper() for s in SFX) + ", SFX_COUNT };")
lengths = [sound("sfx_" + s, gba / f"audio/sfx_{s}.wav") for s in SFX]
subprocess.run(["docker", "run", "--rm", "-v", f"{gba / 'audio'}:/a:ro", "-v", f"{out}:/o", "debian:bookworm-slim", "sh", "-c",
                "apt-get update -qq >/dev/null; apt-get install -y -qq openmpt123 >/dev/null 2>&1; cp /a/pingpong_song.mod /tmp/s.mod; cd /tmp; "
                "openmpt123 --batch --quiet --render --samplerate 48000 --channels 1 --no-float --force --repeat 0 s.mod >/dev/null 2>&1; cp s.mod.wav /o/song.wav"], check=True)
song = sound("song", out / "song.wav")
(out / "song.wav").unlink()
asm = [".section .rodata"]
for n in ["sfx_" + s for s in SFX] + ["song"]:
    asm += [f".global {n}", f".hidden {n}", f"{n}: .incbin \"assets/{n}.raw\""]
asm.append('.section .note.GNU-stack,"",%progbits')
(out / "sounds.s").write_text("\n".join(asm) + "\n")
h.append("typedef struct { const int8_t *data; int length; } Sound;")
h.append("extern const Sound sounds[SFX_COUNT];\nextern const Sound music;")
hidden = '__attribute__((visibility("hidden")))'
s = ['#include "assets.h"', "#ifdef NO_SOUND // the Mac test", "const Sound sounds[SFX_COUNT];", "const Sound music;", "#else"]
s += [f"extern const int8_t {n}[] {hidden};" for n in ["sfx_" + x for x in SFX] + ["song"]]
s.append("const Sound sounds[SFX_COUNT] = { { 0, 0 }, " + ", ".join(f"{{ sfx_{n}, {l} }}" for n, l in zip(SFX, lengths)) + " };")
s += [f"const Sound music = {{ song, {song} }};", "#endif"]
(out / "sounds.c").write_text("\n".join(s) + "\n")
(out / "assets.h").write_text("\n".join(h) + "\n")
(out / "assets.c").write_text("\n".join(c) + "\n")
print("song", song / 24000, "s;", len(widths), "letters")
