"""All the music, written as note text (see modfile.py for the format). Original compositions.

One step = an eighth note, so a bar is 8 steps. To change a tune, edit it here and run:
    python3 tools/music/make_audio.py

Style (stage 4, Adam): bright, bouncy, simple catchy loops with cute plucky chiptune instruments and light playful
percussion, plus a gentle Christmas colour: sleigh bells, celesta / music-box tones, warm carol-style harmony (the
minor four chord before home, sevenths and passing chords). Every melody here is our own; none quotes or arranges an
existing song or carol.

Most songs are 32 bars in four 8-bar sections, A A2 B A2 (A2 = the A tune with a new ending). The B section changes
the lead instrument (usually to the celesta) so a loop never feels like the same 15 seconds over and over.
Each song keeps its "chords" (one entry per bar, "F/D7" = two chords in a bar); the arps and bass lines are made from
them, and tools can check the melody against them.
"""

NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
FLATS = {"Db": "C#", "Eb": "D#", "Gb": "F#", "Ab": "G#", "Bb": "A#"}


def _pc(name):
    return NOTES.index(FLATS.get(name, name))


CHORDS = {
    "C": ["C", "E", "G"], "Cm": ["C", "Eb", "G"], "C7": ["C", "E", "G", "Bb"], "Cmaj7": ["C", "E", "G", "B"],
    "Cm6": ["C", "Eb", "G", "A"], "Cm7": ["C", "Eb", "G", "Bb"], "C#m": ["C#", "E", "G#"],
    "D": ["D", "F#", "A"], "Dm": ["D", "F", "A"], "D7": ["D", "F#", "A", "C"], "Dm7": ["D", "F", "A", "C"],
    "Eb": ["Eb", "G", "Bb"], "Ebm": ["Eb", "Gb", "Bb"],
    "E": ["E", "G#", "B"], "Em": ["E", "G", "B"], "E7": ["E", "G#", "B", "D"], "Em7": ["E", "G", "B", "D"],
    "F": ["F", "A", "C"], "Fm": ["F", "Ab", "C"], "F7": ["F", "A", "C", "Eb"], "Fmaj7": ["F", "A", "C", "E"],
    "F#m": ["F#", "A", "C#"], "F#7": ["F#", "A#", "C#", "E"],
    "G": ["G", "B", "D"], "Gm": ["G", "Bb", "D"], "G7": ["G", "B", "D", "F"], "Gm7": ["G", "Bb", "D", "F"],
    "Gmaj7": ["G", "B", "D", "F#"],
    "A": ["A", "C#", "E"], "Am": ["A", "C", "E"], "A7": ["A", "C#", "E", "G"], "Am7": ["A", "C", "E", "G"],
    "Bb": ["Bb", "D", "F"], "Bbm": ["Bb", "Db", "F"], "Bb7": ["Bb", "D", "F", "Ab"],
    "B7": ["B", "D#", "F#", "A"], "Bm": ["B", "D", "F#"], "Bm7": ["B", "D", "F#", "A"],
}


def _halves(chords):
    """'C Am F G/A' -> list of chords per half bar ('G/A' = G then A in one bar)."""
    out = []
    for tok in chords.replace("|", " ").split():
        if "/" in tok:
            a, b = tok.split("/")
            out += [a, b]
        else:
            out += [tok, tok]
    return out


def _voiced(chord, octave):
    """Chord tones going up from the root at `octave`, e.g. Am7 at 4 -> A4 C5 E5 G5."""
    notes = []
    o = octave
    prev = -1
    for t in CHORDS[chord]:
        if _pc(t) < prev:
            o += 1
        prev = _pc(t)
        notes.append(f"{t}{o}")
    return notes


