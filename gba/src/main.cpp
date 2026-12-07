// Christmas Park: a collection of winter mini games starring the family.
#include "bn_core.h"
#include "bn_log.h"

#include "sb_core.h"
#ifdef SB_DEV
    #include "sb_dev.h"
    #include "sb_devlog.h"
#endif
#include "sb_games.h"
#ifdef SBT_CORE_ENDING
    #include "sb_ending.h"
#endif
#ifdef SBT_CORE_ORNAMENT_SCREEN
    #include "bn_bg_tiles.h"
    #include "bn_sprite_affine_mats.h"
    #include "bn_sprite_palettes.h"
    #include "bn_sprite_tiles.h"
    #include "bn_sprites.h"
    #include "sb_ornament_screen.h"
#endif
#include "sb_progress.h"
#include "sb_restart.h"
#include "sb_save.h"
#include "sb_ui.h"

#if defined(SBT_CORE_EARNED) || defined(SBT_CORE_AWARDED)
namespace
{
    #define SB_TEST_STR2(x) #x
    #define SB_TEST_STR(x) SB_TEST_STR2(x)

    // One digit (0..3) per game in sb::game_id order, e.g. "1200000". Read as text, so a leading 0 is fine.
    void set_test_tiers(const char* digits, bool awarded)
    {
        for(int game = 0; game < sb::GAME_COUNT && digits[game] >= '0' && digits[game] <= '9'; ++game)
        {
            int tier = digits[game] - '0';

            if(awarded)
            {
                sb::progress::debug_set_awarded(game, tier);
            }
            else
            {
                sb::progress::debug_set_earned(game, tier);
            }
        }
    }
}
#endif

