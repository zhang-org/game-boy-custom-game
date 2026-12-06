// Show Jumping (was Pony Gallop): ride in the show jumping arena at the Stable, or cross-country for ever.
//
// The horse gallops on its own (a side-scrolling auto-run, decisions 0020 and 0025): tap A for a small fence, hold
// A for a tall one. A jump that's too small knocks a pole down; a jump that's too big is fine. Rings are jumped
// through (tap for a low one, hold for a high one) and garlands ducked under (hold B): decision 0032. Both modes
// use the same obstacles (horse_jumps.cpp).
//
// Modes (sb::mode_menu):
//   * "Show jumping" (the main mode, Bronze / Silver / Gold from Easy / Medium / Hard): a round over a course of
//     fences in the arena, horse_arena.cpp. Fewest poles knocked.
//   * "Cross-country": Endless, knock 3 and you're out, high score only, horse_xc.cpp.
// Both ride with the shared core in horse_ride.cpp.
//
// How to play: the picture controls pages (horse_howto.cpp), one set per mode, then the shared next-ornament card.
//
// Records (docs/decisions/0025-show-jumping-simple.md): the main mode's fewest poles knocked per level
// (record_slot::HORSE_FIRST + level), Cross-country's best score (record_slot::HORSE_ENDLESS). The Accumulator
// format and its records (slots 29-31) are gone; those slots are retired. The old race's records in slots 6-8 are
// retired too.
//
// Art: tools/art/make_horse.py -> graphics/horse/. Music: horse_song.
#include "bn_bg_palettes.h"
#include "bn_keypad.h"
#include "bn_optional.h"
#include "bn_string.h"

#include "bn_music_items.h"

#include "sb_audio.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_games.h"
#include "sb_save.h"
#include "sb_ui.h"

#include "horse_arena.h"
#include "horse_howto.h"
#include "horse_xc.h"

#ifdef HORSE_TEST_DUCK_SHEET
    #include "bn_log.h"
    #include "sb_characters.h"
    #include "sb_devlog.h"
    #include "horse_jumps.h"
    #include "bn_bg_palettes.h"
    #include "bn_rect_window.h"
    #include "bn_window.h"
#endif

namespace
{
    int g_course_choice = 0;
    int g_mode_choice = 0;
    bool g_xc_pages_shown = false;      // cross-country's pages came up by themselves once since power-on

    // The modes (sb::mode_menu): the arena with its ornaments, and Endless cross-country.
    enum horse_mode
    {
        MODE_ARENA, MODE_ENDLESS
    };

    constexpr sb::game_mode MODES[] = {
        { "Show jumping", sb::mode_levels::LOCKED },
        { "Cross-country", sb::mode_levels::NONE, "High score only" },
    };
}

// The best record shown on the map, the intro, the card and the high score list (sb_games.h: game_info::best_text):
// the hardest course with a round, e.g. "Hard 0 knocked by Ella". The High scores details page lists every level.
bn::string<40> sb::horse_best_text(bool compact)
{
    static constexpr const char* names[] = { "Easy", "Medium", "Hard" };
    return level_record_text(record_slot::HORSE_FIRST, 3, names, horse::arena::record_value_text, compact);
}

// Records of the other modes for the High scores screen (sb_games.h: game_info::mode_record): Cross-country's best
// score (record_slot::HORSE_ENDLESS), as "Cross-country  123  Ella". The same name as in the mode menu, so the
// ornament card finds it by name.
bool sb::horse_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index != 0)
    {
        return false;
    }

    name = MODES[MODE_ENDLESS].name;    // "Cross-country", as in the mode menu (decision 0025)
    text = horse::endless::record_text();
    return true;
}

#ifdef HORSE_TEST_DUCK_SHEET
namespace
{
    // Test builds only (USERFLAGS=-DHORSE_TEST_DUCK_SHEET, with SB_TEST_GAME=5; decision 0060): before the game,
    // the duck audit. Every character rides past a garland three times: ducking on the normal scene
    // (`SHOT horse_duck_<name>_<n>`), ducking with only the sprites on magenta (`horse_duckm_...`, so any hole in
    // the rider or the horse is plain to see, with the garland hidden: tools/art/horse_duck_audit.py finds them), and
    // sitting up on magenta (`horse_upm_...`). Shot 5 of each ride knocks, so the horse's head-down pose is checked too. Then each rider
    // alone on magenta, crouched and sitting, full size and at the controls pages' 3/4 (`horse_rider_<name>`).
    // Ends with `EV horse duck sheet done`.
    void sprites_only(bool on)
    {
        if(on)
        {
            bn::bg_palettes::set_transparent_color(bn::color(31, 0, 31));
            bn::rect_window::internal().set_boundaries(-80, -120, 80, 120);
            bn::rect_window::internal().set_show_nothing();
            bn::rect_window::internal().set_show_sprites(true);
            bn::window::outside().set_show_nothing();
            bn::window::outside().set_show_sprites(true);
        }
        else
        {
            bn::rect_window::internal().set_show_all();
            bn::window::outside().set_show_all();
        }
    }