def bass(chords, pattern="R - - - 5 - - -", octave=2):
    """Bass line from chords. Pattern tokens (8 per bar; the second half is used for a bar's second chord):
    R root, 3 third, 5 fifth, O root an octave up, - hold, . rest."""
    steps = pattern.split()
    out = []
    for i, ch in enumerate(_halves(chords)):
        tones = _voiced(ch, octave)
        pick = {"R": tones[0], "3": tones[1], "5": tones[2], "O": f"{CHORDS[ch][0]}{octave + 1}"}
        for s in steps[(i % 2) * 4:(i % 2) * 4 + 4]:
            out.append(pick.get(s, s))
    return " ".join(out)


def arp(chords, octave=4, pattern="1 - 2 - 3 - 2 -"):
    """Broken chords: 1..4 = chord tones going up (4 = the seventh, or the root an octave up), - hold, . rest."""
    steps = pattern.split()
    out = []
    for i, ch in enumerate(_halves(chords)):
        notes = _voiced(ch, octave)
        if len(notes) == 3:
            notes.append(f"{CHORDS[ch][0]}{octave + 1}")
        for s in steps[(i % 2) * 4:(i % 2) * 4 + 4]:
            out.append(notes[int(s) - 1] if s in "1234" else s)
    return " ".join(out)


def drums(bars, groove, fill=None, first=None):
    """`bars` bars of a one-bar drum groove; `fill` replaces the last bar, `first` the first."""
    out = [groove] * bars
    if fill:
        out[-1] = fill
    if first:
        out[0] = first
    return " | ".join(out)


def cat(*parts):
    return " | ".join(p.strip(" |") for p in parts)


def times(text, n):
    return " ".join([text] * n)


# ============================================================================================ town map
# Cozy and bouncy (a light swing), in F. The chip pluck carries a hopping tune over oom-pah bass; the celesta twinkles
# on the off-beats. The B section hands the tune to the celesta over a warm held organ note, then the A tune returns.
# Gentle sleigh bells on beats 2 and 4, a soft clap on 3.
_MAP_A = "F Am Bb F Gm7 C7 Am7/D7 Gm7/C7"
_MAP_A2 = "F Am Bb Bbm Am7/D7 Gm7/C7 F F"
_MAP_B = "Bb C Am7 Dm7 Gm7 C7 F/D7 G7/C7"
_MAP_TUNE_A = ("C5 . A4 C5 - . F4 . | E4 . A4 C5 - . E5 . | D5 . Bb4 D5 - . F4 . | A4 - G4 - F4 - . . |"
               "G4 . Bb4 D5 - . F5 . | E5 - D5 C5 - . Bb4 . | C5 - A4 . F#4 . A4 . | Bb4 - G4 . E4 . G4 .")
_MAP_TUNE_A2 = ("C5 . A4 C5 - . F4 . | E4 . A4 C5 - . E5 . | D5 . Bb4 D5 - . F5 . | Db5 - C5 - Bb4 - . . |"
                "C5 . A4 C5 D5 . C5 . | Bb4 . G4 Bb4 C5 . E4 . | A4 - C5 - F4 - G4 - | F4 - - - . . . .")
_MAP_TUNE_B = ("F5 - D5 . Bb4 . D5 . | E5 - - G5 - - C5 - | E5 - C5 . A4 . C5 . | D5 - - F5 - - A5 - |"
               "G5 - D5 . Bb4 . D5 . | C5 - - E5 - - G5 - | A5 - F5 . F#5 - A5 . | G5 - F5 . E5 - D5 .")
