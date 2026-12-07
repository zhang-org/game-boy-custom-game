// Winter Derby (was Pony Gallop): ride in the show jumping arena at the Stable, or cross-country for ever.
//
// The horse gallops on its own (a side-scrolling auto-run, decisions 0020 and 0025): tap A for a small fence, hold
// A for a tall one. A jump that's too small knocks a pole down; a jump that's too big is fine. Rings are jumped
// through (tap for a low one, hold for a high one) and garlands ducked under (hold B): decision 0032. Both modes
// use the same obstacles (horse_jumps.cpp).
//
// Modes (sb::mode_menu):
//   * "Show jumping" (the main mode, Bronze / Silver / Gold from Easy / Medium / Hard): a round over a course of
//     fences in the arena, horse_arena.cpp. Fewest poles knocked.
//   * "Cross-country": Endless, knock 3 and you're out, high score only, horse_xc.cpp. Hidden until Ella's
//     jingle bells (decision 0113).
// Both ride with the shared core in horse_ride.cpp.
//
// How to play: the picture controls pages (horse_howto.cpp), one set per mode, then the shared next-ornament card.
//
// Records (docs/decisions/0025-show-jumping-simple.md): only Cross-country's best score
// (record_slot::HORSE_ENDLESS; the levels keep none since decision 0104). The Accumulator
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
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_ui.h"

#include "horse_arena.h"
#include "horse_howto.h"
#include "horse_xc.h"

#if defined(SBT_HORSE_DUCK_SHEET) || defined(SBT_HORSE_FENCE_SHEET)
    #include "bn_log.h"
    #include "sb_characters.h"
    #include "sb_devlog.h"
    #include "horse_jumps.h"
    #include "bn_bg_palettes.h"
    #include "bn_rect_window.h"
    #include "bn_window.h"
#endif
#ifdef SBT_HORSE_FENCE_SHEET
    #include "horse_jumps.h"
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
// the game's only record, "Cross-country 123 by Ella" (the levels keep none: decision 0104).
bn::string<40> sb::horse_best_text(bool compact)
{
    if(! progress::endless_unlocked(GAME_HORSE))
    {
        return bn::string<40>();    // (hidden until Ella's jingle bells: decision 0113)
    }

    static constexpr const char* names[] = { "Cross-country" };
    return level_record_text(record_slot::HORSE_ENDLESS, 1, names, [](int value) { return to_text(value); }, compact);
}

// Records of the other modes for the High scores screen (sb_games.h: game_info::mode_record): Cross-country's best
// score (record_slot::HORSE_ENDLESS), as "Cross-country  123  Ella". The same name as in the mode menu, so the
// ornament card finds it by name.
bool sb::horse_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index != 0 || ! progress::endless_unlocked(GAME_HORSE))
    {
        return false;
    }

    name = MODES[MODE_ENDLESS].name;    // "Cross-country", as in the mode menu (decision 0025)
    text = horse::endless::record_text();
    return true;
}

#ifdef SBT_HORSE_DUCK_SHEET
namespace
{
    // Test builds only (USERFLAGS=-DSBT_HORSE_DUCK_SHEET, with SBT_CORE_GAME=5; decision 0060): before the game,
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

#ifdef SBT_HORSE_FENCE_SHEET
namespace
{
    // Test builds only (USERFLAGS=-DSBT_HORSE_FENCE_SHEET, with SBT_CORE_GAME=5): the draw order audit (v0.6.1).
    // The horse rides past every obstacle kind three ways: cleared (the right jump), knocked by running straight
    // through it (no jump, or not ducking under the garland), and knocked by a jump that's too small (a tap over a
    // tall fence or a high ring; a jump under the garland). A shot every 2 frames while it's near
    // (`SHOT horse_fence_<kind>_<clear|run|low>_<nn>`). Ends with `EV horse fence sheet done`.
    void fence_sheet()
    {
        constexpr const char* WAYS[] = { "clear", "run", "low" };

        for(int kind = 0; kind < sb::horse::K_COUNT; ++kind)
        {
            for(int way = 0; way < 3; ++way)
            {
                const sb::horse::obstacle_type& t = sb::horse::obstacle_info(kind);
                sb::horse::ride r;
                r.set_pace(2.3);
                constexpr int OBSTACLE_X = 260;
                sb::horse::obstacle o(OBSTACLE_X, kind);
                int hold = way == 0 ? t.hold : t.hold > 3 ? 3 : t.hold > 0 ? 16 : 3;
                bool duck_ok = way == 0 && t.group == sb::horse::obstacle_group::DUCK;
                int lead = sb::horse::takeoff_lead(kind, 2.3);
                if(lead < 0)
                {
                    lead = sb::horse::takeoff_lead(sb::horse::K_SMALL_RED, 2.3);
                }
                int held = -1, shots = 0;

                for(int f = 0; f < 500 && shots < 60; ++f)
                {
                    bool press = false;

                    if(held < 0 && way != 1 && ! duck_ok && r.speed() > 2 && r.centre() >= OBSTACLE_X - lead)
                    {
                        press = true;
                        held = 0;
                    }

                    bool hold_a = held >= 0 && held < hold;
                    if(held >= 0)
                    {
                        ++held;
                    }

                    r.step(press, hold_a || press, duck_ok && r.speed() > 1);

                    if(o.judge(r))
                    {
                        r.knocked();
                        BN_LOG("EV horse fence sheet knock ", t.log_name, ' ', WAYS[way]);
                    }

                    o.update();
                    o.draw(r, false);
                    r.draw();
                    sb::update();
                    int dx = r.centre() - OBSTACLE_X;

                    if(dx > -64 && dx < 56 && f % 2 == 0)
                    {
                        bn::string<40> name("horse_fence_");
                        name.push_back(char('0' + kind));
                        name.push_back('_');
                        name.append(WAYS[way]);
                        name.push_back('_');
                        name.push_back(char('0' + shots / 10));
                        name.push_back(char('0' + shots % 10));
                        SB_SHOT(name);
                        ++shots;
                    }
                }
            }
        }

        BN_LOG("EV horse fence sheet done");
    }
}
#endif

void sb::horse_run()
{
#ifdef SBT_HORSE_DUCK_SHEET
    duck_sheet();
#endif
#ifdef SBT_HORSE_FENCE_SHEET
    fence_sheet();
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

        if(! progress::endless_unlocked(GAME_HORSE))
        {
            g_mode_choice = MODE_ARENA;     // (another save file, or Reset story)
        }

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
                bn::span<const game_mode> modes(MODES);
                modes = progress::endless_unlocked(GAME_HORSE) ? modes : modes.first(1);
                bool chosen = mode_menu(GAME_HORSE, modes, g_mode_choice, g_course_choice);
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
