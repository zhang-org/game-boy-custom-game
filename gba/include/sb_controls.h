// Controls pages: how to play, shown as pictures instead of a long text.
//
// Each page shows a Miyoo Mini Plus (the buttons the page is about light up, and sink in while they're
// "pressed"), a close-up of the game on the Miyoo's screen acting out what the buttons do, and a panel with the
// page's topic as its header (controls_page::title, "Brake"), a short list of labels and a tip. The title bar's
// left shows the game's short name (game_info::short_title in sb_games.cpp, "Snowball"), the same on every page of
// the game and on the card, from the game id the pages were registered with.
//
//   * Only A and B turn the pages (decision 0071); the D-pad and Start do nothing.
//     A goes to the next page; on the last page it goes on to the game.
//     B goes back a page; on the first page it leaves (to the map, or back to the pause menu).
//   * After the game's own pages comes one more, drawn by this module: the NEXT-ORNAMENT CARD (see "The
//     next-ornament card" below). Every game with controls pages gets it without any code of its own.
//   * Before playing: game_intro_pages() shows them the first time a game is played (B goes back to the map),
//     and skips them after that.
//   * In the pause menu, "How to play" shows the same pages once a game has registered them with
//     set_controls_pages() (game_intro_pages() does that for you; clear it with set_controls_pages({}, nullptr)
//     when the game ends). There, B goes back to the pause menu.
//
// The game does the animation (controls_animation): it gets the Miyoo's screen rectangle (SCREEN_* below,
// Butano coordinates) and places its own backgrounds and sprites so the right part of the game shows through
// it. Anything outside the rectangle is hidden behind the page, as long as its sprites use BG priority 2 or 3
// and its backgrounds priority 2 or 3 (the page is at priority 1, its text at 0).
//
// SORT LAYERS: Butano allows only 16 different (BG priority, z order) pairs among all sprites at once, and the
// game's own sprites are still there (hidden) while the pages are open. So the animation should reuse pairs
// the game already uses, not new ones ("No more sprite sort layers available" otherwise). The page itself
// uses (1, 0) and the text (0, 0).
//
// Art: tools/art/make_controls.py -> graphics/ui/controls_frame (the page), controls_card (the card's page) and
// controls_buttons (lit buttons, label icons). The numbers below must match that script.
//
// HOW TO CONVERT A GAME from the scrolling how-to (game_intro() in sb_ui.h) to these pages: see
// DEVELOPMENT_NOTES.md section 12, "How to convert a game's scrolling how-to into picture controls pages" (a worked
// example, step by step).
#ifndef SB_CONTROLS_H
#define SB_CONTROLS_H

#include "bn_span.h"

namespace sb
{
    // The Miyoo's screen on the page, in screen pixels (top-left 0, 0).
    constexpr int CONTROLS_SCREEN_X = 13;
    constexpr int CONTROLS_SCREEN_Y = 28;
    constexpr int CONTROLS_SCREEN_W = 72;
    constexpr int CONTROLS_SCREEN_H = 56;

    // The controls a page can light up / press (a bit mask).
    enum controls_key : unsigned
    {
        KEY_A = 1,
        KEY_B = 2,
        KEY_DPAD = 4,
        KEY_START = 8,
    };

    // One line in the labels list: the button's icon (0 for a follow-on line under the one above), an optional
    // red name ("A"), and the text.
    struct controls_label
    {
        unsigned key;
        const char* name;
        const char* text;
    };

    struct controls_page
    {
        const char* title;      // the topic: the panel's header (one or two words, at most 126 px)
        bn::span<const controls_label> labels;
        const char* tip;        // wrapped to fit, in blue under the labels. Labels and tip share the panel under the
                                // header: lines close up to fit ~5 labels and ~4 tip lines (more logs CHECK FAIL
                                // howto page_overflow in the dev ROM)
        unsigned lit;           // the controls this page is about (KEY_* mask)
    };

