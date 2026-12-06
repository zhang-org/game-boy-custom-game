# 0053: Ma Long hits the ball like the Hard CPU, he just lobs less

Date: 2026-12-05 · Status: accepted (Adam, playtest of PR #124) · **Replaces:** Ma Long's shots in [0040](0040-ma-long-secret-opponent.md) and the tuning in [0050](0050-ma-long-easier.md) (his smash-heavy shot choice, topspin dip, sidespin, wide aim and the "kill"). His unlock, walk-up, look, golden paddle and your side of the game (Hard's) still apply.

Adam: even with 0050's slower numbers, the way Ma Long hits (mostly smashes, dipping topspin, sidespin, the kill) made it too hard for any person to react. He should hit the ball the same way the Hard CPU does, and just lob it up less. Adam playtests it himself (no bot runs for this one).

## The rule
- Ma Long uses Hard's whole shot logic and numbers: shot choice, flight times (46 / 34 / 44), where he aims, spin serves, how he returns your smashes, running speed and reaction. `malong_plan()` and its constants are gone.
- He is harder only because he **lobs less** (the slow, high floater you can smash). These are the only differences from Hard's row in `LEVELS` (`MALONG_LEVEL` in `pingpong.cpp`):

| | Hard | Ma Long |
|---|---|---|
| `weak_from` (always a floater from this difficulty) | 72 | 88 |
| `weak_chance_range` (a growing chance below that) | 24 | 16: never below 72 |
| PERFECT serve comes back as a floater | 85 % | 50 % |
| strong serve comes back as a floater | 20 % | 5 % |
| PERFECT topspin serve returned as a lob | 50 % | 25 % |

- His smashes still leave the ghost trail (looks only).
- The intro now says "He hardly ever lobs. Make him lob, then smash it!" (it said "He smashes hard").

## Changing it
- Lobbing: `weak_from`, `weak_chance_range` and the floater percentages in `MALONG_LEVEL`. Anything else there should stay equal to Hard's row unless Adam asks.
