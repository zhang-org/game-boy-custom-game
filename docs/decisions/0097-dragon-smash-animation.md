# 0097: The Dragon Smash's animation, and spin lobs that always drift

Date: 2026-12-06 · Status: proposed (v0.6.3 audit, for Adam) · Changes [0088](0088-v062-feedback.md), [0096](0096-dragon-smash-is-a-surprise.md)

**Dragon Smash** (`malong_super()`, still about 5 s):

- The big ball is its own sprite (`pingpong_bigball`, drawn at every size). Scaling the 8x8 ball up cut its corners off.
- Ma Long hops over the table's edge, hangs ("Uh-oh..."), winds up on the ball's side while you tremble, and swings with his whole body. The dark goes straight to the white flash.
- The ball squashes flat with you on it for 8 frames, then bounces off one way while you spin off the other way, paddle and all.
- "DRAGON SMASH!!!" is twice the size and at the bottom, out of your way. The twinkle is twice the size, and the camera flashes stop for it. "Oops. Too much?" no longer touches the scoreboard.

**Spin lobs:** every one drifts 17-32 px sideways from its bounce until it reaches you (`MALONG_SPIN_DRIFT_MIN`, `MAX`); half of them used to drift less than 10 px and a third 33-51 px. The spin is worked out from the drift. A lob hit from the side nearly always drifts back to that side, where a plain lob would go on across.

**Every match:** a high ball passes in front of the letters on the names board.
