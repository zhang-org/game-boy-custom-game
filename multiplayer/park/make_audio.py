#!/usr/bin/env python3
"""make_audio.py FOLDER: makes the sounds and songs that only multiplayer has, as 8-bit mono, 24000 samples a second
(sfx_NAME.raw and song_NAME.raw). Needs nothing but Python. All tunes are our own.

A song is note text: 8 steps a bar, "-" holds, "." rests. Each song checks itself: on beats 1 and 3 the tune and the
bass must be in the chord, and every note in the key or in `passing` (the chromatic notes meant to be there)."""
import math, pathlib, random, sys

SR, TAU = 24000, 2 * math.pi
PC = {n: i for names in ("C C# D D# E F F# G G# A A# B", "C Db D Eb E F Gb G Ab A Bb B") for i, n in enumerate(names.split())}
KINDS = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "m7": (0, 3, 7, 10), "dim": (0, 3, 6)}


def midi(note): return PC[note[:-1]] + 12 * int(note[-1]) + 12
def hz(m): return 440 * 2 ** ((m - 69) / 12)


def halves(text):
    """'C F/G7' -> the chord of every half bar, as (root, intervals)"""
    out = []
    for bar in text.split():
        for ch in (bar.split("/") * 2)[:2]:
            root = ch[:2] if ch[1:2] in ("#", "b") else ch[:1]
            out.append((PC[root], KINDS[ch[len(root):]]))
    return out


# ---- instruments: harmonics, fade per second, level it fades to, attack, how long it rings after the note
INSTRUMENTS = {
    "chip": ([math.sin(math.pi * n * .25) / n * 1.4 for n in range(1, 30)], 9, .35, .002, .02),
    "square": ([(n % 2) / n for n in range(1, 30)], 6, .5, .002, .02),
    "organ": ([.8, .7, .5, .45, 0, .25, 0, .22], 1, .85, .004, .02),
    "stab": ([.8, .7, .5, .45, 0, .25, 0, .22], 14, .2, .003, .02),
    "night": ([math.sin(math.pi * n * .125) / n * 1.8 for n in range(1, 14)], 2, .6, .012, .08),
    "reed": ([.5, .2, .6, .2, .4, .1, .2], 4, .5, .008, .03),
    "bell": ([.8, .3, .2, .12], 7, 0, .001, .3),
    "pluck": ([.8, .45, .3, .15, .1, .06], 18, 0, .001, .05),
    "bass": ([.7, .7, .5, .35, .25, .18, .12, .08], 7, .4, .003, .02),  # strong overtones: the speaker has no bass
    "tuba": ([.45, .8, .75, .55, .4, .25, .15, .1, .06], 4, .55, .012, .03),
}
notes = {}


def note(kind, m, length):
    """one note, `length` samples and its ring"""
    if (kind, m, length) not in notes:
        parts, fade, level, attack, ring = INSTRUMENTS[kind]
        f, size = hz(m), 1024
        parts = [(n + 1, a) for n, a in enumerate(parts) if (n + 1) * f < 10000]
        table = [sum(a * math.sin(TAU * n * i / size) for n, a in parts) for i in range(size)]
        total, up, down = length + int(ring * SR), int(attack * SR), int(ring * SR)
        step = f * size / SR
        notes[kind, m, length] = [table[int(i * step) & 1023] * (level + (1 - level) * math.exp(-fade * i / SR)) * min(1, i / up, (total - i) / down)
                                  for i in range(total)]
    return notes[kind, m, length]


# ---- sound tools
def tone(f, to, seconds, wave="sine", fade=3., attack=.002):
    """slides from f to `to`; fade is over the whole sound"""
    out, p, n = [], 0., int(SR * seconds)
    size, parts = 512, {"sine": [1], "square": [1, 0, .33, 0, .2, 0, .14], "soft": [1, .4, .2, .1], "saw": [1 / k for k in range(1, 11)]}[wave]
    top = max(f, to)
    table = [sum(a * math.sin(TAU * (k + 1) * i / size) for k, a in enumerate(parts) if (k + 1) * top < 11000) for i in range(size)]
    for i in range(n):
        p += f * (to / f) ** (i / n) * size / SR
        out.append(table[int(p) & 511] * math.exp(-fade * i / n) * min(1, i / (attack * SR), (n - i) / 60))
    return out


def noise(seconds, fade=4., seed=1, attack=.001):
    r, n = random.Random(seed), int(SR * seconds)
    return [(r.random() * 2 - 1) * math.exp(-fade * i / n) * min(1, i / (attack * SR), (n - i) / 60) for i in range(n)]


