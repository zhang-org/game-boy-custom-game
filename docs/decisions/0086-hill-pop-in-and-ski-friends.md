# 0086: Big Hill: nothing pops up on the screen, and ski friends are only on skis

Date: 2026-12-06 · Status: proposed (Adam's playtest)

**Pop-in.** Adam saw obstacles appear in the middle of the screen. Things on the hill wait in one queue, sorted by distance, and get their sprites 200 px ahead, below the screen. The last stretch of every level was never sorted: its gates were added before the obstacles above them, so those waited behind a gate and popped up late. Endless has no finish, so it never did this.

- The finish stretch is now sorted, and every sort covers everything still to come, not only the newest section.
- **Check:** the dev ROM logs `CHECK FAIL sled pop-in` whenever something gets its sprites while it's already on the screen. Bot runs, about 50 a level: 13 (Easy), 28 (Medium), 41 and 48 (Hard) before, 0 after. Endless was 0 and still is.

**Ski friends.** On skis (Endless), the people who ski with you are never at the side of the hill, cheering or on a sled, whether or not they're out with you right now: Cherry for everyone else, and Charly, Billy and Bo for Cherry. On a sled nobody skis, so the sled levels still have everyone.