MAP = {
    "gain": 1.4,
    "bpm": 100,
    "swing": (7, 5),
    "chords": cat(_MAP_A, _MAP_A2, _MAP_B, _MAP_A2),
    "tracks": [
        ("chip", 44, cat(_MAP_TUNE_A, _MAP_TUNE_A2, "@celesta:44 " + _MAP_TUNE_B, "@chip:44 " + _MAP_TUNE_A2)),
        ("celesta", 20, cat(arp(_MAP_A, 5, ". 3 . . . 2 . ."), arp(_MAP_A2, 5, ". 3 . . . 2 . ."),
                            "@warm:16 " + arp(_MAP_B, 4, "2 - - - 2 - - -"),
                            "@celesta:20 " + arp(_MAP_A2, 5, ". 3 . . . 2 . ."))),
        ("pbass", 32, cat(bass(_MAP_A, "R . 5 . R . 5 ."), bass(_MAP_A2, "R . 5 . R . 5 ."),
                          bass(_MAP_B, "R . 5 . O . 5 ."), bass(_MAP_A2, "R . 5 . R . 5 ."))),
        ("drums", 30, cat(drums(8, "k . j . c . j o", "k . c . c . J ."),
                          drums(8, "k . j . c . j o", "k . c . c c J ."),
                          drums(8, "k o j o c o j o", "k o c o c c J .", first="k t j o c o j o"),
                          drums(8, "k . j . c . j o", "k . c . c c J ."))),
    ],
}

# ============================================================================================ jingles
# Game over: a friendly "aww" that sighs down through the minor four chord and lands softly home, with a little
# celesta sparkle and one sleigh-bell shake.
JINGLE_OVER = {
    "gain": 1.5,
    "bpm": 120,
    "chords": "F Fm C C",
    "tracks": [
        ("chip", 44, "C5 . A4 . F4 . A4 . | C5 . Ab4 . F4 . . . | E4 - - - - - . . | . . . ."),
        ("celesta", 30, ". . . . . . . . | . . . . . . . . | C5 E5 G5 C6 - - - - | - - . ."),
        ("pbass", 32, "F2 - - - C3 - - - | F2 - - - Ab2 - - - | C3 - - - - - . . | . . . ."),
        ("drums", 26, "k . . . c . . . | k . . . c . . . | J . . . . . . . | . . . ."),
    ],
}
# New record: a bright, quick fanfare that skips up and lands home, the celesta a third above it ending on a high
# sparkle, with a triangle and a sleigh-bell shake.
JINGLE_RECORD = {
    "gain": 1.4,
    "bpm": 150,
    "chords": "C F/G C C",
    "tracks": [
        ("chip", 44, "C5 . E5 . G5 . C5 E5 | F5 - A5 - G5 - B4 D5 | C5 - - - - - . . | . . . ."),
        ("celesta", 30, "E5 . G5 . C6 . E5 G5 | A5 - C6 - B5 - D5 G5 | E6 - - - - - - - | - - . ."),
        ("pbass", 32, "C3 . C3 . C3 . C3 . | F2 . F2 . G2 . G2 . | C3 - - - - - . . | . . . ."),
        ("drums", 30, "k . c . k . c c | k . c . k c c c | t . J . . . . . | . . . ."),
    ],
}

# ============================================================================================ games
# Jingle Flap (upbeat): a hopping sleigh-ride tune in C. The chip pluck jumps on the off-beats, sleigh bells ring on
# every off-beat, and the B section turns into a skipping celesta tune.
_FLAP_A = "C Am F G C Am Dm7/G7 C"
_FLAP_A2 = "C E7 Am C7 F Fm C/G7 C"
_FLAP_B = "F G Em Am Dm G C/A7 Dm7/G7"
_FLAP_TUNE_A = ("G4 C5 . E5 . G5 . E5 | A4 C5 . E5 . A5 . E5 | A5 - G5 F5 - C5 A4 . | B4 - D5 - G5 - . . |"
                "G4 C5 . E5 . G5 . E5 | A4 C5 . E5 . A5 . G5 | F5 - E5 D5 - B4 G4 . | C5 - - - . . G4 .")
_FLAP_TUNE_A2 = ("G4 C5 . E5 . G5 . E5 | G#4 B4 . E5 . G#5 . E5 | A4 C5 . E5 . A5 . E5 | G5 - E5 - C5 - Bb4 . |"
                 "A4 C5 . F5 . A5 . F5 | Ab4 C5 . F5 . Ab5 . F5 | E5 - C5 - D5 - B4 - | C5 - - - . . . .")
