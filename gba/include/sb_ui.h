// Text boxes, menus and the shared screens every mini game uses (intro, pause, game over).
// The boxes are drawn on a dedicated BG layer at priority 0 that sits above everything else.
#ifndef SB_UI_H
#define SB_UI_H

#include "bn_span.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "sb_text.h"

namespace sb
{
    // Creates the UI layer if needed. Called automatically by the functions below, and once at boot (main.cpp)
    // so the layer sits at the very start of BG VRAM and never splits the free space: created later, it landed
    // in the middle and the town map's top layer (10 blocks in one piece) no longer fit after a game.
    void ui_init();

    // Draws a box in tile units (8x8 px; the screen is 30x20 tiles, (0, 0) is the top-left tile).
    // holly: the red holly-berry decoration in the top-left corner (the character select boxes go without it).
    void panel(int tile_x, int tile_y, int tiles_w, int tiles_h, bool holly = true);

    // Removes every box.
    void panel_clear();

    // Hides the UI layer (and frees its background) until the next panel() call.
    // Call before leaving a scene if you need all 4 background layers, and call ui_init() again right after
    // that scene ends, before any other background is created (see ui_init()).
    void ui_release();

    // ---- The save icon (decision 0113): a small disk blinking in the top right corner for 2 seconds. sb_save.cpp calls
    // save_icon_show() when story progress or a high score has been saved; another save meanwhile starts the
    // 2 seconds again. It's drawn on the UI layer (the boxes' tiles and palette), so it costs no sprite, palette or z
    // order in any scene. It keeps off the HUD, text and box borders: it takes the first free place from the corner
    // down or to the left, and waits while the screen is dark or a box slides in. No free place: no icon.
    void save_icon_show();
    void save_icon_frame();     // every frame (sb::update())
    // For a game with a HUD picture in the corner that isn't at BG priority 0 (Ice Fishing's cooler), which the icon would
    // cover: it goes under the top 32 pixels. The game turns it off again when it ends.
    void save_icon_keep_low(bool low);

    // Something that moves beside a menu: menu() calls update() every frame while it waits.
    class menu_animation
    {
    public:
        virtual ~menu_animation() = default;
        virtual void update() = 0;
    };

    // Shows a vertical menu inside a box and waits for a choice. Returns the chosen index,
    // or -1 if `allow_cancel` is true and the player presses B. With `start_closes` (a menu that START opened),
    // START closes it and returns MENU_START; without it START does nothing.
    constexpr int MENU_START = -2;
    int menu(int tile_x, int tile_y, const bn::span<const bn::string_view>& items, int start = 0,
             bool allow_cancel = true, menu_animation* animation = nullptr, bool start_closes = false);

    // Shows a message box at the bottom of the screen with up to 3 lines and waits for A (or B).
    void message(const bn::string_view& line1, const bn::string_view& line2 = "",
                 const bn::string_view& line3 = "");

    // ---- Shared mini game screens ----

    // Title card + how-to-play box shown over the game's (already drawn) scene.
    // `howto` has up to 4 short lines (about 26 characters each).
    // Returns true when the player presses A to start, false if they press B (back to the map).
    bool game_intro(int game, const bn::span<const bn::string_view>& howto);

    // Call when the player presses Start during play. Shows "Paused" with Continue (also B or Start) / How to play /
    // Quit to map, and "Change level" above How to play once this run of the game has started a round from level_menu() or
    // mode_menu() (docs/decisions/0036-pause-change-level.md). Returns true if the player chose to leave the round:
    // Quit to map, or Change level. Leave the round the same way for both (nothing is awarded for an unfinished
    // round), then ask change_level_chosen(): true means open the game's chooser again instead of going to the map.
    // Continue first counts 3, 2, 1 with the game still frozen (decision 0127). `count` false: no 3, 2, 1, for a game
    // that can't hurt you right away (Ice Fishing) or is still waiting to start.
    bool game_pause(bool count = true);

    // That 3, 2, 1 (about 1.5 seconds), for a game with its own pause menu.
    void resume_countdown();

    // True once after game_pause() returned true for "Change level" (the call clears it). The game then goes back to
    // its level_menu() / mode_menu() (the cursor starts on the level being played: the game's remembered choice).
    bool change_level_chosen();

    // Forgets that the game has a chooser (no "Change level" in the pause menu) and any unanswered Change level.
    // Called by game_intro(), game_intro_pages() and set_controls_pages({}, nullptr), i.e. when a game starts or ends.
    void reset_pause_change_level();

    // Shows the result box (score, best score + name, NEW RECORD! when `record`) and asks "Play again" /
    // "Back to map". `detail` is an optional extra line (e.g. "You won 7-4!"). Returns true to play again.
    // The caller records the score first (record = submit_score(...)), then award_ornament(), then this:
    // the record is saved before the ornament banner waits for a button.
    bool game_over(int game, int score, bool record, const bn::string_view& detail = "");

    // ---- Ornaments (sb_progress.h) ----

    // Reports a finished result to sb::progress::report_result() and, if it earned a new ornament tier,
    // shows ornament_banner() right away. Call it once per finished result, before the result box.
    // The banner plays a jingle, so when this returns > 0 the result box shouldn't play its own (game_over()
    // already skips it). Returns the new tier (1..3) or 0.
    int award_ornament(int game, int level, int value);

