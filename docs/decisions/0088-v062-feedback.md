# 0088: v0.6.2 feedback, part 1: Star Climb, Hard sled, walk-ups, Ma Long

Date: 2026-12-06 · Status: proposed (Adam and Charly's feedback on v0.6.1) · Changes [0081](0081-star-climb-blocks-and-sizes.md), [0082](0082-star-climb-1000-m.md), [0053](0053-ma-long-hits-like-hard.md)

- **Star Climb: no wide shelves.** Only normal and small ones; the golden perch Rudolph sets you down on is the one wide platform left. The Clouds are a tiny bit harder (bigger gaps, a few more movers, fewer spares).
- **Above the North Star it gets harder every 200 m**, up to 2600 m, then stays there (`north_step()`): bigger gaps (up to 46 px between middles, always inside one 69 px bounce), fewer spares, more small stars. From 1200 m there are stretches of only small stars or only movers, from 1400 m also only one-jump comets. A comet stretch can't strand you: the platform before a comet is off the screen once you bounce off it.
- **The baby reindeer is Rudolph**, with a big red nose. He floats below you, behind every platform, at most 0.8 px a frame, and doesn't swap sides when you turn.
- **Dev ROM:** "Get ready" in Star Climb can also start at 1400, 1800, 2200 and 2600 m.
- **Big Hill, Hard: 25% slower** (2.25 to 2.85 px a frame). That is a little slower than Medium's 2.5 to 3.1; Hard keeps its tighter gates and denser hill.
- **Walk-ups walk into view.** Anyone who comes to talk to you from off the screen (Cherry, Bo, Billy) starts off the screen instead of appearing on it.
- **Ma Long:** 45% of his lobs are spin lobs that curve and kick sideways, as slow as the others. Three mistimed returns in a row (held too long, or swung too early) trigger his Dragon Smash, which can't be returned. The count carries over from point to point; a well-timed or plain return resets it. Test with `SBT_PONG_SUPER`.
- **The A that closes a scene no longer starts a game.** After the King of the Pond's thanks you stand on Ice Fishing's doormat and the same press went in. When the map opens, A counts again once it has been up for 24 frames (90 at most).
