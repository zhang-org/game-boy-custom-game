# 0077: Star Climb: easier clouds without cookies, fewer shelves after the reindeer, and a dev place picker

Date: 2026-12-06 · Status: proposed (Adam's v0.6.1 playtest) · **Replaces:** the clouds' cookie rates in [0062](0062-star-climb-200m-places.md) and "a spare in every gap" after a reindeer in [0041](0041-star-climb-round-7.md)

Adam: the clouds are still a bit too difficult because platforms are scarce; a cookie doesn't make sense in the clouds; there are a little too many platforms where the reindeer drops you; and the dev ROM should be able to start at each place.

- **Clouds (400-600 m):** no cookies or cookie twins. A spare rainbow in 55 % of the gaps (it was about 1 in 6, plus a few cookies), gaps of 24-32 px (26-36), and 30 % movers (37-45 %).
- **After a reindeer:** a spare shelf in half the gaps (was all of them), and the gaps are up to 28 px (26). Still plain shelves only.
- **Dev ROM:** on "Get ready", Up / Down picks the place you start at (0, 200, ... 1200 m). Play again keeps it. A climb that starts above 0 m saves no record and earns no ornament.
- The other places are unchanged. Adam will play the Stars and above with the picker, then decide about cookies there.

Bot check, starting at 400 m (`SBT_CLIMB_START=400`), climbs that reach 600 m:

| Bot | Before | Now |
|---|---|---|
| Weak | 26 of 49 (53 %) | 31 of 43 (72 %) |
| Average | 16 of 19 | 11 of 11 |
| Strong | 12 of 12 | 12 of 12 |