def band(x, f, q=1., loop=False):
    """lets through what is around f Hz; loop: x repeats, so the end runs into the start"""
    w = TAU * f / SR
    al = math.sin(w) / (2 * q)
    b, a1, a2 = al / (1 + al), -2 * math.cos(w) / (1 + al), (1 - al) / (1 + al)
    x1 = x2 = y1 = y2 = 0.
    for _ in range(2 if loop else 1):
        out = []
        for v in x:
            y = b * (v - x2) - a1 * y1 - a2 * y2
            x1, x2, y1, y2 = v, x1, y, y1
            out.append(y)
    return out


def ping(f, seconds=.2, fade=5.): return mix(tone(f, f, seconds, fade=fade), vol(tone(f * 2.76, f * 2.76, seconds, fade=fade * 2), .3))
def vol(x, v): return [s * v for s in x]
def at(seconds, x): return [0.] * int(seconds * SR) + x
def mix(*xs): return [sum(v) for v in zip(*(x + [0.] * (max(map(len, xs)) - len(x)) for x in xs))]
def run(fs, gap, last=.25, kind=lambda f, s: tone(f, f, s, "square")): return mix(*(at(i * gap, kind(f, last if f == fs[-1] and i == len(fs) - 1 else gap * 1.5)) for i, f in enumerate(fs)))
def shape(x, fn): return [v * fn(i / SR) for i, v in enumerate(x)]


def crowd(seconds, people, vowel, bend, seed):
    """voices with their own pitch, start and wobble, all on one vowel (its formants in Hz)"""
    r, out = random.Random(seed), [0.] * int(SR * seconds)
    for _ in range(people):
        f, start, wob, ph = r.uniform(170, 460), r.uniform(0, .14), r.uniform(4, 7), r.random()
        parts = [(k, sum(g * math.exp(-((k * f - c) / w) ** 2) for c, w, g in vowel)) for k in range(1, 24) if k * f < 5000]
        table = [sum(a * math.sin(TAU * (k * i / 512 + k * k * ph)) for k, a in parts) for i in range(512)]
        p, s, n = 0., int(start * SR), int(SR * (seconds - start - r.uniform(0, .12)))
        for i in range(n):
            t = i / n
            p += f * bend(t) * (1 + .02 * math.sin(TAU * wob * i / SR + ph * 9)) * 512 / SR
            out[s + i] += table[int(p) & 511] * min(1, i / 1500, (1 - t) * 2.5)
    return out


def again(x, fade=.08):
    """For a sound that goes on: play it again every len(x) samples. The end of one fades out exactly as the next fades in,
    so together they are the loop itself, and one that comes a frame late does not click."""
    n = int(fade * SR)
    return [v * i / n for i, v in enumerate(x[:n])] + x[n:] + [v * (1 - i / n) for i, v in enumerate(x[:n])]


def grains(seconds, count, f, seed):
    """little crunches all over a loop"""
    r, n = random.Random(seed), int(SR * seconds)
    out = [0.] * n
    for k in range(count):
        s, a = r.randrange(n), r.uniform(.3, 1)
        for i, v in enumerate(band(noise(.025, 5, seed * 99 + k), f * r.uniform(.6, 1.6), 2)):
            out[(s + i) % n] += v * a
    return out


def wobble(*waves):  # whole numbers of turns a second, so it fits in a loop
    return lambda t: 1 + sum(a * math.sin(TAU * f * t + f) for f, a in waves)


def flat(seconds, seed): return [random.Random(seed * 1e6 + i).random() * 2 - 1 for i in range(int(seconds * SR))]


