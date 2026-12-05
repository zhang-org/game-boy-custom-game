// Show Jumping (was Pony Gallop): ride in the show jumping arena at the Stable, or cross-country for ever.
//
// Modes (sb::mode_menu):
//   * "Show jumping" (the main mode, Bronze / Silver / Gold from Easy / Medium / Hard): a round over a course of
//     numbered fences in the arena, horse_arena.cpp. Its format is the dev variant HORSE_FORMAT (sb_variants.h):
//     A "Course" (the default in both ROMs): a clear round, fewest faults then the fastest time;
//     B "Accumulator": fences worth 1-8 points, then the joker (the mode is called "Accumulator" in the menu).
//   * "Cross-country": Endless, high score only, horse_xc.cpp.
// Both ride with the shared core in horse_ride.cpp: hold > / < for speed (slow = a high, short jump, fast = a
// long, low one) and A to take off.
//
// How to play: the picture controls pages (horse_howto.cpp), one set per mode, then the shared next-ornament card.
//
// Records (docs/decisions/0017-record-slots.md): each format of the main mode keeps its own, per level: the Course its
// best round (fewest faults, then time: record_slot::HORSE_FIRST + level), the Accumulator its best points (then time:
// record_slot::HORSE_ACCUM_FIRST + level). Endless keeps its best score (record_slot::HORSE_ENDLESS). The old race's
// records in slots 6-8 are no longer used.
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
#include "sb_variants.h"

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

    // The main mode's name follows the format being played (the card and the menu say which one it is).
    constexpr sb::game_mode COURSE_MODES[] = {
        { "Show jumping", sb::mode_levels::LOCKED },
        { "Cross-country", sb::mode_levels::NONE, "Endless: best score only" },
    };

    constexpr sb::game_mode ACCUMULATOR_MODES[] = {
        { "Accumulator", sb::mode_levels::LOCKED },
        { "Cross-country", sb::mode_levels::NONE, "Endless: best score only" },
    };

    int current_format()
    {
        return sb::variant(sb::variant_id::HORSE_FORMAT) == sb::HORSE_FORMAT_ACCUMULATOR ?
                    sb::horse::FORMAT_ACCUMULATOR : sb::horse::FORMAT_COURSE;
    }

    sb::horse::howto_set main_pages(int format)
    {
        return format == sb::horse::FORMAT_ACCUMULATOR ? sb::horse::HOWTO_ACCUMULATOR : sb::horse::HOWTO_COURSE;
    }
}

// The best record shown on the map, the intro, the card and the high score list (sb_games.h: game_info::best_text),
// for the format being played: the hardest course with a round, e.g. "Hard Clear 41.3s by Ella" (Course) or
// "Hard 40 pts by Ella" (Accumulator). The High scores details page lists every level of that format from it.
bn::string<40> sb::horse_best_text(bool compact)
{
    static constexpr const char* names[] = { "Easy", "Medium", "Hard" };

    if(current_format() == horse::FORMAT_ACCUMULATOR)
    {
        return level_record_text(record_slot::HORSE_ACCUM_FIRST, 3, names, horse::arena::accumulator_value_text,
                                 compact);
    }

    return level_record_text(record_slot::HORSE_FIRST, 3, names, horse::arena::record_value_text, compact);
}

// Records of the other modes for the High scores screen (sb_games.h: game_info::mode_record): Endless
// cross-country's best score (record_slot::HORSE_ENDLESS), as "Show Jumping Endless  123  Ella".
bool sb::horse_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index != 0)
    {
        return false;
    }

    name = "Endless";       // the mode menu calls it "Cross-country", with the note "Endless: best score only"
    text = horse::endless::record_text();
    return true;
}

void sb::horse_run()
{
#if defined(SB_DEV) && defined(HORSE_TEST_FORMAT)
    // Test builds: USERFLAGS="-DHORSE_TEST_FORMAT=1" plays the Accumulator (=0 the Course) without the Variants
    // page. It sets the variant itself (saved in dev SRAM), so the goal table and the card agree.
    set_variant(variant_id::HORSE_FORMAT, HORSE_TEST_FORMAT);
#endif
    int format = current_format();
    bn::span<const game_mode> modes = format == horse::FORMAT_ACCUMULATOR ?
                bn::span<const game_mode>(ACCUMULATOR_MODES) : bn::span<const game_mode>(COURSE_MODES);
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
        howto.set_pages(main_pages(format));

        if(game_intro_pages(GAME_HORSE, howto.pages(), howto))
        {
            while(true)
            {
                bool chosen = mode_menu(GAME_HORSE, modes, g_mode_choice, g_course_choice);
                panel_clear();

                if(! chosen)
                {
                    break;
                }

                // From here the pause menu's "How to play" shows this mode's pages (the card's mode is set by
                // mode_menu()).
                bool cross_country = g_mode_choice == MODE_ENDLESS;
                howto.set_pages(cross_country ? horse::HOWTO_CROSS_COUNTRY : main_pages(format));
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
                    // and its card come up before the ride: the strikes and "no hints out here" are new. B on
                    // the first page goes back to the mode menu.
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
                    arena->reset(g_course_choice, format);
                    again = arena->play();
                }

                if(! again)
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