_FLAP_TUNE_B = ("A5 - - F5 - - C5 - | B4 - - D5 - - G5 - | G5 - - E5 - - B4 - | C5 - - E5 - - A5 - |"
                "F5 - - D5 - - A4 - | B4 - D5 - G5 - - - | E5 - C5 - C#5 - E5 - | F5 - D5 - B4 - G4 -")
FLAPPY = {
    "gain": 1.35,
    "bpm": 160,
    "chords": cat(_FLAP_A, _FLAP_A2, _FLAP_B, _FLAP_A2),
    "tracks": [
        ("chip", 44, cat(_FLAP_TUNE_A, _FLAP_TUNE_A2, "@celesta:44 " + _FLAP_TUNE_B, "@chip:44 " + _FLAP_TUNE_A2)),
        ("mallet", 24, cat(arp(_FLAP_A, 4, ". 3 . 2 . 3 . 2"), arp(_FLAP_A2, 4, ". 3 . 2 . 3 . 2"),
                           "@chip:14 " + arp(_FLAP_B, 3, "1 3 2 3 1 3 2 3"),
                           "@mallet:24 " + arp(_FLAP_A2, 4, ". 3 . 2 . 3 . 2"))),
        ("pbass", 32, bass(cat(_FLAP_A, _FLAP_A2, _FLAP_B, _FLAP_A2), "R . O . 5 . O .")),
        ("drums", 28, cat(drums(8, "k j c j k j c j", "k . c c k c J ."),
                          drums(8, "k j c j k j c j", "k . c c k c J ."),
                          drums(8, "k o c j k o c j", "k . c c k c J .", first="t o c j k o c j"),
                          drums(8, "k j c j k j c j", "k . c c k c J ."))),
    ],
}

# Ping Pong (upbeat): in Bb with a light swing. The tune bounces between a low and a high note like the ball going
# back and forth, a wood block ticks like the ball on the table, and the B section is a warm bell tune.
_PONG_A = "Bb Gm Eb F Bb Gm Cm7/F7 Bb"
_PONG_A2 = "Bb D7 Gm Bb7 Eb Ebm Bb/F7 Bb"
_PONG_B = "Eb F Dm Gm Cm F Bb/G7 Cm7/F7"
_PONG_TUNE_A = ("F4 . F5 . D5 . Bb4 . | G4 . G5 . D5 . Bb4 . | G4 . G5 . Eb5 . Bb4 . | A4 - C5 - F5 - . . |"
                "D5 . D5 F5 . D5 Bb4 . | Bb4 . Bb4 D5 . Bb4 G4 . | Eb5 - D5 C5 A4 . C5 . | Bb4 - - - . . F4 .")
_PONG_TUNE_A2 = ("F4 . F5 . D5 . Bb4 . | F#4 . F#5 . D5 . A4 . | G4 . G5 . D5 . Bb4 . | D5 - F5 - Ab5 - . . |"
                 "G5 . Eb5 . Bb4 . G4 . | Gb5 . Eb5 . Bb4 . Gb4 . | F5 - D5 - Eb5 - C5 - | Bb4 - - - . . . .")
_PONG_TUNE_B = ("G4 - - Bb4 - - Eb5 - | A4 - - C5 - - F5 - | F5 - - D5 - - A4 - | Bb4 - - - G4 - . . |"
                "C5 - - Eb5 - - G5 - | A5 - - F5 - - C5 - | D5 - F5 - B4 - D5 - | Eb5 - C5 - A4 - C5 -")
