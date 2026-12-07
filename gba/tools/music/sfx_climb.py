"""Extra Gingerbread Jump sound effects (make_audio.py picks up every tools/music/sfx_<game>.py).

Run this file on its own to (re)write just these sounds:
    python3 gba/tools/music/sfx_climb.py
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_audio import SR, at, mix, noise, seq, silence, tone, write_wav  # noqa: E402

SFX = {
    # v0.6.1 (decision 0062): a cookie you've jumped off once breaks. A crisp snap, then a crunchy crumble of
    # little noise bursts (the crumbs) under a short falling "plink", so you hear it go even off the edge of the
    # picture.
    "sfx_crumble": lambda: mix(
        seq(noise(0.04, vol=0.75, decay=9, smooth=0.1), silence(0.3)),
        seq(silence(0.03), *[mix(noise(0.022, vol=0.5 - k * 0.07, decay=6, smooth=0.35), silence(0.018))
                             for k in range(6)]),
        at(0.02, tone(1300, 520, 0.16, wave="triangle", vol=0.35, decay=4))),
    # Decision 0104: the gingerbread rocket's engine, as long as the tow (2 s): a pop, then a sputtering roar that
    # climbs with you and fades as it lets go.
    "sfx_climb_rocket": lambda: _rocket(),
}


def _rocket(seconds=2.1):
    roar = noise(seconds, vol=1.0, decay=0.2, smooth=0.72)
    hum = tone(95, 260, seconds, wave="triangle", vol=0.28, decay=0.2)
    whistle = tone(420, 1250, seconds, wave="sine", vol=0.12, decay=0.1)
    n = len(roar)
    out = []
    for i in range(n):
        t = i / SR
        putter = 0.72 + 0.28 * math.sin(2 * math.pi * (17 + 6 * t) * t)
        fade = min(1, t / 0.04) * min(1, (n - i) / SR / 0.45)
        out.append((roar[i] * putter + hum[i] * putter + whistle[i]) * fade)
    return mix(noise(0.12, vol=0.6, decay=6, smooth=0.4), out)

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "audio")
    for name, fn in SFX.items():
        write_wav(os.path.join(out, f"{name}.wav"), fn())
    print("Wrote", ", ".join(SFX))