    // Saves an ornament the moment it's won, while the round still goes on (a long climb, the cheering after the
    // finish line): a power cut can't take it back. The award_ornament() at the end of the round then shows its banner
    // (and returns its tier) as if it had been earned there.
    void bank_ornament(int game, int level, int value);

    // The celebration for a newly earned ornament: a box slides down with "SILVER ORNAMENT!", the game,
    // the goal and "Collect it at the big tree!", with a jingle and sparkles, and waits for A.
    // Hide the game's HUD text first (it would draw over the box). Leaves the UI layer empty.
    void ornament_banner(int game, int tier);

    // "Silver ornament: Win on Medium", or "All gold! Play for fun!" when the game is done.
    bn::string<48> next_ornament_text(int game);

    // The difficulty menu of a game with Easy / Medium / Hard (ornament locks, sb_progress.h): locked levels
    // are greyed out with "locked" and can't be picked (A explains how to unlock them), and a box below
    // shows the next ornament goal. `level` is the game's remembered choice: it starts there (moved to the
    // highest open level the first time and whenever a new level has just opened, never on a locked one)
    // and holds the choice afterwards. Returns false if the player pressed B.
    bool level_menu(int game, int& level, int tile_x = 11, int tile_y = 5);

    // ---- Mode picker (docs/decisions/0008-game-redesigns.md, one list since 0016-mode-menu-one-list.md) ----
    // How the levels work in one mode of a game.
    enum class mode_levels
    {
        LOCKED,     // Easy / Medium / Hard with the ornament locks, exactly as level_menu(): the mode with ornaments
        OPEN,       // Easy / Medium / Hard, all open (a mode without ornaments; no game uses it now)
        NONE,       // no levels: the menu shows "Play" under the mode's header (e.g. an Endless mode)
    };

    struct game_mode
    {
        const char* name;               // "Battle Royale", "Endless": the mode's header in the list
        mode_levels levels;
        const char* note = nullptr;     // the box below, for a mode that isn't LOCKED (~26 characters):
                                        // "High score only". nullptr = "Just for fun: no ornaments".
    };

    // The start menu of a game with several modes (docs/decisions/0016-mode-menu-one-list.md): ONE list of every
    // playable option, grouped under a blue header per mode, e.g. Snowball Fight:
    //     Battle Royale / > Easy / Medium  locked / Hard  locked / Endless / Play
    // Up/Down move the cursor through the entries (it skips the headers and wraps around), A starts, B goes back.
    // A LOCKED mode's levels behave exactly like level_menu()'s (greyed out with "locked", A explains the lock, the
    // cursor starts on the highest open level the first time and whenever a new one has opened). The goal box below
    // follows the highlighted entry: the next ornament goal for the LOCKED mode, the mode's name and note for the
    // others. A list taller than the room above the goal box scrolls, with red arrows at the right.
    // `mode` (an index into `modes`) and `level` are the game's remembered choices (the cursor starts there): keep
    // them in statics in the game's file and pass them every time. They're only written when A starts a mode
    // (`level` only for a mode with levels). Returns false on B. Each game declares its own modes in its own file:
    //   constexpr sb::game_mode MODES[] = { { "Downhill", sb::mode_levels::LOCKED },
    //                                       { "Endless", sb::mode_levels::NONE, "High score only" } };
    //   if(! sb::mode_menu(sb::GAME_SLED, MODES, g_mode_choice, g_course_choice)) { /* back to the map */ }
    // The box's top-left is (tile_x, tile_y); it reaches down to just above the goal box (tiles y 14-18) at most,
    // and grows up to tile row 3 (or tile_y, if that's higher) if the list needs it. 6 rows fit without scrolling
    // from row 3 (a LOCKED or OPEN mode takes 4 rows, a NONE mode 2).
    // A also tells the how-to's ornament card which mode is being played (set_card_mode() in sb_controls.h): a mode
    // that isn't LOCKED gets "Just for fun: high score only" and its best from game_info::mode_record (same name).
    bool mode_menu(int game, bn::span<const game_mode> modes, int& mode, int& level, int tile_x = 11,
                   int tile_y = 3);

    // The next ornament goal ("Next ornament: Silver" / "Reach 50", or "All gold!") in a box across the
    // bottom of the screen (tiles x 2..27, y 14..18). Under the level menus, and on Jingle Flap's "Get ready".
    class goal_box
    {

    public:
        static constexpr int X = 2, Y = 14, W = 26, H = 5;

        void show(int game);
        // The same box with two lines of your own (red heading, dark text), e.g. a mode without ornaments.
        void show_text(const bn::string_view& line1, const bn::string_view& line2);
        void hide();

    private:
        label _line1, _line2;
        bool _shown = false;
    };

    // Text drawn greyed out (dark text, half see-through over the box: it uses sprite blending and sets
    // the transparency alpha). For locked choices in menus.
    class faded_label
    {

    public:
        void set(int x, int y, const bn::string_view& text, align alignment = align::LEFT);
        void clear() { _sprites.clear(); }

    private:
        bn::vector<bn::sprite_ptr, 16> _sprites;
    };
}

#endif
