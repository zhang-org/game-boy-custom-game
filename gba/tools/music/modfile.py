"""Writes 4-channel ProTracker .mod files from songs written as note text.

Instruments are synthesised here (no sampled audio from anywhere else), so all music is our own.

A song is a dict:
    {
        "bpm": 120,                  # quarter notes per minute; one step = one eighth note
        "swing": (7, 5),             # optional: ticks for the on-beat and off-beat eighth (default 6/6 = straight)
        "gain": 1.2,                 # optional: scales every track volume (evens out loudness between songs)
        "tracks": [                  # up to 4 tracks, played together
            ("lead", 40, "C5 - E5 - G5 . . . | ..."),
            ("bass", 48, "C3 - - - G2 - - - | ..."),
            ("drums", 40, "k . h . s . h . | ..."),
        ],
    }
Tokens (separated by spaces, '|' is ignored and just helps you count bars):
    C5, F#4, Bb4 play a note (octaves 3..5 for most instruments, 2..4 for "bass"/"pbass", 4..6 for "celesta")
    -            keep holding the previous note
    .            silence (cuts the note; on a drums track the last hit rings out)
    @name        switch this track to another instrument from here on (@name:40 also sets its volume, @:40 only
                 the volume); handy for a bell answering a pluck on the same channel
    drums (only on a "drums" track):
        k kick   s snare   c clap   h hi-hat   o shaker   r wood block
        j sleigh bells (one shake)   J sleigh bells (a long shake)   t triangle
All tracks should have the same number of steps; shorter ones are padded with silence.

Swing: a MOD row is an eighth note at speed 6 (6 ticks). With "swing": (7, 5) every on-beat row lasts 7 ticks and
every off-beat row 5, so the eighths bounce (a light shuffle) and the tempo stays the same.
"""
import math
import random
import struct

RATE = 8287          # playback rate of a sample at MOD note C-2 (period 428)
BASE_FREQ = RATE / 32.0  # a 32-sample single-cycle loop plays this pitch at C-2 (we call it "C4")
DRUM_RATE = RATE * 2     # drums are rendered at twice the rate (brighter bells) and played an octave up (period 214)

NOTE_INDEX = {"C": 0, "C#": 1, "D": 2, "D#": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "A#": 10, "B": 11,
              "Db": 1, "Eb": 3, "Gb": 6, "Ab": 8, "Bb": 10}
PERIODS = [856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
           428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
           214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113]


def _clip(v):
    return max(-128, min(127, int(round(v))))


def _cycle(fn, n=32, amp=100):
    return bytes((_clip(fn(i / n) * amp)) & 0xFF for i in range(n))


def _oneshot(fn, seconds, amp=110, rate=RATE):
    n = int(rate * seconds)
    return bytes((_clip(fn(i / rate) * amp)) & 0xFF for i in range(n))


def _attack_loop(fn, n, cycles, tau, sustain, amp):
    """A tone that starts at full level, falls to `sustain` over a few cycles, then holds there (looped).

    Returns (data, loop_start): `cycles` cycles of n samples with a falling level, then one cycle at the sustain
    level that the MOD player repeats for as long as the note is held. Gives plucky notes that can still sustain.
    """
    out = bytearray()
    for c in range(cycles):
        level = sustain + (1 - sustain) * math.exp(-c / tau)
        out += bytes((_clip(fn(i / n) * amp * level)) & 0xFF for i in range(n))
    loop_start = len(out)
    out += bytes((_clip(fn(i / n) * amp * sustain)) & 0xFF for i in range(n))
    return bytes(out), loop_start


def _square(duty):
    return lambda t: 1.0 if (t % 1.0) < duty else -1.0


def _triangle(t):
    t = t % 1.0
    return 4 * t - 1 if t < 0.5 else 3 - 4 * t


def _flute(t):
    return 0.8 * math.sin(2 * math.pi * t) + 0.2 * math.sin(4 * math.pi * t)


def _chip_wave(t):
    # A soft chiptune pulse: a 25% square rounded off with a triangle, so it is cute rather than buzzy.
    return 0.55 * _square(0.25)(t) + 0.45 * _triangle(t)


def _warm_wave(t):
    # Organ-like: fundamental, octave and a little twelfth. Used for gentle held carol-style harmony.
    return 0.7 * math.sin(2 * math.pi * t) + 0.22 * math.sin(4 * math.pi * t) + 0.1 * math.sin(6 * math.pi * t)


