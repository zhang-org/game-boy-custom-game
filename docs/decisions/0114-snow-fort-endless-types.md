# 0114: Snow Fort Endless: four ways to move, less dodging, a slower ramp

Date: 2026-12-07 · Status: accepted (Adam, for v0.8) · Changes Endless in [0014](0014-snowball-fight-stage2.md) and [0110](0110-snow-fort-roll-maps-heart.md). Battle Royale is unchanged.

Adam: the bots dodge too well in Endless and get hard too fast, and they should move in different ways, like Pac-Man's ghosts. The heart at 15 hits stays.

## Who moves how
Each person is always the same type, so the family can learn them.

| Type | Who | What they do |
|---|---|---|
| Chaser | Cheng, Alyssa | Comes straight at you, throws from near by, then walks round you to another side |
| Ambusher | Lillian, Charly, Bo | Goes to a spot in line with where you're heading and waits there |
| Flanker | Adam, Ella | Goes wide round you to the side opposite the others, and only throws from there |
| Shy | Billy, Cherry, Aiden | Comes near, throws from far off or gets scared, runs to their corner, tries again |

- **A mix:** whoever walks in is usually of a type there's least of, rarely somebody who just went out, and never a shy one if nobody else is there.
- **Breather:** every 20 seconds or so everybody backs off to their own corner for about 4 seconds. Walk up to them and they throw back. Breathers get shorter and rarer with your score.
- **Nobody waits for ever:** 8 seconds without a throw and anyone comes straight at you. If they lose you, they look where you were, where you were going, then in places none of them can see.
- **The old rules stay:** they walk like you, never roll, and only know where you are from seeing you (now or within the last 3 seconds).

## How hard
`ENDLESS_RAMP` in `snowball.cpp`, blended between its rows at 0, 20, 40 and 80 hits.

- **People:** 2, then 3 / 4 / 5 at 8 / 18 / 30 hits (was 6 / 12 / 20).
- **Dodging:** a 14% chance per snowball at the start, 30% at 40 hits, 36% at most (Easy has 55%, Hard 75%). Stepping aside when you wind up: 6% to 18% (Easy 40%, Hard 65%). Raised a little at the end, after the table below was measured (it had 5 to 22% and 3 to 12%), so you still have to aim.
- **Aiming:** at first they stand in line with you for half a second before they wind up, and they don't all throw at once. Both fade out as your score goes up.
- **Skills:** about Medium at 20 hits, near Hard at 40, then slowly past Hard, so every run ends.

## Before and after
For Adam's playtest the independent check was skipped.

Autopilot, all arenas, 340 or more runs per number. The bots never stop to think and land a hit every 2.6 to 2.8 seconds, so a person's run lasts longer for the same score. The expert sees every snowball; the other two miss many.

| | Decent | Strong | Expert |
|---|---|---|---|
| Average hits | 5.6 → 17.0 | 6.3 → 17.4 | 9.2 → 27.8 |
| Median / best hits | 5 / 20 → 16 / 43 | 6 / 22 → 17 / 43 | 9 / 27 → 29 / 56 |
| Average / longest run (seconds) | 18 / 51 → 48 / 109 | 20 / 50 → 48 / 105 | 27 / 60 → 72 / 140 |
| People in the arena, average | 1.8 → 2.1 | 1.8 → 2.1 | 2.0 → 2.5 |
| Throws dodged by someone free to dodge | 18% → 3% | 17% → 3% | 15% → 4% |
| Runs with a heart | 0% → 20% | 1% → 18% | 3% → 40% |

Started as tough as after 40 hits, the expert lasts 20 seconds on average; after 80, 15 seconds.

**The types in the expert's games:** ambushers throw from in front of you 78% of the time (the others 56 to 69%), flankers from the side opposite the others 66% (the others 31 to 35%), shy ones from 71 px (the others 39 to 48) and they spend half their time going to or resting in their corner. Chasers throw almost twice as often as anyone else.

**Battle Royale:** the same bots from the same random seeds played the same 3,455 rounds in the old and the new build, with the same result every time.