    // What the animation is pressing in a frame.
    struct controls_state
    {
        unsigned pressed = 0;   // KEY_* mask
        int dpad = 0;           // -1 left, 0 none, 1 right
    };

    // The game's side of the pages.
    class controls_animation
    {

    public:
        virtual ~controls_animation() = default;

        // The pages are opening: hide whatever of the game shouldn't show. Called before the page's background
        // is created, so a game using all 3 free backgrounds can free one here (and get it back in close()).
        virtual void open() = 0;

        // Draws frame `t` (0, 1, 2 ...) of page `page` through the Miyoo's screen and says what is pressed.
        // t starts again at 0 when the page changes.
        virtual controls_state frame(int page, int t) = 0;

        // The pages are closing: put the game back as it was (the page's background is already gone), and clear
        // everything the animation made, its text labels too.
        // Also called, then open() again, each time the pages go on to the next-ornament card (frame() isn't
        // called there): that wipes the animation so nothing of it shows on the card. Text labels are at BG
        // priority 0, on top of the card, so one that frame() alone clears would stay. open() / close() must
        // therefore work several times in a row.
        virtual void close() = 0;

        // The next-ornament card is about to show (after that close() and open()): frame() isn't called until
        // wake(), so a game short of sprite palettes can free its demo's sprites here. The game itself must stay
        // hidden. close() may come without a wake().
        virtual void rest()
        {
        }

        // The card is going and a page comes next: make what rest() freed again.
        virtual void wake()
        {
        }
    };

    // Shows the pages, then the next-ornament card of `game` (none if game < 0). Returns true to go on to the
    // game (A on the last page), false for B on the first page (back to the map with `intro`, back to
    // the pause menu without). Games don't call it: game_intro_pages() and the pause menu do.
    bool controls_pages(int game, bn::span<const controls_page> pages, controls_animation& animation, bool intro);

    // The start screen of a game with controls pages (instead of game_intro()): shows them the first time the
    // game is played, and registers them for the pause menu. Returns true to play, false to go back to the map.
    // Call it once when the game starts, before its mode / level menu: it also sets the card back to the main
    // mode (set_card_mode() below).
    bool game_intro_pages(int game, bn::span<const controls_page> pages, controls_animation& animation);

    // The pages "How to play" in the pause menu shows (none: the game's how-to text, if it has one), with the
    // card of `game` after them. game_intro_pages() calls it for you. When the game ends, clear it with
    // set_controls_pages({}, nullptr): that also forgets the card's mode.
    void set_controls_pages(bn::span<const controls_page> pages, controls_animation* animation, int game = -1);

    // Shows the registered pages, if any (used by the pause menu): 1 = go back to the game, 0 = back to the
    // pause menu, -1 = there are none.
    int show_controls_pages();

    // ---- The next-ornament card (the last page of every game's controls pages) ----
    // The Miyoo's screen shows the ornament hanging from a pine branch, and the panel says what to do:
    //   * the main mode (the one with ornaments): the three ornaments (earned ones in colour), "Next: Silver",
    //     the goal (progress::goal_text(), the one table in sb_progress.cpp) and the best record;
    //     "All done: Gold!" once Gold is earned.
    //   * a mode without ornaments (Endless, Team 3v3...): "Just for fun: high score only" and that mode's best,
    //     from the game's game_info::mode_record (sb_games.h), found by the mode's name, so the name a game
    //     gives a mode in its sb::game_mode list and in its mode_record should be the same ("Endless"). If none
    //     matches and mode_record has exactly one record, the card uses that one.
    // Nothing to do for a game that uses sb::mode_menu(): it calls set_card_mode() when A starts a mode, and
    // game_intro_pages() sets the main mode again when the game starts. A game with a mode choice of its own
    // calls set_card_mode() when a mode starts.
    void set_card_mode(int game, const char* mode_name, bool ornaments);
    // Back to the main mode (game_intro_pages() and set_controls_pages({}, nullptr) do it).
    void reset_card_mode();
}

#endif