def _pbass_wave(t):
    return 0.8 * _triangle(t) + 0.2 * _square(0.5)(t)


def _bell(t):
    f = BASE_FREQ
    env = math.exp(-t * 5.0)
    shimmer = math.exp(-t * 9.0)
    return env * (0.65 * math.sin(2 * math.pi * f * t) + 0.25 * shimmer * math.sin(2 * math.pi * f * 2 * t)
                  + 0.18 * shimmer * math.sin(2 * math.pi * f * 3.01 * t)
                  + 0.1 * shimmer * math.sin(2 * math.pi * f * 4.2 * t))


def _celesta(t):
    # A music-box / celesta tone, pitched an octave above the other instruments: a clear sine with a quick sparkle
    # two octaves up, fading out gently.
    f = BASE_FREQ * 2
    body = math.exp(-t * 3.2)
    sparkle = math.exp(-t * 14.0)
    return (0.72 * body * math.sin(2 * math.pi * f * t) + 0.3 * sparkle * math.sin(2 * math.pi * f * 4 * t)
            + 0.12 * sparkle * math.sin(2 * math.pi * f * 3 * t)) * min(1.0, t * 400)


def _mallet(t):
    # A little marimba / toy xylophone: round, short and bouncy.
    f = BASE_FREQ
    return (0.8 * math.exp(-t * 9.0) * math.sin(2 * math.pi * f * t)
            + 0.3 * math.exp(-t * 28.0) * math.sin(2 * math.pi * f * 4 * t)) * min(1.0, t * 600)


def _pluck(t):
    f = BASE_FREQ
    env = math.exp(-t * 7.0)
    return env * (0.7 * _triangle(f * t) + 0.3 * math.sin(2 * math.pi * f * 2 * t))


_rng = random.Random(1225)
_noise = [(_rng.random() * 2 - 1) for _ in range(DRUM_RATE)]


def _n(t):
    return _noise[int(t * DRUM_RATE) % DRUM_RATE]


def _hp(t):
    """High-passed noise (difference of neighbouring noise samples): bright and airy."""
    i = int(t * DRUM_RATE) % DRUM_RATE
    return 0.5 * (_noise[i] - _noise[i - 1])


def _kick(t):
    # A soft, round kick: a quick pitch drop from 150 Hz to 50 Hz.
    phase = 2 * math.pi * (50 * t + (100 / 22) * (1 - math.exp(-t * 22)))
    return math.sin(phase) * math.exp(-t * 16) * min(1.0, t * 2000)


def _snare(t):
    return (0.6 * _n(t) + 0.4 * math.sin(2 * math.pi * 210 * t) * math.exp(-t * 30)) * math.exp(-t * 26)


def _clap(t):
    # Three quick slaps of bright noise, then a short tail: a light hand clap.
    hits = sum(math.exp(-(t - d) * 160) for d in (0.0, 0.011, 0.022) if t >= d)
    tail = math.exp(-(t - 0.022) * 32) if t >= 0.022 else 0
    return (0.7 * _hp(t) + 0.3 * _n(t)) * (0.6 * hits + 0.55 * tail)


def _hat(t):
    return 0.9 * _hp(t) * math.exp(-t * 85)


def _shaker(t):
    # A soft swish: rises for 12 ms, then fades.
    env = (t / 0.012) if t < 0.012 else math.exp(-(t - 0.012) * 45)
    return 0.75 * _hp(t) * env


def _wood(t):
    # A wood block "tok": cute and dry.
    return (0.75 * math.sin(2 * math.pi * 1180 * t) * math.exp(-t * 55)
            + 0.3 * math.sin(2 * math.pi * 2950 * t) * math.exp(-t * 90)) * min(1.0, t * 3000)


_BELL_PARTIALS = [(3150, 0.35), (4020, 0.3), (4870, 0.25), (5730, 0.2), (6610, 0.14)]


def _sleigh(t, strikes):
    # Sleigh bells: a handful of tiny bells (bright, slightly out-of-tune partials) plus airy noise, struck a few
    # times as the strap is shaken.
    out = 0.0
    for d, a in strikes:
        if t >= d:
            u = t - d
            ring = sum(g * math.sin(2 * math.pi * f * u + f) for f, g in _BELL_PARTIALS) * math.exp(-u * 30)
            out += a * (ring + 0.55 * _hp(t) * math.exp(-u * 70))
    return out