PINGPONG = {
    "gain": 1.45,
    "bpm": 140,
    "swing": (7, 5),
    "chords": cat(_PONG_A, _PONG_A2, _PONG_B, _PONG_A2),
    "tracks": [
        ("chip", 44, cat(_PONG_TUNE_A, _PONG_TUNE_A2, "@bell:46 " + _PONG_TUNE_B, "@chip:44 " + _PONG_TUNE_A2)),
        ("mallet", 24, cat(arp(_PONG_A, 4, ". 1 . 3 . 2 . 3"), arp(_PONG_A2, 4, ". 1 . 3 . 2 . 3"),
                           "@chip:14 " + arp(_PONG_B, 3, ". 2 . 3 . 2 . 3"),
                           "@mallet:24 " + arp(_PONG_A2, 4, ". 1 . 3 . 2 . 3"))),
        ("pbass", 32, cat(bass(_PONG_A, "R . 5 . R . 5 ."), bass(_PONG_A2, "R . 5 . R . 5 ."),
                          bass(_PONG_B, "R . O . 5 . O ."), bass(_PONG_A2, "R . 5 . R . 5 ."))),
        ("drums", 28, cat(drums(8, "k r c r k r c j", "k r c r k c J ."),
                          drums(8, "k r c r k r c j", "k r c r k c J ."),
                          drums(8, "k j c r k j c r", "k r c r k c J .", first="t j c r k j c r"),
                          drums(8, "k r c r k r c j", "k r c r k c J ."))),
    ],
}

# Snow Dash (lively): a quick sleigh ride in A. Fast chip arpeggio runs, a bouncing octave bass and sleigh bells on
# every off-beat; the B section glides on long celesta notes over chip arpeggios.
_SLED_A = "A E F#m D A E D/E A"
_SLED_A2 = "A E F#m D Bm7 E7 D/Dm A/E"
_SLED_B = "D E C#m F#m Bm E A/F#7 Bm7/E7"
_SLED_TUNE_A = ("E5 C#5 E5 A5 - E5 C#5 . | B4 G#4 B4 E5 - B4 G#4 . | C#5 A4 C#5 F#5 - E5 C#5 . | D5 - F#5 - A5 - . . |"
                "A5 - G#5 F#5 E5 - C#5 . | B4 - C#5 D5 E5 - G#4 . | F#5 - E5 D5 E5 - B4 . | A4 . C#5 . E5 . . .")
_SLED_TUNE_A2 = ("E5 C#5 E5 A5 - E5 C#5 . | B4 G#4 B4 E5 - B4 G#4 . | C#5 A4 C#5 F#5 - E5 C#5 . | D5 - F#5 - A5 - . . |"
                 "D5 B4 D5 F#5 - E5 D5 . | D5 - B4 - G#4 - E4 . | F#5 - A5 - F5 - A5 - | E5 - C#5 - B4 - G#4 .")
_SLED_TUNE_B = ("F#5 - - - A5 - F#5 - | G#5 - - - B5 - G#5 - | E5 - - - G#5 - E5 - | F#5 - - - C#5 - A4 - |"
                "B4 - D5 - F#5 - B5 - | G#5 - - - E5 - B4 - | C#5 - E5 - A#4 - C#5 - | D5 - F#5 - E5 - D5 -")
SLED = {
    "gain": 1.2,
    "bpm": 168,
    "chords": cat(_SLED_A, _SLED_A2, _SLED_B, _SLED_A2),
    "tracks": [
        ("chip", 44, cat(_SLED_TUNE_A, _SLED_TUNE_A2, "@celesta:46 " + _SLED_TUNE_B, "@chip:44 " + _SLED_TUNE_A2)),
        ("mallet", 24, cat(arp(_SLED_A, 4, ". 2 . 3 . 2 . 3"), arp(_SLED_A2, 4, ". 2 . 3 . 2 . 3"),
                           "@chip:14 " + arp(_SLED_B, 3, "1 2 3 2 1 2 3 2"),
                           "@mallet:24 " + arp(_SLED_A2, 4, ". 2 . 3 . 2 . 3"))),
        ("pbass", 32, bass(cat(_SLED_A, _SLED_A2, _SLED_B, _SLED_A2), "R . O R 5 . O 5")),
        ("drums", 28, cat(drums(8, "k j c j k j c j", "k k c c k c J ."),
                          drums(8, "k j c j k j c j", "k k c c k c J ."),
                          drums(8, "k j c j k k c j", "k k c c k c J .", first="t j c j k k c j"),
                          drums(8, "k j c j k j c j", "k k c c k c J ."))),
    ],
}

