"""Extra Snow Fort sound effects (make_audio.py picks up every tools/music/sfx_<game>.py).

Run this file on its own to (re)write just these sounds:
    python3 gba/tools/music/sfx_snowball.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_audio import mix, noise, seq, silence, write_wav  # noqa: E402

SFX = {
    # A roll in the snow (decision 0110): a soft brush, then a softer one as you come up. Low and airy, so it never
    # sounds like a throw (sfx_whoosh).
    "sfx_snow_roll": lambda: mix(noise(0.2, vol=0.5, decay=4, smooth=0.93),
                                 seq(silence(0.11), noise(0.12, vol=0.4, decay=5, smooth=0.9))),
}

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "audio")
    for name, fn in SFX.items():
        write_wav(os.path.join(out, f"{name}.wav"), fn())
