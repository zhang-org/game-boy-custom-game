"""Extra Winter Derby sound effects (make_audio.py picks up every tools/music/sfx_<game>.py).

Run this file on its own to (re)write just these sounds:
    python3 gba/tools/music/sfx_horse.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_audio import mix, noise, seq, tone, write_wav  # noqa: E402

SFX = {
    # A PERFECT tap on the hoofbeat: a bright little bell.
    "sfx_hb_perfect": lambda: mix(tone(1760, 1760, 0.09, wave="sine", vol=0.45, decay=4),
                                  tone(2637, 2637, 0.06, wave="sine", vol=0.25, decay=5)),
    # A GOOD tap: a soft wooden tick.
    "sfx_hb_good": lambda: tone(1200, 900, 0.04, wave="triangle", vol=0.4, decay=5),
    # The horse is tired: a sagging snort.
    "sfx_hb_tired": lambda: seq(mix(noise(0.18, vol=0.4, decay=3, smooth=0.85),
                                    tone(330, 220, 0.18, wave="triangle", vol=0.35, decay=1)),
                                tone(220, 150, 0.22, wave="triangle", vol=0.35, decay=2)),
    # The pony's jingle bells when she jumps (decision 0113): three quick shakes, each softer, of a few tiny bells that
    # don't quite agree. Short, with no low notes: it stays out of the way of the jump and the points.
    "sfx_bells": lambda: seq(*[mix(tone(2093 * d, 2093 * d, length, wave="sine", vol=0.26 * v, decay=5),
                                   tone(2794 * d, 2794 * d, length, wave="sine", vol=0.22 * v, decay=6),
                                   tone(3729 * d, 3729 * d, length, wave="sine", vol=0.14 * v, decay=8))
                               for d, v, length in ((1.0, 1.0, 0.06), (1.12, 0.75, 0.06), (1.0, 0.6, 0.16))]),
}

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "audio")
    for name, fn in SFX.items():
        write_wav(os.path.join(out, f"{name}.wav"), fn())
    print("Wrote", ", ".join(SFX))