# Gingerbread Jump and Snowball Fight (they share this song): uplifting and playful, in D. A cheeky chip tune built on
# repeated notes, off-beat mallet chords, and a soaring celesta B section that climbs like the stars.
_CATCH_A = "D G Bm A G A F#m/Bm Em7/A7"
_CATCH_A2 = "D G Bm A G Gm D/A7 D"
_CATCH_B = "G A F#m Bm Em7 A7 D/B7 Em7/A7"
_CATCH_TUNE_A = ("F#5 . F#5 E5 . D5 A4 . | B4 . B4 D5 . G5 - . | F#5 . F#5 E5 . D5 B4 . | C#5 - E5 - A5 - . . |"
                 "G5 . G5 F#5 . E5 D5 . | E5 . E5 D5 . C#5 A4 . | C#5 . C#5 D5 . E5 F#5 . | G5 - E5 - E5 . C#5 .")
_CATCH_TUNE_A2 = ("F#5 . F#5 E5 . D5 A4 . | B4 . B4 D5 . G5 - . | F#5 . F#5 E5 . D5 B4 . | C#5 - E5 - A5 - . . |"
                  "G5 . G5 F#5 . E5 D5 . | D5 . D5 Bb4 . G4 Bb4 . | A4 . D5 . C#5 . E5 . | D5 - - - . . . .")
_CATCH_TUNE_B = ("B4 - - D5 - - G5 - | C#5 - - E5 - - A5 - | A5 - - F#5 - - C#5 - | D5 - - - B4 - . . |"
                 "G4 - - B4 - - E5 - | G5 - - E5 - - C#5 - | D5 - F#5 - D#5 - F#5 - | E5 - G5 - E5 - C#5 -")
CATCH = {
    "gain": 1.4,
    "bpm": 132,
    "chords": cat(_CATCH_A, _CATCH_A2, _CATCH_B, _CATCH_A2),
    "tracks": [
        ("chip", 44, cat(_CATCH_TUNE_A, _CATCH_TUNE_A2, "@celesta:46 " + _CATCH_TUNE_B,
                         "@chip:44 " + _CATCH_TUNE_A2)),
        ("mallet", 24, cat(arp(_CATCH_A, 4, ". 2 . 3 . 2 . 3"), arp(_CATCH_A2, 4, ". 2 . 3 . 2 . 3"),
                           "@chip:14 " + arp(_CATCH_B, 3, "1 2 3 2 1 2 3 2"),
                           "@mallet:24 " + arp(_CATCH_A2, 4, ". 2 . 3 . 2 . 3"))),
        ("pbass", 32, cat(bass(_CATCH_A, "R . O . 5 . O ."), bass(_CATCH_A2, "R . O . 5 . O ."),
                          bass(_CATCH_B, "R - . R 5 - . O"), bass(_CATCH_A2, "R . O . 5 . O ."))),
        ("drums", 28, cat(drums(8, "k o c o k o c j", "k . c c k c J ."),
                          drums(8, "k o c o k o c j", "k . c c k c J ."),
                          drums(8, "k j c j k j c j", "k . c c k c J .", first="t j c j k j c j"),
                          drums(8, "k o c o k o c j", "k . c c k c J ."))),
    ],
}

# Ice Fishing (calm): a slow, lazy-swung lullaby in G with dreamy seventh chords. A music-box celesta over a soft
# organ, a quiet shaker and the odd sleigh bell; the B section is a gentle flute tune over celesta arpeggios.
_FISH_A = "Gmaj7 Em7 Cmaj7 D7 Bm7 Em7 Am7 D7"
_FISH_A2 = "Gmaj7 Em7 Cmaj7 Cm6 Bm7/E7 Am7/D7 G G"
_FISH_B = "Cmaj7 Bm7 Am7 D7 Cmaj7 B7 Em7/A7 Am7/D7"
_FISH_TUNE_A = ("B4 - D5 - F#5 - - - | E5 - D5 - B4 - - - | E5 - - D5 C5 - B4 - | A4 - - - . . . . |"
                "D5 - - F#5 - - A5 - | G5 - - E5 - - B4 - | C5 - - B4 A4 - G4 - | F#4 - - - A4 - C5 -")
