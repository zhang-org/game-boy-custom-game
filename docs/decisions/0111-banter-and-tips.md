# 0111: Banter between the family, and tips in their own box

Date: 2026-12-07 · Status: accepted (Adam chose every line, for v0.7.1) · Replaces the townsfolk's lines in [0048](0048-living-town-2.md) and Bo's paddle line in [0108](0108-golden-paddle-and-camera.md)

- **A talk is two boxes: something personal, then the tip.** Both take turns, so no line comes twice in a row (also after a game). They're tables at the top of `gba/src/world_map.cpp`.
- **Some people have lines just for you,** in place of the usual personal one: Aiden, Ella and Alyssa for each other, Cheng and Bo, Cheng and Lillian. The tip still follows.
- **Adam and Charly, and Billy and Lillian at the igloo,** say one short line to each other before their usual talk (which is their tip). Never in a handover, the intro, the ending or the scene with the King bait.
- **The story comes first:** Ma Long waiting, the golden paddle, Cherry's hat. At most 3 boxes: the two boxes of Cherry's first hat talk count as her personal line.
- **Bo is the exception: one box, no separate tip** (Cheng gets two). He invites you to the Rec Hall until Ma Long is beaten ("Try Hard" only once Hard is open), and never after that. Then he has one box: the golden paddle (once he has it) and Ma Long.
- **Snowballs:** the same people have extra lines when one of them throws. You call whoever throws one back by name.
- **Cussing is always bleeped** (`f***`), also in code, comments and logs.
- **Adam and Charly are warm to everyone** and only deadpan with each other. Their hints, greetings and "How am I doing?" have more lines, and so do Ma Long, Crumb and the titles after a loss (`pick_line()`).