# ---- the effects: loudness in dB, then the sound
HORN = [233, 311, 392, 466]
AH = [(800, 260, 1), (1250, 260, .8), (2700, 400, .35)]
AW = [(600, 180, 1), (900, 200, .7), (2500, 350, .12)]
SFX = {
    "goal": (-11, lambda: shape(band(mix(*(tone(f * d, f * d, 1.3, "saw", 0, .03) for f in HORN for d in (1, 1.006))), 900, .6), lambda t: min(1, (1.3 - t) / .2))),
    "whistle": (-13, lambda: shape(mix(tone(2350, 2420, .5, "sine", 0, .01), tone(2560, 2640, .5, "sine", 0, .01), vol(band(noise(.5, 0), 2600, 2), .5)),
                                   lambda t: (.6 + .4 * math.sin(TAU * 38 * t)) * min(1, (.5 - t) / .06))),
    "puck": (-14, lambda: mix(tone(1700, 1100, .08, "soft", 6, .0005), vol(band(noise(.05, 6), 2600, 1), 1.4))),
    "bodycheck": (-12, lambda: mix(tone(620, 260, .22, "soft", 5), vol(band(noise(.28, 7), 700, .7), 2.5), at(.04, vol(band(noise(.24, 5, 2), 2300, 4), 1.4)))),
    "light_out": (-14, lambda: mix(*(at(i * .065, mix(ping(f, .12, 6), vol(band(noise(.03, 5, i), 3000, 1), 1.5))) for i, f in enumerate((2637, 2217, 1760, 1319))), at(.26, vol(tone(900, 420, .2, "soft", 2), .5)))),
    "hop": (-13, lambda: tone(620, 1180, .1, "soft", 2.5)),
    "empty": (-13, lambda: mix(*(at(i * .15, tone(f, f * .8, .13 + .1 * (i == 2), "square", 2)) for i, f in enumerate((740, 587, 440))))),
    "saw": (-14, lambda: mix(*(at(d, shape(band(noise(.2, .5, 3 + i, .02), f, 1.6), lambda t, r=r: .25 + (t * r % 1))) for i, (d, f, r) in enumerate(((0, 1700, 95), (.22, 2500, 120)))))),
    "sew": (-14, lambda: mix(*(at(i * .042, mix(tone(f, f * .8, .035, "soft", 5, .0005), vol(band(noise(.03, 5, i), 3000, 1.5), 1.2))) for i, f in enumerate([1500, 1150] * 5)), vol(tone(470, 490, .43, "saw", .3), .15))),
    "hammer": (-14, lambda: mix(*(at(d, vol(mix(ping(2090, .16, 7), tone(820, 560, .07, "soft", 5, .0005), band(noise(.04, 6), 1800, 1)), v)) for d, v in ((0, .8), (.15, 1))))),
    "toy_done": (-12, lambda: mix(run((784, 988, 1175), .06, .07), at(.18, ping(1568, .32, 5)), at(.18, vol(tone(1568, 1568, .2, "square", 4), .4)), at(.3, vol(tone(1500, 2300, .07, "soft", 1), .5)))),
    "order_ok": (-12, lambda: mix(ping(1319, .3, 5), at(.1, ping(1760, .4, 5)), at(.1, vol(tone(880, 880, .2, "square", 4), .4)), at(.1, vol(band(noise(.2, 5), 3800, 3), .7)))),
    "order_fail": (-12, lambda: mix(*(at(d, mix(tone(415, 400, s, "square", f), tone(440, 424, s, "square", f))) for d, s, f in ((0, .13, .5), (.17, .28, 1.5))))),
    "key": (-13, lambda: mix(*(at(d, vol(ping(f, .2, 6), v)) for d, f, v in ((0, 2093, .8), (.04, 2794, .4), (.08, 2349, .6), (.15, 3136, 1))))),
    "door_open": (-13, lambda: mix(tone(1000, 600, .05, "soft", 4), vol(band(noise(.04, 4), 2000, 1), 1.5), at(.08, vol(shape(band(noise(.36, .5, 5, .05), 800, 1), lambda t: .6 + .4 * math.sin(TAU * 22 * t)), 1.6)),
                                   at(.42, vol(tone(700, 480, .1, "soft", 4), .9)), at(.42, vol(ping(1175, .25, 5), .6)), at(.48, vol(ping(1760, .3, 5), .6)))),
    "button": (-14, lambda: mix(tone(1300, 650, .06, "soft", 4, .0005), at(.045, vol(tone(650, 520, .06, "soft", 4), .7)), band(noise(.02, 4), 2800, 1))),
    "push": (-14, lambda: shape(mix(vol(band(noise(.45, .8, 7, .03), 750, 1.3), 2), band(noise(.45, .8, 8, .03), 1700, 2)), lambda t: .3 + abs(math.sin(math.pi * 17 * t + 2 * math.sin(9 * t))))),
    "elevator": (-16.4, lambda: again(shape([sum(a * math.sin(TAU * f * i / SR) for f, a in ((220, .5), (440, 1), (444, .6), (660, .6), (880, .4), (1320, .25))) for i in range(12000)], wobble((8, .15))))),
    "ball_roll": (-16.4, lambda: again(mix(shape(band(flat(.5, 2), 560, 1, True), wobble((4, .45), (10, .2))), vol(grains(.5, 26, 1500, 3), .9)))),
    "ball_fall": (-12, lambda: mix(tone(1900, 520, .6, "soft", .8), at(.58, vol(band(noise(.25, 5), 650, .8), 3)))),
    "obstacle": (-12, lambda: mix(vol(band(noise(.2, 5), 900, .6), 2.5), tone(760, 330, .12, "square", 4), *(at(d, vol(tone(f, f * .7, .05, "soft", 4), .7)) for d, f in ((.07, 1500), (.13, 1100), (.18, 1800), (.25, 900), (.31, 1300))))),
    "avalanche": (-16.4, lambda: again(mix(shape(band(flat(1, 4), 480, .9, True), wobble((1, .2), (3, .2), (7, .15))), shape(vol(band(flat(1, 5), 1100, .9, True), .5), wobble((2, .3), (5, .3))), vol(grains(1, 50, 1800, 6), .7)))),
    "rescue": (-12, lambda: mix(tone(420, 1050, .2, "soft", .3), at(.2, tone(1047, 1047, .09, "square", 2)), at(.28, tone(1397, 1397, .2, "square", 4)), at(.28, vol(ping(2794, .25), .3)))),
    "snowed": (-12, lambda: mix(vol(band(noise(.3, 4, 9, .01), 600, .6), 3), at(.16, tone(660, 560, .13, "soft", 2)), at(.3, tone(523, 390, .24, "soft", 2)))),
    "cheer": (-13, lambda: mix(crowd(1.5, 26, AH, lambda t: 1 + .35 * min(1, t * 5) - .15 * t, 1), vol(shape(band(noise(1.5, 1, 11, .1), 1700, .7), lambda t: .6 + .4 * math.sin(TAU * 11 * t)), 5))),
    "aww": (-13, lambda: crowd(1.1, 22, AW, lambda t: 1.3 - .45 * t ** .7, 2)),
    "tick": (-15, lambda: mix(tone(1900, 1700, .035, "soft", 6, .0003), band(noise(.015, 5), 3000, 1))),
    "tick_fast": (-14, lambda: mix(tone(2700, 2500, .03, "soft", 5, .0003), band(noise(.012, 5), 3500, 1))),
    "win": (-11, lambda: mix(run((784, 988, 784, 1175, 1319), .09, .1), at(.45, tone(1568, 1568, .4, "square", 3)), at(.45, vol(tone(988, 988, .4, "square", 3), .6)), at(.45, vol(ping(3136, .4, 4), .4)))),
    "lose": (-12, lambda: mix(run((784, 740, 622), .15, .16), at(.45, shape(tone(523, 494, .38, "square", 2), lambda t: 1 + .25 * math.sin(TAU * 7 * t))))),
    "thud": (-12, lambda: mix(tone(190, 70, .16, "soft", 5), vol(band(noise(.14, 6, 12), 800, .8), 2.4), at(.015, vol(band(noise(.09, 7, 13), 2300, 1.4), .7)))),  # a snowball hits someone on the park map (0148)
}