_FISH_TUNE_A2 = ("B4 - D5 - F#5 - - - | E5 - D5 - B4 - - - | E5 - - D5 C5 - B4 - | Eb5 - - D5 C5 - A4 - |"
                 "D5 - B4 - G#4 - B4 - | C5 - A4 - F#4 - A4 - | G4 - - - B4 - D5 - | G5 - - - - - . .")
_FISH_TUNE_B = ("E5 - - - G5 - E5 - | D5 - - - F#5 - D5 - | C5 - - - E5 - C5 - | A4 - - - - - . . |"
                "G4 - C5 - E5 - G5 - | F#5 - - - D#5 - B4 - | E5 - - D5 C#5 - - - | C5 - - B4 A4 - - -")
FISHING = {
    "gain": 1.0,
    "bpm": 84,
    "swing": (7, 5),
    "chords": cat(_FISH_A, _FISH_A2, _FISH_B, _FISH_A2),
    "tracks": [
        ("celesta", 50, cat(_FISH_TUNE_A, _FISH_TUNE_A2, "@flute:30 " + _FISH_TUNE_B, "@celesta:50 " + _FISH_TUNE_A2)),
        ("warm", 18, cat(arp(_FISH_A, 3, "2 - - - 3 - - -"), arp(_FISH_A2, 3, "2 - - - 3 - - -"),
                         "@celesta:22 " + arp(_FISH_B, 4, "1 - 2 - 3 - 4 -"),
                         "@warm:18 " + arp(_FISH_A2, 3, "2 - - - 3 - - -"))),
        ("bass", 18, bass(cat(_FISH_A, _FISH_A2, _FISH_B, _FISH_A2), "R - - - 5 - - -")),
        ("drums", 26, cat(drums(8, "k . . o j . . o", "k . . o J . . ."),
                          drums(8, "k . . o j . . o", "k . . o J . . ."),
                          drums(8, "k . o . j . o .", "k . o . J . . .", first="t . o . j . o ."),
                          drums(8, "k . . o j . . o", "k . . o J . . ."))),
    ],
}

# Winter Derby (bouncy): a gallop in G with a strong shuffle (long-short eighths). Staccato chip hops, a wood block
# clip-clopping on the off-beats like hooves, and a playful marimba B section with sleigh bells.
_HORSE_A = "G C G D G C Am/D G"
_HORSE_A2 = "G C E7 Am C Cm G/D G"
_HORSE_B = "C D Bm Em Am D G/E7 Am7/D7"
_HORSE_TUNE_A = ("D5 . D5 B4 . G4 B4 . | E5 . E5 C5 . G4 C5 . | B4 . D5 . G5 - D5 . | F#5 . E5 . D5 - . . |"
                 "D5 . D5 B4 . G4 B4 . | E5 . E5 C5 . G4 E5 . | C5 . A4 C5 D5 . F#4 . | G4 - - . G5 . . .")
_HORSE_TUNE_A2 = ("D5 . D5 B4 . G4 B4 . | E5 . E5 C5 . G4 C5 . | B4 . B4 G#4 . E4 G#4 . | A4 . C5 . E5 - . . |"
                  "E5 . E5 C5 . G4 C5 . | Eb5 . Eb5 C5 . G4 C5 . | B4 . D5 . A4 . F#4 . | G4 - - . . . . .")
_HORSE_TUNE_B = ("C5 . E5 G5 . E5 C5 . | D5 . F#5 A5 . F#5 D5 . | B4 . D5 F#5 . D5 B4 . | E5 - - . G5 - - . |"
                 "A4 . C5 E5 . C5 A4 . | F#4 . A4 D5 . C5 A4 . | G4 . B4 . G#4 . B4 . | C5 . E5 . D5 . C5 .")
