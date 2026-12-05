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

void sb::horse_run()
{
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