# ---- drums
DRUMS = {
    "k": lambda: mix(tone(420, 90, .11, "soft", 5), vol(band(noise(.02, 5), 1500, 1), .6)),
    "s": lambda: mix(vol(band(noise(.13, 6), 2600, .5), 1.1), vol(tone(420, 300, .07, "soft", 5), .5)),
    "r": lambda: vol(band(noise(.06, 5, 2), 2600, .6), .6),  # a light snare tap
    "h": lambda: vol(band(noise(.035, 6, 3), 7000, .8), .5),
    "c": lambda: vol(mix(*(at(d, band(noise(.07, 6, 4), 1500, 1.2)) for d in (0, .011, .022))), 1.2),
    "w": lambda: vol(tone(1250, 1150, .05, "soft", 6), .6),  # wood block
    "W": lambda: vol(tone(900, 830, .05, "soft", 6), .6),
    "i": lambda: vol(ping(2090, .14, 6), .35),  # a small hammer on iron
    "j": lambda: vol(mix(*(tone(f, f, .12, fade=6) for f in (3150, 4020, 4870, 5730)), band(noise(.06, 6, 5), 7000, 1)), .16),  # sleigh bells
    "t": lambda: vol(mix(tone(640, 420, .12, "soft", 4), band(noise(.04, 5), 900, 1)), .8),  # tom
    "x": lambda: vol(band(noise(.5, 6, 6), 5000, .4), .7),  # cymbal
}