HORSE = {
    "gain": 1.35,
    "bpm": 150,
    "swing": (8, 4),
    "chords": cat(_HORSE_A, _HORSE_A2, _HORSE_B, _HORSE_A2),
    "tracks": [
        ("chip", 44, cat(_HORSE_TUNE_A, _HORSE_TUNE_A2, "@mallet:50 " + _HORSE_TUNE_B, "@chip:44 " + _HORSE_TUNE_A2)),
        ("celesta", 24, cat(arp(_HORSE_A, 5, ". . 3 . . . 1 ."), arp(_HORSE_A2, 5, ". . 3 . . . 1 ."),
                            "@chip:14 " + arp(_HORSE_B, 4, ". 2 . 3 . 2 . 3"),
                            "@celesta:24 " + arp(_HORSE_A2, 5, ". . 3 . . . 1 ."))),
        ("pbass", 32, cat(bass(_HORSE_A, "R . 5 . R . 5 ."), bass(_HORSE_A2, "R . 5 . R . 5 ."),
                          bass(_HORSE_B, "R . O . 5 . O ."), bass(_HORSE_A2, "R . 5 . R . 5 ."))),
        ("drums", 28, cat(drums(8, "k r c r k r c r", "k r c r k c J ."),
                          drums(8, "k r c r k r c r", "k r c r k c J ."),
                          drums(8, "k j c r k j c r", "k r c r k c J .", first="t j c r k j c r"),
                          drums(8, "k r c r k r c r", "k r c r k c J ."))),
    ],
}

# Gingerbread Jump's 1000 m moment (decision 0082): a small, wide-eyed music-box lullaby in D for the gingerbread man, all
# celesta and bells over a soft organ. No drums but a sleigh bell now and then. Only heard once (and in the dev ROM).
_GIFT_A = "D Gmaj7 Bm7 A G F#m Em7 A7"
_GIFT_B = "Gmaj7 A F#m Bm G Gm D/A7 D"
_GIFT_TUNE_A = ("A4 - D5 - F#5 - A5 - | F#5 - - - D5 - - - | A4 - D5 - F#5 - B5 - | A5 - - - E5 - - - |"
                "G5 - F#5 - E5 - D5 - | C#5 - - - A4 - - - | B4 - E5 - G5 - F#5 - | E5 - - - . . . . |")
_GIFT_TUNE_B = ("B4 - D5 - G5 - B5 - | A5 - - - E5 - - - | A5 - F#5 - C#5 - F#5 - | D5 - - - B4 - - - |"
                "G5 - - F#5 E5 - D5 - | G5 - - F#5 D5 - Bb4 - | A4 - D5 - E5 - C#5 - | D5 - - - - - . .")
GIFT = {
    "gain": 1.1,
    "bpm": 92,
    "chords": cat(_GIFT_A, _GIFT_B),
    "tracks": [
        ("celesta", 50, cat(_GIFT_TUNE_A, _GIFT_TUNE_B)),
        ("bell", 16, cat(arp(_GIFT_A, 4, ". . 2 . 3 . 4 ."), arp(_GIFT_B, 4, ". 1 2 3 . 3 2 1"))),
        ("warm", 22, bass(cat(_GIFT_A, _GIFT_B), "R - - - 5 - - -", 3)),
        ("drums", 22, cat(drums(8, "j . . . . . . .", "j . . . J . . .", first="t . . . . . . ."),
                          drums(8, "j . . . o . . .", "j . . . J . . .", first="t . . . . . . ."))),
    ],
}

SONGS = {
    "map_song": MAP,
    "jingle_over": JINGLE_OVER,
    "jingle_record": JINGLE_RECORD,
    "flappy_song": FLAPPY,
    "pingpong_song": PINGPONG,
    "sled_song": SLED,
    "catch_song": CATCH,
    "fishing_song": FISHING,
    "horse_song": HORSE,
    "climb_gift_song": GIFT,
}
