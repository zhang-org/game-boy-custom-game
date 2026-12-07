"""Extra Snow Dash sound effects (make_audio.py picks up every tools/music/sfx_<game>.py).

Run this file on its own to (re)write just these sounds:
    python3 gba/tools/music/sfx_sled.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_audio import mix, noise, seq, silence, tone, write_wav  # noqa: E402

SFX = {
    # The wipeout sting (stage 4, decision 0030): "WIPED OUT" thumps onto the screen (a low thud and a burst of
    # snow), then a falling minor arpeggio on a soft square wave settles into a low, fading note.
    "sfx_wipeout": lambda: mix(
        seq(noise(0.10, vol=0.7, decay=7, smooth=0.25), silence(0.9)),
        seq(tone(150, 55, 0.18, wave="triangle", vol=0.8, decay=3), silence(0.8)),
        seq(silence(0.08),
            tone(659, 659, 0.11, vol=0.32, decay=1.5, duty=0.25),
            tone(523, 523, 0.11, vol=0.32, decay=1.5, duty=0.25),
            tone(440, 440, 0.11, vol=0.32, decay=1.5, duty=0.25),
            mix(tone(330, 311, 0.5, vol=0.32, decay=3, duty=0.25),
                tone(165, 156, 0.5, wave="triangle", vol=0.35, decay=3)))),
}

if __name__ == "__main__":
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "audio")
    for name, fn in SFX.items():
        write_wav(os.path.join(out, f"{name}.wav"), fn())
    print("Wrote", ", ".join(SFX))