def follow(chords, pattern, octave, per=8):
    """notes made from the chords: 1 2 3 4 = going up (4: the seventh, or the root again), 5 6 = 2 and 3 an octave up, c = all"""
    out, steps = [], pattern.split()
    for i, (root, kind) in enumerate(halves(chords)):
        up = [12 * octave + 12 + root + k for k in kind]
        up = up + ([up[0] + 12] if len(up) == 3 else []) + [up[1] + 12, up[2] + 12]
        part = (i * per // 2) % len(steps)
        out += [up[:3] if s == "c" else [up[int(s) - 1]] if s in "123456" else s for s in steps[part:part + per // 2]]
    return out


def read(text): return [[midi(s)] if s not in "-." else s for s in text.replace("|", " ").split()]


def song(name, bpm, key, chords, tracks, drums, swing=.5, passing="", drum=1.):
    """tracks: (instrument, volume, steps, steps a bar, role). swing: the part of a beat its first half takes"""
    beat, bars, ch = SR * 60 / bpm, len(halves(chords)) // 2, halves(chords)
    total = round(bars * 4 * beat)
    out = [0.] * total

    def when(step, per):
        b = step * 4 / per
        whole, part = int(b), b % 1
        return round((whole + (part * 2 * swing if part < .5 else swing + (part - .5) * 2 * (1 - swing))) * beat)

    def add(x, start, v):
        for i, s in enumerate(x, start):
            out[i % total] += s * v  # what rings past the end goes on at the start
    scale, allowed = {(PC[key.rstrip("m")] + k) % 12 for k in ((0, 2, 3, 5, 7, 8, 10) if key[-1] == "m" else (0, 2, 4, 5, 7, 9, 11))}, {PC[p] for p in passing.split()}
    for kind, v, steps, per, role in tracks:
        assert len(steps) == bars * per, (name, kind, len(steps), bars * per)
        sounding = None
        for i, s in enumerate(steps):
            if s != "-":
                sounding = None if s == "." else s
            root, tones = ch[i * 2 // per]
            inside = {(root + t) % 12 for t in tones}
            if sounding and i % (per // 2) == 0 and not {n % 12 for n in sounding} <= inside:
                raise SystemExit(f"{name}: {role} bar {i // per + 1} step {i % per} is not in the chord")
            if isinstance(s, str):
                continue
            end = i + 1
            while end < len(steps) and steps[end] == "-":
                end += 1
            length = when(end, per) - when(i, per)
            for n in s:
                assert n % 12 in scale | allowed, (name, role, "bar", i // per + 1, "note", n % 12, "not in the key")
                add(note(kind, n, round(length * (.92 if end - i > 1 else .8))), when(i, per), v)
    hits = {k: f() for k, f in DRUMS.items()}
    bar = [b.split() for b in drums.split("|")]
    assert len(bar) == bars, (name, "drums", len(bar), bars)
    for b, steps in enumerate(bar):
        for i, s in enumerate(steps):
            for k in s.strip("."):
                add(hits[k], when(b * len(steps) + i, len(steps)), drum)
    return out


def beats(groove, fill, n=8, first=None): return "|".join([first or groove] + [groove] * (n - 2) + [fill])


def songs():
    """name -> function that makes the song"""
    out = {}

    def add(name, bpm, key, chords, tune, others, drums, lead="chip", lead_b=None, level=.42, level_b=.46, form="A2B", **more):
        """chords and tune: the parts A, 2 (A with another end) and B, played in the order of form"""
        def make():
            text = " ".join(chords[p] for p in form)
            parts = [(lead, level, [s for p in form for s in (read(tune[p]) if p != "B" or not lead_b else ["."] * 64)], 8, "tune")]
            if lead_b:
                parts.append((lead_b, level_b, [s for p in form for s in (read(tune[p]) if p == "B" else ["."] * 64)], 8, "tune"))
            for kind, v, pattern, octave, *where in others:  # where: only in those parts
                per = len(pattern.split())
                if per > 16 or "|" in pattern:
                    steps, per = [s for p in form for s in (read(pattern) if p in where[0] else ["."] * 64)], 8
                else:
                    steps = [s for p in form for s in (follow(chords[p], pattern, octave, per) if not where or p in where[0] else ["."] * per * 8)]
                parts.append((kind, v, steps, per, "bass" if kind == "bass" else "chords"))
            return song(name, bpm, key, text, parts, "|".join(drums[p] for p in form), **more)
        out[name] = make

    # Stadium organ with chords on the off-beats; the B part is long answering notes.
    a = "F#5 . F#5 A5 - F#5 D5 . | A4 . D5 F#5 - E5 D5 . | G5 . G5 B5 - G5 D5 . | E5 - C#5 . A4 . C#5 E5 | F#5 . F#5 A5 - F#5 D5 . | B4 . D5 F#5 - E5 D5 . |"
    add("hockey", 150, "D", {"A": "D D G A D Bm G A7", "2": "D D G A D Bm G/A7 D", "B": "G A F#m Bm G Em A A7"},
        {"A": a + "B5 - A5 G5 D5 - G5 - | A5 - G5 E5 C#5 . A4 .", "2": a + "B5 - G5 . A5 - C#5 E5 | D5 - - . A4 . D5 .",
         "B": "B5 - - G5 D5 - - . | C#5 - - E5 A5 - - . | A5 - - F#5 C#5 - - . | D5 - - F#5 B5 - - . | B5 . B5 A5 G5 . D5 . | G5 . G5 F#5 E5 . B4 . | A4 C#5 E5 . C#5 E5 A5 . | G5 . G5 . E5 . C#5 ."},
        [("stab", .13, ". c . c . c . c", 4, "A2"), ("stab", .15, "c . . c . . c .", 4, "B"), ("bass", .36, "1 . 1 3 1 . 3 1", 2)],
        {"A": beats("k h s h k k s h", "k . s k t t s s", first="kx h s h k k s h"), "2": beats("k h s h k k s h", "k k s . s s t t"), "B": beats("k h c h k h c h", "k s c s t t s s", first="kx h c h k h c h")}, lead="organ", level=.34, drum=1.2)

    # Night: a pulse that never stops, fast twinkling bells, few notes. The B part takes the twinkle into the tune.
    add("lights", 132, "Em", {"A": "Em Em C D Em Em Am B7", "2": "Em G C D Em Am B7 Em", "B": "Am Em Am Em C G Am B7"},
        {"A": "B4 - - - - - E5 - | G5 - - F#5 E5 - - . | E5 - - - - - G5 - | F#5 - - E5 D5 - - . | B4 - - - - - E5 - | G5 - - A5 B5 - - . | C6 - - B5 A5 - E5 - | F#5 - - - D#5 - - .",
         "2": "B4 - - - - - E5 - | D5 - - E5 G5 - - . | E5 - - - - - G5 - | F#5 - - G5 A5 - - . | B5 - - A5 G5 - E5 - | C6 - - B5 A5 - - . | F#5 - A5 - D#5 - F#5 - | E5 - - - - - . .",
         "B": "E5 . C5 . A4 . C5 . | E5 . B4 . G4 . B4 . | A5 . E5 . C5 . E5 . | B5 . G5 . E5 . G5 . | C6 - - B5 G5 - E5 - | B5 - - A5 G5 - D5 - | C6 - A5 - E5 - C5 - | B4 - D#5 - F#5 - A5 -"},
        [("bell", .28, "1 . 3 . 5 . 3 . 4 . 3 . 5 . 6 .", 5, "A"), ("bell", .28, "1 2 3 5 . 3 2 . 1 2 3 5 . 6 5 .", 5, "2"), ("bell", .28, ". . 5 . . . 6 . . . 5 . . . 6 .", 5, "B"), ("bass", .34, "1 1 1 1 1 1 1 1", 2, "A2"), ("bass", .34, "1 1 4 1 1 1 4 1", 2, "B")],
        {"A": beats("k h . h k h . h", "k h . h k h w w"), "2": beats("k h w h k h . w", "k h w h k w w w"), "B": beats("k h c h k h c h", "k h c h k t t t")}, lead="night", level=.36, passing="D#")

    # Toy factory: a march on reeds with wood blocks and little hammers; the B part slips off its notes and back.
    a = "G4 B4 D5 . G5 . D5 . | B5 - A5 G5 D5 . B4 . | C5 E5 G5 . E5 . C5 . | A5 - F#5 . D5 . C5 . | G4 B4 D5 . G5 . D5 . | G#5 - F#5 E5 D5 . B4 . |"
    add("workshop", 160, "G", {"A": "G G C D7 G E7 Am D7", "2": "G G C D7 G E7 Am/D7 G", "B": "Em B7 Em A7 C Cm G D7"},
        {"A": a + "C5 . E5 . A5 G5 E5 . | F#5 . A5 . D5 D5 D5 .", "2": a + "C5 E5 A5 . F#5 . D5 . | G5 . D5 . G4 . . .",
         "B": "E5 D#5 E5 . G5 . E5 . | D#5 D5 D#5 . F#5 . B4 . | G5 F#5 G5 . B5 . G5 . | C#5 C5 C#5 . E5 . A5 . | G5 . E5 . C5 . E5 . | G5 . Eb5 . C5 . Eb5 . | D5 . G5 . B5 A5 G5 . | F#5 E5 F#5 G5 A5 . D5 ."},
        [("pluck", .2, ". c . c . c . c", 4), ("bass", .36, "1 . 3 . 1 . 3 .", 2)],
        {"A": beats("k . r . k r r .", "k r r r s . i i"), "2": beats("k w r W k r ri W", "k r r r s . i ."), "B": beats("k w ri w k W r iW", "k i r i s r r r")}, lead="reed", lead_b="chip", level=.42, level_b=.4, passing="G# D# C# Bb")

    # Sneaking on tiptoe, with a swing: short plucked notes and a lot of silence. The B part is bells, a little warmer.
    a = "D5 . . F5 . . E5 . | D5 . A4 . F4 . . . | C#5 . . E5 . . G5 . | E5 . C#5 . A4 . . . |"
    add("vault", 126, "Dm", {"A": "Dm Dm A7 A7 Dm Gm A7 Dm", "2": "Dm Dm A7 A7 Dm Gm A7 Dm", "B": "Bb F Gm Dm Bb F E7 A7"},
        {"A": a + "D5 . . F5 . . A5 . | Bb5 . G5 . D5 . . . | C#5 . E5 . G5 . E5 . | F5 . E5 . D5 . . .", "2": a + "A5 . F5 . D5 . F5 . | G5 . . Bb5 . . A5 . | G5 . E5 . C#5 . A4 . | D5 . . A4 D5 . . .",
         "B": "D5 - F5 . Bb5 . F5 . | C6 - A5 . F5 . . . | Bb5 - G5 . D5 . G5 . | A5 - F5 . D5 . . . | D5 - F5 . Bb5 . A5 . | A5 - F5 . C5 . . . | G#4 . B4 . D5 . E5 . | C#5 . E5 . G5 . A4 ."},
        [("pluck", .2, ". . c . . . c .", 4), ("bass", .34, "1 . . . 3 . . 3", 2, "A2"), ("bass", .34, "1 . 3 . 1 . 3 .", 2, "B")],
        {"A": beats("k . w . . h w .", "k . w . W . w w"), "2": beats("k . w . . h w W", "k . w . r . W ."), "B": beats("k h r h k h r h", "k . w . W . r r")}, lead="pluck", lead_b="bell", level=.62, level_b=.5, swing=.6, passing="C# G# B")

    # The tuba has the tune and rolls around; horns go "pah", a small pipe answers from above.
    a = "Eb3 - . G3 Bb3 - G3 . | Eb3 - D3 . Eb3 . . . | Ab3 - . C4 Eb4 - C4 . | Bb3 - Ab3 . F3 . D3 . | Eb3 - . G3 Bb3 - G3 . | C4 - Bb3 . G3 . Eb3 . |"
    add("bigball", 126, "Eb", {"A": "Eb Eb Ab Bb7 Eb Cm Fm7 Bb7", "2": "Eb Eb Ab Bb7 Eb Cm Fm7/Bb7 Eb", "B": "Ab Eb Bb7 Eb Ab Adim Eb/C7 Fm7/Bb7"},
        {"A": a + "F3 - . Ab3 C4 - Ab3 . | Bb3 . F3 . D3 F3 Ab3 .", "2": a + "F3 - Ab3 . Bb3 - D3 . | Eb3 . Bb2 . Eb3 . . .",
         "B": "Ab3 . C4 . Eb4 . C4 . | G3 . Bb3 . Eb4 . Bb3 . | F3 E3 F3 . Ab3 G3 Ab3 . | G3 F#3 G3 . Bb3 A3 Bb3 . | C4 . Ab3 . Eb3 . Ab3 . | A3 . C4 . Eb4 - C4 . | Bb3 . G3 . C4 . E3 . | F3 . Ab3 . Bb3 . D3 ."},
        [("stab", .25, ". . c . . . c .", 4), ("square", .32, ". . . . . . . . | . . . . . Bb5 G5 Bb5 | . . . . . . . . | . . . . . F5 D5 F5 | . . . . . . . . | . . . . . G5 Eb5 G5 | . . . . . . . . | . . . . . . . .", 0, "A2"),
         ("square", .32, "Eb5 - - - C5 - - - | Bb4 - - - G5 - - - | F5 - - - D5 - - - | Eb5 - - - Bb4 - - - | Ab5 - - - Eb5 - - - | Eb5 - - - A5 - - - | G5 - - - E5 - - - | Ab5 - - - D5 - - .", 0, "B")],
        {"A": beats("k . r . t . r .", "k . r . t t r r"), "2": beats("k . r . t . r h", "k . r . t . x ."), "B": beats("k h r h t h r h", "k . r . t t t t")}, lead="tuba", level=.62, swing=.6, passing="E F# A", drum=1.6)

    # Running away: the bass never lets go, the tune pushes ahead of the beat.
    a = "C5 . C5 Eb5 . C5 G5 . | Eb5 . D5 C5 . G4 C5 . | C5 . C5 Eb5 . C5 Ab5 . | F5 . Eb5 D5 . Bb4 D5 . | Eb5 . Eb5 G5 . Eb5 C6 . | G5 . F5 Eb5 . C5 Eb5 . |"
    add("avalanche", 180, "Cm", {"A": "Cm Cm Ab Bb Cm Cm Ab G7", "2": "Cm Cm Ab Bb Cm Cm Ab/G7 Cm", "B": "Fm Cm Fm Cm Ab Eb Fm G7"},
        {"A": a + "Ab5 - G5 - Eb5 - C5 - | B4 . D5 . F5 . G5 .", "2": a + "Ab5 . C5 . B4 . D5 . | C5 . G4 . C5 . . .",
         "B": "Ab5 - - - F5 - G5 - | G5 - - - Eb5 - D5 - | Ab5 - - - C6 - Ab5 - | G5 - - - C5 - D5 - | Eb5 . Eb5 F5 Ab5 . C5 . | G5 . G5 F5 Eb5 . Bb4 . | F5 . Ab5 . C6 . Ab5 . | B5 . G5 . F5 . D5 ."},
        [("chip", .13, "1 3 4 3 1 3 4 3", 4, "B"), ("stab", .14, "c . . c . . c .", 4, "A2"), ("bass", .4, "1 1 4 1 1 1 4 1", 2)],
        {"A": beats("k h s h k h s h", "k s k s s s s s", first="kx h s h k h s h"), "2": beats("k h s h k k s h", "k s s t t s s s"), "B": beats("k k s h k k s h", "s s s s t t t t", first="kx k s h k k s h")}, lead="square", level=.36, form="A2B2", passing="B")

    # Everybody in: sleigh bells, claps and a skipping tune; bells take over in the B part.
    a = "E5 . C#5 E5 - . A5 . | F#5 . D5 F#5 - . A4 . | C#5 E5 A5 - C#6 - A5 . | B5 - G#5 . E5 . . . | A5 . F#5 A5 - . C#5 . | D5 F#5 A5 - F#5 - D5 . |"
    add("party", 144, "A", {"A": "A D A E7 F#m D Bm E7", "2": "A D A E7 F#m D Bm/E7 A", "B": "D E C#m F#m Bm E7 A/F#7 Bm/E7"},
        {"A": a + "B4 . D5 . F#5 . B5 . | G#5 - F#5 . E5 . D5 .", "2": a + "D5 . F#5 . G#5 . E5 . | A5 . E5 . A5 . . .",
         "B": "A5 - - F#5 D5 - F#5 - | B5 - - G#5 E5 - G#5 - | G#5 - - E5 C#5 - E5 - | A5 - - F#5 C#5 - - . | F#5 . F#5 . D5 . B4 . | G#5 . G#5 . B4 . D5 . | E5 - A5 - A#5 - C#6 - | B5 - F#5 - G#5 - E5 -"},
        [("pluck", .18, ". c . c . c . c", 4), ("bell", .12, ". . . 5 . . . 6", 5, "A2"), ("bass", .36, "1 . 4 . 3 . 4 .", 2)],
        {"A": beats("kj j cj j kj j cj j", "k j c c k c cj .", first="kx j cj j kj j cj j"), "2": beats("kj j cj j kj k cj j", "k j c j c c cj ."), "B": beats("kj h cj h kj h cj h", "k j c c t t c c")}, lead="chip", lead_b="bell", level=.46, level_b=.72, passing="A#")
    return out


def save(path, x, db, peak, edge=0):
    """to 8 bits at db loud, the highest peaks rounded off so none is over `peak`. edge: samples to fade at both ends"""
    if edge:
        x = [v * min(1, i / 12, (len(x) - 1 - i) / edge) for i, v in enumerate(x)]
    want, gain = 127 * 10 ** (db / 20), 1.
    top = max(map(abs, x))
    for _ in range(40):  # find the gain that gives that loudness
        got = math.sqrt(sum((peak * math.tanh(v / top * gain)) ** 2 for v in x[::3]) / len(x[::3]))
        gain *= min(2, want / got)
        if abs(got / want - 1) < .005:
            break
    data = bytes(round(peak * math.tanh(v / top * gain)) & 255 for v in x)
    path.write_bytes(data)
    return len(data)


if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    size = sum(save(folder / f"sfx_{name}.raw", make(), db, 114, 0 if name in ("elevator", "ball_roll", "avalanche") else 100) for name, (db, make) in SFX.items())
    print(len(SFX), "effects", round(size / 1e3), "kB")
    size = 0
    for name, make in songs().items():
        size += save(folder / f"song_{name}.raw", make(), -23.2 if name == "avalanche" else -24.2, 75)  # the same as the old songs above 400 Hz
        notes.clear()
    print("songs", round(size / 1e6, 1), "MB")
