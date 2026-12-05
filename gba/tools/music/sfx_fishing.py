"""Extra Ice Fishing sound effects (make_audio.py picks up every tools/music/sfx_<game>.py).

Run this file on its own to (re)write just these sounds:
    python3 gba/tools/music/sfx_fishing.py

These use their own random generator (not make_audio's shared one), so adding them doesn't change any other
game's sounds when make_audio.py rewrites everything.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_audio import SR, mix, seq, tone, write_wav  # noqa: E402


def _rumble(seconds, base=65.0, vol=0.8, seed=19):
    """A low, rolling rumble: a deep wobbling hum with soft filtered noise under it, swelling in and out."""
    rng = random.Random(seed)
    n = int(SR * seconds)
    out = []
    phase = 0.0
    last = 0.0
    for i in range(n):
        t = i / n
        f = base * (1 + 0.12 * math.sin(2 * math.pi * 3.5 * t))
        phase += f / SR
        hum = 0.6 * math.sin(2 * math.pi * phase) + 0.25 * math.sin(4 * math.pi * phase)
        last = last * 0.97 + (rng.random() * 2 - 1) * 0.03
        env = math.sin(math.pi * t) ** 0.7
        out.append((hum + 3.0 * last) * vol * env)
    return out


def _shark_growl(seconds=0.75, seed=33):
    """The Ice Shark noses in: a low, menacing growl that swells and slides down, with a gritty buzz on top.
    (Our own sound: no tune, no famous movie motif.)"""
    rng = random.Random(seed)
    n = int(SR * seconds)
    out = []
    phase = 0.0
    last = 0.0
    for i in range(n):
        t = i / n
        f = 120.0 * (0.62 ** t) * (1 + 0.06 * math.sin(2 * math.pi * 11 * t))
        phase += f / SR
        p = phase % 1.0
        saw = 2 * p - 1                                   # a sawtooth: buzzy, not a pure hum
        last = last * 0.9 + (rng.random() * 2 - 1) * 0.1
        env = min(1.0, t / 0.35) * (1 - max(0.0, (t - 0.8) / 0.2))
        out.append((0.55 * saw + 0.35 * math.sin(2 * math.pi * phase) + 1.2 * last) * env)
    return out


def _chomp(seed=34):
    """The Ice Shark bites: two fast snaps (a click of teeth and a low thud), like jaws shutting."""
    rng = random.Random(seed)

    def snap(vol):
        n = int(SR * 0.07)
        out = []
        for i in range(n):
            t = i / n
            click = (rng.random() * 2 - 1) * math.exp(-t * 30)
            thud = math.sin(2 * math.pi * (180 - 120 * t) * i / SR) * math.exp(-t * 6)
            out.append((0.7 * click + 0.8 * thud) * vol)
        return out
    return seq(snap(1.0), [0.0] * int(SR * 0.05), snap(0.8))


SFX = {
    # The King of the Pond is near (the hints after a perfect cast with the King bait): a low rumble.
    "sfx_rumble": lambda: _rumble(0.9),
    # A perfect cast: a bright little rising chime.
    "sfx_perfect": lambda: seq(tone(1319, 1319, 0.06, wave="sine", vol=0.4, decay=1),
                               mix(tone(1976, 1976, 0.16, wave="sine", vol=0.4, decay=3),
                                   tone(2637, 2637, 0.12, wave="sine", vol=0.2, decay=4))),
    # The Ice Shark (round 5, decision 0033): its growl as it noses in, and its bite. Both use their own random
    # generators, so adding them changes no other sound.
    "sfx_shark": lambda: _shark_growl(),
    "sfx_chomp": lambda: _chomp(),
}

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "audio")
    for name, fn in SFX.items():
        write_wav(os.path.join(out, f"{name}.wav"), fn())
    print("Wrote", ", ".join(SFX))
