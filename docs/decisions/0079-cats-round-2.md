# 0079: The cats, round 2: a new Easton, his belly, Billy's fish, butt pats, slower cats

Date: 2026-12-06 · Status: accepted (Adam's notes after playing) · Changes [0073](0073-easton.md) (Easton), [0074](0074-family-idles.md) (Lillian's idle) and [0075](0075-everyone-stays-home.md) (how cats get out of the way)

## Easton's looks
- Redrawn in every pose, a bit bigger than Pepper and Begonia: a big round head, a solid round body, short thick legs, a soft thick tail, plain white eyes. White chest spot and belly patch, no flecks.
- His own 32x32 sheet, `world_easton` (14 frames, the shared world palette, still one sprite). His feet are on row 23, so the sprite is placed exactly like a 16x16 cat. `EASTON_HALF_WIDTH` (11) is for the draw order.
- He rests away from the Stable's wall, because he's a bit wider than a cell.

## The belly is a trap
Press A while he lies on his back and he bites you, whoever you are (Cheng too, who also sneezes). You jump back a step, he rolls back up. Nothing is saved and he still likes you if he did. Walking up to him no longer makes him sit up when he's on his back. He flops a bit more often and for longer, so you can catch him at it.

## Billy and Easton
| | Easton | Saved (slot 41) |
|---|---|---|
| No fish yet | hisses and backs off. "Give him a fish?" Yes: friends | met 0, fish 0 |
| Friends | headbutts Billy and asks for another. Yes: still friends. **No: offended, back to hissing** | met 1, fish 1 |
| Billy said No | hisses, and both remember. "Say sorry with a fish?" Yes: friends again | met 1, fish 0 |

B counts as No. Every state has three lines that take turns. The save version and slots don't change.

**The fish** lies on the ground in front of Easton's nose, never over or under a person, a wall or the pot. He first backs up a step if you're right beside him, and comes out if you or something else would hide him. With no room anywhere it goes to his mouth. Then he comes to Billy.

## Begonia's butt pats
When Lillian pets Begonia, Begonia puts her front down and her butt and tail up, and wiggles between the pats. Press A on her and you pat her the same way: if she's above or below you, she comes to your side first. (As Billy, at the fishing hole, only when the line is about pats.)

## Speed
You now walk at 1 pixel a frame and run at 2. The cats:

| | Pixels a frame | Before |
|---|---|---|
| A stroll | 1/2 | 1 |
| Following you, getting out of the way | 1 | 2 |
| Keeping up when you run or got far ahead, Easton running to Adam or Charly, a scene waiting for them, Cheng right next to them | 2 | 4 |

Never 4. They leave earlier instead: they keep 7 cells ahead of Cheng clear (it was 4). Their legs move slower too (`CAT_STRIDE`).

## Checking it
`SBT_MAP_EASTON_POSE` and `SBT_MAP_EASTON_SWEEP` (DEVELOPMENT_NOTES section 11).

**His grass (Adam: his mouth was not over it).** He stands up with his front paws on the pot's rim and his mouth in the blades, and pulls at them.