int main()
{
    bn::core::init();
    sb::restart_on_errors();        // gift ROM: an error starts the game again (decision 0113)
    sb::save_init();
    sb::set_player_character(sb::last_character());

    // Test builds only: pre-fill the ornament progress (make USERFLAGS="-DSBT_CORE_EARNED=3333333
    // -DSBT_CORE_AWARDED=1200000 -DSBT_MAP_PRESENTS=10"). The tiers are set exactly at every boot.
    // SB_PROGRESS_SELFTEST runs the progress self-test first (needs a new save). SB_SAVE_SELFTEST (dev ROM) runs the
    // save converter self-test before it, and leaves a new save.
#if defined(SB_DEV) && defined(SB_SAVE_SELFTEST)
    sb::save_selftest();
    sb::set_player_character(sb::last_character());
#endif
#ifdef SB_PROGRESS_SELFTEST
    sb::progress::selftest();
#endif
#ifdef SBT_CORE_EARNED
    set_test_tiers(SB_TEST_STR(SBT_CORE_EARNED), false);
#endif
#ifdef SBT_CORE_AWARDED
    set_test_tiers(SB_TEST_STR(SBT_CORE_AWARDED), true);
#endif
#ifdef SBT_MAP_PRESENTS
    for(int present = 0; present < SBT_MAP_PRESENTS && present < sb::progress::PRESENT_COUNT; ++present)
    {
        sb::progress::set_present_found(present);
    }
#endif
#ifdef SBT_FISH_KING_BAIT
    // make USERFLAGS=-DSBT_FISH_KING_BAIT: gives the King of the Pond bait at boot (saved, decision 0018), as Billy
    // would after the fishing Gold. Nothing takes it away: use a new save (or Presets > New save in the dev ROM).
    sb::progress::give_king_bait();
#endif
#ifdef SBT_CORE_ENDING_SEEN
    // make USERFLAGS=-DSBT_CORE_ENDING_SEEN: marks the ending as seen (saved), to see the star on the map
    // tree. Nothing unmarks it: use a new save to undo it.
    if(! sb::progress::ending_seen())
    {
        sb::progress::set_ending_seen();
    }
#endif
#if defined(SBT_CORE_EARNED) || defined(SBT_CORE_AWARDED) || defined(SBT_MAP_PRESENTS)
    for(int game = 0; game < sb::GAME_COUNT; ++game)
    {
        BN_LOG("SB_TEST progress: game ", game, " earned ", sb::progress::earned_tier(game), " awarded ",
               sb::progress::awarded_tier(game));
    }

    BN_LOG("SB_TEST progress: presents ", sb::progress::presents_found_count());
#endif

    // The text box layer goes first, at the start of BG memory, so it never splits the space the scenes need.
    sb::ui_init();
    sb::restart_watchdog_start();

#ifdef SBT_CORE_ORNAMENT_SCREEN
    // Test builds only (make USERFLAGS=-DSBT_CORE_ORNAMENT_SCREEN): open the ornament screen at boot, again each
    // time it's closed (to check that it frees everything: watch the SBT_CORE_RESOURCE_LOG lines).
    for(int opened = 0; ; ++opened)
    {
        sb::update();       // Butano frees VRAM at the next frame
        BN_LOG("SB_TEST ornament screen open #", opened, ": before, sprites ", bn::sprites::used_items_count(),
               " sprite_tiles ", bn::sprite_tiles::used_tiles_count(), " sprite_colors ",
               bn::sprite_palettes::used_colors_count(), " bg_tiles ", bn::bg_tiles::used_tiles_count(),
               " affine ", bn::sprite_affine_mats::used_count());
        sb::show_ornament_screen(opened % sb::GAME_COUNT);
    }
#endif

#ifdef SBT_CORE_MODE_MENU
    // Test builds only (USERFLAGS=-DSBT_CORE_MODE_MENU): the mode picker (sb::mode_menu, sb_ui.h) with Snowball
    // Fight's modes, over an empty screen, again and again. Logs each choice ("EV mode ..." in the dev ROM).
    {
        constexpr sb::game_mode modes[] = {
            { "Battle Royale", sb::mode_levels::LOCKED },
            { "Endless", sb::mode_levels::NONE, "High score only" },
        };
        int mode = 0, level = 0;

        while(true)
        {
            bool chosen = sb::mode_menu(sb::GAME_SNOWBALL, modes, mode, level);
            BN_LOG("SB_TEST mode menu: ", chosen ? "start" : "back", " mode ", mode, " level ", level);
            sb::update();
        }
    }
#endif

#ifdef SBT_CORE_ENDING
    // Test builds only (make USERFLAGS=-DSBT_CORE_ENDING): all the presents found (saved), play the ending at boot,
    // then carry on to the title screen as usual (which then shows that the ending was seen).
#ifdef SB_DEV
    // Dev ROM: the ending marks itself seen, and "ending seen" needs every Gold handed over (or the progress check
    // logs CHECK FAIL progress), so hand them all over first, the way the real ending is reached.
    for(int game = 0; game < sb::GAME_COUNT; ++game)
    {
        sb::progress::debug_set_earned(game, sb::progress::TIER_GOLD);
        sb::progress::debug_set_awarded(game, sb::progress::TIER_GOLD);
    }
#endif
    for(int present = 0; present < sb::progress::PRESENT_COUNT; ++present)
    {
        sb::progress::set_present_found(present);
    }

    sb::play_ending();
#endif

#ifdef SBT_CORE_GAME
    // Test builds only (make USERFLAGS=-DSBT_CORE_GAME=2): skip the opening, character select and map and
    // go straight into one game (the numbers are sb::game_id). Used with the headless harness.
#ifdef SB_DEV
    // Dev ROM: the dev boot still runs (dev settings, variant choices, the checks at boot); a boot scenario is
    // ignored here (boot() logs a WARN), since there's no map to take it.
    sb::dev::boot();
#endif

    while(true)
    {
#ifdef SB_DEV
        // The scene leak check, as when the map starts a game (world_map.cpp run_exit_action()): the update()
        // after SB_SCENE_END() is the frame it checks on.
        SB_SCENE_BEGIN(sb::devlog::game_scene_name(SBT_CORE_GAME));
        sb::game(SBT_CORE_GAME).run();
        sb::panel_clear();
        SB_SCENE_END();
        sb::update();
#else
        sb::game(SBT_CORE_GAME).run();
#endif
    }
#else
#ifdef SB_DEV
    // Dev ROM: a scenario compiled in (SB_DEV_SCENARIO) or picked on the title's dev menu skips the title and/or
    // the save files and the character select; the map takes it when it opens (sb::dev::take_pending_scenario()).
    if(! sb::dev::boot())
    {
        sb::opening_scenes();
    }
#else
    sb::opening_scenes();
#endif

    while(true)
    {
        sb::world_map_scene();
    }
#endif
}
