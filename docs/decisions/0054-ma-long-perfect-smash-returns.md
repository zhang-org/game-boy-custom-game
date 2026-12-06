# 0054: Ma Long gets your PERFECT smashes back more often, and only 30 % as a floater

Date: 2026-12-05 · Status: accepted (Adam, playtest of PR #124) · **Adds to** [0053](0053-ma-long-hits-like-hard.md) (he still hits like the Hard CPU and lobs less). Nothing earlier is replaced except the two `MALONG_LEVEL` numbers below.

Adam: with 0053 he was a bit too easy because he didn't return PERFECT smashes well. He should return them better, but still sometimes miss (that's how you beat him), and come back with a floater about 30 % of the time.

## The rule
- A PERFECT smash that would win the point: Ma Long gets it back **80 %** of the time when it's wide (Hard 60 %) and always when it goes close to him (like Hard): `perfect_return` 80, `perfect_return_close` 20 in `MALONG_LEVEL`.
- Of the ones he gets back, **30 %** come back as a floater (`MALONG_PERFECT_RETURN_FLOATER`) you can smash again. The rest come back as his normal shot. Hard always floats them back.
- So you beat him with wide PERFECT smashes (1 in 5 is a winner) and by smashing his floaters.

## Changing it
- `perfect_return` / `perfect_return_close` in `MALONG_LEVEL`, and `MALONG_PERFECT_RETURN_FLOATER`, in `gba/src/games/pingpong.cpp`.
