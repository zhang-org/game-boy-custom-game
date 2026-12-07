// The ornament screen: the town's big Christmas tree with one ornament per game, so the player can see at a
// glance what they've won and exactly what to do next.
//
// The tree fills the left of the screen with 7 hooks (rows of 2 / 2 / 3, in sb::game_id order) and the star on
// top. An earned ornament hangs on its hook in its tier's colours (bronze, silver, gold; gold ones sparkle);
// an empty hook shows a dashed glass bauble. The star appears once all 7 are gold (the golden star when all 10
// presents are found too). The D-pad moves a cursor over the ornaments and the star; the panel on the right
// shows the game, its place, the tier won, the best record, the exact next goal, and the totals (Gold n/7,
// Presents n/10). B or Start closes it.
//
// CALLING IT (from the town map: Start menu, or A on the tree)
//   The screen is a scene of its own, like a game: it needs ONE free regular background, about 700 BG tiles of
//   VRAM for its picture (an 8bpp background), and a few sprite palettes and sort layers. The town map uses 2
//   backgrounds and ~1150 BG tiles plus 14-16 sprite palettes, so the map scene must be CLOSED before calling it:
//   destroy the map's backgrounds, sprites and text labels (leave the scene's scope, the way the map does before
//   starting a game), then call show_ornament_screen(), then build the map again (the player's cell is kept in
//   g_cell_x / g_cell_y, as after a game). Calling it with the map still alive runs out of BG VRAM / palettes,
//   and leftover labels (BG priority 0) would show on top of the screen.
//
//   Fades: if the screen isn't already faded out, it fades out first; it fades in by itself, and when the
//   player closes it, it fades out and returns with the screen black (is_faded() is true), so the caller just
//   builds its scene and fades in as usual. Everything it created (its background, sprites, labels, the panel
//   box) is released before it returns. The UI layer (sb_ui.h) must exist (ui_init(), done at boot).
#ifndef SB_ORNAMENT_SCREEN_H
#define SB_ORNAMENT_SCREEN_H

namespace sb
{
    // Shows the screen with the cursor on `selected_game` (a sb::game_id) and returns when the player presses
    // B or Start: true for B (from the Start menu, B goes back there).
    bool show_ornament_screen(int selected_game = 0);
}

#endif
