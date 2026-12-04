// Snowberry: a collection of winter mini games starring the family.
#include "bn_core.h"
#include "bn_log.h"

#include "sb_core.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_ui.h"

#if defined(SB_TEST_ORNAMENTS) || defined(SB_TEST_AWARDED)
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
    sb::save_init();
    sb::set_player_character(sb::last_character());

    // Test builds only: pre-fill the ornament progress (make USERFLAGS="-DSB_TEST_ORNAMENTS=3333333
    // -DSB_TEST_AWARDED=1200000 -DSB_TEST_PRESENTS=5"). Tiers can only go up, so use a new save to test
    // lower values. SB_PROGRESS_SELFTEST runs the progress self-test instead (needs a new save).
#ifdef SB_PROGRESS_SELFTEST
    sb::progress::selftest();
#endif
#ifdef SB_TEST_ORNAMENTS
    set_test_tiers(SB_TEST_STR(SB_TEST_ORNAMENTS), false);
#endif
#ifdef SB_TEST_AWARDED
    set_test_tiers(SB_TEST_STR(SB_TEST_AWARDED), true);
#endif
#ifdef SB_TEST_PRESENTS
    for(int present = 0; present < SB_TEST_PRESENTS && present < sb::progress::PRESENT_COUNT; ++present)
    {
        sb::progress::set_present_found(present);
    }
#endif
#if defined(SB_TEST_ORNAMENTS) || defined(SB_TEST_AWARDED) || defined(SB_TEST_PRESENTS)
    for(int game = 0; game < sb::GAME_COUNT; ++game)
    {
        BN_LOG("SB_TEST progress: game ", game, " earned ", sb::progress::earned_tier(game), " awarded ",
               sb::progress::awarded_tier(game));
    }

    BN_LOG("SB_TEST progress: presents ", sb::progress::presents_found_count());
#endif

    // The text box layer goes first, at the start of BG memory, so it never splits the space the scenes need.
    sb::ui_init();

#ifdef SB_TEST_GAME
    // Test builds only (make USERFLAGS=-DSB_TEST_GAME=2): skip the opening, character select and map and
    // go straight into one game (the numbers are sb::game_id). Used with the headless harness.
    while(true)
    {
        sb::game(SB_TEST_GAME).run();
    }
#else
    sb::title_scene();
    sb::character_select_scene(false);

    while(true)
    {
        sb::world_map_scene();
    }
#endif
}
