# 0075: Everyone stays home, and animals get out of the way

Date: 2026-12-06 · Status: accepted (Adam decided) · Replaces the stand-in table of [0018](0018-howto-wording-king-bait-stand-ins.md); changes [0048](0048-living-town-2.md), [0051](0051-living-town-3.md), [0071](0071-bo-news-and-howto-a-b.md) and [0074](0074-family-idles.md)

Adam, playing as Billy: the guides handed over the Ice Fishing ornament and Adam stood on top of Lillian's cats, which didn't move.

## Who is where
- Everyone stays at their own spot, doing their own thing, with their own lines. The spot of whoever you play as is empty.
- **Lines, idles and activities belong to the person, never to the spot** (`own_lines` in `gba/src/world_map.cpp`). Nobody says someone else's line, talks to you as if you were someone else, or talks about you as if you weren't there.
- Someone fills in only where the story needs it:

| You play as | What changes |
|---|---|
| Billy | Lillian fishes at the igloo and tells the King's story (map and Ice Fishing cutscene). Her house spot is empty and she doesn't pet or treat her cats. Pepper and Begonia sit up right of the fishing hole, side on, staring at it (`world_cats` frames 25-26). You can pet them. |
| Bo | Cheng runs over with the Ma Long news, then runs on with his lap. Later he reminds you, then says his own line. |
| Lillian | Pepper and Begonia follow you. A on Pepper asks "Give Pepper a treat?". |
| Aiden | Easton follows you. A on the snowman dresses your snowman. |
| Ella | Alyssa rides the pony. While it rests, A on it has "Brush the pony" first: you walk round to its head and brush it. It rests longer, so you have time. |
| Alyssa | The pony rests and Ella brushes it. You feed and pat it like everyone. You can't ride it. |
| Cherry, Cheng | A neighbour also says their tip: Ella the SELECT (music) one, Bo the START (play as someone else) one. |
| Adam, Charly | The other one guides alone, as before. |

## Animals
- **In a scene** nobody stands on an animal, walks through one or hides one right behind them. As people start walking, the cats (Easton too) trot to the nearest free cell nobody needs (`make_way()`). When the map opens on a scene they already sit clear. They wander back afterwards.
- **A scene never fails because of an animal.** Walkers wait a moment for a cat. After 90 frames it's simply moved.
- **The pony** is too big to move: people walk round it.
- **Cheng and the ridden pony never pass over a cat** (Pepper, Begonia, Easton, at home or following you). The cat trots off in good time and goes back to what it was doing once they've passed. They don't stop or turn round for it, and cats don't step in front of them. The cats keep off the cells in `mover_rows` (`keep_clear()`: 4 cells ahead of Cheng, the pony's whole lane, and the cells their heads pass over). If a cat is boxed in, they wait, and turn round after 4 seconds.
- **In the town**, a cat hops aside for anyone (you, Cheng, the pony), turns back if someone steps onto the cell it's going to, and slips past you out of a dead end.
- The two guides no longer walk home on the same cell.
- **New scenes:** move people with `walk_npcs()` / `put_guide()` and this works by itself.

## Checking it
`-DSBT_MAP_SCENE_AUDIT=1` (dev ROM) logs `CHECK FAIL overlap <a> <b> <cell> <scene>` on any frame where two of you, the people, the cats and the pony share a cell, or a cat is under someone's feet. `=2` also plays all 12 walk scenes as all 10 characters by itself (the script only taps B) and ends with `EV scene audit done`. The result must be no failures.
