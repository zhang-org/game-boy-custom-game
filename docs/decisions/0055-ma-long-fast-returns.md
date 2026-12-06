# 0055: Ma Long returns your weaker power shots fast, and his shots to the middle are a little faster

Date: 2026-12-05 · Status: accepted (Adam, playtest of PR #124) · **Adds to** [0053](0053-ma-long-hits-like-hard.md) and [0054](0054-ma-long-perfect-smash-returns.md).

Adam: he returns your auto hits at a good speed, and should do the same for your weaker power shots. His shots to the middle of the table can be a little faster, because you can get to those more easily and still return them.

## The rule
- **Weaker power shots:** your smash or power drive that isn't PERFECT and has a difficulty below `MALONG_ATTACK_POWER_BELOW` (60). Difficulty is power plus how far he has to run; little charge and not too wide is below 60. He returns these with his fast attacking shot (34 frames, like Hard's attack, and the same as his answer to your auto hits), not his slower normal shot (46). Serves and everything else still use Hard's `attack_below` (28).
- **Middle of the table:** his normal and attacking shots fly up to `MALONG_CENTRE_FASTER` (6) frames faster when aimed at the very middle. That fades to no change at `MALONG_CENTRE_X` (24 px) out (the table's edge is at 44). Wide shots are as fast as Hard's. Floaters and serves are unchanged.

## Changing it
- `MALONG_ATTACK_POWER_BELOW`, `MALONG_CENTRE_X`, `MALONG_CENTRE_FASTER` and `centre_faster()` in `gba/src/games/pingpong.cpp`.
