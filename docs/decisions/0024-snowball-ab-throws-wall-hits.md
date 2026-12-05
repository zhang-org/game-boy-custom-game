# 0024: Snowball Fight: A throws, B charges, and every touch knocks a wall

Date: 2026-12-05 · Status: accepted (Adam, stage 3 plan, "Small fixes") · Changes two points of [0014](0014-snowball-fight-stage2.md); everything else there still holds

## Why
Adam asked for it in the stage 3 plan:
- **A = quick throw (tap), B = hold to charge, let go to throw.** Until now A did both (tap short, hold long) and B did nothing.
- **Walls:** he saw walls not break "from some distances". Every throw that visually touches a wall must damage it.

## What changes

### Controls (replaces 0014's "Charging" and "B does nothing")
- **A:** a quick, short throw. It goes after the usual short wind-up by itself, whether you still hold A or not. Holding A never charges.
- **B:** hold to charge, let go to throw. The longer you hold, the farther and faster (the same strength curve as the old held A: full after 42 frames). A tap of B is the same short throw as A.
- Everything else stays: every throw shows the wind-up (the only warning), you walk slowly while winding up and still turn the way you walk (charge, step round a corner, turn, let go), the cooldown, and no throwing while you blink.
- The charge bar over your head shows only while you hold B.
- **CPUs throw with B** (a short hold is the same throw as A). They press the same buttons as you through the same code, as before, and they play exactly as they did (the autopilot's win rates didn't move, see below).
- The how-to's Throw page acts out a tap of A, then a charge with B. The wording follows [0018](0018-howto-wording-king-bait-stand-ins.md): `A  Throw` / `Hold B  Charge` / `let go: throw`.

### Wall hits (replaces 0014's "Walls" line)
Before, a snowball knocked a wall only when its **shadow** (its spot on the ground) was on the wall block's footprint. But the snowball is drawn 11 px above its shadow and is 8 px wide, so many throws were drawn hitting the block and flew on, or landed at its foot with a splat on it, and the block stayed whole.

A snowball now knocks a block when any of these is true (`hit_wall()` in `snowball.cpp`):
1. its shadow is on the block's footprint (as before);
2. it's **drawn touching the block** (the real sprite shapes share a pixel) while it's **level with it**: its shadow is within 7 px of the block's middle row. Nobody can stand there in line with a block (`blocked()` keeps feet 8 px away), so this only adds the block's sides and the strip just in front of it;
3. it's drawn touching the block on the frame it **comes down** (the end of its range, also just in front of or behind the block).

A snowball drawn over a block while its shadow is farther in front (8 px or more, where people stand) is **flying past in front of it**: it's drawn in front of the block, the way a person walking past is. One drawn partly behind a block while its shadow is farther behind flies past behind it. Those don't knock the block. If they did, someone standing right in front of a wall could never be hit from the front: the ball would touch the wall's drawing 15 px before reaching them.

The CPUs' "would my throw get through?" checks use the same, slightly wider box (`throw_clear()`), so they don't throw into a block's side.

## How we check it
Dev test: `./build.sh dev -u "-DSB_TEST_GAME=6 -DSNOWBALL_WALL_AUDIT"`, harness script `waitlog snowball wall audit done 20000`. Before the game starts, `wall_audit()` throws a quick and a charged snowball at one block from every distance (1 px steps, from touching up to past the range; up / down stop at 13 tiles because the field is only that tall), from every row or column 20 px either side of the block's middle, in all 4 directions: 38 678 throws, with the game's own `release()` and `update_balls()`. On each frame it checks where `render()` draws the ball against the drawn block, pixel by pixel. It logs a `WALLAUDIT` line per throw type x direction x distance tile and `CHECK FAIL snowball wall_audit ...` if a throw touched the block and left it whole.

| | Throws that touched a block | Left it whole |
|---|---|---|
| Before (foundation `23d4e21`) | 11 677 | **4 296** (every direction, every distance) |
| After | 11 685 | **0** |

Before, the gaps were: past the block's sides (vertical throws 9-11 px off its middle: 48 a tile), level with its front (sideways throws 6-7 px below its middle: 16 a tile), and where a throw came down at the block's foot (the last 1-2 tiles of every range: up to 99). The full table is in the stage 3 small-fixes PR.

Autopilot (`-DSNOWBALL_AUTOPILOT=4`, decent bot, Battle Royale): before 47% / 25% / 4% wins (44 rounds a level), after 46% / 21% / 8% (103 rounds a level). The same within the noise, near 0014's goal of 45 / 25 / 12.

## Changing it
Add a new decision file. The two numbers are `WALL_LEVEL` (7 px) and `BALL_HALF_W` (3 px) in `snowball.cpp`; rerun the audit after changing the ball or wall art (`ball_overlaps_wall()` has their shapes).