def _jingle(t):
    return _sleigh(t, [(0.0, 1.0), (0.032, 0.7), (0.064, 0.45)])


def _jingle_long(t):
    strikes = [(i * 0.027, 0.35 + 0.55 * math.sin(math.pi * i / 16)) for i in range(16)]
    return _sleigh(t, strikes) * 0.8


def _triangle_ding(t):
    # An orchestral triangle: a high shimmering "ting" that rings a little.
    return (0.5 * math.sin(2 * math.pi * 2960 * t) + 0.3 * math.sin(2 * math.pi * 4410 * t + 1)
            + 0.2 * math.sin(2 * math.pi * 6180 * t + 2)) * math.exp(-t * 5.5) * min(1.0, t * 3000)


class Inst:
    """A synthesised sample. offset: MOD octave = our octave - offset. loop_start: None = one-shot."""

    def __init__(self, data, offset, loop_start=None, drum=False):
        self.data = data
        self.offset = offset
        self.loop_start = loop_start
        self.drum = drum


def _looped(data, offset):
    return Inst(data, offset, 0)


def _attack(args, offset):
    data, loop_start = _attack_loop(*args)
    return Inst(data, offset, loop_start)


def _drum(fn, seconds, amp=110):
    return Inst(_oneshot(fn, seconds, amp, DRUM_RATE), 2, None, True)


INSTRUMENTS = {
    # sustained tones (looped single cycles)
    "lead": _looped(_cycle(_square(0.25), amp=60), 2),
    "square": _looped(_cycle(_square(0.5), amp=50), 2),
    "flute": _looped(_cycle(_flute, amp=105), 2),
    "warm": _looped(_cycle(_warm_wave, amp=100), 2),
    "bass": _looped(_cycle(_triangle, n=64, amp=110), 1),
    # plucky tones that can still be held (a falling start, then a quiet loop)
    "chip": _attack((_chip_wave, 32, 48, 7.0, 0.55, 118), 2),
    "pbass": _attack((_pbass_wave, 64, 24, 5.0, 0.65, 122), 1),
    # one-shots (ring out and stop on their own)
    "bell": Inst(_oneshot(_bell, 0.9), 2),
    "celesta": Inst(_oneshot(_celesta, 0.85, amp=124), 3),
    "mallet": Inst(_oneshot(_mallet, 0.4, amp=122), 2),
    "pluck": Inst(_oneshot(_pluck, 0.5), 2),
    # drums
    "kick": _drum(_kick, 0.2),
    "snare": _drum(_snare, 0.16),
    "clap": _drum(_clap, 0.15),
    "hat": _drum(_hat, 0.05),
    "shaker": _drum(_shaker, 0.09),
    "wood": _drum(_wood, 0.08),
    "jingle": _drum(_jingle, 0.2),
    "jingle_long": _drum(_jingle_long, 0.5),
    "triangle": _drum(_triangle_ding, 0.55, amp=100),
}
DRUMS = {"k": "kick", "s": "snare", "c": "clap", "h": "hat", "o": "shaker", "r": "wood",
         "j": "jingle", "J": "jingle_long", "t": "triangle"}
# Each drum's level relative to the drums track volume, so one volume per track keeps the kit balanced.
DRUM_GAIN = {"kick": 1.0, "snare": 0.75, "clap": 0.7, "hat": 0.6, "shaker": 0.55, "wood": 0.6,
             "jingle": 0.75, "jingle_long": 0.7, "triangle": 0.5}


def _parse(text):
    return [tok for tok in text.replace("|", " ").split() if tok]


def _note_period(tok, octave_offset):
    name = tok[:-1]
    octave = int(tok[-1])
    if name not in NOTE_INDEX:
        raise ValueError(f"bad note {tok}")
    mod_oct = octave - octave_offset
    idx = (mod_oct - 1) * 12 + NOTE_INDEX[name]
    if not 0 <= idx < len(PERIODS):
        raise ValueError(f"note {tok} out of range for this instrument")
    return PERIODS[idx]


def steps_of(text):
    """Number of steps in a track's text (instrument switches don't count)."""
    return sum(1 for tok in _parse(text) if not tok.startswith("@"))


