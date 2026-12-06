# 0071: Bo's longer Ma Long news, people who walk up face you, how-to pages with A and B only

Date: 2026-12-06 · Status: accepted (Adam asked for all three) · Replaces Bo's lines in [0048](0048-living-town-2.md) and the Left / Right / Start keys of the how-to pages.

## Bo's news about Ma Long
Adam: it was "a bit short". After the call ("Hey, Ella!") Bo, or whoever stands at his spot when you play as Bo, now says six boxes, in this order:
1. WOW! You're SO good at ping pong! You even won on Hard!
2. Have you heard of Ma Long? He's a legend from China!
3. He's won SIX Olympic golds! Many call him the best ever.
4. And guess what? He saw how good you are...
5. ...and now he wants to play YOU! Can you believe it?!
6. Go back to the Rec Hall and set the Level to Ma Long!

The last one names the real menu row (decision 0059). No line mentions the speaker, so one set works for everybody.

## Whoever walks up faces you
Bo kept facing the way he had last walked: at the Rec Hall's doormat he ends up below you after a step to the left, so he talked to the left. Now `fisher_walks_to_you()` itself turns the two of you to each other, at the call and again when they arrive, on whichever side. So it holds for Bo, the igloo's fisher (bait and King) and Cherry's skis, and for any new walk-up. Also fixed there: the igloo fisher's rod is only put away when it's the fisher who walks (Cherry's visit used to leave it hidden).

## How-to pages: A and B only
- A: next page; on the last page (the ornament card), play.
- B: back a page; on the first page, out (map or pause menu).
- The D-pad and Start do nothing. Start no longer skips to the game. Select still switches the music.
- The "<" and ">" in the title bar are gone; the game's name and the page number moved out to the edges.
- The pages no longer wrap round, so the card is only reached through all the pages.
