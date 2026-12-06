"""Extra town map sound effects (make_audio.py picks up every tools/music/sfx_<game>.py).

Run this file on its own to (re)write just these sounds:
    python3 gba/tools/music/sfx_town.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_audio import at, bell, mix, write_wav  # noqa: E402

SFX = {
    # Decision 0084: the gold glint on a thing you can press A on. Two tiny, high bell notes, one quick "ti-ting".
    "sfx_glint": lambda: mix(bell(1976, 0.16, vol=0.3, decay=12), at(0.05, bell(2637, 0.17, vol=0.3, decay=12))),
    # Stepping onto a mini game's doormat, as its box opens: three quick rising bells, lower and fuller than the glint.
    "sfx_doormat": lambda: mix(bell(784, 0.2, vol=0.35, decay=9), at(0.06, bell(1047, 0.2, vol=0.35, decay=9)),
                               at(0.12, bell(1568, 0.26, vol=0.35, decay=9))),
}

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "audio")
    for name, fn in SFX.items():
        write_wav(os.path.join(out, f"{name}.wav"), fn())
    print("Wrote", ", ".join(SFX))