def build_mod(song, title="snowberry"):
    bpm = song["bpm"]
    tracks = song["tracks"]
    if len(tracks) > 4:
        raise ValueError("max 4 tracks")
    parsed = [(inst, vol, _parse(notes)) for inst, vol, notes in tracks]
    steps = max(steps_of(notes) for _i, _v, notes in tracks)
    # One sample slot per (instrument, volume) so notes never need a volume effect.
    slots = []

    gain = song.get("gain", 1.0)

    def slot(name, vol):
        key = (name, max(1, min(64, int(round(vol * gain)))))
        if key not in slots:
            slots.append(key)
        return slots.index(key) + 1

    cells = [[[0, 0, 0, 0] for _ in range(4)] for _ in range(steps)]
    for ch, (inst, vol, toks) in enumerate(parsed):
        sounding = False
        row = 0
        for tok in toks:
            if tok.startswith("@"):
                name, _, v = tok[1:].partition(":")
                if name:
                    if name not in INSTRUMENTS or inst == "drums":
                        raise ValueError(f"bad instrument switch {tok}")
                    inst = name
                if v:
                    vol = int(v)
                continue
            if tok == "-":
                pass
            elif tok == ".":
                # Drums always ring out (a sleigh-bell shake or triangle shouldn't stop at the next step's rest);
                # only the next hit replaces them.
                if sounding and inst != "drums":
                    cells[row][ch] = [0, 0, 0xC, 0]
                    sounding = False
            else:
                if inst == "drums":
                    if tok not in DRUMS:
                        raise ValueError(f"bad drum {tok}")
                    name = DRUMS[tok]
                    cells[row][ch] = [slot(name, vol * DRUM_GAIN[name]), PERIODS[24], 0, 0]
                else:
                    period = _note_period(tok, INSTRUMENTS[inst].offset)
                    cells[row][ch] = [slot(inst, vol), period, 0, 0]
                sounding = True
            row += 1
    if len(slots) > 31:
        raise ValueError("too many instrument/volume combinations (max 31)")

    def put_effect(row, eff, prm):
        for ch in range(4):
            if cells[row][ch][2] == 0 and cells[row][ch][3] == 0:
                cells[row][ch][2], cells[row][ch][3] = eff, prm
                return
        raise ValueError(f"no free channel for effect on row {row}")

    # Speed 6 ticks per row; at tempo T there are T*2/5 ticks per second.
    # One row is an eighth note, so T = bpm / 2.
    tempo = max(32, min(255, int(round(bpm / 2))))
    on, off = song.get("swing", (6, 6))
    if on + off != 12:
        raise ValueError("swing ticks must add up to 12 (it keeps the tempo)")
    put_effect(0, 0xF, on)
    put_effect(0, 0xF, tempo)
    if on != off:
        for row in range(1, steps):
            put_effect(row, 0xF, on if row % 2 == 0 else off)
    if steps % 64:
        put_effect(steps - 1, 0xD, 0)
    patterns = []
    for start in range(0, steps, 64):
        rows = cells[start:start + 64]
        while len(rows) < 64:
            rows.append([[0, 0, 0, 0] for _ in range(4)])
        patterns.append(rows)
    out = bytearray()
    out += title.encode()[:20].ljust(20, b"\0")
    for i in range(31):
        if i < len(slots):
            name, vol = slots[i]
            ins = INSTRUMENTS[name]
            length = (len(ins.data) + 1) // 2
            out += f"{name}{vol}".encode()[:22].ljust(22, b"\0")
            if ins.loop_start is None:
                loop_start, loop_len = 0, 1
            else:
                loop_start = ins.loop_start // 2
                loop_len = length - loop_start
            out += struct.pack(">HBBHH", length, 0, vol, loop_start, loop_len)
        else:
            out += b"\0" * 22 + struct.pack(">HBBHH", 0, 0, 0, 0, 1)
    out += bytes([len(patterns), 127])
    out += bytes(list(range(len(patterns))) + [0] * (128 - len(patterns)))
    out += b"M.K."
    for rows in patterns:
        for row in rows:
            for smp, period, eff, prm in row:
                out += bytes([(smp & 0xF0) | (period >> 8), period & 0xFF, ((smp & 0x0F) << 4) | eff, prm])
    for name, _vol in slots:
        data = INSTRUMENTS[name].data
        if len(data) % 2:
            data += b"\0"
        out += data
    return bytes(out)