    void duck_sheet()
    {
        int player = sb::player_character();
        constexpr const char* PREFIX[] = { "horse_duck_", "horse_duckm_", "horse_upm_" };

        for(int pass = 0; pass < 3; ++pass)
        {
            for(int c = 0; c < sb::character_count; ++c)
            {
                sb::set_player_character(c);
                sb::horse::ride r;
                r.set_pace(2.3);
                sprites_only(pass > 0);
                r.set_snow_visible(pass == 0);
                constexpr int GARLAND_X = 260;
                sb::horse::obstacle garland(GARLAND_X, sb::horse::K_GARLAND);
                int shots = 0;

                for(int f = 0; f < 400 && shots < 8; ++f)
                {
                    bool duck = pass < 2 && r.speed() > 1;
                    r.step(false, false, duck);
                    garland.draw(r, pass > 0);     // (on magenta, no garland: its posts would shut gaps in)
                    r.draw();
                    sb::update();
                    int dx = r.centre() - GARLAND_X;

                    if(dx > -40 && dx < 30 && f % 3 == 0)
                    {
                        bn::string<40> name(PREFIX[pass]);
                        name.append(sb::character_name(c));
                        name.push_back('_');
                        name.push_back(char('0' + shots));
                        SB_SHOT(name);
                        ++shots;

                        if(shots == 5)
                        {
                            r.knocked();
                        }
                    }
                }
            }
        }

        for(int c = 0; c < sb::character_count; ++c)
        {
            sb::set_player_character(c);
            sb::horse::rider big(1, 1), small(1, 1, bn::fixed(0.75)), big_up(1, 1), small_up(1, 1, bn::fixed(0.75));
            big.place(-40, 0, true);
            small.place(0, 0, true);
            big_up.place(40, 0, false);
            small_up.place(80, 0, false);
            sb::update();
            bn::string<40> name("horse_rider_");
            name.append(sb::character_name(c));
            SB_SHOT(name);
            sb::update();
        }

        sprites_only(false);
        sb::set_player_character(player);
        BN_LOG("EV horse duck sheet done");
    }
}
#endif

void sb::horse_run()
{
#ifdef HORSE_TEST_DUCK_SHEET
    duck_sheet();
#endif

    horse::howto howto;

    {
        // Only one of the two scenes is alive at a time (each has its own backgrounds and sprites). The mode
        // menu shows over whichever one is there; picking the other mode fades over to its scene.
        bn::optional<horse::arena> arena;
        bn::optional<horse::endless> endless;

        auto use_arena = [&]() {
            endless.reset();
            arena.emplace();
            howto.set_scene(&*arena);
        };

        auto use_endless = [&]() {
            arena.reset();
            endless.emplace();
            howto.set_scene(&*endless);
        };

        if(g_mode_choice == MODE_ENDLESS)
        {
            use_endless();
        }
        else
        {
            use_arena();
        }

        play_music(bn::music_items::horse_song);

        if(bn::bg_palettes::fade_intensity() > 0)
        {
            fade_in();
        }

        // The first time: the main mode's pages and its ornament card (Start > How to play shows them later).
        howto.set_pages(horse::HOWTO_COURSE);

        if(game_intro_pages(GAME_HORSE, howto.pages(), howto))
        {
            while(true)
            {
                bool chosen = mode_menu(GAME_HORSE, MODES, g_mode_choice, g_course_choice);
                panel_clear();

                if(! chosen)
                {
                    break;
                }

                // From here the pause menu's "How to play" shows this mode's pages (the card's mode is set by
                // mode_menu()).
                bool cross_country = g_mode_choice == MODE_ENDLESS;
                howto.set_pages(cross_country ? horse::HOWTO_CROSS_COUNTRY : horse::HOWTO_COURSE);
                bool again;

                if(cross_country)
                {
                    if(! endless)
                    {
                        fade_out();
                        use_endless();
                        fade_in();
                    }

                    set_controls_pages(howto.pages(), &howto, GAME_HORSE);

                    // The first time cross-country is picked (no cross-country score saved yet), its own pages
                    // and its card come up before the ride: the 3 knocks and the score are new. B on the first
                    // page goes back to the mode menu.
                    if(! g_xc_pages_shown && extra_score(record_slot::HORSE_ENDLESS) <= 0)
                    {
                        if(! controls_pages(GAME_HORSE, howto.pages(), howto, false))
                        {
                            continue;
                        }

                        g_xc_pages_shown = true;
                    }

                    again = endless->play();
                }
                else
                {
                    if(! arena)
                    {
                        fade_out();
                        use_arena();
                        fade_in();
                    }

                    set_controls_pages(howto.pages(), &howto, GAME_HORSE);
                    arena->reset(g_course_choice);
                    again = arena->play();
                }

                // (Start > Change level ends the round like Quit and comes back to the mode menu: sb_ui.h)
                if(! again && ! change_level_chosen())
                {
                    break;
                }

                play_music(bn::music_items::horse_song);
            }
        }

        if(arena)
        {
            arena->set_hud_visible(false);
        }

        if(endless)
        {
            endless->set_hud_visible(false);
        }

        set_controls_pages({}, nullptr);
        fade_out();
    }

    panel_clear();
}
