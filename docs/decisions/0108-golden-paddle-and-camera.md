# 0108: You give Bo the golden paddle, and someone films Ma Long's match

Date: 2026-12-06 · Status: accepted (Adam, v0.7; see [0105](0105-christmas-park.md)) · **Replaces** the cheer in [0098](0098-bo-cheers-and-crumb-polish.md), Bo's "You beat Ma Long?!" line in [0048](0048-living-town-2.md), and the background TV camera in [0059](0059-ma-long-arena-and-menu.md).

## The golden paddle

- The first time you're on the map after beating Ma Long, Bo walks up and asks to hold the golden paddle. You hand it over (it flies into his raised hand), and he promises to lend it to anyone who plays. As Bo, Cheng walks up instead and says Bo should look after it and lend it to everyone.
- `progress::malong_cheered()` (slot 35, bit 10) now also means "Bo has it". No new save slot: a save that saw the old cheer counts as having given it.
- From then on Bo bounces his ball with a golden paddle on the map (`world_fx` 70), and says he keeps it safe before his usual line.
- **Nothing changes in play:** everyone still plays with the golden paddle once Ma Long has been beaten. Ma Long's result box says "Golden paddle: lent by Bo" once he has it ("The golden paddle is yours!" before that, and always as Bo).
- Bo's paddle and ball sort with him (the end of `sort_people()`): in front of him, behind anyone standing lower. They share his z order and use `put_above()`, so they need no new sort layer.

To check it: `-s malongbeat` (with `-p bo` for Cheng's version). After the Gold handover the scene plays, then Bo bounces his ball with the golden paddle by the Peng house, right of the Rec Hall.

## Ma Long's arena

- All nine others are there: eight in the stands, and the ninth films the match from behind the TV camera (Alyssa, or Aiden when you're Alyssa; the camera is drawn for their height). They keep filming after a point, with a small bounce.
- The camera is a sprite (`pingpong_tvcam`, the shared ping pong palette, its tally light drawn on), so the operator stands behind it.
- The banner says CHRISTMAS PARK GAMES in bigger letters, in two halves round a gold snowflake, because Ma Long's head is in front of the middle most of the time.
