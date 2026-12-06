// Sled Dash: ride down the Big Hill to the finish line, plus an Endless ride.
//
// Two modes (the mode picker, sb::mode_menu; docs/decisions/0016-mode-menu-one-list.md):
// - Downhill (the main mode, ornaments): pick a level (Easy, Medium or Hard) and ride to the finish line at the
//   bottom of the hill with HEARTS hearts. A crash costs a heart and most of your speed; losing the last one is a
//   wipeout. A level has red and blue gates again (decision 0067, LEVEL_GATES; 0065 had taken them out): riding past
//   one costs a heart too (MISSED_GATE_COSTS_HEART). Never a golden gate in a level (those are Endless's).
//   Reaching the finish clears the level: Bronze = Easy, Silver = Medium, Gold = Hard. No timer, no ghost.
//   Every ride is a new random hill, laid out from the level's row in LEVELS (length, speed, difficulty tiers),
//   so it's never the same ride twice; the safe line (see "The hill") keeps it passable. A level has no points
//   and no score (stage 4, docs/decisions/0030-sled-level-scoring-removed.md): the tricks are there for fun, and
//   the results box shows how far you got, not a score.
// - Endless (high score only): the same random hill with no end, WITH gates. It speeds up (ENDLESS_PACES) and gets
//   tighter (a tier every ENDLESS_TIER_EVERY pixels), HEARTS hearts (only crashes cost one: a missed gate just
//   scores nothing). Quitting from the pause menu keeps the score. Hidden until the skis are unlocked
//   (sb::progress::skis_unlocked(), decision 0065): not in the mode menu, no Endless how-to page
//   (controls_pages_now()), no record on the map or the High scores screen (sled_best_text(), sled_mode_record()).
//   Endless is skied (decision 0065, "skiing" below): the player rides their ski sheet instead of the sled, with
//   Cherry (who gave them the skis on the map) leading them off at the start, skiing beside them in the calm
//   stretches and helping them up at a wipeout (decision 0067). Playing as Cherry: Charly, Billy and Bo.
// Family on the sides (decision 0034): now and then the bank trees open up on one side and someone in the family
//   (every other time a brother or sister) comes down a snow path (decision 0067) and waves, or sleds alongside for a
//   bit and goes out down another path. Just for show.
// The family (decision 0034): at the top of a level the player's brother or sister pushes the sled off during the
//   countdown and "GO!" (family_pushers(): a Wang gets the other two, Cherry gets Charly, Bo and Billy: decision
//   0063; on skis Cherry leads instead, or Charly, Billy and Bo for Cherry: decision 0067); at a level's finish line
//   everyone else runs in from both sides and cheers
//   at the bottom (finish_cheer(); A skips to the results).
// Scoring, Endless only (decisions 0023 and 0034): a point per metre (PX_PER_METRE pixels), a gate you ride
//   through is GATE_POINTS_START (+10), and every 10th gate (golden) you ride through makes it GATE_POINTS_RAISE
//   more from then on (+20, +30 ...: gate_value()), JUMP_POINTS for every jump. In the air the rider does a trick in both modes (trick_pose()).
// Records (decision 0030): only Endless's best score (record_slot::SLED_ENDLESS). Slots SLED_FIRST .. +2 (the old
//   per-level scores) are unused.
// Obstacles: each one is a tree, rock, two rocks or snowman for the game (its hitbox, obstacle_boxes) and has a
//   look of its own (look_for(): bushes, stumps, snowy shrubs, boulders, flat and snowy rocks), so the hill isn't
//   all trees. A look never changes the hitbox, the layout or the difficulty.
// Wipeout (the last heart): a slow-motion scene (wipe_step()): the hill turns grey, the rider tumbles off and lands
//   sprawled in the snow, a big red "WIPED OUT" stamps onto the screen with a sting, then the results box. A skips
//   it after the first second.
// No brake: B does nothing. With hearts and no timer, holding a brake would make every level a slow, safe crawl.
// Ramps: a ramp throws you forward at LAUNCH_SPEED or faster, so the log behind it is always cleared, at any speed.
// How to play: picture pages (CONTROLS_PAGES, sled_controls; sb_controls.h), then the shared next-ornament card.
//
// View: top-down 3/4. The sled stays in the upper part of the screen and the hill scrolls UP past it.
// Everything is drawn at ZOOM (80%) so you can see further down the hill. All the game logic works in
// unzoomed "course" coordinates; only draw_x() / draw_y() scale things for the screen.
//
// Test switches (make USERFLAGS=..., with -DSB_TEST_GAME=2; DEVELOPMENT_NOTES section 10):
//   SLED_AUTOPILOT=1|2|3       a bot steers (weak / average / strong)
//   SLED_BOT_LOOP=0|1|2|3      with SLED_AUTOPILOT: rides level 0-2 (or 3 = Endless) SLED_BOT_RUNS times in a row
//                              with no menus, logging "EV sled bot ..." per run, then "EV sled bot done"
//   SLED_TEST_FINISH=0|1|2     starts that level a few seconds before its finish line (banner, celebration, the
//                              results and the ornament), "SHOT sled_finish" as you cross it
//   SLED_TEST_FINISH_LOSE=<digits>  with SLED_TEST_FINISH: a crash (1) or a missed test gate (2) per digit on the
//                              run-in, to check the hearts at the finish (test_finish_lose_setup())
//   SLED_TEST_TRICK=0..3 | 9   starts Easy with a ramp straight ahead after every section: that trick (spin, flip,
//                              hands, roll) on every jump, or 9 = each in turn; "SHOT sled_trick_<name>" mid-air
//   SLED_TEST_NO_LAUNCH        the old jumps that landed on the log, to compare
//   SLED_TEST_WIPEOUT=0..3     starts that level (3 = Endless) with one heart left and a rock straight ahead: the
//                              wipeout scene ("SHOT sled_wipeout_slowmo" / _tumble / _landed / _stamp), then the
//                              results box
//   SLED_TEST_OBSTACLES        starts Easy with every obstacle look in rows across the hill ("SHOT sled_obstacles")
//   SLED_TEST_MISS=0..3        starts that level (3 = Endless) with three gates far off the sled's straight way down:
//                              a level loses a heart at each ("SHOT sled_missed"), the third is the wipeout; Endless
//                              loses none.
//   SB_TEST_SKIS               (sb_progress.cpp) the skis are always unlocked: Endless in the menu, pages, records
//   SLED_TEST_PLAYER=<id>      rides as that character (sb::chr): who pushes at the top, who cheers at the finish
// The family (decision 0034): every run, the dev ROM logs "EV sled push <names>" and "SHOT sled_push"; a level's
//   finish "EV sled finish crowd 9", "SHOT sled_cheer_run" (twice, mid run-in) and "SHOT sled_cheer"; a level's
//   results box "SHOT sled_results".
//
//   SB_TEST_SKIS with SLED_TEST_WIPEOUT=3 / SLED_TEST_MISS=3: straight onto skis. Every Endless run logs
//   "EV sled ski teacher ...", "SHOT sled_ski_teacher" / "sled_ski_wave"; a ski wipeout "EV sled ski <name> skis in to
//   help you up" and "SHOT sled_ski_helper_coming" / "sled_ski_helper" / "sled_ski_helper_pull" / "sled_ski_helper_up".
//   SLED_TEST_CALM (decision 0067): ski Endless with no teacher, its sections calm, open, calm ... (straight down the
//   middle, ramps at x 0, for a skier who isn't steered). A calm stretch logs "EV sled calm <name> skis in ... frame
//   <f> n <n>", "... jumps <trick>[ with you]", "EV sled together <n>", "... gone", and "SHOT sled_calm_opening" /
//   "sled_calm_path_in" / "sled_calm_alongside" / "sled_calm_together" / "sled_calm_together_points". The side
//   family's paths: "SHOT sled_side_path_in" / "sled_side_path_out" / "sled_side_walk_in".
//
// Art: tools/art/make_sled.py -> graphics/sled/; the skiers and skis: tools/art/make_ski.py -> graphics/ski/.
// Music: sled_song.
#include "bn_bg_palette_ptr.h"
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_sprite_double_size_mode.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_utility.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_sled_hill.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_sled_banner.h"
#include "bn_sprite_items_sled_course.h"
#include "bn_sprite_items_sled_fx.h"
#include "bn_sprite_items_sled_obstacles.h"
#include "bn_sprite_items_sled_puff.h"
#include "bn_sprite_items_sled_path.h"
#include "bn_sprite_items_sled_ramp.h"
#include "bn_sprite_items_sled_sled.h"
#include "bn_sprite_items_sled_track.h"
#include "bn_sprite_items_sled_wipeout.h"
#include "bn_sprite_items_ski_adam.h"
#include "bn_sprite_items_ski_skis.h"
#include "bn_sprite_items_ski_charly.h"
#include "bn_sprite_items_ski_billy.h"
#include "bn_sprite_items_ski_bo.h"
#include "bn_sprite_items_ski_cherry.h"
#include "bn_sprite_items_ski_lillian.h"
#include "bn_sprite_items_ski_cheng.h"
#include "bn_sprite_items_ski_ella.h"
#include "bn_sprite_items_ski_aiden.h"
#include "bn_sprite_items_ski_alyssa.h"
#include "bn_sprite_items_ski_adam_hat.h"
#include "bn_sprite_items_ski_charly_hat.h"
#include "bn_sprite_items_ski_billy_hat.h"
#include "bn_sprite_items_ski_bo_hat.h"
#include "bn_sprite_items_ski_lillian_hat.h"
#include "bn_sprite_items_ski_cheng_hat.h"
#include "bn_sprite_items_ski_ella_hat.h"
#include "bn_sprite_items_ski_aiden_hat.h"
#include "bn_sprite_items_ski_alyssa_hat.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_snow.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_variants.h"

namespace
{
    // ---------------------------------------------------------------------------- tuning
    // Speeds are in pixels per frame (60 frames per second). Distances down the hill are in pixels.

    // How the top speed goes up during a ride.
    struct pace_def
    {
        bn::fixed start;        // top speed at the start ...
        bn::fixed step;         // ... + this ...
        int every;              // ... every this many pixels ...
        bn::fixed top;          // ... up to this
    };

    // The three levels (Downhill). Everything about how hard a level is lives in one row. The difficulty tier
    // (see sled_game::hill_section()) goes from tier_first at the start to tier_last near the finish: higher
    // tiers bring narrower gates, less room beside the safe line, forests (tier 1+), chutes and double logs (2+).
    // Tuned with the bots (SLED_BOT_LOOP; numbers in decision 0023): Easy is cleared by nearly everyone, Hard
    // needs skill.
    struct level_def
    {
        const char* name;
        int length;             // pixels from the start to the finish line
        pace_def pace;
        int tier_first, tier_last;
    };

    constexpr level_def LEVELS[3] = {
        //  name      length   start  step  every  top    tiers
        { "Easy",     4800,  { 2.0,   0.1,  1600,  2.3 },  0, 1 },
        { "Medium",   6000,  { 2.5,   0.15, 1500,  3.1 },  2, 4 },
        { "Hard",     7200,  { 3.0,   0.2,  1400,  3.8 },  4, 6 },
    };
    constexpr int LEVEL_COUNT = 3;

    constexpr int HEARTS = 3;                   // hearts you can lose (crashes, and in a level missed gates): the
                                                // last one is a wipeout
    constexpr bool LEVEL_GATES = true;          // a level has red and blue gates (decision 0067 brought them back
                                                // after 0065; never golden: gate_item()). The obstacles are back to
                                                // before 0065 too (no extra squeeze or obstacles).
                                                // TEXT IN SYNC: the "Steer" and "Hearts" pages
    constexpr bool MISSED_GATE_COSTS_HEART = true;  // a level (not Endless): riding past a gate costs a heart
                                                // (decision 0034). TEXT IN SYNC: the "Steer" and "Hearts" pages
    constexpr int HEART_BLINK_FRAMES = 40;      // the hearts blink the lost one this long
    constexpr int SLALOM_SWING_PCT = 45;        // a level's slalom: sideways px per 100 down to the next gate, at most
    constexpr int JUMP_GATE_SHIFT = 12;         // a level's gate after a jump: this far from the ramp's line, at most

    // Scoring (Endless only; decisions 0023, 0030 and 0034). Riding scores a point per metre: about 12 a second
    // at the start, 24 at the top speed. A gate starts at GATE_POINTS_START, and every golden gate you ride THROUGH
    // makes all the gates after it worth GATE_POINTS_RAISE more (+10, then +20 after the first gold, +30 after the
    // second ...); the golden gate itself already scores the new value ("Gates now +20!"). Riding past a golden
    // gate raises nothing. A jump (about one section in six) is JUMP_POINTS. The levels score nothing.
    constexpr int PX_PER_METRE = 10;
    constexpr int GATE_POINTS_START = 10;       // TEXT IN SYNC: the "Endless" how-to page says "Gate +10" ...
    constexpr int GATE_POINTS_RAISE = 10;       // ... "Gold  gates +10" (how-to)
    constexpr int GOLDEN_EVERY = 10;            // every 10th gate is golden (the "Steer" page: "Every 10th gate
                                                // is gold.")
    constexpr int JUMP_POINTS = 50;             // ... the "Endless" page says "+50"
    constexpr int TOGETHER_POINTS = 100;        // a jump beside your ski buddy in a calm stretch (decision 0067),
                                                // instead of JUMP_POINTS: TEXT IN SYNC the "Ski Endless" page
    constexpr int TOGETHER_FRAMES = 20;         // ... you both took off this close together

    constexpr int AIR_FRAMES = 42;              // time in the air after a ramp
    constexpr int AIR_HEIGHT = 16;              // how high the sled flies
    constexpr bn::fixed RAMP_BONUS = 0.5;       // extra speed when you land
    constexpr bn::fixed SPEED_EASE_UP = bn::fixed(1) / 50;   // how quickly you pick up speed
    constexpr bn::fixed SPEED_EASE_DOWN = bn::fixed(1) / 16; // ... and lose it
#ifdef SLED_TEST_NO_LAUNCH
    constexpr bn::fixed LAUNCH_SPEED = 0;       // test builds: the old jumps (no throw), to compare
#else
    constexpr bn::fixed LAUNCH_SPEED = 2.5;     // a ramp throws you forward at least this fast, so every jump clears
                                                // its log (LOG_AFTER_RAMP), whatever your speed (Easy starts at
                                                // 2.0). The log has to be 8 px behind the sled when you land: from
                                                // a ramp 8 px ahead that's 92 px of flight, 2.19 px a frame for
                                                // AIR_FRAMES; 2.5 flies 105 (13 px to spare).
#endif
    constexpr int LOG_AFTER_RAMP = 76;          // the log lies this far past its ramp
    constexpr int RAMP_HALF = 20;               // hit the ramp within this many pixels of its middle (the art
                                                // in make_sled.py: lip 36 px wide, foot 44 px)
    constexpr int GATE_MARGIN = 0;              // the sled's middle must be this far inside the poles

    // Steering (sideways) physics: a little momentum so it feels like sliding on snow.
    constexpr bn::fixed STEER_ACCEL = bn::fixed(3) / 20;
    constexpr bn::fixed STEER_COUNTER_ACCEL = bn::fixed(1) / 4;
    constexpr bn::fixed STEER_MAX = 2;
    constexpr bn::fixed STEER_FRICTION = bn::fixed(9) / 10;
    constexpr bn::fixed LEAN_THRESHOLD = bn::fixed(6) / 10;

    // Crashing into a tree, rock, snowman or log.
    constexpr int CRASH_FRAMES = 60;                          // blinking time after a crash
    constexpr bn::fixed CRASH_SPEED_FACTOR = bn::fixed(1) / 4; // speed kept right after a crash
    constexpr bn::fixed CRASH_BUMP = bn::fixed(3) / 2;         // sideways push away from what you hit

    // Where the sled rides and how far it can go sideways (course coordinates: the y of things on the hill
    // is SLED_Y + their distance below the sled).
    constexpr int SLED_Y = -36;
    constexpr int SLED_X_LIMIT = 84;
    constexpr int START_CLEAR = 220;            // pixels of open hill before the first section
    constexpr int SPAWN_AHEAD = 200;            // things appear this far below the sled (just off screen)
    constexpr int DESPAWN_Y = -104;
    constexpr int FINISH_STOP = 84;             // after the finish line the sled glides to a stop this far past it
    constexpr int CHEER_FRAMES = 190;           // ... while the family cheers (finish_cheer()), then the results box
    constexpr int CHEER_SKIP_FROM = 80;         // A skips to the results from here on
    // The family (decision 0034). At the top of the hill the player's brother or sister pushes the sled off
    // (family_pushers()); at a level's finish line everyone else runs in from both sides and cheers.
    constexpr int PUSH_BEHIND = 6;              // the pushers stand this far up the hill from the sled ...
    constexpr int PUSH_SPREAD = 17;             // ... and this far to its side (one: on the left; two, the Wangs:
                                                // one each side), so you see all of them, hands on the sled
    constexpr int PUSH_BEHIND_MIDDLE = 14;      // three (Cherry's, decision 0063): the third stands in the middle,
                                                // this far up the hill, pushing on the sled's back over her head
    constexpr int PUSH_FRAMES = 30;             // after "GO!" they run with the sled this long, then let go and wave
    constexpr bn::fixed PUSH_ACCEL = bn::fixed(1) / 20;     // the push: 1.5 px/frame when they let go
    constexpr int BANKS_END_BEFORE = 110;       // a level's bank trees end this far above the finish line (off
                                                // screen once you cross it: the crowd needs their palette)
    constexpr int CROWD_AFTER = 44;             // the crowd stands this far below where the sled stops ...
    constexpr int CROWD_SPACING = 20;           // ... in a shallow V, this far apart
    constexpr int CROWD_RUN_FROM = 160;         // they run in from this far out to the sides (off screen)
    constexpr bn::fixed CROWD_RUN_SPEED = bn::fixed(5) / 2;
    // Family on the sides (decision 0034): now and then the bank trees on one side stop for a stretch (an opening)
    // and someone in the family comes through it: walks in and waves as you go by, or sleds alongside you for a
    // bit. Just for show: no collision, no effect on the run, always out at the bank (never among the obstacles).
    // The player's brothers and sisters come every other time (side_family_pick()).
    constexpr bool SIDE_FAMILY = true;
    constexpr int OPEN_FIRST = 600;             // the first opening is at least this far down the hill
    constexpr int OPEN_LEN = 360;               // an opening is this long (no bank trees on that side)
    constexpr int OPEN_GAP_MIN = 650;           // from the end of one opening to the start of the next ...
    constexpr int OPEN_GAP_MAX = 1000;          // ... (a ride: Easy 3, Medium about 4, Hard 5)
    constexpr int OPEN_END_BEFORE = 600;        // a level: no opening starts closer than this to the finish
    constexpr int SIDE_SPOT_X = 104;            // where a walker stands and a sledder rides (course x, either side;
                                                // the sled reaches 84, the bank trees stand at 100-138)
    constexpr bn::fixed SIDE_WALK_SPEED = bn::fixed(5) / 4;
    // The side paths (decision 0067): every opening has a snow path down through the bank (sled_path) at its top, where
    // whoever comes through it comes in, and another at its bottom, where they go out, so it's clear how they come and
    // go (they used to slide in sideways over the trees). A path runs PATH_LEN down the hill, from x PATH_OUT_X (off
    // the screen) to PATH_IN_X (the side of the hill, where a walker stands and a sledder rides). Cherry's calm
    // stretches in ski Endless use the same paths.
    constexpr int PATH_LEN = 80;
    constexpr int PATH_OUT_X = 172;
    constexpr int PATH_IN_X = SIDE_SPOT_X;
    constexpr int PATH_DRAW_DY = 8;             // the art's middle line is drawn this far (screen px) below the middle
                                                // of whoever follows the path (their runners or boots)
    // The wipeout scene after the last crash (wipe_step()), in frames from the crash.
    constexpr int WIPE_GREY_FRAMES = 30;        // the hill fades to grey (the rider keeps its colours)
    constexpr int WIPE_TUMBLE_FRAMES = 72;      // the rider tumbles through the air ...
    constexpr int WIPE_STAMP = 100;             // ... lands, and here "WIPED OUT" stamps down (with the sting)
    constexpr int WIPE_SKIP_FROM = 60;          // A skips from here on (to the stamp, or after it to the results)
    constexpr int WIPE_END = 176;               // the results box (a level: on skis it's WIPE_SKI_END, decision 0067)
    constexpr int WIPE_THROW = 56;              // the rider lands this far down the hill from the sled ...
    constexpr int WIPE_SIDE = 28;               // ... and this far to the side
    constexpr int MENU_SLED_X = -16;            // the sled waits here while the mode menu covers the middle, and
                                                // slides back to x 0 during the countdown (runs start at 0)

    // Zoomed out: the hill is drawn at ZOOM, with the sled at screen y SLED_DRAW_Y. At 80% with the sled
    // 16 px higher you see ~165 px of hill ahead instead of 116.
    constexpr bn::fixed ZOOM = 0.8;
    constexpr int SLED_DRAW_Y = -52;

    bn::fixed draw_x(bn::fixed x)
    {
        return x * ZOOM;
    }

    bn::fixed draw_y(bn::fixed y)
    {
        return SLED_DRAW_Y + (y - SLED_Y) * ZOOM;
    }

    // Pools.
    constexpr int OBJECT_POOL = 40;             // (dense forest rows need more than 32)
    constexpr int TRACK_POOL = 14;
    constexpr int PUFF_POOL = 8;
    constexpr int SPARK_POOL = 6;               // the celebration at the finish line
    constexpr int SNOWFLAKES = 12;
    constexpr int TRACK_STEP = 6;
    constexpr int MAX_ITEMS = 128;              // gates, obstacles, ramps, logs and the finish laid out ahead of the
                                                // sled (never more than ~100: the hill is made as you ride, see
                                                // hill_generate()). The trees along the edges are not stored.

    // ------------------------------------------------------------------------ Endless
    // Record: extra record slot SLED_ENDLESS_SLOT, the best score (higher = better, 0 = none). It's Sled Dash's
    // only record (decision 0030): the levels keep none, and slots SLED_FIRST .. +2 are unused.
    constexpr int SLED_ENDLESS_SLOT = sb::record_slot::SLED_ENDLESS;
    constexpr int HILL_AHEAD = 520;             // lay out sections until this far below the sled
    constexpr int ENDLESS_TIER_EVERY = 2400;    // pixels (240 m) per difficulty tier
    constexpr int TIER_MAX = 6;
#ifdef SLED_TEST_REBASE
    constexpr int ENDLESS_REBASE = SLED_TEST_REBASE;    // test builds: move distances back often, to test it
#else
    constexpr int ENDLESS_REBASE = 16384;       // distances are moved back by this once the sled passes 2x it
                                                // (bn::fixed overflows above ~500 000: DEVELOPMENT_NOTES §10)
#endif

    // How Endless speeds up. One row per option of the dev ROM variant sled_endless_pace (the gift ROM plays row 0).
    constexpr pace_def ENDLESS_PACES[] = {
        { 2.1, 0.15, 1500, 4.0 },   // Normal: top speed after ~1950 m
        { 2.0, 0.1, 1800, 3.6 },    // Gentle
        { 2.3, 0.2, 1300, 4.4 },    // Steep
    };
    static_assert(sizeof(ENDLESS_PACES) / sizeof(ENDLESS_PACES[0]) ==
                  sb::variant_option_count(sb::variant_id::SLED_ENDLESS_PACE));

    // The kinds of section the hill is made of (see sled_game::hill_section()).
    // SEC_CALM: ski Endless's calm stretch with your buddy (decision 0067; never in a level or on the sled).
    enum section_type { SEC_OPEN, SEC_SLALOM, SEC_JUMP, SEC_FOREST, SEC_CHUTE, SEC_CALM, SEC_COUNT };
    [[maybe_unused]] constexpr const char* SECTION_NAMES[SEC_COUNT] = { "open", "slalom", "jump", "forest", "chute",
                                                                        "calm" };

    // ------------------------------------------------------------------------ skiing (decisions 0065 and 0067)
    // Endless is skied, not sledded: the player rides their ski sheet (graphics/ski, tools/art/make_ski.py; the Santa
    // hat copy while their hat is on, decision 0058), one 32x32 sprite instead of the sled and the sitting rider. The
    // physics, hitbox, gates and scoring are Endless's, unchanged. Cherry, who gave you the skis, skis ahead of you
    // at the start as your teacher (the family push is for the sled), then waves and peels off to the side; now and
    // then she skis beside you through a calm stretch (SEC_CALM); at a wipeout she skis in and helps you up. Playing
    // as Cherry, her three Sled pushers do it (decision 0067): Charly, Billy and Bo lead her off in a V, then take
    // turns at the calm stretches, and the last one (or Charly) helps her up.
    enum ski_frame
    {
        SKI_STRAIGHT, SKI_STRAIGHT_B, SKI_TURN_LEFT, SKI_TURN_RIGHT, SKI_JUMP, SKI_TRICK, SKI_CRASH, SKI_SPRAWL,
        SKI_WAVE_A, SKI_WAVE_B, SKI_STOP,
        SKI_SIT,        // sitting up after a wipeout, the screen-right hand up to be pulled up (decision 0067)
        SKI_REACH       // snowplough, the screen-right hand held out low to help someone up (decision 0067)
    };

    struct ski_sheets
    {
        const bn::sprite_item& plain;
        const bn::sprite_item& hat;     // Cherry: her own sheet (she always wears her hat)
    };

    const ski_sheets SKI_SHEETS[sb::character_count] = {     // sb::chr order
        { bn::sprite_items::ski_adam, bn::sprite_items::ski_adam_hat },
        { bn::sprite_items::ski_charly, bn::sprite_items::ski_charly_hat },
        { bn::sprite_items::ski_billy, bn::sprite_items::ski_billy_hat },
        { bn::sprite_items::ski_bo, bn::sprite_items::ski_bo_hat },
        { bn::sprite_items::ski_cherry, bn::sprite_items::ski_cherry },
        { bn::sprite_items::ski_lillian, bn::sprite_items::ski_lillian_hat },
        { bn::sprite_items::ski_cheng, bn::sprite_items::ski_cheng_hat },
        { bn::sprite_items::ski_ella, bn::sprite_items::ski_ella_hat },
        { bn::sprite_items::ski_aiden, bn::sprite_items::ski_aiden_hat },
        { bn::sprite_items::ski_alyssa, bn::sprite_items::ski_alyssa_hat },
    };

    // The skier's sheet: the player's with their own Santa hat if it's on; anyone else plain (Cherry: hers).
    const bn::sprite_item& ski_sheet(int character)
    {
        const ski_sheets& s = SKI_SHEETS[character];
        return character == sb::player_character() && sb::progress::santa_hat_on(character) ? s.hat : s.plain;
    }

    // Who skis with you: Cherry (decision 0065). When you are Cherry, her three Sled pushers (family_pushers(),
    // decision 0063) instead (decision 0067): all three lead her off at the start, and they take turns in this order
    // at the calm stretches and at a wipeout.
    constexpr int CHERRY_SKI_BUDDIES[] = { sb::chr::CHARLY, sb::chr::BILLY, sb::chr::BO };
    constexpr int CHERRY_SKI_BUDDY_COUNT = 3;

    // The long skis on the snow (ski_skis, 16x16: make_ski.py): a second sprite behind the skier, since the 32x32
    // frames only have room for the boots' end of them. Straight, turning left / right, snowplough; red (yours,
    // Charly's), then the same four in green (Cherry's). None in the air, the crash or the sprawl (those frames
    // draw their own).
    constexpr int SKIS_GREEN = 4;
    constexpr int SKIS_DY = 20;                 // the skis sprite's middle below the skier's (its row 0 = the skier's
                                                // row 28)

    int skis_frame_for(int ski_frame, int character)
    {
        int frame;

        switch(ski_frame)
        {
        case SKI_STRAIGHT:
        case SKI_STRAIGHT_B:
        case SKI_WAVE_A:
        case SKI_WAVE_B:
            frame = 0;
            break;
        case SKI_TURN_LEFT:
            frame = 1;
            break;
        case SKI_TURN_RIGHT:
            frame = 2;
            break;
        case SKI_STOP:
        case SKI_REACH:
            frame = 3;
            break;
        default:
            return -1;
        }

        return character == sb::chr::CHERRY ? frame + SKIS_GREEN : frame;
    }

    constexpr int SKI_DY = -2;                  // the skier's middle, from the sled's (boots and skis on the sled's
                                                // runners: rows 26-31 of the 32x32 frame)
    constexpr int TEACH_AHEAD = 34;             // Cherry waits this far down the hill from you for the countdown ...
    constexpr int TEACH_LEAD = 84;              // ... leads for this many frames after "GO!" (in the open snow
                                                // before the first section, START_CLEAR), drifting a little ahead
    constexpr int TEACH_WEAVE = 18;             // ... in easy swings this wide, either side of the middle ...
    constexpr int TEACH_SIDE_X = 98;            // ... then peels off to here (inside the bank trees), slows to a stop
    constexpr int TEACH_PEEL_FRAMES = 40;       // over this many frames, and waves as the hill carries her off
    constexpr int TEACH_WING_X = 24;            // Cherry's three teachers (decision 0067): Charly in front, Billy and
    constexpr int TEACH_WING_BACK = 16;         // Bo this far to his sides and up the hill (a little V) ...
    constexpr int TEACH_FRONT_EXTRA = 14;       // ... and Charly this much further down than Cherry would be
    // The help-up at a ski wipeout (decision 0067; frames from the crash). "WIPED OUT" stamps down at WIPE_STAMP and
    // slides up out of the way at WIPE_STAMP_LIFT; meanwhile your buddy skis down from above the screen in easy
    // swings, stops beside you, holds out a hand, you sit up and take it, and stand; then the results box.
    constexpr int WIPE_HELP_FROM = 96;          // she sets off from above the screen ...
    constexpr int WIPE_HELP_ARRIVE = 170;       // ... and stops beside you here ...
    constexpr int WIPE_HELP_REACH = 182;        // ... holds out her hand ...
    constexpr int WIPE_HELP_SIT = 192;          // ... you sit up and take it ...
    constexpr int WIPE_HELP_UP = 210;           // ... and stand up; she waves ...
    constexpr int WIPE_SKI_END = 252;           // ... then the results box
    constexpr int WIPE_STAMP_LIFT = 144;        // "WIPED OUT" slides up to the top over 16 frames from here
    constexpr int WIPE_HELP_SIDE = 26;          // she stops this far from you, on the middle's side ...
    constexpr int WIPE_HELP_BELOW = 4;          // ... and this much further down the hill
    // Calm stretches in ski Endless (decision 0067): now and then (SEC_CALM, about every 30 s, never twice running)
    // the trees on one side open onto a side path, your buddy skis in along it and skis beside you through a short
    // stretch with few obstacles (all on the other half of the hill) and two ramps side by side, one for each of you
    // (no logs). Jump at the same time and it's "Together!" (TOGETHER_POINTS). Then she skis back out along the path.
    // The speed and the tier stay what your distance says. She's just for show: no collision.
    constexpr int CALM_PCT = 20;                // the chance a section is calm, once allowed ...
    constexpr int CALM_FIRST = 3;               // ... from the 4th section of the run on ...
    constexpr int CALM_GAP = 5;                 // ... and this many sections after the last one
    constexpr int CALM_LEAD_IN = 40;            // the opening and its path start this far above the stretch
    constexpr int CALM_RAMP_X = 56;             // her ramp (on her side of the hill) ...
    constexpr int CALM_YOUR_RAMP_MAX = 12;      // ... yours on the safe line, no further over to her side than this
    constexpr int CALM_LANE_MIN = 46;           // she skis on her own side, this far out from the middle ...
    constexpr int CALM_BESIDE = 40;             // ... this far beside you if she can
    constexpr int CALM_AWAY = 30;               // the obstacles stand at least this far over on the other side
    constexpr int CALM_OUT_LEAD = 70;           // she heads for the way out this far above it

    // ------------------------------------------------------------------------ tricks
    // In the air after a ramp the rider does a trick, picked at random (never the same one twice in a row). They
    // are poses of the sled and rider sprites (trick_pose()): no extra art.
    enum trick_kind { TRICK_SPIN, TRICK_FLIP, TRICK_HANDS, TRICK_ROLL, TRICK_COUNT };
    constexpr const char* TRICK_NAMES[TRICK_COUNT] = { "Spin!", "Flip!", "No hands!", "Barrel roll!" };
    [[maybe_unused]] constexpr const char* TRICK_KEYS[TRICK_COUNT] = { "spin", "flip", "hands", "roll" };

    // ------------------------------------------------------------------------ art layout
    constexpr int SPRITE_PRIORITY = 2;
    constexpr int PATH_PRIORITY = 3;            // the side paths: on the snow, under the tracks (sled_path)
    constexpr int TRACK_PRIORITY = 3;
    constexpr int BG_PRIORITY = 3;

    enum item_type
    {
        IT_PINE, IT_SNOWY_PINE, IT_ROCK, IT_ROCKS, IT_SNOWMAN,      // obstacles: their hitbox (obstacle_boxes)
        IT_GATE, IT_RAMP, IT_LOG, IT_FINISH
    };

    // The frames of sled_obstacles (make_sled.py). An obstacle's look (the frame) is stored in its variant
    // (look_for()); the first five are the plain looks of the five obstacle types, the rest stand in for a tree
    // (bush, snowy shrub, stump: drawn on the pine's footprint) or a rock (boulder, flat rock, snowy rock: on the
    // rock's), with the same hitbox.
    enum obstacle_look
    {
        LOOK_PINE, LOOK_SNOWY_PINE, LOOK_ROCK, LOOK_ROCKS, LOOK_SNOWMAN,
        LOOK_BUSH, LOOK_SNOWY_SHRUB, LOOK_STUMP, LOOK_BOULDER, LOOK_FLAT_ROCK, LOOK_SNOWY_ROCK, LOOK_COUNT
    };

    [[maybe_unused]] constexpr const char* LOOK_NAMES[LOOK_COUNT] = {
        "pine", "snowy_pine", "rock", "rocks", "snowman", "bush", "snowy_shrub", "stump", "boulder", "flat_rock",
        "snowy_rock"
    };

    // An obstacle's variant: bit 0 = flipped, bits 1-4 = its look.
    int obstacle_variant(int look, int flip)
    {
        return (look << 1) | (flip & 1);
    }

    int obstacle_look(char variant)
    {
        return (static_cast<unsigned char>(variant) >> 1) & 15;
    }

    // The look of an obstacle of `type` at (d, x) on the run with `seed`: a hash of where it is, not the hill's
    // random numbers, so the looks never change where things go (same sections, places and hitboxes, so the same
    // difficulty). `forest`: forest rows and chute walls stay mostly trees.
    int look_for(int type, int d, int x, unsigned seed, bool forest)
    {
        unsigned h = unsigned(d) * 2654435761u ^ unsigned(x + 1024) * 40503u ^ seed;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        int roll = int(h % 100u);

        switch(type)
        {
        case IT_PINE:
        case IT_SNOWY_PINE:
            if(forest)
            {
                return roll < 68 ? type : roll < 80 ? LOOK_BUSH : roll < 90 ? LOOK_STUMP : LOOK_SNOWY_SHRUB;
            }

            return roll < 34 ? type : roll < 56 ? LOOK_BUSH : roll < 78 ? LOOK_STUMP : LOOK_SNOWY_SHRUB;
        case IT_ROCK:
            return roll < 28 ? LOOK_ROCK : roll < 54 ? LOOK_BOULDER : roll < 77 ? LOOK_FLAT_ROCK : LOOK_SNOWY_ROCK;
        default:
            return type;    // two rocks, the snowman
        }
    }

    [[maybe_unused]] constexpr const char* ITEM_NAMES[] = { "pine", "snowy_pine", "rock", "rocks", "snowman", "gate",
                                                            "ramp", "log", "finish" };

    enum course_frame { CF_GATE_RED = 0, CF_GATE_BLUE, CF_LOG_L, CF_LOG_R, CF_SHADOW, CF_GATE_GOLD };

    struct hitbox
    {
        int half_w, top, bottom;
    };

    constexpr hitbox obstacle_boxes[5] = {
        { 7, 5, 13 },   // pine
        { 7, 5, 13 },   // snowy pine
        { 9, 1, 12 },   // rock
        { 12, 1, 12 },  // two rocks
        { 6, 2, 12 },   // snowman
    };
    constexpr hitbox log_box = { 29, -6, 12 };
    constexpr hitbox sled_box = { 8, 4, 13 };
    constexpr int FOOT_OFFSET = 12;
    constexpr int SLED_FOOT_OFFSET = 12;
    constexpr int RIDER_DY = -4;

    // Depth: only a few z values (Butano has 16 sprite sort layers in total). Things on the hill are in front of the
    // rider if their foot is lower on the screen (Z_FRONT), else behind (Z_BEHIND). A ski buddy further up or down the
    // hill than you (the teachers, the help-up at a wipeout: decision 0067) splits that in three: the things between
    // her and you get the middle layer, and she sorts against them like you do (sled_game::depth_z(), buddy_z()).
    constexpr int Z_NEAR = -5;                  // things lower than a buddy who is lower than you
    constexpr int Z_NEAR_BUDDY = -4;            // ... that buddy, and her skis
    constexpr int Z_NEAR_SKIS = -3;
    constexpr int Z_FX = -3;
    constexpr int Z_FRONT = -2;
    constexpr int Z_RIDER = -1;
    constexpr int Z_SLED = 0;
    constexpr int Z_BEHIND = 1;
    constexpr int Z_FAR_BUDDY = 2;              // a buddy higher up the hill than you, and her skis ...
    constexpr int Z_FAR_SKIS = 3;
    constexpr int Z_FAR = 4;                    // ... and the things higher than her
    constexpr int Z_PATH = 2;                   // (the side paths, at PATH_PRIORITY)
    constexpr int DEPTH_NONE = -0x7fff;         // (no buddy on the hill)
    constexpr int DEPTH_SAME = 6;               // a buddy this close to your line sorts like you (beside you)

    // v moved towards `target` by at most `step`.
    bn::fixed approach(bn::fixed v, bn::fixed target, bn::fixed step)
    {
        return v < target ? bn::min(target, v + step) : bn::max(target, v - step);
    }

    // One thing on the hill, at distance d from the start.
    struct course_item
    {
        int d;
        short x;
        char type;
        char variant;   // obstacles: flipped (bit 0), look (bits 1-4, obstacle_variant()). Gates: colour (bit 0),
                        // golden (bit 1), half width (bits 2-7)
    };

    int gate_half(const course_item& it)
    {
        return static_cast<unsigned char>(it.variant) >> 2;
    }

    bool gate_golden(const course_item& it)
    {
        return (it.variant & 2) != 0;
    }

    // A tiny random generator for laying out the hill (each run starts it from its own seed).
    struct course_random
    {
        unsigned state;

        int range(int lo, int hi)
        {
            state = state * 1103515245u + 12345u;
            return lo + int((state >> 16) % unsigned(hi - lo + 1));
        }
    };

    // The trees along both edges of the hill, made a pair at a time as the sled gets near them. Now and then one
    // side has an opening (SIDE_FAMILY): no trees there for OPEN_LEN, for a family member to come through.
    struct edge_trees
    {
        static constexpr int FIRST = 60;
        static constexpr unsigned EDGE_LOOKS = 0x51ed;  // look_for()'s seed for the banks

        course_random rnd;
        int next_d = FIRST;             // distance of the next pair
        int end_d = 0;
        course_item pending[2];
        int pending_count = 0;
        int pending_index = 0;

        // The openings: their own random numbers (the trees are the same with or without them).
        course_random open_rnd;
        int open_next = 0x3fffffff;     // the next opening starts at the first pair from here on ...
        int open_last = 0;              // ... unless that's past here (a level: well above the finish)
        int open_d0 = 0, open_d1 = -1;  // the last opening (no trees on open_side between these)
        int open_side = 0;
        bool open_new = false;          // made, not yet taken by the game (take_opening())
        // Openings for ski Endless's calm stretches (decision 0067), laid out with the hill (reserve()): the last two.
        static constexpr int RESERVED = 2;
        int res_d0[RESERVED] = {}, res_d1[RESERVED] = { -1, -1 }, res_side[RESERVED] = {};
        int res_next = 0;

        // From `first` down to `end` (a level's finish plus a bit; Endless: as good as forever). Openings start
        // between OPEN_FIRST and `last_open`.
        void reset(unsigned seed, int first, int end, int last_open)
        {
            rnd = { seed };
            next_d = first;
            end_d = end;
            pending_count = 0;
            pending_index = 0;
            open_rnd = { seed ^ 0x9e3779b9u };
            open_next = first - FIRST + OPEN_FIRST + open_rnd.range(0, 200);
            open_last = SIDE_FAMILY ? last_open : -1;
            open_d0 = 0;
            open_d1 = -1;
            open_side = 0;
            open_new = false;

            for(int i = 0; i < RESERVED; ++i)
            {
                res_d0[i] = 0;
                res_d1[i] = -1;
                res_side[i] = 0;
            }

            res_next = 0;
        }

        // A calm stretch's opening, from d0 to d1 on `side` (decision 0067). The next family opening moves out of its
        // way (after it, with the usual gap).
        void reserve(int d0, int d1, int side)
        {
            res_d0[res_next] = d0;
            res_d1[res_next] = d1;
            res_side[res_next] = side;
            res_next = (res_next + 1) % RESERVED;

            if(open_next + OPEN_LEN + 100 > d0 && open_next < d1 + 100)
            {
                open_next = d1 + open_rnd.range(OPEN_GAP_MIN, OPEN_GAP_MAX);
            }
        }

        // The last family opening is over (above distance d), so a calm stretch's can start there.
        bool family_opening_clear(int d) const
        {
            return ! open_new && open_d1 + 100 < d;
        }

        // Endless: moves every distance back by `by` (sled_game::endless_rebase()).
        void shift(int by)
        {
            next_d -= by;
            open_next -= by;
            open_d0 -= by;
            open_d1 -= by;

            for(int i = 0; i < RESERVED; ++i)
            {
                res_d0[i] -= by;
                res_d1[i] -= by;
            }

            for(course_item& it : pending)
            {
                it.d -= by;
            }
        }

        // A tree at distance d on `side` (-1 left, 1 right) would stand in the opening (a 32 px tree, both ends).
        bool in_opening(int side, int d) const
        {
            for(int i = 0; i < RESERVED; ++i)
            {
                if(side == res_side[i] && d >= res_d0[i] - 20 && d <= res_d1[i] + 12)
                {
                    return true;
                }
            }

            return side == open_side && d >= open_d0 - 20 && d <= open_d1 + 12;
        }

        // A new opening within `ahead` of distance `travel` (once each): its start, end and side.
        bool take_opening(int travel, int ahead, int& d0, int& d1, int& side)
        {
            if(! open_new || open_d0 - travel > ahead)
            {
                return false;
            }

            open_new = false;
            d0 = open_d0;
            d1 = open_d1;
            side = open_side;
            return true;
        }

        // The next tree, if it is within `ahead` of distance `travel`.
        bool next(int travel, int ahead, course_item& out)
        {
            while(pending_index == pending_count)
            {
                if(next_d >= end_d)
                {
                    return false;
                }

                if(next_d >= open_next && next_d <= open_last)
                {
                    open_d0 = next_d;
                    open_d1 = next_d + OPEN_LEN;
                    open_side = open_rnd.range(0, 1) ? 1 : -1;
                    open_new = true;
                    open_next = open_d1 + open_rnd.range(OPEN_GAP_MIN, OPEN_GAP_MAX);
                }

                // Out of reach of the sled: SLED_X_LIMIT + half a sled < 100 - half a tree.
                int left_x = -rnd.range(100, 138);
                int left_type = rnd.range(0, 1) ? IT_PINE : IT_SNOWY_PINE;
                int left_flip = rnd.range(0, 1);
                int right_d = next_d + rnd.range(10, 30);
                int right_x = rnd.range(100, 138);
                int right_type = rnd.range(0, 1) ? IT_PINE : IT_SNOWY_PINE;
                int right_flip = rnd.range(0, 1);
                // (Out of reach, so their looks only dress the banks: mostly trees, now and then a bush or stump.)
                int left_look = look_for(left_type, next_d, left_x, EDGE_LOOKS, true);
                int right_look = look_for(right_type, right_d, right_x, EDGE_LOOKS, true);
                pending_count = 0;
                pending_index = 0;

                if(! in_opening(-1, next_d))
                {
                    pending[pending_count++] = { next_d, short(left_x), char(left_type),
                                                 char(obstacle_variant(left_look, left_flip)) };
                }

                if(! in_opening(1, right_d))
                {
                    pending[pending_count++] = { right_d, short(right_x), char(right_type),
                                                 char(obstacle_variant(right_look, right_flip)) };
                }

                next_d += rnd.range(36, 64);
            }

            if(pending[pending_index].d - travel > ahead)
            {
                return false;
            }

            out = pending[pending_index++];
            return true;
        }
    };

    struct world_obj
    {
        bn::optional<bn::sprite_ptr> a, b;
        course_item it = {};    // a copy (edge trees are not in the item list)
        bool active = false;
        bn::fixed y;
        bool checked = false;   // gates and ramps: already passed the sled
    };

    struct track
    {
        bn::sprite_ptr sprite;
        bn::fixed y;
        bool active = false;
    };

    struct puff
    {
        bn::sprite_ptr sprite;
        bn::fixed x, y, dx;
        int age = 0;
        bool active = false;
    };

    // The finish celebration: sparkles bursting up from the banner.
    struct spark
    {
        bn::optional<bn::sprite_ptr> sprite;
        bn::fixed x, y, dx, dy;
        int age = 0;
    };

    // The clear way down through a section, as points joined by straight lines. Obstacles keep away from it, so
    // there's always a way through (gates sit on it; you can also leave it, at your own risk).
    struct safe_line
    {
        static constexpr int MAX_POINTS = 12;
        int d[MAX_POINTS] = {};
        int x[MAX_POINTS] = {};
        int count = 0;

        void add(int dd, int xx)
        {
            BN_ASSERT(count < MAX_POINTS, "Sled safe_line full");
            d[count] = dd;
            x[count] = xx;
            ++count;
        }

        int at(int dd) const
        {
            if(count == 0)
            {
                return 0;
            }

            if(dd <= d[0])
            {
                return x[0];
            }

            for(int i = 1; i < count; ++i)
            {
                if(dd <= d[i])
                {
                    return x[i - 1] + (x[i] - x[i - 1]) * (dd - d[i - 1]) / bn::max(1, d[i] - d[i - 1]);
                }
            }

            return x[count - 1];
        }
    };

    // A move from x towards `to` over `dd` pixels of hill, no steeper than `slope_pct` (sideways pixels per 100
    // down). 35 is safe at the top speed: STEER_MAX 2 px/frame against 4 px/frame down, minus the slide.
    int reach(int from, int to, int dd, int slope_pct)
    {
        int most = dd * slope_pct / 100;
        return bn::clamp(to, from - most, from + most);
    }

    // Who pushes `player` off at the top of the hill: their brother or sister (decision 0034). Adam and Charly push
    // each other, so do Billy and Lillian (the Chen house) and Cheng and Bo (the Peng house). The Wangs are three,
    // so the other two push together. Cherry has no siblings, so Charly, Bo and Billy push her (decision 0063,
    // Adam's v0.6.1 playtest; 0034 had Charly alone). Returns how many (1-3); the third is in the middle.
    constexpr int MAX_PUSHERS = 3;

    int family_pushers(int player, int (&out)[MAX_PUSHERS])
    {
        using namespace sb::chr;
        out[1] = -1;
        out[2] = -1;

        switch(player)
        {
        case ADAM:
            out[0] = CHARLY;
            return 1;
        case BILLY:
            out[0] = LILLIAN;
            return 1;
        case LILLIAN:
            out[0] = BILLY;
            return 1;
        case BO:
            out[0] = CHENG;
            return 1;
        case CHENG:
            out[0] = BO;
            return 1;
        case ELLA:
            out[0] = AIDEN;
            out[1] = ALYSSA;
            return 2;
        case AIDEN:
            out[0] = ELLA;
            out[1] = ALYSSA;
            return 2;
        case ALYSSA:
            out[0] = ELLA;
            out[1] = AIDEN;
            return 2;
        case CHARLY:
            out[0] = ADAM;
            return 1;
        default:        // Cherry: Bo on the left, Billy on the right, Charly in the middle behind her
            out[0] = BO;
            out[1] = BILLY;
            out[2] = CHARLY;
            return 3;
        }
    }

    // A family member on the hill (the pushers, the finish crowd): a 16x32 character sprite at the game's zoom.
    struct family_member
    {
        bn::sprite_ptr sprite;
        int character;
        bn::fixed x, target_x;  // course x (the crowd runs from x to target_x)
        bn::fixed d;            // course distance down the hill
        int delay;              // the crowd: frames after the finish before it starts running in
        int frame = -1;
        bool flipped = false;

        family_member(bn::sprite_ptr&& s, int c, bn::fixed xx, bn::fixed tx, bn::fixed dd, int wait) :
            sprite(bn::move(s)), character(c), x(xx), target_x(tx), d(dd), delay(wait)
        {
        }
    };

    // Family on the sides (decision 0034): who comes through the `n`-th opening of a run (0, 1, ...). Every other
    // one is the player's brother or sister (family_pushers(): Cherry, who has none, gets her three pushers), in
    // turn; the ones between are anyone else, at random, never the one just before.
    int side_family_pick(int player, int n, int last)
    {
        int near[MAX_PUSHERS];
        int near_count = family_pushers(player, near);

        if(n % 2 == 0)
        {
            return near[(n / 2) % near_count];
        }

        for(int tries = 0; tries < 16; ++tries)
        {
            int c = sb::rand_range(0, sb::character_count - 1);

            if(c != player && c != last && c != near[0] && c != near[1] && c != near[2])
            {
                return c;
            }
        }

        return near[0];
    }

    // The one family member out at the side of the hill right now (side_family_*()).
    struct side_cameo
    {
        enum { NONE = -1, WAITING, COMING, THERE, GOING };

        bn::optional<bn::sprite_ptr> person, sled;
        int phase = NONE;
        int character = 0;
        bool sledding = false;  // sleds alongside you (else walks in, waves and walks off)
        int side = 1;           // -1 left, 1 right
        int d0 = 0, d1 = 0;     // the opening
        bn::fixed x, d;         // course x, and distance down the hill (a sledder: its sled)
        int t = 0;
        int frame = -1;
        bool flipped = false;
        int sled_frame = -1;
    };

    // Someone skiing with you (decision 0065; round 2, decision 0067): Cherry, or for Cherry Charly, Billy and Bo.
    struct ski_buddy
    {
        bn::optional<bn::sprite_ptr> body, skis;
        int character = sb::chr::CHERRY;
        bn::fixed x, d;             // course x, and distance down the hill (the wipeout: course y on the screen)
        bn::fixed form_x, form_d;   // the start: her place in the teachers' V
        int side = 1;               // the start: she peels off to this side ...
        int stop_x = TEACH_SIDE_X;  // ... and stops this far out
        int frame = SKI_STOP;
        int shown = -1;             // (the frame on the sprite)
        int mat = 0;                // (its matrix: 0 the zoom, 1 flipped, 2 the trick's)
    };

    // A snow path pair at an opening (decision 0067): in at the top (d0 .. d0 + PATH_LEN), out at the bottom (d1 -
    // PATH_LEN .. d1), on `side`.
    struct side_path
    {
        bn::optional<bn::sprite_ptr> in, out;
        int d0 = 0, d1 = 0, side = 1;
        bool active = false;
    };

    // Where a path puts someone at distance d: the way in (from PATH_OUT_X at d0 to PATH_IN_X at d0 + PATH_LEN), or the
    // way out (from PATH_IN_X at d1 - PATH_LEN to PATH_OUT_X at d1). Course x, either side.
    bn::fixed path_in_x(int side, int d0, bn::fixed d)
    {
        bn::fixed k = bn::clamp(d - d0, bn::fixed(0), bn::fixed(PATH_LEN));
        return side * (PATH_OUT_X + (PATH_IN_X - PATH_OUT_X) * k / PATH_LEN);
    }

    bn::fixed path_out_x(int side, int d1, bn::fixed d)
    {
        bn::fixed k = bn::clamp(d - (d1 - PATH_LEN), bn::fixed(0), bn::fixed(PATH_LEN));
        return side * (PATH_IN_X + (PATH_OUT_X - PATH_IN_X) * k / PATH_LEN);
    }

    // A calm stretch laid out on the hill, waiting for you to get there (decision 0067).
    struct calm_plan
    {
        bool pending = false;
        int top = 0;                // the opening and its path in start here ...
        int end = 0;                // ... and its path out ends here
        int side = 1;               // her side
        int ramp_d[2] = {};         // her ramps (at CALM_RAMP_X on her side)
        int ramps = 0;
    };

    // The sled and rider in the air, `t` frames after take-off: sets `mat` (the zoom plus the trick's turn) and
    // gives the rider's offset from the sled (course pixels) and whether the rider waves both arms (FRAME_CHEER).
    // Used by the game and by the how-to pages, so they look the same.
    //   Spin: a full turn, flat. Flip: head over heels (squashed upside down and back). Barrel roll: a sideways
    //   roll (squashed mirror image and back). No hands: the rider stands up, arms in the air, the sled wobbles.
    void trick_pose(bn::sprite_affine_mat_ptr& mat, int trick, int t, bn::fixed& rider_dx, bn::fixed& rider_dy,
                    bool& cheer)
    {
        constexpr int T0 = 4;                   // the trick starts 4 frames after take-off ...
        constexpr int T1 = AIR_FRAMES - 6;      // ... and is done 6 frames before landing
        constexpr bn::fixed THIN = bn::fixed(1) / 16;   // (an affine scale must stay above 0)
        int k = bn::clamp(t - T0, 0, T1 - T0);
        bn::fixed turn = bn::fixed(360) * k / (T1 - T0);
        mat.set_rotation_angle(0);
        mat.set_scale(ZOOM);
        mat.set_horizontal_flip(false);
        mat.set_vertical_flip(false);
        rider_dx = 0;
        rider_dy = RIDER_DY;
        cheer = false;

        switch(trick)
        {
        case TRICK_SPIN:
        {
            bn::fixed angle = turn < 360 ? turn : bn::fixed(0);
            mat.set_rotation_angle(angle);
            // The rider turns round the sled with it (counter-clockwise, as Butano turns sprites).
            rider_dx = RIDER_DY * bn::degrees_lut_sin(angle);
            rider_dy = RIDER_DY * bn::degrees_lut_cos(angle);
            break;
        }
        case TRICK_FLIP:
        {
            bn::fixed c = bn::degrees_lut_cos(turn);
            mat.set_vertical_scale(bn::max(bn::abs(c) * ZOOM, THIN));
            mat.set_vertical_flip(c < 0);
            rider_dy = RIDER_DY * c;
            break;
        }
        case TRICK_ROLL:
        {
            bn::fixed c = bn::degrees_lut_cos(turn);
            mat.set_horizontal_scale(bn::max(bn::abs(c) * ZOOM, THIN));
            mat.set_horizontal_flip(c < 0);
            break;
        }
        default:    // TRICK_HANDS
        {
            cheer = k > 0 && k < T1 - T0;
            bn::fixed s = bn::degrees_lut_sin(turn);
            rider_dy = RIDER_DY - bn::abs(s) * 4;
            bn::fixed wobble = s * 8;
            mat.set_rotation_angle(wobble < 0 ? wobble + 360 : wobble);
            break;
        }
        }
    }

    class sled_game
    {
    public:
        sled_game() :
            _bg(bn::regular_bg_items::sled_hill.create_bg(0, 0)),
            _sled(bn::sprite_items::sled_sled.create_sprite(0, SLED_Y, 0)),
            _rider(sb::character_sprite(sb::player_character()).create_sprite(0, SLED_Y + RIDER_DY, sb::FRAME_SIT)),
            _shadow(bn::sprite_items::sled_course.create_sprite(0, SLED_Y, CF_SHADOW)),
            _fx(bn::sprite_items::sled_fx.create_sprite(0, 0, 0)),
            _zoom(bn::sprite_affine_mat_ptr::create()),
            _zoom_flipped(bn::sprite_affine_mat_ptr::create()),
            _trick_mat(bn::sprite_affine_mat_ptr::create()),
            _snow(SNOWFLAKES, 1)
        {
            _zoom.set_scale(ZOOM);
            _zoom_flipped.set_scale(ZOOM);
            _zoom_flipped.set_horizontal_flip(true);
            _trick_mat.set_scale(ZOOM);
            _buddy_mat = bn::sprite_affine_mat_ptr::create();
            _buddy_mat->set_scale(ZOOM);
            _bg.set_priority(BG_PRIORITY);
            _sled.set_bg_priority(SPRITE_PRIORITY);
            _sled.set_affine_mat(_zoom);
            _rider.set_bg_priority(SPRITE_PRIORITY);
            _rider.set_affine_mat(_zoom);
            _shadow.set_bg_priority(SPRITE_PRIORITY);
            _shadow.set_affine_mat(_zoom);
            _shadow.set_z_order(Z_BEHIND);
            _shadow.set_visible(false);
            _fx.set_bg_priority(SPRITE_PRIORITY);
            _fx.set_affine_mat(_zoom);
            _fx.set_visible(false);

            for(int i = 0; i < OBJECT_POOL; ++i)
            {
                _objects.push_back(world_obj());
            }

            make_tracks();
            make_puffs();

            for(int i = 0; i < SPARK_POOL; ++i)
            {
                _sparks.push_back(spark());
            }
        }

        // A level (Downhill): a new random hill down to the finish line. `start_d` > 0 (test builds only) starts
        // that far down the hill.
        void reset_level(int level, int start_d = 0)
        {
            _endless = false;
            _level = level;
            const level_def& def = LEVELS[level];
            reset_run(def.pace, start_d);
            set_ski(false);
            _finish_d = def.length;
            // (The bank trees stop BANKS_END_BEFORE above the finish line, so they're off screen when the family's
            // crowd needs their palette: finish_cheer().)
            _edges.reset(_seed * 2654435761u, edge_trees::FIRST + start_d, def.length - BANKS_END_BEFORE,
                         def.length - OPEN_END_BEFORE);
            SB_EV("sled level start ", level, " seed ", _seed, " length ", def.length);
            hill_generate();
            spawn_items();
            place_sled();
        }

        // Endless: a new random hill with no end.
        void reset_endless()
        {
            _endless = true;
            _level = 0;
            _pace = bn::clamp(sb::variant(sb::variant_id::SLED_ENDLESS_PACE), 0, 2);
            reset_run(ENDLESS_PACES[_pace], 0);
            set_ski(true);      // Endless is skied (decision 0065)
            _finish_d = 0x3fffffff;
            _edges.reset(_seed * 2654435761u, edge_trees::FIRST, 0x3fffffff, 0x3fffffff);
            SB_EV("sled endless start seed ", _seed, " pace ", _pace);
            hill_generate();
            spawn_items();
            place_sled();
        }

        bool endless() const
        {
            return _endless;
        }

        // The wipeout scene is playing (or has played: until the next run). The pause menu waits.
        bool wiping() const
        {
            return _wipe >= 0;
        }

        // Puts the colours back and drops the stamp (a new run, or leaving the game).
        void end_wipe()
        {
            for(bn::sprite_palette_ptr& palette : _greys)
            {
                palette.set_grayscale_intensity(0);
            }

            _greys.clear();

            if(_grey_bg)
            {
                _grey_bg->set_grayscale_intensity(0);
                _grey_bg.reset();
            }

            _stamp.clear();
            _stamp_mat.reset();

            if(_wipe >= 0)
            {
                _rider.set_affine_mat(_zoom);
            }

            _wipe = -1;
        }

        // The family is cheering at the finish (until the results box): the pause menu waits, since the crowd uses
        // nearly all the sprite palettes.
        bool cheering() const
        {
            return _crowd_waiting || ! _crowd.empty();
        }

        // The crowd goes home (before the results box, and for a new run).
        void end_cheer()
        {
            _crowd.clear();
            _cheer_t = 0;
            _crowd_waiting = false;
        }

        // Moves the waiting sled aside (MENU_SLED_X) for the mode menu. The countdown slides it back to the middle.
        void wait_aside()
        {
            _x = MENU_SLED_X;
            place_sled();
        }

        // ---- The run's result (also while riding: the HUD shows it)
        int metres() const
        {
            int d = _final_travel >= 0 ? _final_travel : _base + _travel.integer();
            return bn::min(d, _finish_d) / PX_PER_METRE;
        }

        int bonus() const
        {
            return _bonus;
        }

        // Endless's score. (A level scores nothing: score() is just its metres, for the dev log.)
        int score() const
        {
            return metres() + _bonus;
        }

        bool cleared() const
        {
            return _cleared;
        }

        int gates_passed() const
        {
            return _gates_passed;
        }

        int gates_missed() const
        {
            return _gates_missed;
        }

        int golden_passed() const
        {
            return _golden_passed;
        }

        int jumps() const
        {
            return _jumps;
        }

        // Endless: what a gate is worth now. +10 to start, +10 more for every golden gate ridden through
        // (decision 0034). (A level scores nothing.)
        int gate_value() const
        {
            return GATE_POINTS_START + GATE_POINTS_RAISE * _golden_passed;
        }

        int crash_count() const
        {
            return _crash_count;
        }

        // Hearts lost to missed gates (a level only; also counted in crash_count()).
        int miss_hearts() const
        {
            return _miss_hearts;
        }

        int run_frames() const
        {
            return _time_frames;
        }

        unsigned seed() const
        {
            return _seed;
        }

        int finish_metres() const
        {
            return _finish_d / PX_PER_METRE;
        }

        void hide_hud()
        {
            _score_label.clear();
            _hearts_label.clear();
            _lost_label.clear();
            _togo_label.clear();
            _popup.clear();
            _count_label.clear();
            _shown_score = -1;
            _shown_lives = -1;
            _shown_togo = -1;
        }

        // Hides the HUD for the pause menu and the how-to pages, and shows it again after.
        void set_hud_visible(bool visible)
        {
            _score_label.set_visible(visible);
            _hearts_label.set_visible(visible);
            _lost_label.set_visible(visible);
            _togo_label.set_visible(visible);
            _popup.set_visible(visible);
            _count_label.set_visible(visible);
        }

        // ---- For the how-to pages (sled_controls below): they hide the game's own sprites and act each page out
        // with sprites of their own, through the Miyoo's screen. show_scene() puts everything back as it was.
        void hide_scene()
        {
            _sled.set_visible(false);
            _rider.set_visible(false);
            _shadow.set_visible(false);
            _fx.set_visible(false);

            // The things on the hill give their sprites back (up to ~50 in a forest: the pages need room, Butano
            // has 128). They stay on the hill (active) and get new ones in show_scene().
            for(world_obj& o : _objects)
            {
                o.a.reset();
                o.b.reset();
            }

            for(track& t : _tracks)
            {
                t.sprite.set_visible(false);
            }

            for(puff& p : _puffs)
            {
                p.sprite.set_visible(false);
            }

            for(spark& s : _sparks)
            {
                s.sprite.reset();       // (the celebration doesn't come back: it only lasts a moment)
            }

            // The pushers go (their palettes: the pages need room) and come back in show_scene().
            _pushers_hidden = ! _pushers.empty();
            _pushers.clear();
            for(ski_buddy& b : _buddies)
            {
                b.body.reset();         // (skiing: the buddies too; show_scene() brings them back)
                b.skis.reset();
            }

            _buddy_shadow.reset();
            _skis.reset();

            for(side_path& p : _paths)
            {
                p.in.reset();           // (the side paths: place_paths() makes them again)
                p.out.reset();
            }

            _side.person.reset();       // (and the one at the side: show_scene() brings them back)
            _side.sled.reset();
            _snow.set_visible(false);
        }

        void show_scene()
        {
            _bg.set_position(0, _bg_y);
            if(_ski)
            {
                make_skis();
            }

            place_sled();       // the sled, rider and shadow (blinking, flying) as they were
            _fx.set_visible(_fx_timer > 0);

            for(world_obj& o : _objects)
            {
                if(o.active)
                {
                    make_sprites(o);
                    place_object(o, o.it);
                }
            }

            for(track& t : _tracks)
            {
                t.sprite.set_visible(t.active);
            }

            for(puff& p : _puffs)
            {
                p.sprite.set_visible(p.active);
            }

            if(_pushers_hidden && _push_t < PUSH_FRAMES)
            {
                make_pushers();     // (still pushing: once they've let go, they'd be gone in a moment anyway)
                place_pushers();
            }

            _pushers_hidden = false;

            if(buddies_riding())
            {
                for(ski_buddy& b : _buddies)
                {
                    make_buddy_sprites(b);
                }

                place_buddies();
            }

            place_paths();

            if(_side.phase > side_cameo::WAITING)
            {
                make_side_sprites();
                place_side();
            }

            _snow.set_visible(true);
        }

        bn::regular_bg_ptr& hill()
        {
            return _bg;
        }

        const bn::sprite_affine_mat_ptr& zoom() const
        {
            return _zoom;
        }

#if defined(SLED_TEST_WIPEOUT) || defined(SLED_TEST_OBSTACLES) || defined(SLED_TEST_MISS) || defined(SLED_TEST_FINISH_LOSE)
        // Test builds: things laid out right below the start (before the first section), sorted in.
        void test_item(int d, int x, int type, int look)
        {
            add_item(d, x, type, type == IT_GATE ? look << 2 : obstacle_variant(look, 0));

            for(int i = _items.size() - 1; i > _next_item && _items[i - 1].d > _items[i].d; --i)
            {
                course_item swap = _items[i];
                _items[i] = _items[i - 1];
                _items[i - 1] = swap;
            }
        }

        // SLED_TEST_WIPEOUT: one heart left and a boulder straight ahead (the sled rides straight down at x 0).
        void test_wipeout_setup()
        {
            _crash_count = HEARTS - 1;
            test_item(160, 0, IT_ROCK, LOOK_BOULDER);
            spawn_items();
            update_hud();
        }

        // SLED_TEST_MISS: three gates well off to the side of the sled's way down (it rides straight at x 0): a
        // level loses a heart at each ("Missed!"), the third is a wipeout; Endless loses none.
        void test_miss_setup()
        {
            test_item(140, 60, IT_GATE, 20);
            test_item(260, -60, IT_GATE, 20);
            test_item(380, 60, IT_GATE, 20);
            spawn_items();
        }

#ifdef SLED_TEST_FINISH_LOSE
        // SLED_TEST_FINISH_LOSE=<digits> (with SLED_TEST_FINISH): on the run-in to the finish, one thing per digit,
        // 80 px apart from 140 px below the start (the line is 480 below it): 1 = a rock straight ahead (a crash),
        // 2 = a gate far to the side (a miss), anything else = nothing there (e.g. 99992: just a miss 20 px above
        // the line, its heart still blinking as you cross it).
        void test_finish_lose_setup(int start_d)
        {
            int digits[8];
            int count = 0;

            for(int code = SLED_TEST_FINISH_LOSE; code > 0 && count < 8; code /= 10)
            {
                digits[count++] = code % 10;
            }

            for(int i = 0; i < count; ++i)
            {
                int d = start_d + 140 + i * 80;

                if(digits[count - 1 - i] == 1)
                {
                    test_item(d, 0, IT_ROCK, LOOK_BOULDER);
                }
                else if(digits[count - 1 - i] == 2)
                {
                    test_item(d, 60, IT_GATE, 20);
                }
            }

            spawn_items();
        }
#endif

        // SLED_TEST_OBSTACLES: every look, in rows either side of the sled's way down.
        void test_obstacles_setup()
        {
            constexpr int xs[] = { -70, -36, 36, 70 };

            for(int look = 0; look < LOOK_COUNT; ++look)
            {
                int type = look < LOOK_BUSH ? look : look <= LOOK_STUMP ? IT_PINE : IT_ROCK;
                test_item(130 + (look / 4) * 44, xs[look % 4], type, look);
            }

            spawn_items();
        }
#endif

        // One frame. Returns true when the run is over (finished or wiped out, and stopped).
        bool step()
        {
            ++_frames;

            if(_countdown > 0)
            {
                if(_x < 0)
                {
                    _x = bn::min(bn::fixed(0), _x + bn::fixed(1) / 2);     // back to the start (wait_aside())
                    place_sled();
                }

                update_countdown();
                update_pushers();
                _snow.update();
                return false;
            }

            if(_wipe >= 0)
            {
                return wipe_step();
            }

            if(_finished)
            {
                // Glides to a stop FINISH_STOP past the line (never into the crowd), whatever the speed.
                bn::fixed left = bn::fixed(_finish_d + FINISH_STOP) - _travel;
                _speed = bn::clamp(left / 20, bn::fixed(0), _speed);
                _vx = _vx * bn::fixed(9) / 10;
                scroll_world();
                spawn_items();
                place_paths();
                place_side();
                update_fx();
                update_sparks();
                update_crowd();
                _snow.update(0, -_speed / 2 * ZOOM);
                place_sled();

                if(_coast <= CHEER_FRAMES - CHEER_SKIP_FROM && bn::keypad::a_pressed())
                {
                    return true;
                }

                return --_coast <= 0;
            }

            ++_time_frames;
            pace_update();
            hill_generate();

            if(_endless && _travel.integer() > 2 * ENDLESS_REBASE)
            {
                endless_rebase(ENDLESS_REBASE);
            }

            update_speed();
            steer();
            scroll_world();
            spawn_items();
            place_paths();
            update_side();
            spawn_tracks();
            check_course();

            if(_wipe >= 0)
            {
                return false;       // the last crash: the wipeout scene takes over from the next frame
            }

            update_fx();
            update_pushers();
            update_calm();
            _snow.update(0, -_speed * bn::fixed(7) / 10 * ZOOM);
            place_sled();
            update_hud();
#if defined(SB_DEV) && defined(SLED_TEST_OBSTACLES)
            if(_time_frames == 40)
            {
                SB_SHOT("sled_obstacles");
            }
#endif
            return false;
        }

    private:
        static constexpr int COUNT_STEP = 36;

        bn::regular_bg_ptr _bg;
        bn::sprite_ptr _sled;
        bn::sprite_ptr _rider;
        bn::sprite_ptr _shadow;
        bn::sprite_ptr _fx;
        bn::sprite_affine_mat_ptr _zoom;
        bn::sprite_affine_mat_ptr _zoom_flipped;
        bn::sprite_affine_mat_ptr _trick_mat;   // the sled and rider while they do a trick in the air
        sb::snowfall _snow;
        bn::fixed _fx_x, _fx_y;
        bn::vector<course_item, MAX_ITEMS> _items;
        edge_trees _edges;
        course_item _edge_item = {};
        bool _edge_waiting = false;
        bn::vector<world_obj, OBJECT_POOL> _objects;
        bn::vector<track, TRACK_POOL> _tracks;
        bn::vector<puff, PUFF_POOL> _puffs;
        bn::vector<spark, SPARK_POOL> _sparks;
        sb::label _score_label, _hearts_label, _lost_label, _togo_label, _popup, _count_label;

        bool _endless = false;
        int _level = 0;
        int _pace = 0;                          // Endless: ENDLESS_PACES row
        pace_def _pace_def = {};
        bn::fixed _cruise;                      // the top speed now
        int _next_speedup = 0;                  // distance (from the very start) of the next speed-up
        int _finish_d = 0;                      // a level's finish line (Endless: out of reach)
        int _next_item = 0;
        bn::fixed _x, _vx, _speed, _travel, _bg_y, _next_track;
        int _frames = 0;
        int _time_frames = 0;
        int _gates_passed = 0;
        int _gates_missed = 0;
        int _golden_passed = 0;
        int _bonus = 0;                         // gate, golden gate and jump points
        int _crash = 0;                         // blinking after a crash (frames left)
        int _crash_count = 0;                   // hearts lost this run (crashes, and a level's missed gates)
        int _miss_hearts = 0;                   // ... of them, for missed gates
        int _heart_blink = 0;                   // the lost heart blinks in the HUD (frames left)
        int _crashed_d = 0, _crashed_x = 0;     // the last thing you hit (it can't hit you again)
        int _jumps = 0;
        int _air = 0;
        int _trick = 0;
        int _last_trick = -1;
        bool _cheer = false;                    // the rider waves both arms (after the finish line)
        int _rider_frame = sb::FRAME_SIT;
        bool _tricking = false;                 // the sled and rider use _trick_mat
        int _countdown = 0;
        bool _finished = false;
        bool _cleared = false;
        int _final_travel = -1;                 // the distance when the run ended (-1 while riding)
        int _coast = 0;
        int _fx_timer = 0;
        int _fx_frame = 0;
        int _popup_timer = 0;
        int _shown_score = -1;
        int _shown_lives = -1;
        int _shown_togo = -1;

        // Skiing (Endless, decisions 0065 and 0067): the player rides their ski sheet (no sled); Cherry (Charly, Billy
        // and Bo for Cherry) leads at the start, skis beside you in the calm stretches and helps you up at a wipeout.
        enum buddy_phase
        {
            BUDDY_NONE, BUDDY_WAIT, BUDDY_LEAD, BUDDY_PEEL,     // the start (the teachers)
            BUDDY_CALM_IN, BUDDY_CALM_ALONG, BUDDY_CALM_OUT,    // a calm stretch
            BUDDY_WIPE                                          // the help-up
        };
        static constexpr int MAX_BUDDIES = CHERRY_SKI_BUDDY_COUNT;
        bool _ski = false;
        bn::optional<bn::sprite_ptr> _skis;     // the player's long skis (ski_skis)
        bn::vector<ski_buddy, MAX_BUDDIES> _buddies;
        int _buddy_phase = BUDDY_NONE;
        int _buddy_t = 0;
        bn::fixed _lead_x, _lead_d;             // the start: the teachers' V (its front)
        bn::optional<bn::sprite_affine_mat_ptr> _buddy_mat;     // a calm buddy's trick in the air
        bn::optional<bn::sprite_ptr> _buddy_shadow;
        int _buddy_air = 0;                     // a calm buddy in the air (frames left)
        int _buddy_trick = 0;
        int _buddy_jump_frame = -1000;          // when she last took off (_frames) ...
        int _takeoff_frame = -1000;             // ... and you did: close together is "Together!"
        int _together = 0;                      // jumps together this run
        int _buddy_x_before = 0;                // (the help-up: her x last frame, for her turning frame)
        int _depth_line = SLED_Y + SLED_FOOT_OFFSET;    // depth_z(): your foot ...
        int _buddy_line = DEPTH_NONE;           // ... and the first buddy's (DEPTH_NONE: none on the hill)
        calm_plan _calm;                        // the next calm stretch, laid out ahead ...
        calm_plan _calm_now;                    // ... and the one you're in
        int _calm_ramp_next = 0;                // her next ramp in it
        int _calm_count = 0;                    // calm stretches this run (Cherry's buddies take turns)
        int _calm_last_section = -100;          // the section number of the last one
        side_path _paths[2];                    // the side paths on the hill (decision 0067)

        // The family (decision 0034): the pushers at the top, the crowd at a level's finish
        bn::vector<family_member, MAX_PUSHERS> _pushers;
        int _push_t = -1;                       // frames since "GO!" (-1: the countdown)
        bool _pushers_hidden = false;           // the how-to pages took them away (hide_scene())
        bn::vector<family_member, sb::character_count - 1> _crowd;
        int _cheer_t = 0;                       // frames since the crowd came
        bool _crowd_waiting = false;            // over the finish line: the crowd comes once it fits
        side_cameo _side;                       // family on the sides (decision 0034; update_side())
        int _side_count = 0;                    // ... openings so far this run
        int _side_last = -1;                    // ... who came through the last one
        int _side_kind = 0;                     // ... the first one sleds (1) or walks (0), then it mixes

        // The wipeout scene (wipe_step())
        int _wipe = -1;                         // frames since the last crash (-1: not wiping)
        int _wipe_side = 1;                     // the rider is thrown to this side
        bn::fixed _wipe_x;                      // where the rider came off
        bn::fixed _wipe_cam;                    // how far the hill has scrolled since the crash
        bn::vector<bn::sprite_palette_ptr, 8> _greys;      // the palettes the scene turns grey
        bn::optional<bn::bg_palette_ptr> _grey_bg;
        bn::vector<bn::sprite_ptr, 3> _stamp;   // "WIPED OUT"
        bn::optional<bn::sprite_affine_mat_ptr> _stamp_mat;

        // The hill (see "The hill" below)
        unsigned _seed = 0;
        course_random _gen = { 1 };             // lays out the sections
        int _base = 0;                          // Endless: how far every distance has been moved back
        int _gen_d = 0, _gen_x = 0;             // where the next section starts, and the safe line's x there
        bool _gen_done = false;                 // a level: the finish line is laid out
        int _gates_made = 0;                    // gates laid out so far (every GOLDEN_EVERY-th is golden)
        int _last_section = -1;
        int _sections = 0;
        safe_line _line;                        // the last section's safe line
#ifdef SB_DEV
        bool _pool_warned = false;
#endif
#ifdef SLED_AUTOPILOT
        static constexpr int BOT_SKILL = SLED_AUTOPILOT + 0 < 1 ? 2 : SLED_AUTOPILOT + 0 > 3 ? 3 : SLED_AUTOPILOT + 0;
    #ifdef SLED_BOT_LAG
        static constexpr int AUTOPILOT_LAG = SLED_BOT_LAG;
    #else
        static constexpr int AUTOPILOT_LAG = BOT_SKILL == 1 ? 14 : BOT_SKILL == 2 ? 9 : 5;     // frames
    #endif
        static constexpr int BOT_LAG_SLOTS = 32;
        int _bot_targets[BOT_LAG_SLOTS] = {};
#endif

        // What both modes start a run with: a new seed, the hill empty, the sled at the top.
        void reset_run(const pace_def& pace, int start_d)
        {
            _seed = sb::rng().get() | 1;
            _gen = { _seed };
            _pace_def = pace;
            _cruise = pace.start;
            _next_speedup = start_d + pace.every;
            _items.clear();
            _next_item = 0;
            _edge_waiting = false;
            _x = 0;
            _vx = 0;
            _speed = 0;
            _travel = start_d;
            _frames = 0;
            _time_frames = 0;
            _gates_passed = 0;
            _gates_missed = 0;
            _golden_passed = 0;
            _bonus = 0;
            _crash = 0;
            _crash_count = 0;
            _miss_hearts = 0;
            _heart_blink = 0;
            _crashed_d = -0x3fffffff;
            _crashed_x = 0;
            _jumps = 0;
            _air = 0;
            _last_trick = -1;
            _cheer = false;
            end_trick();
            _countdown = 3 * COUNT_STEP;
            _finished = false;
            _cleared = false;
            _final_travel = -1;
            _coast = 0;
            _fx_timer = 0;
            _popup_timer = 0;
            _bg_y = 0;
            _next_track = TRACK_STEP;
            _shown_score = -1;
            _shown_lives = -1;
            _shown_togo = -1;
            _base = 0;
            _gen_d = start_d + START_CLEAR;
            _gen_x = 0;
            _gen_done = false;
            _gates_made = 0;
            _last_section = -1;
            _sections = 0;
            _line = safe_line();
#ifdef SB_DEV
            _pool_warned = false;
#endif

            for(world_obj& o : _objects)
            {
                o.a.reset();
                o.b.reset();
                o.active = false;
            }

            for(track& t : _tracks)
            {
                t.active = false;
                t.sprite.set_visible(false);
            }

            for(puff& p : _puffs)
            {
                p.active = false;
                p.sprite.set_visible(false);
            }

            for(spark& s : _sparks)
            {
                s.sprite.reset();
            }

            _fx.set_visible(false);
            _shadow.set_visible(false);
            _popup.clear();
            _count_label.clear();
            _bg.set_y(0);
            end_wipe();
            _pushers.clear();
            _push_t = -1;
            _pushers_hidden = false;
            clear_buddy();
            clear_paths();
            _calm = calm_plan();
            _calm_now = calm_plan();
            _calm_count = 0;
            _calm_last_section = -100;
            _together = 0;
            _takeoff_frame = -1000;
            _buddy_jump_frame = -1000;
            _depth_line = SLED_Y + SLED_FOOT_OFFSET;
            end_cheer();
            clear_side();
            _side_count = 0;
            _side_last = -1;
            _side_kind = sb::rand_range(0, 1);
            make_tracks();
            make_puffs();
        }

        // The tracks and the puffs of snow (pools, hidden until used). The finish gives them up (finish_cheer()) to
        // make room for the crowd's palettes, and a new run makes them again.
        void make_tracks()
        {
            while(! _tracks.full())
            {
                bn::sprite_ptr sprite = bn::sprite_items::sled_track.create_sprite(0, 0, 0);
                sprite.set_bg_priority(TRACK_PRIORITY);
                sprite.set_affine_mat(_zoom);
                sprite.set_visible(false);
                _tracks.push_back({ sprite, 0, false });
            }
        }

        void make_puffs()
        {
            while(! _puffs.full())
            {
                bn::sprite_ptr sprite = bn::sprite_items::sled_puff.create_sprite(0, 0, 0);
                sprite.set_bg_priority(SPRITE_PRIORITY);
                sprite.set_affine_mat(_zoom);
                sprite.set_visible(false);
                _puffs.push_back({ sprite, 0, 0, 0, 0, false });
            }
        }

        // The top speed now.
        bn::fixed cruise() const
        {
            return _cruise;
        }

        // ------------------------------------------------------------------- per frame
        void update_countdown()
        {
            if(_countdown == 3 * COUNT_STEP && _pushers.empty())
            {
                if(_ski)
                {
                    start_teacher();
                }
                else
                {
                    start_pushers();
                }
            }

            if(_countdown % COUNT_STEP == 0)
            {
                _count_label.set(0, 8, sb::to_text(_countdown / COUNT_STEP), sb::text_color::YELLOW, sb::align::CENTER);
                sb::sfx(bn::sound_items::sfx_countdown);
            }

            --_countdown;

            if(_countdown == 0)
            {
                _count_label.set(0, 8, "GO!", sb::text_color::YELLOW, sb::align::CENTER);
                sb::sfx(bn::sound_items::sfx_go);
                _speed = 0;             // the push gets it going (update_speed())
                _push_t = 0;
                update_hud();
            }
        }

        // The top speed goes up every _pace_def.every pixels (Endless says "Faster!"; a level speeds up quietly).
        void pace_update()
        {
            if(_base + _travel.integer() < _next_speedup)
            {
                return;
            }

            _next_speedup += _pace_def.every;

            if(_cruise < _pace_def.top)
            {
                _cruise = bn::min(_pace_def.top, _cruise + _pace_def.step);
                SB_EV("sled faster ", _cruise, " at ", metres(), " m");

                if(_endless)
                {
                    popup("Faster!", sb::text_color::YELLOW);
                    sb::sfx(bn::sound_items::sfx_go);
                }
            }
        }

        void update_speed()
        {
            if(_time_frames == 40)
            {
                _count_label.clear();
            }

            if(_crash > 0)
            {
                --_crash;
            }

            bn::fixed target = cruise();

            if(_push_t >= 0 && _push_t < PUSH_FRAMES)
            {
                _speed = bn::min(target, _speed + PUSH_ACCEL);     // pushed off
            }
            else if(_speed < target)
            {
                _speed = bn::min(target, _speed + SPEED_EASE_UP);
            }
            else if(_air == 0)
            {
                _speed = bn::max(target, _speed - SPEED_EASE_DOWN);
            }
        }

        void steer()
        {
            bool left = bn::keypad::left_held();
            bool right = bn::keypad::right_held();

#ifdef SLED_AUTOPILOT
            // Test builds only (make USERFLAGS=-DSLED_AUTOPILOT=1..3): see autopilot_target(). Like a person, the
            // bot reacts late: it steers for the target it chose AUTOPILOT_LAG frames ago.
            {
                _bot_targets[_frames % BOT_LAG_SLOTS] = autopilot_target();
                int lag = bn::min(AUTOPILOT_LAG, _time_frames);
                int target = _bot_targets[(_frames - lag + BOT_LAG_SLOTS) % BOT_LAG_SLOTS];
                bn::fixed ahead = _x + _vx * 8;     // where the slide takes us
                left = ahead > target + 2;
                right = ahead < target - 2;
            }
#endif
            bn::fixed grip = 1;

            if(_air > 0)
            {
                grip = grip / 3;    // hardly any steering in the air
            }

            if(left && ! right)
            {
                _vx -= (_vx > 0 ? STEER_COUNTER_ACCEL : STEER_ACCEL) * grip;
            }
            else if(right && ! left)
            {
                _vx += (_vx < 0 ? STEER_COUNTER_ACCEL : STEER_ACCEL) * grip;
            }
            else if(_air == 0)
            {
                _vx *= STEER_FRICTION;

                if(bn::abs(_vx) < bn::fixed(1) / 32)
                {
                    _vx = 0;
                }
            }

            _vx = bn::clamp(_vx, -STEER_MAX, STEER_MAX);
            _x += _vx;

            if(_x < -SLED_X_LIMIT)
            {
                _x = -SLED_X_LIMIT;
                _vx = 0;
            }
            else if(_x > SLED_X_LIMIT)
            {
                _x = SLED_X_LIMIT;
                _vx = 0;
            }

            if((left || right) && bn::abs(_vx) > 1 && _frames % 4 == 0 && _air == 0)
            {
                int side = _vx < 0 ? 1 : -1;
                spawn_puff(_x + side * 11, side);
            }
        }

        // Screen y of something at course distance d.
        bn::fixed screen_y(int d) const
        {
            return bn::fixed(SLED_Y) + (bn::fixed(d) - _travel);
        }

        void scroll_world()
        {
            _travel += _speed;
            _bg_y -= _speed * ZOOM;

            if(_bg_y < -256)
            {
                _bg_y += 256;
            }

            _bg.set_y(_bg_y);

            for(world_obj& o : _objects)
            {
                if(! o.active)
                {
                    continue;
                }

                const course_item& it = o.it;
                o.y = screen_y(it.d);

                if(o.y < DESPAWN_Y)
                {
                    o.a.reset();
                    o.b.reset();
                    o.active = false;
                    continue;
                }

                place_object(o, it);
            }

            for(track& t : _tracks)
            {
                if(! t.active)
                {
                    continue;
                }

                t.y -= _speed;

                if(t.y < -88)
                {
                    t.active = false;
                    t.sprite.set_visible(false);
                    continue;
                }

                t.sprite.set_y(draw_y(t.y));
            }

            for(puff& p : _puffs)
            {
                if(! p.active)
                {
                    continue;
                }

                ++p.age;

                if(p.age >= 18)
                {
                    p.active = false;
                    p.sprite.set_visible(false);
                    continue;
                }

                p.x += p.dx;
                p.y -= _speed - bn::fixed(1) / 4;
                p.sprite.set_position(draw_x(p.x), draw_y(p.y));
                p.sprite.set_tiles(bn::sprite_items::sled_puff.tiles_item(), p.age / 6);
            }

            _next_track -= _speed;
        }

        void place_object(world_obj& o, const course_item& it)
        {
            int z = depth_z(o.y.integer() + FOOT_OFFSET);

            switch(it.type)
            {
            case IT_GATE:
                // Two poles, gate_half to the left and right of the middle.
                o.a->set_position(draw_x(it.x - gate_half(it)), draw_y(o.y));
                o.b->set_position(draw_x(it.x + gate_half(it)), draw_y(o.y));
                break;
            case IT_LOG:
                o.a->set_position(draw_x(it.x - 16), draw_y(o.y));
                o.b->set_position(draw_x(it.x + 16), draw_y(o.y));
                break;
            case IT_FINISH:
                o.a->set_position(draw_x(-32), draw_y(o.y));
                o.b->set_position(draw_x(32), draw_y(o.y));
                z = Z_FRONT;
                break;
            case IT_RAMP:
                o.a->set_position(draw_x(it.x), draw_y(o.y));
                z = Z_BEHIND;   // you ride on top of it
                break;
            default:
                o.a->set_position(draw_x(it.x), draw_y(o.y));
                break;
            }

            o.a->set_z_order(z);

            if(o.b)
            {
                o.b->set_z_order(z);
            }
        }

        bn::sprite_ptr make_sprite(const bn::sprite_item& item, int frame)
        {
            bn::sprite_ptr sprite = item.create_sprite(0, 200, frame);
            sprite.set_bg_priority(SPRITE_PRIORITY);
            sprite.set_affine_mat(_zoom);
            return sprite;
        }

        void spawn_items()
        {
            int travel = _travel.integer();

            while(_next_item < _items.size() && _items[_next_item].d - travel <= SPAWN_AHEAD)
            {
                if(! spawn(_items[_next_item]))
                {
                    return;     // no free slot: try again next frame
                }

                ++_next_item;
            }

            while(true)
            {
                if(! _edge_waiting)
                {
                    if(! _edges.next(travel, SPAWN_AHEAD, _edge_item))
                    {
                        break;
                    }

                    _edge_waiting = true;
                }

                if(! spawn(_edge_item))
                {
                    break;
                }

                _edge_waiting = false;
            }
        }

        // Puts an item on screen. Returns false if all the object slots are in use.
        bool spawn(const course_item& it)
        {
            world_obj* slot = nullptr;

            for(world_obj& o : _objects)
            {
                if(! o.active)
                {
                    slot = &o;
                    break;
                }
            }

            if(! slot)
            {
#ifdef SB_DEV
                if(! _pool_warned)
                {
                    _pool_warned = true;     // once per run: the item waits a frame or more (it may pop in late)
                    SB_WARN("sled object pool full (", OBJECT_POOL, ") at ", _travel.integer(), _endless ? " endless" : "");
                }
#endif
                return false;
            }

            slot->it = it;
            slot->active = true;
            slot->checked = false;
            make_sprites(*slot);
            slot->y = screen_y(it.d);
            place_object(*slot, it);
            return true;
        }

        // The sprites of an item (when it comes on screen, and again after the how-to pages).
        void make_sprites(world_obj& o)
        {
            const course_item& it = o.it;

            switch(it.type)
            {
            case IT_GATE:
            {
                int frame = gate_golden(it) ? CF_GATE_GOLD : (it.variant & 1) ? CF_GATE_BLUE : CF_GATE_RED;
                o.a = make_sprite(bn::sprite_items::sled_course, frame);
                o.b = make_sprite(bn::sprite_items::sled_course, frame);
                break;
            }
            case IT_RAMP:
                o.a = make_sprite(bn::sprite_items::sled_ramp, 0);
                break;
            case IT_LOG:
                o.a = make_sprite(bn::sprite_items::sled_course, CF_LOG_L);
                o.b = make_sprite(bn::sprite_items::sled_course, CF_LOG_R);
                break;
            case IT_FINISH:
                o.a = make_sprite(bn::sprite_items::sled_banner, 0);
                o.b = make_sprite(bn::sprite_items::sled_banner, 1);
                break;
            default:
            {
                int look = obstacle_look(it.variant);
                o.a = make_sprite(bn::sprite_items::sled_obstacles, look);
                // (Affine sprites flip with their matrix, not set_horizontal_flip().)
                if(look != LOOK_SNOWMAN && (it.variant & 1))
                {
                    o.a->set_affine_mat(_zoom_flipped);
                }
                break;
            }
            }
        }

        void spawn_puff(bn::fixed x, int direction)
        {
            for(puff& p : _puffs)
            {
                if(! p.active)
                {
                    p.active = true;
                    p.x = x;
                    p.y = SLED_Y + 10;
                    p.dx = bn::fixed(direction) * (bn::fixed(1) / 2 + bn::fixed(sb::rand_range(0, 8)) / 16);
                    p.age = 0;
                    p.sprite.set_position(draw_x(p.x), draw_y(p.y));
                    p.sprite.set_tiles(bn::sprite_items::sled_puff.tiles_item(), 0);
                    p.sprite.set_z_order(Z_BEHIND);
                    p.sprite.set_visible(true);
                    return;
                }
            }
        }

        // A puff anywhere (the wipeout's landing).
        void spawn_puff_at(bn::fixed x, bn::fixed y, bn::fixed dx)
        {
            for(puff& p : _puffs)
            {
                if(! p.active)
                {
                    p.active = true;
                    p.x = x;
                    p.y = y;
                    p.dx = dx;
                    p.age = 0;
                    p.sprite.set_position(draw_x(p.x), draw_y(p.y));
                    p.sprite.set_tiles(bn::sprite_items::sled_puff.tiles_item(), 0);
                    p.sprite.set_z_order(Z_FX);
                    p.sprite.set_visible(true);
                    return;
                }
            }
        }

        void spawn_tracks()
        {
            if(_next_track > 0)
            {
                return;
            }

            _next_track += TRACK_STEP;

            if(_air > 0)
            {
                return;     // no tracks while flying
            }

            for(track& t : _tracks)
            {
                if(! t.active)
                {
                    t.active = true;
                    t.y = SLED_Y + 10;
                    bn::fixed slope = _speed > 0 ? _vx / _speed : bn::fixed(0);
                    int frame = slope < bn::fixed(-3) / 10 ? 1 : slope > bn::fixed(3) / 10 ? 2 : 0;
                    t.sprite.set_tiles(bn::sprite_items::sled_track.tiles_item(), frame);
                    t.sprite.set_position(draw_x(_x), draw_y(t.y));
                    t.sprite.set_visible(true);
                    return;
                }
            }
        }

        void popup(const bn::string_view& text, sb::text_color color)
        {
            _popup.set(0, -24, text, color, sb::align::CENTER);    // just below the sled (it rides at SLED_DRAW_Y)
            _popup_timer = 50;
        }

        void popup_points(const char* prefix, int points)
        {
            bn::string<24> text(prefix);
            text.append("+");
            text.append(sb::to_text(points));
            popup(text, sb::text_color::YELLOW);
        }

        // ----------------------------------------------------------------- riding
        void check_course()
        {
            if(_air > 0 && --_air == 0)
            {
                land();
            }

            int sl = (_x - sled_box.half_w).integer();
            int sr = (_x + sled_box.half_w).integer();
            int st = SLED_Y + sled_box.top;
            int sbottom = SLED_Y + sled_box.bottom;

            for(world_obj& o : _objects)
            {
                if(! o.active)
                {
                    continue;
                }

                const course_item& it = o.it;
                int oy = o.y.integer();

                switch(it.type)
                {
                case IT_GATE:
                    // Judged when the poles reach the sled.
                    if(! o.checked && oy <= SLED_Y + 6)
                    {
                        o.checked = true;
                        gate(bn::abs(_x - it.x) < gate_half(it) - GATE_MARGIN, gate_golden(it), it.x);

                        if(_wipe >= 0)
                        {
                            return;     // that miss was the last heart
                        }
                    }
                    break;

                case IT_RAMP:
                    if(! o.checked && oy <= SLED_Y + 8)
                    {
                        o.checked = true;

                        if(_air == 0 && _crash == 0 && bn::abs(_x - it.x) < RAMP_HALF)
                        {
                            take_off();
                        }
                    }
                    break;

                case IT_FINISH:
                    if(oy <= SLED_Y + 8)
                    {
                        finish();
                        return;
                    }
                    break;

                default:
                {
                    if(_air > 0 || _crash > 0)
                    {
                        break;  // flying over it, or still blinking after a crash
                    }

                    if(it.d == _crashed_d && it.x == _crashed_x)
                    {
                        break;  // the one you just hit: still sliding past it after the blink, it can't hit twice
                    }

                    const hitbox& box = it.type == IT_LOG ? log_box : obstacle_boxes[int(it.type)];
                    int ox = it.x;

                    if(ox + box.half_w >= sl && ox - box.half_w <= sr && oy + box.bottom >= st && oy + box.top <= sbottom)
                    {
                        _crashed_d = it.d;
                        _crashed_x = it.x;
                        crash(ox, oy + box.top, it.type, it.type == IT_LOG ? -1 : obstacle_look(it.variant));
                        return;
                    }
                    break;
                }
                }
            }
        }

        // A gate reached the sled: through it (between the poles) or past it. Endless scores it; a level has no
        // points (decision 0030): a gate just chimes and the golden one sparkles. In a level a MISSED gate costs a
        // heart (decision 0034: "Missed!", the hearts blink), except while you're still blinking from a crash
        // (you can't steer then). Endless never takes a heart for a gate: a miss there just scores nothing.
        void gate(bool passed, bool golden, [[maybe_unused]] int gx)
        {
            if(passed)
            {
                ++_gates_passed;

                if(golden)
                {
                    ++_golden_passed;
                    sb::sfx(bn::sound_items::sfx_pp_perfect);
                    show_fx(_x.integer(), SLED_Y - 6, 0);   // a big sparkle
                    SB_EV("sled golden gate ", _golden_passed, " at ", metres(), " m");

                    if(_endless)
                    {
                        // Every gate from here on is worth more, this one too (decision 0034).
                        _bonus += gate_value();
                        bn::string<24> text("Gates now +");
                        text.append(sb::to_text(gate_value()));
                        text.append("!");
                        popup(text, sb::text_color::YELLOW);
                        _popup_timer = 70;
                        SB_EV("sled gates now ", gate_value());
#ifdef SB_DEV
                        if(_golden_passed == 1)
                        {
                            SB_SHOT("sled_gates_now");
                        }
#endif
                    }
                }
                else
                {
                    sb::sfx(bn::sound_items::sfx_select);

                    if(_endless)
                    {
                        _bonus += gate_value();
                        popup_points("", gate_value());
                    }
                }

                return;
            }

            ++_gates_missed;
            sb::sfx(bn::sound_items::sfx_miss);

            if(_endless)
            {
                if(golden)
                {
                    popup("Missed the gold!", sb::text_color::RED);
                }

                return;
            }

            if(! MISSED_GATE_COSTS_HEART || _crash > 0)
            {
                SB_EV("sled gate missed (no heart: ", _crash > 0 ? "crash blink" : "off", ") at ", metres(), " m");
                return;
            }

            ++_crash_count;
            ++_miss_hearts;
            _heart_blink = HEART_BLINK_FRAMES;
            SB_EV("sled gate missed heart at ", metres(), " m x ", _x.integer(), " gate ", gx, " hearts lost ",
                  _crash_count);
            popup("Missed!", sb::text_color::RED);
#if defined(SB_DEV) && defined(SLED_TEST_MISS)
            SB_SHOT("sled_missed");
#endif

            if(_crash_count >= HEARTS)
            {
                wipeout();
            }
            else
            {
                update_hud();
            }
        }

        // Up the ramp: into the air, with a trick (never the same one twice in a row).
        void take_off()
        {
            _air = AIR_FRAMES;
            _speed = bn::max(_speed, LAUNCH_SPEED);    // (it doesn't slow down in the air)
            ++_jumps;
#if defined(SLED_TEST_TRICK)
            _trick = SLED_TEST_TRICK >= 0 && SLED_TEST_TRICK < TRICK_COUNT ? SLED_TEST_TRICK : (_jumps - 1) % TRICK_COUNT;
#else
            _trick = sb::rand_range(0, TRICK_COUNT - 2);

            if(_last_trick >= 0 && _trick >= _last_trick)
            {
                ++_trick;
            }
#endif
            _last_trick = _trick;
            _takeoff_frame = _frames;
            _tricking = true;
            _sled.set_affine_mat(_trick_mat);
            _rider.set_affine_mat(_trick_mat);
            SB_EV("sled jump ", _jumps, " trick ", TRICK_KEYS[_trick], " speed ", _speed, " at ", _travel.integer());
            sb::sfx(bn::sound_items::sfx_whoosh);
            // (Up together with your buddy in a calm stretch: "Together!" instead of the trick's name, decision 0067.)
            popup(_frames - _buddy_jump_frame <= TOGETHER_FRAMES ? "Together!" : TRICK_NAMES[_trick],
                  sb::text_color::YELLOW);
        }

        void land()
        {
            end_trick();
            _speed += RAMP_BONUS;
            sb::sfx(bn::sound_items::sfx_land);
            spawn_puff(_x - 10, -1);
            spawn_puff(_x + 10, 1);

            if(_endless)
            {
                // (A level: the trick is just for fun.) Beside your buddy in a calm stretch, both of you off your
                // ramps together: "Together!" (decision 0067).
                bool together = bn::abs(_buddy_jump_frame - _takeoff_frame) <= TOGETHER_FRAMES;
                int points = together ? TOGETHER_POINTS : JUMP_POINTS;
                _bonus += points;
                popup_points(together ? "Together! " : "", points);

                if(together)
                {
                    ++_together;
                    _buddy_jump_frame = -1000;
                    SB_EV("sled together ", _together, " at ", metres(), " m");
#ifdef SB_DEV
                    SB_SHOT("sled_calm_together_points");
#endif
                }
            }
        }

        // Back to the plain zoom (landed, or the run ended).
        void end_trick()
        {
            if(_tricking)
            {
                _tricking = false;
                _sled.set_affine_mat(_zoom);
                _rider.set_affine_mat(_zoom);
            }
        }

        void crash(int ox, int oy, [[maybe_unused]] int type, [[maybe_unused]] int look)
        {
            ++_crash_count;
            _heart_blink = HEART_BLINK_FRAMES;
            SB_EV("sled hit ", ITEM_NAMES[type], " look ", look >= 0 ? LOOK_NAMES[look] : "log", " speed ", _speed,
                  " at ", _travel.integer(), " crash ", _crash_count);
            sb::sfx(bn::sound_items::sfx_crash);
            _speed *= CRASH_SPEED_FACTOR;
            _vx = _x < ox ? -CRASH_BUMP : CRASH_BUMP;
            _crash = CRASH_FRAMES;
            show_fx(((_x.integer() + ox) / 2), (SLED_Y + 8 + oy) / 2, 2);
            popup("Crash!", sb::text_color::RED);

            for(int i = 0; i < 3; ++i)
            {
                spawn_puff(_x - 10 + i * 10, i - 1);
            }

            if(_crash_count >= HEARTS)
            {
                wipeout();
            }
        }

        // The run is over: the distance stops counting.
        void end_run(bool cleared, int coast)
        {
            _finished = true;
            _cleared = cleared;
            _final_travel = _base + _travel.integer();
            _coast = coast;
            _air = 0;
            end_trick();
            _popup.clear();
            _popup_timer = 0;
            _togo_label.clear();
            _pushers.clear();
            // Nothing blinks any more (Adam's round 5 review): the HUD isn't updated after this, so a heart lost just
            // above the finish line stayed drawn mid-blink, one heart too many, for the whole celebration (the
            // results box then said one fewer), and a crash just above it left the sled hidden mid-blink.
            _heart_blink = 0;
            _crash = 0;
            update_hud();
        }

        // The last heart: the run ends and the wipeout scene starts (wipe_step()).
        void wipeout()
        {
            end_run(false, 0);
            hide_hud();
            _wipe = 0;
            _wipe_x = _x;
            _wipe_side = _vx < 0 ? -1 : 1;      // (the crash pushed the sled away from what it hit)
            _wipe_cam = 0;
            clear_buddy();      // (skiing: the teachers or a calm buddy, if still there; one comes back to help)
            _calm.pending = false;
            SB_EV("sled wipeout at ", metres(), " m", _endless ? " endless" : "");

#if defined(SLED_BOT_LOOP) && defined(SLED_AUTOPILOT)
            _wipe = wipe_end();                 // test builds: the bots don't watch it
            return;
#endif
            sb::stop_music();

            // Grey: the hill and everything on it, but not the rider (its own palette) or the stamp.
            _grey_bg = _bg.palette();
            add_grey(_sled.palette());
            add_grey(_shadow.palette());        // gates, logs, ramps, the banner
            add_grey(_fx.palette());
            add_grey(_tracks[0].sprite.palette());
            add_grey(_puffs[0].sprite.palette());

            if(_side.person)
            {
                add_grey(_side.person->palette());     // the family member at the side
            }

            for(side_path& p : _paths)
            {
                if(p.in)
                {
                    add_grey(p.in->palette());          // the side paths (sled_course's palette: already in)
                }

                if(p.out)
                {
                    add_grey(p.out->palette());
                }
            }

            for(world_obj& o : _objects)
            {
                if(o.active && o.a && o.it.type < IT_GATE)
                {
                    add_grey(o.a->palette());   // the trees and rocks (if any are on screen)
                    break;
                }
            }

            _rider.set_affine_mat(_trick_mat);
            _tricking = false;
        }

        void add_grey(const bn::sprite_palette_ptr& palette)
        {
            for(const bn::sprite_palette_ptr& p : _greys)
            {
                if(p == palette)
                {
                    return;
                }
            }

            if(! _greys.full())
            {
                _greys.push_back(palette);
            }
        }

        // One frame of the wipeout scene. Slow motion: the hill drifts to a stop and the snow falls at a third of
        // its speed, the colours drain to grey, the rider tumbles off over WIPE_TUMBLE_FRAMES and lands sprawled
        // in the snow (arms and legs out: FRAME_CHEER on its side), then "WIPED OUT" stamps down (WIPE_STAMP) with
        // the sting. Returns true when it's over (the results box comes next).
        bool wipe_step()
        {
            int t = _wipe;
            int end = wipe_end();

            if(t >= end)
            {
                return true;
            }

            if(t >= WIPE_SKIP_FROM && bn::keypad::a_pressed())
            {
                t = t < WIPE_STAMP ? WIPE_STAMP : t >= WIPE_STAMP + 12 ? end - 1 : t;
            }

            _speed = _speed * bn::fixed(92) / 100;
            _wipe_cam += _speed;
            _vx = _vx * bn::fixed(9) / 10;
            _x = bn::clamp(_x + _vx, bn::fixed(-SLED_X_LIMIT), bn::fixed(SLED_X_LIMIT));
            scroll_world();
            spawn_items();
            place_paths();
            place_side();       // (standing still: it's slow motion)
            update_fx();

            if(t % 3 == 0)
            {
                _snow.update(0, -_speed / 2 * ZOOM);
            }

            // The colours drain away.
            bn::fixed grey = bn::min(bn::fixed(1), bn::fixed(t) / WIPE_GREY_FRAMES);

            for(bn::sprite_palette_ptr& palette : _greys)
            {
                palette.set_grayscale_intensity(grey);
            }

            if(_grey_bg)
            {
                _grey_bg->set_grayscale_intensity(grey);
            }

            wipe_place_riders(t);

            // (The crash sound and star at t 0 come from crash().)
            if(t == WIPE_TUMBLE_FRAMES)
            {
                sb::sfx(bn::sound_items::sfx_land);
                bn::fixed ry = SLED_Y + WIPE_THROW + 8 - _wipe_cam;

                for(int i = 0; i < 3; ++i)
                {
                    spawn_puff_at(_wipe_x + _wipe_side * WIPE_SIDE - 10 + i * 10, ry, bn::fixed(i - 1) / 2);
                }
            }

            wipe_stamp(t);

#ifdef SB_DEV
            if(t == 20)
            {
                SB_SHOT("sled_wipeout_slowmo");
            }
            else if(t == 46)
            {
                SB_SHOT("sled_wipeout_tumble");
            }
            else if(t == WIPE_STAMP - 6)
            {
                SB_SHOT("sled_wipeout_landed");
            }
            else if(t == WIPE_STAMP + 30)
            {
                SB_SHOT("sled_wipeout_stamp");
            }
#endif

            _wipe = t + 1;
            return false;
        }

        // When the wipeout scene ends (the results box): later on skis, for the help-up (decision 0067).
        int wipe_end() const
        {
            return _ski ? WIPE_SKI_END : WIPE_END;
        }

        // The sled where it stopped, and the rider flying off it (or lying in the snow).
        void wipe_place_riders(int t)
        {
            constexpr int T = WIPE_TUMBLE_FRAMES;
            int k = bn::min(t, T);
            bn::fixed p = bn::fixed(k) / T;
            bn::fixed ease = 1 - (1 - p) * (1 - p);
            bn::fixed lift = bn::fixed(34) * 4 * p * (1 - p);
            bn::fixed forward = WIPE_THROW * ease;
            bn::fixed side = WIPE_SIDE * ease * _wipe_side;
            int angle = (ease * 450).integer();    // a turn and a quarter: it ends lying on its side

            if(t > T)
            {
                int b = t - T;                      // a little bounce as it lands

                if(b < 12)
                {
                    lift = bn::fixed(3 * b * (12 - b)) / 36;
                }

                angle = 450;
            }

            angle %= 360;

            if(_wipe_side > 0)
            {
                angle = (360 - angle) % 360;        // (Butano turns counter-clockwise: tumble the way it flies)
            }

            if(_ski)
            {
                wipe_place_skier(t, side, lift, forward, angle);
                return;
            }

            int rider_frame = t >= T ? sb::FRAME_CHEER : sb::FRAME_SIT;

            if(rider_frame != _rider_frame)
            {
                _rider_frame = rider_frame;
                _rider.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), rider_frame);
            }

            _trick_mat.set_scale(ZOOM);
            _trick_mat.set_horizontal_flip(false);
            _trick_mat.set_vertical_flip(false);
            _trick_mat.set_rotation_angle(angle);
            bn::fixed ground = SLED_Y + forward - _wipe_cam;
            _rider.set_position(draw_x(_wipe_x + side), draw_y(ground + RIDER_DY + 6 - lift));
            _rider.set_z_order(Z_FX);
            _rider.set_visible(true);
            _shadow.set_visible(t < T + 4);
            _shadow.set_position(draw_x(_wipe_x + side), draw_y(ground + 10));
            _sled.set_tiles(bn::sprite_items::sled_sled.tiles_item(), _wipe_side > 0 ? 2 : 1);
            _sled.set_position(draw_x(_x), draw_y(SLED_Y - _wipe_cam));
            _sled.set_z_order(Z_SLED);
            _sled.set_visible(true);
        }

        // "WIPED OUT": three 64x32 pieces under one affine matrix, slammed down from twice the size with a little
        // overshoot, then a shudder.
        void wipe_stamp(int t)
        {
            constexpr int STAMP_Y = -26;        // between the sled (top) and where the rider lands
            int ts = t - WIPE_STAMP;

            if(ts < 0)
            {
                return;
            }

            if(_stamp.empty())
            {
                _stamp_mat = bn::sprite_affine_mat_ptr::create();
                sb::sfx(bn::sound_items::sfx_wipeout);
                SB_EV("sled wiped out stamp");

                for(int i = 0; i < 3; ++i)
                {
                    bn::sprite_ptr sprite = bn::sprite_items::sled_wipeout.create_sprite(0, STAMP_Y, i);
                    sprite.set_bg_priority(1);  // over the hill (and the rider)
                    sprite.set_z_order(0);
                    sprite.set_affine_mat(*_stamp_mat);
                    sprite.set_double_size_mode(bn::sprite_double_size_mode::ENABLED);
                    _stamp.push_back(sprite);
                }
            }

            bn::fixed scale = 1;

            if(ts < 6)
            {
                scale = 2 - bn::fixed(11) * ts / 60;               // 2.0 down to 1.08 ...
            }
            else if(ts < 9)
            {
                scale = bn::fixed(9) / 10 + bn::fixed(ts - 6) / 30;    // ... a squash at 0.9, back to 1
            }

            int shake = ts >= 6 && ts < 18 ? ((ts % 2) ? 1 : -1) * (18 - ts) / 4 : 0;
            // On skis it then slides up to the top, out of the way of the help-up (decision 0067).
            int lift = _ski ? bn::clamp(t - WIPE_STAMP_LIFT, 0, 16) * 2 : 0;
            _stamp_mat->set_scale(scale);

            for(int i = 0; i < _stamp.size(); ++i)
            {
                _stamp[i].set_position(bn::fixed(i - 1) * 64 * scale + shake, STAMP_Y + shake / 2 - lift);
            }
        }

        // Over the finish line: the level is cleared. The rider cheers and sparkles burst from the banner.
        void finish()
        {
            end_run(true, CHEER_FRAMES);
            SB_EV("sled finish line hud hearts ", _shown_lives, " left ", HEARTS - _crash_count);
            SB_CHECK(_shown_lives == HEARTS - _crash_count, "sled finish_hearts hud ", _shown_lives, " left ",
                     HEARTS - _crash_count);
            _cheer = true;
            _crowd_waiting = true;      // the family comes as soon as there's room (update_crowd())
            sb::sfx(bn::sound_items::sfx_record);
            show_fx(_x.integer(), SLED_Y - 4, 0);
            _count_label.set(0, 8, "Finish!", sb::text_color::YELLOW, sb::align::CENTER);

            for(int i = 0; i < _sparks.size(); ++i)
            {
                spark& s = _sparks[i];
                s.sprite = make_sprite(bn::sprite_items::sled_fx, i % 2);
                s.sprite->set_z_order(Z_FX);
                s.x = -50 + i * 20;
                s.y = SLED_Y + 6;
                s.dx = bn::fixed(i * 2 - 5) / 8;
                s.dy = -bn::fixed(3) / 2 - bn::fixed(i % 3) / 4;
                s.age = 0;
                s.sprite->set_position(draw_x(s.x), draw_y(s.y));
            }

#if defined(SB_DEV) && defined(SLED_TEST_FINISH)
            SB_SHOT("sled_finish");
#endif
        }

        // ---- The family (decision 0034)
        bn::sprite_ptr family_sprite(int character, bn::fixed x, bn::fixed d, int frame)
        {
            const bn::sprite_item& item = sb::character_sprite(character);
            bn::sprite_ptr sprite = item.create_sprite(draw_x(x), draw_y(SLED_Y + d - _travel), frame);
            sprite.set_bg_priority(SPRITE_PRIORITY);
            sprite.set_affine_mat(_zoom);
            return sprite;
        }

        void set_family_frame(family_member& m, int frame, bool flipped)
        {
            if(frame != m.frame)
            {
                m.frame = frame;
                m.sprite.set_tiles(sb::character_sprite(m.character).tiles_item(), frame);
            }

            if(flipped != m.flipped)
            {
                m.flipped = flipped;    // (affine sprites flip with their matrix)
                m.sprite.set_affine_mat(flipped ? _zoom_flipped : _zoom);
            }
        }

        void place_family(family_member& m, int z, int hop = 0)
        {
            m.sprite.set_position(draw_x(m.x), draw_y(SLED_Y + m.d - _travel - hop));
            m.sprite.set_z_order(z);
        }

        // The countdown starts: the player's sibling(s) stand right behind the sled, hands on it.
        void start_pushers()
        {
            _push_t = -1;
            int count = make_pushers();
            SB_EV("sled push ", sb::character_name(_pushers[0].character), count > 1 ? " and " : "",
                  count > 1 ? sb::character_name(_pushers[1].character) : "", count > 2 ? " and " : "",
                  count > 2 ? sb::character_name(_pushers[2].character) : "");
            (void) count;
        }

        // The pushers' sprites (also again after the how-to pages). Returns how many.
        int make_pushers()
        {
            int who[MAX_PUSHERS];
            int count = family_pushers(sb::player_character(), who);

            for(int i = 0; i < count; ++i)
            {
                _pushers.push_back(family_member(family_sprite(who[i], _x, _travel - PUSH_BEHIND, sb::FRAME_DOWN),
                                                 who[i], _x, _x, _travel - PUSH_BEHIND, 0));
            }

            return count;
        }

        // The pushers: still behind the sled for the countdown, running with it for PUSH_FRAMES after "GO!", then
        // they let go and stay put, waving, as the hill carries them off the top of the screen (then they're gone).
        void update_pushers()
        {
            if(_ski)
            {
                // Skiing: no push (you pole off: PUSH_ACCEL still gets you going); Cherry leads instead.
                update_teacher();

                if(_push_t >= 0 && _push_t < PUSH_FRAMES)
                {
                    ++_push_t;
                }

                return;
            }

            if(_pushers.empty())
            {
                return;
            }

            bool pushing = _push_t < PUSH_FRAMES;
            place_pushers();
#ifdef SB_DEV
            if(_push_t == 12)
            {
                SB_SHOT("sled_push");
            }
#endif

            if(_push_t >= 0)
            {
                ++_push_t;
            }

            if(! pushing && SLED_Y + _pushers[0].d - _travel < DESPAWN_Y - 8)
            {
                _pushers.clear();       // off the top of the screen
            }
        }

        void place_pushers()
        {
            bool pushing = _push_t < PUSH_FRAMES;

            for(int i = 0; i < _pushers.size(); ++i)
            {
                family_member& m = _pushers[i];
                int frame;

                if(pushing)
                {
                    // (Beside the sled's back corners, so you see all of them: one on the left, two one each side,
                    // a third in the middle behind the rider, decision 0063.)
                    m.x = i == 2 ? _x : _pushers.size() == 1 || i == 0 ? _x - PUSH_SPREAD : _x + PUSH_SPREAD;
                    m.d = _travel - (i == 2 ? PUSH_BEHIND_MIDDLE : PUSH_BEHIND);
                    frame = _push_t < 0 ? sb::FRAME_DOWN :
                            (_push_t / 5) % 2 ? sb::FRAME_DOWN_WALK_A : sb::FRAME_DOWN_WALK_B;
                }
                else
                {
                    frame = ((_push_t + i * 7) / 9) % 2 ? sb::FRAME_CHEER : sb::FRAME_DOWN;
                }

                set_family_frame(m, frame, false);
                place_family(m, Z_BEHIND);
            }
        }

        // ---- Skiing (Endless, decision 0065)
        // The rider's look for the run: the ski sheet (Endless) or the sitting character on the sled (a level).
        void set_ski(bool ski)
        {
            _ski = ski;
            clear_buddy();
            int player = sb::player_character();

            if(ski)
            {
                _rider.set_item(ski_sheet(player), SKI_STRAIGHT);
                _rider_frame = SKI_STRAIGHT;
                make_skis();
            }
            else
            {
                _rider.set_item(sb::character_sprite(player), sb::FRAME_SIT);
                _rider_frame = sb::FRAME_SIT;
                _skis.reset();
            }

            // Skiing, the (hidden) sled takes the course's art, so it holds no palette of its own (sled_course's is in
            // use anyway): one more free for Cherry's three teachers (decision 0067).
            if(ski)
            {
                _sled.set_item(bn::sprite_items::sled_course, CF_SHADOW);
            }
            else
            {
                _sled.set_item(bn::sprite_items::sled_sled, 0);
            }

            _sled.set_visible(! ski);
            SB_EV("sled rider ", ski ? "skis" : "sleds", " as ", sb::character_name(player),
                  sb::progress::santa_hat_on(player) ? " hat" : "");
        }

        // The skier: straight (bobbing), carving left or right with the slide, poling off after "GO!", in the air
        // (jump; arms up for "No hands!") with the trick's matrix, blinking after a crash. No sled.
        void place_skier()
        {
            int frame;
            int lift = 0;

            if(_air > 0)
            {
                int t = AIR_FRAMES - _air;
                lift = AIR_HEIGHT * 4 * t * _air / (AIR_FRAMES * AIR_FRAMES);
                bn::fixed dx, dy;
                bool cheer;
                trick_pose(_trick_mat, _trick, t, dx, dy, cheer);
                frame = cheer ? SKI_TRICK : SKI_JUMP;
#if defined(SB_DEV) && defined(SLED_TEST_TRICK)
                if(t == AIR_FRAMES / 2)
                {
                    BN_LOG("SHOT sled_trick_", TRICK_KEYS[_trick]);
                }
#endif
            }
            else if(_vx < -LEAN_THRESHOLD)
            {
                frame = SKI_TURN_LEFT;
            }
            else if(_vx > LEAN_THRESHOLD)
            {
                frame = SKI_TURN_RIGHT;
            }
            else if(_push_t >= 0 && _push_t < PUSH_FRAMES)
            {
                frame = (_push_t / 6) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;     // poling off
            }
            else if(_countdown > 0 || _speed == 0)
            {
                frame = SKI_STRAIGHT;
            }
            else
            {
                frame = (_frames / 10) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;
            }

            if(frame != _rider_frame)
            {
                _rider_frame = frame;
                _rider.set_tiles(ski_sheet(sb::player_character()).tiles_item(), frame);
            }

            _shadow.set_visible(_air > 0);
            _shadow.set_position(draw_x(_x), draw_y(SLED_Y + 8));
            bool visible = _crash == 0 || (_crash / 4) % 2 == 0;
            _rider.set_position(draw_x(_x), draw_y(SLED_Y + SKI_DY - lift));
            _rider.set_z_order(Z_RIDER);
            _sled.set_visible(false);
            _rider.set_visible(visible);
            place_skis(_skis, _air > 0 ? -1 : frame, sb::player_character(), _x, SLED_Y + SKI_DY, Z_SLED, visible);
        }

        // The long skis under a skier (ski_skis); `frame` is the skier's (no skis sprite for some: skis_frame_for()).
        void place_skis(bn::optional<bn::sprite_ptr>& skis, int frame, int character, bn::fixed x, bn::fixed y, int z,
                        bool visible)
        {
            if(! skis)
            {
                return;
            }

            int f = frame < 0 ? -1 : skis_frame_for(frame, character);

            if(f < 0 || ! visible)
            {
                skis->set_visible(false);
                return;
            }

            skis->set_tiles(bn::sprite_items::ski_skis.tiles_item(), f);
            skis->set_position(draw_x(x), draw_y(y + SKIS_DY));
            skis->set_z_order(z);
            skis->set_visible(true);
        }

        static bn::sprite_ptr make_skis_sprite(const bn::sprite_affine_mat_ptr& zoom)
        {
            bn::sprite_ptr sprite = bn::sprite_items::ski_skis.create_sprite(0, 0, 0);
            sprite.set_bg_priority(SPRITE_PRIORITY);
            sprite.set_affine_mat(zoom);
            sprite.set_visible(false);
            return sprite;
        }

        void make_skis()
        {
            if(! _skis)
            {
                _skis = make_skis_sprite(_zoom);
            }
        }

        // ---- Depth (decision 0067)
        // A thing on the hill with its foot at course y `foot`: in front of you or behind you, and with a buddy further
        // up or down the hill than you, in front of her or behind her too.
        int depth_z(int foot) const
        {
            int a = _depth_line;
            int b = _buddy_line;

            if(b == DEPTH_NONE || bn::abs(b - a) <= DEPTH_SAME)
            {
                return foot > a ? Z_FRONT : Z_BEHIND;
            }

            if(b < a)
            {
                return foot > a ? Z_FRONT : foot > b ? Z_BEHIND : Z_FAR;
            }

            return foot > b ? Z_NEAR : foot > a ? Z_FRONT : Z_BEHIND;
        }

        // A buddy with her foot at course y `foot`: her z and her skis' (beside you: like yours).
        void buddy_z(int foot, int& body, int& skis) const
        {
            if(bn::abs(foot - _depth_line) <= DEPTH_SAME)
            {
                body = Z_RIDER;
                skis = Z_SLED;
            }
            else if(foot < _depth_line)
            {
                body = Z_FAR_BUDDY;
                skis = Z_FAR_SKIS;
            }
            else
            {
                body = Z_NEAR_BUDDY;
                skis = Z_NEAR_SKIS;
            }
        }

        // ---- The ski buddies (decisions 0065 and 0067)
        // Who skis beside you in the next calm stretch: Cherry, or (for Cherry) Charly, Billy and Bo in turn.
        int calm_buddy_character() const
        {
            if(sb::player_character() != sb::chr::CHERRY)
            {
                return sb::chr::CHERRY;
            }

            return CHERRY_SKI_BUDDIES[_calm_count % CHERRY_SKI_BUDDY_COUNT];
        }

        // Who helps you up at a wipeout: Cherry, or (for Cherry) the last one who skied beside her (Charly before any).
        int helper_character() const
        {
            if(sb::player_character() != sb::chr::CHERRY)
            {
                return sb::chr::CHERRY;
            }

            return _calm_count > 0 ? CHERRY_SKI_BUDDIES[(_calm_count - 1) % CHERRY_SKI_BUDDY_COUNT] : sb::chr::CHARLY;
        }

        // Skiing with you (Cherry always, unless you're her; else whoever is out with you now): not at the side too.
        bool skiing_with_you(int character) const
        {
            if(! _ski)
            {
                return false;
            }

            if(sb::player_character() != sb::chr::CHERRY && character == sb::chr::CHERRY)
            {
                return true;
            }

            for(const ski_buddy& b : _buddies)
            {
                if(b.character == character)
                {
                    return true;
                }
            }

            return false;
        }

        void make_buddy_sprites(ski_buddy& b)
        {
            b.body = ski_sheet(b.character).create_sprite(0, 0, b.frame);
            b.body->set_bg_priority(SPRITE_PRIORITY);
            b.body->set_affine_mat(_zoom);
            b.shown = b.frame;
            b.mat = 0;
            b.skis = make_skis_sprite(_zoom);
        }

        ski_buddy& add_buddy(int character, int frame)
        {
            ski_buddy b;
            b.character = character;
            b.frame = frame;
            _buddies.push_back(b);
            make_buddy_sprites(_buddies.back());
            return _buddies.back();
        }

        // A buddy at course x b.x with her middle at course y `y` (on the screen), `lift` up in the air (the trick's
        // matrix, no skis sprite), mirrored or not. The first buddy's foot is the depth line (depth_z()).
        void place_buddy_at(ski_buddy& b, bn::fixed y, bool flip, int lift = 0, bool air = false)
        {
            if(! b.body)
            {
                return;
            }

            if(b.frame != b.shown)
            {
                b.shown = b.frame;
                b.body->set_tiles(ski_sheet(b.character).tiles_item(), b.frame);
            }

            int mat = air ? 2 : flip ? 1 : 0;

            if(mat != b.mat)
            {
                b.mat = mat;
                b.body->set_affine_mat(mat == 2 ? *_buddy_mat : mat == 1 ? _zoom_flipped : _zoom);
            }

            int foot = (y - SKI_DY).integer() + SLED_FOOT_OFFSET;
            int body_z, skis_z;
            buddy_z(foot, body_z, skis_z);

            if(&b == &_buddies[0])
            {
                _buddy_line = foot;
            }

            b.body->set_position(draw_x(b.x), draw_y(y - lift));
            b.body->set_z_order(body_z);
            b.body->set_visible(true);
            place_skis(b.skis, air ? -1 : b.frame, b.character, b.x, y, skis_z, true);
        }

        // The buddies on the hill as they are (after the how-to pages).
        void place_buddies()
        {
            for(ski_buddy& b : _buddies)
            {
                place_buddy_at(b, SLED_Y + SKI_DY + b.d - _travel, false, 0, false);
            }
        }

        void clear_buddy()
        {
            _buddies.clear();
            _buddy_shadow.reset();
            _buddy_phase = BUDDY_NONE;
            _buddy_t = 0;
            _buddy_air = 0;
            _buddy_line = DEPTH_NONE;
        }

        // The teachers (start), the calm buddy (riding), not the help-up.
        bool buddies_riding() const
        {
            return _buddy_phase != BUDDY_NONE && _buddy_phase != BUDDY_WIPE;
        }

        // ---- The help-up at a ski wipeout (decision 0067)
        // The wipeout on skis: tumbling (the crash frame, turning), then sprawled in the snow (head to the left, or to
        // the right when thrown left; not turned). Your buddy skis in, holds out a hand, you sit up (SKI_SIT, the hand
        // up to hers) and stand (SKI_STOP, on your skis again).
        void wipe_place_skier(int t, bn::fixed side, bn::fixed lift, bn::fixed forward, int angle)
        {
            bool landed = t >= WIPE_TUMBLE_FRAMES;
            int frame = ! landed ? SKI_CRASH : t < WIPE_HELP_SIT ? SKI_SPRAWL : t < WIPE_HELP_UP ? SKI_SIT : SKI_STOP;

            if(frame != _rider_frame)
            {
                _rider_frame = frame;
                _rider.set_tiles(ski_sheet(sb::player_character()).tiles_item(), frame);
            }

            // The sprawl lies head to the left (flipped when thrown left); sitting up, the hand goes up towards her
            // (she's on the middle's side: the frame's hand is on the right, so flipped when thrown right).
            bool flip = frame == SKI_SPRAWL ? _wipe_side < 0 : frame == SKI_SIT ? _wipe_side > 0 : false;
            _trick_mat.set_scale(ZOOM);
            _trick_mat.set_vertical_flip(false);
            _trick_mat.set_horizontal_flip(landed && flip);
            _trick_mat.set_rotation_angle(landed ? 0 : angle);
            bn::fixed ground = SLED_Y + forward - _wipe_cam;
            bn::fixed x = _wipe_x + side;
            bn::fixed y = ground + SKI_DY + 4 - lift;
            _depth_line = (ground + 4).integer() + SLED_FOOT_OFFSET;
            _rider.set_position(draw_x(x), draw_y(y));
            _rider.set_z_order(landed ? Z_RIDER : Z_FX);     // (flying: over everything; down: sorted like the hill)
            _rider.set_visible(true);
            _shadow.set_visible(t < WIPE_TUMBLE_FRAMES + 4);
            _shadow.set_position(draw_x(x), draw_y(ground + 10));
            _sled.set_visible(false);

            // The crash, sprawl and sit frames draw their own skis; standing, the long skis are back under you.
            place_skis(_skis, frame == SKI_STOP ? SKI_STOP : -1, sb::player_character(), x, y, Z_SLED, true);
            wipe_place_helper(t);
        }

        // Your buddy (Cherry; for Cherry, whoever skied with her last, or Charly) skis down from above the screen in
        // easy swings that die away as she slows, stops in a snowplough beside you (on the middle's side), holds out
        // her hand, pulls you up and waves. The results box comes next as usual.
        void wipe_place_helper(int t)
        {
            if(t < WIPE_HELP_FROM)
            {
                return;
            }

            bn::fixed rx = _wipe_x + WIPE_SIDE * _wipe_side;        // where you lie
            bn::fixed ry = SLED_Y + WIPE_THROW - _wipe_cam;
            bn::fixed tx = rx - _wipe_side * WIPE_HELP_SIDE;        // where she stops
            bn::fixed ty = ry + WIPE_HELP_BELOW;
            bool first = _buddies.empty();

            if(first)
            {
                clear_buddy();
                add_buddy(helper_character(), _wipe_side > 0 ? SKI_TURN_RIGHT : SKI_TURN_LEFT);
                _buddy_phase = BUDDY_WIPE;
                SB_EV("sled ski ", sb::character_name(_buddies[0].character), " skis in to help you up");
            }

            ski_buddy& b = _buddies[0];
            constexpr int K = WIPE_HELP_ARRIVE - WIPE_HELP_FROM;
            int k = bn::min(t, WIPE_HELP_ARRIVE) - WIPE_HELP_FROM;
            bn::fixed p = bn::fixed(k) / K;
            bn::fixed ease = 1 - (1 - p) * (1 - p);
            bn::fixed sx = tx - _wipe_side * 36;                    // from up the hill, nearer the middle ...
            bn::fixed sy = ty - 150;                                // ... above the top of the screen
            bn::fixed swing = bn::fixed(14) * bn::degrees_lut_sin((k * 6) % 360) * (1 - p);
            bn::fixed before = b.x;
            b.x = sx + (tx - sx) * ease + swing;
            b.d = sy + (ty - sy) * ease;
            bn::fixed vx = first ? bn::fixed(0) : b.x - before;
            bool flip = false;

            if(t < WIPE_HELP_ARRIVE - 8)
            {
                b.frame = vx < -bn::fixed(1) / 2 ? SKI_TURN_LEFT : vx > bn::fixed(1) / 2 ? SKI_TURN_RIGHT :
                          (t / 8) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;
            }
            else if(t < WIPE_HELP_REACH)
            {
                b.frame = SKI_STOP;
            }
            else if(t < WIPE_HELP_UP + 6)
            {
                b.frame = SKI_REACH;            // (the frame reaches right: you're on her left when thrown left)
                flip = _wipe_side < 0;
            }
            else
            {
                b.frame = ((t - WIPE_HELP_UP) / 9) % 2 ? SKI_WAVE_B : SKI_WAVE_A;
            }

            place_buddy_at(b, b.d + SKI_DY, flip);
#ifdef SB_DEV
            if(t == WIPE_HELP_FROM + 34)
            {
                SB_SHOT("sled_ski_helper_coming");
            }
            else if(t == WIPE_HELP_ARRIVE + 4)
            {
                SB_SHOT("sled_ski_helper");
            }
            else if(t == WIPE_HELP_SIT + 8)
            {
                SB_SHOT("sled_ski_helper_pull");
            }
            else if(t == WIPE_HELP_UP + 14)
            {
                SB_SHOT("sled_ski_helper_up");
            }
#endif
        }

        // ---- The teachers at the start (decision 0065; Cherry's three, decision 0067)
        // The countdown starts (skiing): Cherry waits just down the hill in a snowplough. Playing as Cherry, Charly waits
        // there with Billy and Bo either side of him, a little further up (a V).
        void start_teacher()
        {
            clear_buddy();
            _push_t = -1;
#ifdef SLED_TEST_CALM
            SB_EV("sled ski teacher none: test calm");
            return;
#endif
            bool cherry = sb::player_character() == sb::chr::CHERRY;
            int count = cherry ? CHERRY_SKI_BUDDY_COUNT : 1;
            _buddy_phase = BUDDY_WAIT;
            _lead_x = 0;
            _lead_d = _travel + TEACH_AHEAD + (cherry ? TEACH_FRONT_EXTRA : 0);

            for(int i = 0; i < count; ++i)
            {
                ski_buddy& b = add_buddy(cherry ? CHERRY_SKI_BUDDIES[i] : sb::chr::CHERRY, SKI_STOP);
                b.form_x = i == 0 ? 0 : i == 1 ? -TEACH_WING_X : TEACH_WING_X;
                b.form_d = i == 0 ? 0 : -TEACH_WING_BACK;
                b.x = _lead_x + b.form_x;
                b.d = _lead_d + b.form_d;
            }

            place_buddies();
            SB_EV(cherry ? "sled ski teachers Charly Billy Bo" : "sled ski teacher Cherry");
        }

        // After "GO!" they lead in easy swings for TEACH_LEAD frames, a little faster than you, then each turns off to
        // a side (the front one away from you, the wings to their own sides), slows to a stop and waves as you go by
        // (the hill carries them off the top).
        void update_teacher()
        {
            int count = _buddies.size();

            switch(_buddy_phase)
            {
            case BUDDY_WAIT:
                _lead_d = _travel + TEACH_AHEAD + (count > 1 ? TEACH_FRONT_EXTRA : 0);

                for(ski_buddy& b : _buddies)
                {
                    b.x = _lead_x + b.form_x;
                    b.d = _lead_d + b.form_d;
                }

                if(_push_t >= 0)
                {
                    _buddy_phase = BUDDY_LEAD;
                    _buddy_t = 0;
                }
                break;
            case BUDDY_LEAD:
            {
                ++_buddy_t;
                _lead_d += _speed + bn::fixed(1) / 8;
                int a = (_buddy_t * 4) % 360;
                _lead_x = TEACH_WEAVE * bn::degrees_lut_sin(a);
                bn::fixed c = bn::degrees_lut_cos(a);

                for(int i = 0; i < count; ++i)
                {
                    ski_buddy& b = _buddies[i];
                    b.x = _lead_x + b.form_x;
                    b.d = _lead_d + b.form_d;
                    b.frame = c > bn::fixed(1) / 2 ? SKI_TURN_RIGHT : c < -bn::fixed(1) / 2 ? SKI_TURN_LEFT :
                              ((_buddy_t + i * 5) / 10) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;
                }
#ifdef SB_DEV
                if(_buddy_t == TEACH_LEAD / 2)
                {
                    SB_SHOT("sled_ski_teacher");
                }
#endif

                if(_buddy_t >= TEACH_LEAD)
                {
                    _buddy_phase = BUDDY_PEEL;
                    _buddy_t = 0;
                    int away = _x > 0 ? -1 : 1;

                    for(int i = 0; i < count; ++i)
                    {
                        ski_buddy& b = _buddies[i];
                        b.side = i == 0 ? away : b.form_x < 0 ? -1 : 1;
                        b.stop_x = count > 1 && i == 0 ? TEACH_SIDE_X - 26 : TEACH_SIDE_X;
                    }

                    SB_EV("sled ski teacher peels off ", away > 0 ? "right" : "left", " at ", _travel.integer());
                }
                break;
            }
            case BUDDY_PEEL:
            {
                ++_buddy_t;
                int k = bn::min(_buddy_t, TEACH_PEEL_FRAMES);
                bool gone = true;

                for(int i = 0; i < count; ++i)
                {
                    ski_buddy& b = _buddies[i];
                    b.d += _speed * (TEACH_PEEL_FRAMES - k) / TEACH_PEEL_FRAMES;
                    b.x = approach(b.x, b.side * b.stop_x, 2);
                    b.frame = _buddy_t < 16 ? (b.side > 0 ? SKI_TURN_RIGHT : SKI_TURN_LEFT) :
                              ((_buddy_t + i * 4) / 8) % 2 ? SKI_WAVE_B : SKI_WAVE_A;

                    if(SLED_Y + b.d - _travel >= DESPAWN_Y - 16)
                    {
                        gone = false;
                    }
                }
#ifdef SB_DEV
                if(_buddy_t == 30)
                {
                    SB_SHOT("sled_ski_wave");
                }
#endif

                if(gone)
                {
                    SB_EV("sled ski teacher gone at ", _travel.integer());
                    clear_buddy();
                    return;
                }
                break;
            }
            default:
                return;
            }

            place_buddies();
        }

        // ---- Calm stretches (ski Endless, decision 0067; laid out by hill_section(): SEC_CALM)
        // When you reach a calm stretch's path, your buddy comes down it (at your height on the hill, so she slides in
        // from the edge as the path goes by), skis beside you on her side of the hill, takes her ramp when you get to
        // yours (with a trick), and near the end heads out along the path at the bottom.
        void update_calm()
        {
            int travel = _travel.integer();
#ifdef SB_DEV
            if(_calm.pending && travel >= _calm.top - 90 && travel - _speed.integer() - 1 < _calm.top - 90)
            {
                SB_SHOT("sled_calm_opening");      // the path coming up the screen, before she comes
            }
#endif

            if(_calm.pending && travel >= _calm.top)
            {
                if(_buddy_phase == BUDDY_NONE && travel <= _calm.top + PATH_LEN / 2)
                {
                    start_calm();
                }
                else if(travel > _calm.top + PATH_LEN / 2)
                {
                    _calm.pending = false;      // (the teachers are still out: can't happen with CALM_FIRST)
                    SB_EV("sled calm skipped at ", _base + travel);
                }
            }

            if(_buddy_phase < BUDDY_CALM_IN || _buddy_phase > BUDDY_CALM_OUT || _buddies.empty())
            {
                return;
            }

            ski_buddy& b = _buddies[0];
            const calm_plan& c = _calm_now;
            int s = c.side;
            ++_buddy_t;
            b.d = _travel;                      // (beside you on the hill: she keeps your speed)
            bn::fixed before = b.x;

            switch(_buddy_phase)
            {
            case BUDDY_CALM_IN:
                b.x = path_in_x(s, c.top, b.d);
#ifdef SB_DEV
                if(_buddy_t == 26)
                {
                    SB_SHOT("sled_calm_path_in");
                }
#endif

                if(b.d >= c.top + PATH_LEN)
                {
                    _buddy_phase = BUDDY_CALM_ALONG;
                    _buddy_t = 0;
                }
                break;
            case BUDDY_CALM_ALONG:
            {
                // Beside you if she can, always on her side of the hill (the obstacles are on the other); lined up
                // with her ramp as it comes.
                bn::fixed target = _x + s * CALM_BESIDE;
                target = s > 0 ? bn::clamp(target, bn::fixed(CALM_LANE_MIN), bn::fixed(SLED_X_LIMIT)) :
                                 bn::clamp(target, bn::fixed(-SLED_X_LIMIT), bn::fixed(-CALM_LANE_MIN));

                if(_calm_ramp_next < c.ramps && c.ramp_d[_calm_ramp_next] - b.d < 120)
                {
                    target = s * CALM_RAMP_X;
                }

                if(_buddy_air == 0)
                {
                    b.x = approach(b.x, target, bn::fixed(3) / 2);
                }

                if(_calm_ramp_next < c.ramps && c.ramp_d[_calm_ramp_next] - b.d <= 8)
                {
                    if(_buddy_air == 0 && bn::abs(b.x - s * CALM_RAMP_X) < RAMP_HALF)
                    {
                        buddy_take_off(b);
                    }

                    ++_calm_ramp_next;
                }
#ifdef SB_DEV
                if(_buddy_t == 24)
                {
                    SB_SHOT("sled_calm_alongside");
                }
#endif

                if(b.d >= c.end - PATH_LEN - CALM_OUT_LEAD && _buddy_air == 0)
                {
                    _buddy_phase = BUDDY_CALM_OUT;
                    _buddy_t = 0;
                }
                break;
            }
            default:    // BUDDY_CALM_OUT
            {
                bn::fixed target = b.d < c.end - PATH_LEN ? bn::fixed(s * PATH_IN_X) : path_out_x(s, c.end, b.d);
                b.x = approach(b.x, target, bn::fixed(5) / 2);

                if(b.d >= c.end)
                {
                    SB_EV("sled calm ", sb::character_name(b.character), " gone at ", metres(), " m");
                    clear_buddy();
                    return;
                }
                break;
            }
            }

            int lift = 0;
            bool air = _buddy_air > 0;

            if(air)
            {
                int t = AIR_FRAMES - _buddy_air;
                lift = AIR_HEIGHT * 4 * t * _buddy_air / (AIR_FRAMES * AIR_FRAMES);
                bn::fixed dx, dy;
                bool cheer;
                trick_pose(*_buddy_mat, _buddy_trick, t, dx, dy, cheer);
                b.frame = cheer ? SKI_TRICK : SKI_JUMP;
#ifdef SB_DEV
                if(t == AIR_FRAMES / 2 && _air > 0)
                {
                    SB_SHOT("sled_calm_together");
                }
#endif

                if(--_buddy_air == 0)
                {
                    spawn_puff(b.x - 10, -1);
                    spawn_puff(b.x + 10, 1);
                }
            }
            else
            {
                bn::fixed vx = b.x - before;
                b.frame = vx < -bn::fixed(3) / 4 ? SKI_TURN_LEFT : vx > bn::fixed(3) / 4 ? SKI_TURN_RIGHT :
                          ((_frames + 5) / 10) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;
            }

            place_buddy_at(b, SLED_Y + SKI_DY + b.d - _travel, false, lift, air);

            if(air)
            {
                if(! _buddy_shadow)
                {
                    _buddy_shadow = make_sprite(bn::sprite_items::sled_course, CF_SHADOW);
                    _buddy_shadow->set_z_order(Z_BEHIND);
                }

                _buddy_shadow->set_position(draw_x(b.x), draw_y(SLED_Y + 8));
                _buddy_shadow->set_visible(true);
            }
            else if(_buddy_shadow)
            {
                _buddy_shadow->set_visible(false);
            }
        }

        // You reach a calm stretch's path: your buddy comes in.
        void start_calm()
        {
            _calm_now = _calm;
            _calm.pending = false;
            _calm_ramp_next = 0;
            clear_buddy();
            ski_buddy& b = add_buddy(calm_buddy_character(), _calm_now.side > 0 ? SKI_TURN_LEFT : SKI_TURN_RIGHT);
            ++_calm_count;
            b.x = _calm_now.side * PATH_OUT_X;
            b.d = _travel;
            _buddy_phase = BUDDY_CALM_IN;
            _buddy_t = 0;
            SB_EV("sled calm ", sb::character_name(b.character), " skis in ", _calm_now.side < 0 ? "left" : "right",
                  " at ", metres(), " m frame ", _time_frames, " n ", _calm_count);
        }

        // Her ramp: up she goes with a trick (not yours, if you're in the air too).
        void buddy_take_off(const ski_buddy& b)
        {
            _buddy_air = AIR_FRAMES;
            _buddy_trick = sb::rand_range(0, TRICK_COUNT - 2);

            if(_air > 0 && _buddy_trick >= _trick)
            {
                ++_buddy_trick;
            }

            _buddy_jump_frame = _frames;

            if(_air > 0 && _frames - _takeoff_frame <= TOGETHER_FRAMES)
            {
                popup("Together!", sb::text_color::YELLOW);     // (you're both up: the points come as you land)
            }

            SB_EV("sled calm ", sb::character_name(b.character), " jumps ", TRICK_KEYS[_buddy_trick], _air > 0 ?
                  " with you" : "", " at ", metres(), " m");
            (void) b;
        }

        // ---- The side paths (decision 0067)
        void add_path(int d0, int d1, int side)
        {
            side_path* slot = &_paths[0];

            for(side_path& p : _paths)
            {
                if(! p.active)
                {
                    slot = &p;
                    break;
                }

                if(p.d1 < slot->d1)
                {
                    slot = &p;
                }
            }

            slot->in.reset();
            slot->out.reset();
            slot->d0 = d0;
            slot->d1 = d1;
            slot->side = side;
            slot->active = true;
        }

        // The paths' sprites while they're on the screen (made and dropped as they come and go).
        void place_paths()
        {
            for(side_path& p : _paths)
            {
                if(! p.active)
                {
                    continue;
                }

                if(SLED_Y + p.d1 - _travel < DESPAWN_Y - 40)
                {
                    p.in.reset();
                    p.out.reset();
                    p.active = false;
                    continue;
                }

                place_path_piece(p, p.in, p.d0 + PATH_LEN / 2, false);
                place_path_piece(p, p.out, p.d1 - PATH_LEN / 2, true);
            }
        }

        void place_path_piece(const side_path& p, bn::optional<bn::sprite_ptr>& piece, int mid_d, bool out)
        {
            bn::fixed y = draw_y(bn::fixed(SLED_Y + mid_d) - _travel) + PATH_DRAW_DY;

            if(y < -116 || y > 116)
            {
                piece.reset();
                return;
            }

            if(! piece)
            {
                // (Drawn for the right bank coming in: mirrored for the left, upside down for the way out.)
                piece = bn::sprite_items::sled_path.create_sprite(0, 0);
                piece->set_bg_priority(PATH_PRIORITY);
                piece->set_z_order(Z_PATH);
                piece->set_horizontal_flip(p.side < 0);
                piece->set_vertical_flip(out);

                if(_wipe >= 0)
                {
                    add_grey(piece->palette());
                }
            }

            piece->set_position(draw_x(p.side * (PATH_OUT_X + PATH_IN_X) / 2), y);
        }

        void clear_paths()
        {
            for(side_path& p : _paths)
            {
                p.in.reset();
                p.out.reset();
                p.active = false;
            }
        }

        // ---- Family on the sides (decision 0034): the bank trees leave an opening on one side now and then
        // (edge_trees), and when it comes up the hill someone in the family comes through it. Since decision 0067 every
        // opening has a snow path in at its top and out at its bottom (sled_path, add_path()): a walker walks down the
        // path in to the edge of the run, waves both arms as you go by and walks back up it; a sledder sleds down the
        // path onto the side of the hill, rides along beside you and goes out down the path at the bottom. Just for
        // show: no collision, nothing to do with the run.
        void clear_side()
        {
            _side.person.reset();
            _side.sled.reset();
            _side.phase = side_cameo::NONE;
        }

        void make_side_sprites()
        {
            side_cameo& c = _side;
            c.frame = c.sledding ? sb::FRAME_SIT : sb::FRAME_SIDE;
            c.flipped = false;
            c.person = family_sprite(c.character, c.x, c.d, c.frame);

            if(c.sledding)
            {
                c.sled_frame = 0;
                c.sled = make_sprite(bn::sprite_items::sled_sled, 0);
            }
        }

        void set_side_frames(int frame, bool flipped, int sled_frame)
        {
            side_cameo& c = _side;

            if(frame != c.frame)
            {
                c.frame = frame;
                c.person->set_tiles(sb::character_sprite(c.character).tiles_item(), frame);
            }

            if(flipped != c.flipped)
            {
                c.flipped = flipped;
                c.person->set_affine_mat(flipped ? _zoom_flipped : _zoom);
            }

            if(c.sled && sled_frame != c.sled_frame)
            {
                c.sled_frame = sled_frame;
                c.sled->set_tiles(bn::sprite_items::sled_sled.tiles_item(), sled_frame);
            }
        }

        void place_side()
        {
            side_cameo& c = _side;

            if(! c.person)
            {
                return;
            }

            bn::fixed y = bn::fixed(SLED_Y) + c.d - _travel;

            if(c.sledding)
            {
                c.sled->set_position(draw_x(c.x), draw_y(y));
                c.sled->set_z_order(Z_SLED);
                c.person->set_position(draw_x(c.x), draw_y(y + RIDER_DY));
                c.person->set_z_order(Z_RIDER);
            }
            else
            {
                c.person->set_position(draw_x(c.x), draw_y(y));
                c.person->set_z_order(depth_z(y.integer() + FOOT_OFFSET));
            }
        }

        // A walker on a path: how far down the hill they are at course x (the way in, walked down or back up).
        bn::fixed walker_d(const side_cameo& c) const
        {
            return c.d0 + PATH_LEN * (PATH_OUT_X - bn::abs(c.x)) / (PATH_OUT_X - PATH_IN_X);
        }

        // One riding frame: a new opening coming up gets its paths and picks who comes through it; then they come, stay
        // and go.
        void update_side()
        {
            side_cameo& c = _side;
            int travel = _travel.integer();
            int d0, d1, side;

            if(_edges.take_opening(travel, SPAWN_AHEAD, d0, d1, side))
            {
                add_path(d0, d1, side);

                if(c.phase == side_cameo::NONE)
                {
                    c.phase = side_cameo::WAITING;
                    c.d0 = d0;
                    c.d1 = d1;
                    c.side = side;
                    c.character = side_family_pick(sb::player_character(), _side_count, _side_last);

                    if(skiing_with_you(c.character))
                    {
                        // (Skiing: whoever skis with you isn't at the side too.)
                        c.character = side_family_pick(sb::player_character(), 1, c.character);
                    }
                    c.sledding = ((_side_count + _side_count / 2 + _side_kind) & 1) != 0;    // (siblings take turns too)
                    _side_last = c.character;
                    ++_side_count;
                    SB_EV("sled side ", sb::character_name(c.character), c.sledding ? " sleds" : " walks", " at ",
                          _base + d0, side < 0 ? " left" : " right");
                }
            }

            if(c.phase == side_cameo::NONE)
            {
                return;
            }

            bn::fixed out = c.side * PATH_OUT_X;
            bn::fixed spot = c.side * PATH_IN_X;
            bn::fixed y = bn::fixed(SLED_Y) + c.d - _travel;
            ++c.t;

            if(c.phase == side_cameo::WAITING)
            {
                // A walker sets off down the path in time to be at its foot ~90 px before you reach it, at any speed
                // (slow: you see them walk in); a sledder comes down the path as it reaches you. (Not while Cherry's
                // three teachers are still on the hill: the sprite palettes.)
                int join = c.d0 + PATH_LEN;
                int walk_ahead = 90 + (cruise() * 50).integer();
                bool due = c.sledding ? travel >= c.d0 - 20 : join - travel <= walk_ahead;
                bool late = c.sledding ? travel > c.d0 + 10 : join - travel < 60;

                if(due && ! late && _buddies.size() <= 1)
                {
                    c.x = out;
                    c.d = c.d0;
                    c.phase = side_cameo::COMING;
                    c.t = 0;
                    make_side_sprites();
                    place_side();
                }
                else if(late)
                {
                    SB_EV("sled side ", sb::character_name(c.character), " stays home");
                    clear_side();
                }

                return;
            }

            if(y < DESPAWN_Y - 24 || (c.sledding && y > 150))
            {
                clear_side();           // off the top (or a sledder left far behind, after you crash)
                return;
            }

            if(c.sledding)
            {
                // Rides down a little faster than your top speed, so it slowly pulls ahead: down the path in, along
                // the side of the hill, down the path out (out of sight before the trees start again).
                bn::fixed v = cruise() + bn::fixed(1) / 8;
                c.d += v;
                int lean_in = c.side > 0 ? 1 : 2;       // (sled frames: 1 leans left, 2 right)
                int lean = 0;

                if(c.phase == side_cameo::COMING)
                {
                    c.x = path_in_x(c.side, c.d0, c.d);
                    lean = lean_in;

                    if(c.d >= c.d0 + PATH_LEN)
                    {
                        c.phase = side_cameo::THERE;
                        c.t = 0;
                    }
                }
                else if(c.phase == side_cameo::THERE)
                {
                    c.x = spot;

                    if(c.d >= c.d1 - PATH_LEN)
                    {
                        c.phase = side_cameo::GOING;
                        c.t = 0;
                    }
#ifdef SB_DEV
                    if(c.t == 16)
                    {
                        SB_SHOT("sled_side_sled");
                    }
#endif
                }
                else
                {
                    c.x = path_out_x(c.side, c.d1, c.d);
                    lean = 3 - lean_in;

                    if(c.d >= c.d1)
                    {
                        clear_side();
                        return;
                    }
                }
#ifdef SB_DEV
                if(c.phase == side_cameo::COMING && c.t == 16)
                {
                    SB_SHOT("sled_side_path_in");
                }
                else if(c.phase == side_cameo::GOING && c.t == 14)
                {
                    SB_SHOT("sled_side_path_out");
                }
#endif

                // Riding along: a wave now and then (both arms up for a moment).
                bool wave = c.phase == side_cameo::THERE && (c.t / 14) % 3 == 1;
                set_side_frames(wave ? sb::FRAME_CHEER : sb::FRAME_SIT, false, lean);
            }
            else
            {
                int frame;
                bool flipped = false;
                int walk = (c.t / 6) % 2 ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE_WALK_B;

                if(c.phase == side_cameo::COMING)
                {
                    c.x = approach(c.x, spot, SIDE_WALK_SPEED);
                    c.d = walker_d(c);
                    frame = walk;
                    flipped = c.side > 0;       // (FRAME_SIDE faces right)
#ifdef SB_DEV
                    if(c.t == 34)
                    {
                        SB_SHOT("sled_side_walk_in");
                    }
#endif

                    if(c.x == spot)
                    {
                        c.phase = side_cameo::THERE;
                        c.t = 0;
                    }
                }
                else if(c.phase == side_cameo::THERE)
                {
                    // Waves both arms as you go by, then walks back up the path once you're past.
                    frame = (c.t / 9) % 2 ? sb::FRAME_CHEER : sb::FRAME_DOWN;

                    if(y < SLED_Y - 30)
                    {
                        c.phase = side_cameo::GOING;
                        c.t = 0;
                    }
#ifdef SB_DEV
                    if(c.t == 30)
                    {
                        SB_SHOT("sled_side_walk");
                    }
#endif
                }
                else
                {
                    c.x = approach(c.x, out, SIDE_WALK_SPEED);
                    c.d = walker_d(c);
                    frame = walk;
                    flipped = c.side < 0;

                    if(c.x == out)
                    {
                        clear_side();
                        return;
                    }
                }

                set_side_frames(frame, flipped, 0);
            }

            place_side();
        }

        // Over a level's finish line: everyone else in the family runs in from both sides to the bottom of the hill
        // and cheers. That's 9 people: with the rider all 10 characters' palettes, of the 16 there are. So the
        // hill's other palettes go first (update_crowd() waits for them): the obstacles (the last ones and the
        // bank trees end well above the line), the tracks (no new ones after the line: the crowd waits until the
        // last one has scrolled off the top), the finish banner (off the top too), the puffs and the hearts. What's
        // left: the sled, the course (the shadow), the effects (the sparkles), the snow and "Finish!" = 15.
        void finish_cheer()
        {
            for(world_obj& o : _objects)
            {
                if(o.active)
                {
                    o.a.reset();        // (off screen by now)
                    o.b.reset();
                    o.active = false;
                }
            }

            _tracks.clear();
            _puffs.clear();
            clear_side();               // (long gone by now: no opening near the finish)
            clear_paths();
            SB_CHECK(_shown_lives == HEARTS - _crash_count, "sled cheer_hearts hud ", _shown_lives, " left ",
                     HEARTS - _crash_count);
            _hearts_label.clear();
            _lost_label.clear();
            _shown_lives = -1;
            _cheer_t = 0;
            int player = sb::player_character();
            int count = 0;

            for(int c = 0; c < sb::character_count; ++c)
            {
                if(c == player)
                {
                    continue;
                }

                int slot = count - (sb::character_count - 2) / 2;      // -4 .. 4
                int from = slot < 0 || (slot == 0 && (player & 1)) ? -CROWD_RUN_FROM : CROWD_RUN_FROM;
                bn::fixed d = _finish_d + FINISH_STOP + CROWD_AFTER - bn::abs(slot) * 3;
                int delay = (count * 5) % 13;
                _crowd.push_back(family_member(family_sprite(c, from, d, sb::FRAME_SIDE), c, from,
                                               slot * CROWD_SPACING, d, delay));
                _crowd.back().sprite.set_visible(false);
                ++count;
            }

            SB_EV("sled finish crowd ", count);
        }

        // Is there room for the crowd yet? Nothing left on the hill above the top of the screen (the banner, any
        // trees) and no tracks.
        bool crowd_fits()
        {
            bool fits = true;

            for(world_obj& o : _objects)
            {
                if(o.active && o.y < SLED_Y - 60)
                {
                    o.a.reset();        // off the top of the screen (a 32 px sprite at the zoom): let it go
                    o.b.reset();
                    o.active = false;
                }
                else if(o.active)
                {
                    fits = false;
                }
            }

            for(const track& t : _tracks)
            {
                if(t.active)
                {
                    fits = false;
                }
            }

            return fits;
        }

        void update_crowd()
        {
            if(_crowd_waiting && crowd_fits())
            {
                _crowd_waiting = false;
                finish_cheer();
            }

            if(_crowd.empty())
            {
                return;
            }

            ++_cheer_t;

            for(int i = 0; i < _crowd.size(); ++i)
            {
                family_member& m = _crowd[i];
                int frame = sb::FRAME_SIDE;
                bool flipped = m.target_x < m.x;
                int hop = 0;

                if(_cheer_t > m.delay)
                {
                    m.sprite.set_visible(true);

                    if(m.x != m.target_x)
                    {
                        m.x = flipped ? bn::max(m.target_x, m.x - CROWD_RUN_SPEED) :
                                        bn::min(m.target_x, m.x + CROWD_RUN_SPEED);
                        frame = (_cheer_t / 5) % 2 ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE_WALK_B;
                    }
                    else
                    {
                        // Arrived: jumping up and down with their arms in the air, each in their own time.
                        int phase = (_cheer_t + i * 5) % 22;
                        frame = phase < 11 ? sb::FRAME_CHEER : sb::FRAME_DOWN;
                        hop = phase < 11 ? 2 : 0;
                        flipped = false;
                    }
                }

                set_family_frame(m, frame, flipped);
                place_family(m, Z_FRONT, hop);
            }

            if(_cheer_t == 1)
            {
                // Depth: everyone shares one z order (Butano has few sort layers), so stack them once by how far
                // down the hill they stand, back to front: the ones lower on screen are in front, and someone
                // running in passes in front of (or behind) the people who already stopped. Their ground never
                // changes (only the hop), so once is enough.
                bool placed[sb::character_count] = {};

                for(int n = 0; n < _crowd.size(); ++n)
                {
                    int back = -1;

                    for(int i = 0; i < _crowd.size(); ++i)
                    {
                        if(! placed[i] && (back < 0 || _crowd[i].d < _crowd[back].d))
                        {
                            back = i;
                        }
                    }

                    placed[back] = true;
                    _crowd[back].sprite.put_above();
                }
            }

#ifdef SB_DEV
            if(_cheer_t == 40 || _cheer_t == 60)
            {
                SB_SHOT("sled_cheer_run");     // mid run-in: runners passing the ones who already stopped (depth)
            }

            if(_cheer_t == 110)
            {
                SB_SHOT("sled_cheer");
            }
#endif
        }

        void update_sparks()
        {
            for(spark& s : _sparks)
            {
                if(! s.sprite)
                {
                    continue;
                }

                ++s.age;

                if(s.age >= 56)
                {
                    s.sprite.reset();
                    continue;
                }

                s.x += s.dx;
                s.y += s.dy;
                s.dy += bn::fixed(1) / 16;      // they fall back down
                s.sprite->set_position(draw_x(s.x), draw_y(s.y));
                s.sprite->set_tiles(bn::sprite_items::sled_fx.tiles_item(), (s.age / 6) % 2);
            }
        }

        void show_fx(int x, int y, int frame)
        {
            _fx_frame = frame;
            _fx.set_tiles(bn::sprite_items::sled_fx.tiles_item(), frame);
            _fx_x = x;
            _fx_y = y;
            _fx.set_position(draw_x(_fx_x), draw_y(_fx_y));
            _fx.set_z_order(Z_FX);
            _fx.set_visible(true);
            _fx_timer = 24;
        }

        void update_fx()
        {
            if(_fx_timer > 0)
            {
                --_fx_timer;
                _fx_y -= _speed;
                _fx.set_position(draw_x(_fx_x), draw_y(_fx_y));

                if(_fx_timer == 10 && _fx_frame == 0)
                {
                    _fx.set_tiles(bn::sprite_items::sled_fx.tiles_item(), 1);
                }

                if(_fx_timer == 0)
                {
                    _fx.set_visible(false);
                }
            }

            if(_popup_timer > 0 && --_popup_timer == 0)
            {
                _popup.clear();
            }
        }

        // ------------------------------------------------------------------- the hill
        // The hill is laid out a section at a time, HILL_AHEAD pixels ahead of the sled, from the run's own random
        // numbers (_gen), so every ride is different. Each section has a safe line from where the last one ended
        // (_gen_x) and keeps its obstacles off it. Sections get tighter with the tier: a level's goes from
        // tier_first to tier_last on the way down, Endless's goes up every ENDLESS_TIER_EVERY pixels. A level ends
        // with finish_section(): a short run-in and the finish line at exactly the level's length.

        int tier_at(int d) const
        {
            if(_endless)
            {
                return bn::min((_base + d) / ENDLESS_TIER_EVERY, TIER_MAX);
            }

            const level_def& def = LEVELS[_level];
            int span = def.tier_last - def.tier_first + 1;
            return bn::min(def.tier_first + span * bn::max(0, d) / def.length, def.tier_last);
        }

        void endless_rebase(int by)
        {
            _travel -= by;
            _base += by;
            _gen_d -= by;
            _crashed_d -= by;
            _edges.shift(by);
            _edge_item.d -= by;

            if(_side.phase != side_cameo::NONE)
            {
                _side.d0 -= by;
                _side.d1 -= by;
                _side.d -= by;
            }

            for(side_path& p : _paths)
            {
                p.d0 -= by;
                p.d1 -= by;
            }

            auto shift_calm = [by](calm_plan& c) {
                c.top -= by;
                c.end -= by;

                for(int& rd : c.ramp_d)
                {
                    rd -= by;
                }
            };
            shift_calm(_calm);
            shift_calm(_calm_now);

            if(buddies_riding())
            {
                _lead_d -= by;

                for(ski_buddy& b : _buddies)
                {
                    b.d -= by;
                }
            }

            for(course_item& it : _items)
            {
                it.d -= by;
            }

            for(world_obj& o : _objects)
            {
                if(o.active)
                {
                    o.it.d -= by;
                }
            }
        }

        void hill_generate()
        {
            while(! _gen_done && _gen_d - _travel.integer() < HILL_AHEAD)
            {
                // The items already on screen are copies (world_obj::it): drop them from the list.
                if(_next_item > 0)
                {
                    _items.erase(_items.begin(), _items.begin() + _next_item);
                    _next_item = 0;
                }

                if(! _endless && _gen_d >= _finish_d - 600)
                {
                    finish_section();
                    break;
                }

                int first = _items.size();
                hill_section();

                // Sort the new section by distance (the sections follow each other, so the list stays sorted).
                for(int i = first + 1; i < _items.size(); ++i)
                {
                    course_item key = _items[i];
                    int j = i - 1;

                    while(j >= first && _items[j].d > key.d)
                    {
                        _items[j + 1] = _items[j];
                        --j;
                    }

                    _items[j + 1] = key;
                }

                // A level: a section that runs into the last 300 px is cut short there (its last items dropped),
                // and the run-in to the finish line follows.
                if(! _endless && _gen_d > _finish_d - 300)
                {
                    int cut = _finish_d - 300;

                    while(_items.size() > first && _items.back().d >= cut)
                    {
                        _gates_made -= _items.back().type == IT_GATE;
                        _items.pop_back();
                    }

                    _gen_x = bn::clamp(_line.at(cut), -60, 60);
                    _gen_d = cut;
                }
            }
        }

        void add_item(int d, int x, int type, int variant)
        {
            BN_ASSERT(! _items.full(), "Sled has more than MAX_ITEMS items ahead");
            _items.push_back({ d, short(x), char(type), char(variant) });
        }

        // A gate: in Endless every GOLDEN_EVERY-th one is golden. A level's are all red and blue (decision 0067:
        // golden gates are Endless's, where they raise the points; a level has no points).
        void gate_item(int d, int x, int half)
        {
            BN_ASSERT(half > 0 && half < 64, "Sled gate half width ", half);

            if(! _endless && ! LEVEL_GATES)
            {
                return;
            }

            ++_gates_made;
            bool golden = _endless && _gates_made % GOLDEN_EVERY == 0;
            add_item(d, x, IT_GATE, (half << 2) | (golden ? 2 : 0) | (_gates_made % 2));
        }

        // A chute's tree (or the odd rock outside it), with its look (forest mix: mostly trees).
        void tree_item(int d, int x, int type, int flip)
        {
            add_item(d, x, type, obstacle_variant(look_for(type, d, x, _seed, true), flip));
        }

        int pick_obstacle(bool forest)
        {
            int roll = _gen.range(0, 99);

            if(forest)
            {
                return roll < 55 ? IT_PINE : roll < 85 ? IT_SNOWY_PINE : IT_ROCK;
            }

            return roll < 38 ? IT_PINE : roll < 58 ? IT_SNOWY_PINE : roll < 78 ? IT_ROCK : roll < 90 ? IT_ROCKS :
                   IT_SNOWMAN;
        }

        // One obstacle between d0 and d1, at least `clear` (plus its own half width) from the safe line. False if
        // there was no room in 10 tries.
        bool scatter(const safe_line& line, int d0, int d1, int clear, bool forest)
        {
            if(d1 <= d0)
            {
                return false;
            }

            int type = pick_obstacle(forest);
            int half = obstacle_boxes[type].half_w;

            for(int attempt = 0; attempt < 10; ++attempt)
            {
                int od = _gen.range(d0, d1);
                int ox = _gen.range(-82, 82);

                if(bn::abs(ox - line.at(od)) < clear + half)
                {
                    continue;
                }

                int flip = _gen.range(0, 1);
                add_item(od, ox, type, obstacle_variant(look_for(type, od, ox, _seed, forest), flip));
                return true;
            }

            return false;
        }

        // A calm stretch's obstacle (decision 0067): like scatter(), and on the other half of the hill from her side.
        bool scatter_away(const safe_line& line, int d0, int d1, int clear, int side)
        {
            int type = pick_obstacle(false);
            int half = obstacle_boxes[type].half_w;

            for(int attempt = 0; attempt < 10; ++attempt)
            {
                int od = _gen.range(d0, d1);
                int ox = _gen.range(-82, 82);

                if(ox * side > -CALM_AWAY || bn::abs(ox - line.at(od)) < clear + half)
                {
                    continue;
                }

                int flip = _gen.range(0, 1);
                add_item(od, ox, type, obstacle_variant(look_for(type, od, ox, _seed, false), flip));
                return true;
            }

            return false;
        }

        // Lays out the next section from (_gen_d, _gen_x) and moves them to its end.
        void hill_section()
        {
            int t = tier_at(_gen_d);
            int clear = 30 - t;                 // snow kept free either side of the safe line (to the obstacle)
            // Gate half width: Endless 30 .. 24. A level's gates are wider at the high tiers, 30 .. 27, since a miss
            // costs a heart there (decision 0034).
            int half = _endless ? 30 - t : 30 - t / 2;
            int d0 = _gen_d;
            int x0 = _gen_x;
            int type = SEC_OPEN;

            if(_sections > 0)
            {
                // Ski Endless: now and then a calm stretch with your buddy (decision 0067): from the CALM_FIRST-th
                // section, never within CALM_GAP sections of the last one, and only clear of a family opening.
                bool calm_ok = _endless && _ski && _sections >= CALM_FIRST && _sections - _calm_last_section > CALM_GAP &&
                               ! _calm.pending && _edges.family_opening_clear(d0 - CALM_LEAD_IN);

                if(calm_ok && _gen.range(0, 99) < CALM_PCT)
                {
                    type = SEC_CALM;
                }
                else
                {
                    // Forest from tier 1, chute from tier 2; never the same kind twice in a row.
                    do
                    {
                        int roll = _gen.range(0, 99);
                        type = roll < 16 ? SEC_OPEN : roll < 44 ? SEC_SLALOM : roll < 62 ? SEC_JUMP :
                               roll < 82 ? SEC_FOREST : SEC_CHUTE;
                    }
                    while(type == _last_section || (type == SEC_FOREST && t < 1) || (type == SEC_CHUTE && t < 2));
                }
            }

#ifdef SLED_TEST_CALM
            if(_endless && _ski)
            {
                type = _sections % 2 == 0 ? SEC_CALM : SEC_OPEN;    // test builds: calm, open, calm ...
            }
#endif

#ifdef SLED_TEST_TRICK
            type = SEC_JUMP;                    // test builds: a ramp straight ahead, again and again
#endif

            safe_line line;
            line.add(d0, x0);
            int end = d0;

            switch(type)
            {
            case SEC_OPEN:
            {
                // Wide gates, a few obstacles: a breather.
                int len = _gen.range(320, 440);
                end = d0 + len;
                int x1 = reach(x0, _gen.range(-50, 50), len, 35);
#ifdef SLED_TEST_CALM
                x1 = 0;                         // test builds: straight down the middle, for a sled that isn't steered
#endif
                line.add(end, x1);
                int gates = _gen.range(1, 2);

                for(int g = 1; g <= gates; ++g)
                {
                    int gd = d0 + len * g / (gates + 1);
                    gate_item(gd, line.at(gd), half + 4);
                }

                for(int i = 1 + t / 2; i > 0; --i)
                {
                    scatter(line, d0 + 50, end - 30, clear + 8, false);
                }
                break;
            }

            case SEC_SLALOM:
            {
                // Gates swinging left and right, obstacles in between off the line.
                int gates = bn::min(6, _gen.range(3, 4 + t / 3));
                int side = x0 > 0 ? -1 : 1;
                int gx = side * _gen.range(22 + 2 * t, 44 + 3 * t);
                int d = d0 + bn::max(110, bn::abs(gx - x0) * (_endless ? 2 : 3));

                for(int g = 0; g < gates; ++g)
                {
                    line.add(d, gx);
                    gate_item(d, gx, half);

                    if(g + 1 < gates)
                    {
                        int nd = d + _gen.range(250 - 10 * t, 300 - 10 * t);
                        side = -side;
                        int nx = side * _gen.range(22 + 2 * t, 44 + 3 * t);
                        int count = t / 3 + _gen.range(1, 2);

                        // A level: the next gate is never further across than SLALOM_SWING_PCT of the way down to
                        // it, so you can always make it at the top speed (a miss costs a heart; decision 0034).
                        if(! _endless)
                        {
                            nx = reach(gx, nx, nd - d, SLALOM_SWING_PCT);
                        }

                        // (Built first so the obstacles see the next stretch of line.)
                        safe_line stretch;
                        stretch.add(d, gx);
                        stretch.add(nd, nx);

                        for(int i = 0; i < count; ++i)
                        {
                            scatter(stretch, d + 50, nd - 50, clear, false);
                        }

                        d = nd;
                        gx = nx;
                    }
                }

                end = d + 70;
                line.add(end, gx);
                break;
            }

            case SEC_JUMP:
            {
                // A ramp on the line with a log right after it (two logs side by side from tier 2: go round
                // the long way or jump), then a gate where you land.
                int rx = bn::clamp(reach(x0, _gen.range(-45, 45), 140, 35), -50, 50);
#ifdef SLED_TEST_TRICK
                rx = 0;                         // straight ahead of a sled that isn't steered
#endif
                int rd = d0 + bn::max(140, bn::abs(rx - x0) * 3);
                int ld = rd + LOG_AFTER_RAMP;
                line.add(rd, rx);
                add_item(rd, rx, IT_RAMP, 0);

                if(t >= 2)
                {
                    add_item(ld, rx - 29, IT_LOG, 0);
                    add_item(ld, rx + 29, IT_LOG, 0);
                }
                else
                {
                    add_item(ld, rx, IT_LOG, 0);
                }

                // Flying at the top speed covers AIR_FRAMES x 4.4 = 185 px: the gate is past that.
                int gd = rd + _gen.range(200, 230);
                // (A level: closer to the line, since you land only just before it and a miss costs a heart.)
                int gx = _endless ? bn::clamp(rx + _gen.range(-24, 24), -60, 60) :
                                    bn::clamp(rx + _gen.range(-JUMP_GATE_SHIFT, JUMP_GATE_SHIFT), -60, 60);
                line.add(gd, gx);
                gate_item(gd, gx, half);
                end = gd + 60;
                line.add(end, gx);

                // Something off to the side on the way in.
                if(t >= 1)
                {
                    scatter(line, d0 + 30, rd - 40, clear + 8, false);
                }
                break;
            }

            case SEC_FOREST:
            {
                // Rows of trees with a winding way through, and maybe one gate on it.
                int len = bn::min(760, _gen.range(460, 600) + 40 * t);
                end = d0 + len;
                int d = d0;
                int x = x0;

                while(d < end)
                {
                    int dd = bn::min(end - d, _gen.range(150, 200));
                    d += dd;
                    x = bn::clamp(reach(x, _gen.range(-60, 60), dd, 35), -60, 60);
                    line.add(d, x);
                }

                int gate_d = _gen.range(0, 1) ? d0 + len / 2 : -1000;

                if(gate_d > 0)
                {
                    gate_item(gate_d, line.at(gate_d), half);
                }

                int per_row = bn::min(3, 2 + t / 4);

                for(int row = d0 + 40; row < end - 30; row += _gen.range(46, 56) - t)
                {
                    if(bn::abs(row - gate_d) < 24)
                    {
                        continue;
                    }

                    for(int i = 0; i < per_row; ++i)
                    {
                        scatter(line, row, row + 8, clear, true);
                    }
                }
                break;
            }

            case SEC_CALM:
            {
                // Your buddy's stretch (decision 0067): the bank opens on her side (side path in at the top, out at
                // the bottom), two pairs of ramps side by side, yours on the safe line near the middle and hers on her
                // side (no logs), and a few obstacles, all on the other half of the hill. No gates.
                int side = _gen.range(0, 1) ? 1 : -1;
                int len = _gen.range(620, 720);
                end = d0 + len;
                int r1 = d0 + 200;
                int r2 = d0 + 460;
                auto yours = [side](int x) {
                    return side > 0 ? bn::min(x, CALM_YOUR_RAMP_MAX) : bn::max(x, -CALM_YOUR_RAMP_MAX);
                };
                int rx1 = yours(reach(x0, side * 4, r1 - d0, 35));
                int rx2 = yours(bn::clamp(rx1 + _gen.range(-20, 20), -50, 50));
#ifdef SLED_TEST_CALM
                rx1 = 0;                        // test builds: straight ahead of a skier who isn't steered
                rx2 = 0;
#endif
                line.add(r1, rx1);
                line.add(r2, rx2);
                line.add(end, rx2);
                add_item(r1, rx1, IT_RAMP, 0);
                add_item(r1, side * CALM_RAMP_X, IT_RAMP, 0);
                add_item(r2, rx2, IT_RAMP, 0);
                add_item(r2, side * CALM_RAMP_X, IT_RAMP, 0);

                for(int i = 1 + t / 3; i > 0; --i)
                {
                    scatter_away(line, d0 + 60, end - 60, clear + 8, side);
                }

                _calm.pending = true;
                _calm.top = d0 - CALM_LEAD_IN;
                _calm.end = end;
                _calm.side = side;
                _calm.ramp_d[0] = r1;
                _calm.ramp_d[1] = r2;
                _calm.ramps = 2;
                _calm_last_section = _sections;
                _edges.reserve(_calm.top, end, side);
                add_path(_calm.top, end, side);
                break;
            }

            case SEC_CHUTE:
            default:
            {
                // A corridor between two lines of trees, with gates inside it.
                int len = _gen.range(400, 540);
                int wall = 34 - t;              // the trees' inner edges: wall - 7 from the line
                end = d0 + len;
                int x = bn::clamp(x0, -40, 40);
                int d = d0 + bn::max(60, bn::abs(x - x0) * 3);  // (from wherever the last section ended)
                line.add(d, x);

                while(d < end)
                {
                    int dd = bn::min(end - d, 160);
                    d += dd;
                    x = bn::clamp(reach(x, _gen.range(-40, 40), dd, 30), -40, 40);
                    line.add(d, x);
                }

                int wall_from = line.d[1];
                int row = 0;

                for(int rd = wall_from; rd < end - 20; rd += 46, ++row)
                {
                    int lx = line.at(rd);
                    tree_item(rd, lx - wall - 7, row % 3 == 0 ? IT_SNOWY_PINE : IT_PINE, 0);
                    tree_item(rd, lx + wall + 7, row % 3 == 1 ? IT_SNOWY_PINE : IT_PINE, 1);

                    // Now and then a tree outside, so the outside isn't a free run.
                    if(row % 2 == 1)
                    {
                        int side = _gen.range(0, 1) ? 1 : -1;
                        int ox = lx + side * (wall + 7 + _gen.range(26, 44));

                        if(ox > -84 && ox < 84)
                        {
                            int outside = pick_obstacle(true);
                            tree_item(rd + 23, ox, outside, _gen.range(0, 1));
                        }
                    }

                    // A gate between this row and the next.
                    if(row % 3 == 1)
                    {
                        int gd = rd + 23;
                        gate_item(gd, line.at(gd), _endless ? wall - 8 : wall - 6);
                    }
                }
                break;
            }
            }

            _gen_d = end;
            _gen_x = line.at(end);
            _line = line;
            _last_section = type;
            ++_sections;
            SB_EV("sled section ", SECTION_NAMES[type], " at ", (_base + d0) / PX_PER_METRE, " m tier ", t);
        }

        // A level's last stretch, from (_gen_d, _gen_x) (300-600 px before the finish): wide gates swinging left
        // and right, a few obstacles off the line, the last 160 px clear, the finish banner at exactly the level's
        // length, then open snow.
        void finish_section()
        {
            int t = tier_at(_gen_d);
            int clear = 30 - t;
            int half = 30 - t;
            int d = _gen_d;
            int x = _gen_x;
            int last = _finish_d - 160;
            int side = x > 0 ? -1 : 1;

            while(last - d >= 200)
            {
                int dd = _gen.range(160, 220);
                int nd = d + dd;
                int nx = reach(x, side * _gen.range(14, 34), dd, 35);
                gate_item(nd, nx, half + 4);

                safe_line stretch;
                stretch.add(d, x);
                stretch.add(nd, nx);

                for(int i = t / 3 + _gen.range(0, 1); i > 0; --i)
                {
                    scatter(stretch, d + 50, nd - 40, clear + 4, false);
                }

                d = nd;
                x = nx;
                side = -side;
            }

            add_item(_finish_d, 0, IT_FINISH, 0);
            _gen_d = _finish_d + 400;
            _gen_x = 0;
            _gen_done = true;
            SB_EV("sled section finish at ", _finish_d / PX_PER_METRE, " m tier ", t);
        }

#ifdef SLED_AUTOPILOT
        // Test builds only: where the autopilot wants to be. It tries x positions across the hill and picks the
        // one with the fewest obstacles in the next `look` pixels, near the next gate or ramp.
        // SLED_AUTOPILOT=1 (weak: looks 80 px ahead, ignores gates, reacts 14 frames late), 2 (average, 9 frames),
        // 3 (strong: looks further, chases gates, 5 frames). SLED_BOT_LAG=<frames> sets the lag for any skill.
        int autopilot_target() const
        {
            constexpr int skill = BOT_SKILL;
            constexpr int look = skill == 1 ? 80 : skill == 2 ? 120 : 160;
            // In a level a missed gate costs a heart (decision 0034), so every bot aims for the gates there; in
            // Endless a gate is only points (the weak one ignores them).
            int gate_weight = _endless ? (skill == 1 ? 0 : skill == 2 ? 1 : 3) : skill + 1;
            int travel = _travel.integer();
            int x = _x.integer();
            int want = x;
            int want_weight = 0;
            int ramp_d = -1, ramp_x = 0;

            // Everything ahead: on screen (copies in _objects) and not yet (the rest of _items).
            auto each_ahead = [&](auto&& f) {
                for(const world_obj& o : _objects)
                {
                    if(o.active)
                    {
                        f(o.it);
                    }
                }

                for(int i = _next_item; i < _items.size() && _items[i].d - travel < 260; ++i)
                {
                    f(_items[i]);
                }
            };

            int want_d = 1 << 30;
            each_ahead([&](const course_item& it) {
                int dd = it.d - travel;

                if(dd > 4 && dd < want_d && (it.type == IT_GATE || it.type == IT_RAMP) && dd < look + 60)
                {
                    want_d = dd;
                    want = it.x;
                    want_weight = it.type == IT_RAMP ? 4 : gate_weight;

                    if(it.type == IT_RAMP)
                    {
                        ramp_d = it.d;
                        ramp_x = it.x;
                    }
                }
            });

            int best_x = x;
            int best_cost = 1 << 30;

            for(int cx = -80; cx <= 80; cx += 4)
            {
                int cost = bn::abs(cx - want) * want_weight + bn::abs(cx - x);

                each_ahead([&](const course_item& it) {
                    int dd = it.d - travel;

                    if(dd < -8 || dd > look || it.type == IT_GATE || it.type == IT_RAMP || it.type == IT_FINISH)
                    {
                        return;
                    }

                    if(it.type == IT_LOG && ramp_d >= 0 && it.d > ramp_d && it.d - ramp_d < 100 &&
                       bn::abs(cx - ramp_x) < RAMP_HALF - 4)
                    {
                        return;     // flying over it
                    }

                    const hitbox& box = it.type == IT_LOG ? log_box : obstacle_boxes[int(it.type)];

                    if(bn::abs(it.x - cx) < box.half_w + sled_box.half_w + 6)
                    {
                        cost += 4000 - dd * 10;
                    }
                });

                if(cost < best_cost)
                {
                    best_cost = cost;
                    best_x = cx;
                }
            }

            return best_x;
        }
#endif

        // ---------------------------------------------------------------- presentation
        void place_sled()
        {
            if(_ski)
            {
                place_skier();
                return;
            }

            int frame = 0;
            bn::fixed rider_dx = 0;
            bn::fixed rider_dy = RIDER_DY;
            bool cheer = _cheer;

            if(_vx < -LEAN_THRESHOLD)
            {
                frame = 1;
                rider_dx = -1;
            }
            else if(_vx > LEAN_THRESHOLD)
            {
                frame = 2;
                rider_dx = 1;
            }

            // Flying: up in an arc, with the shadow staying on the snow, doing a trick.
            int lift = 0;

            if(_air > 0)
            {
                int t = AIR_FRAMES - _air;
                lift = AIR_HEIGHT * 4 * t * _air / (AIR_FRAMES * AIR_FRAMES);
                frame = 0;
                trick_pose(_trick_mat, _trick, t, rider_dx, rider_dy, cheer);
#if defined(SB_DEV) && defined(SLED_TEST_TRICK)
                if(t == AIR_FRAMES / 2)
                {
                    BN_LOG("SHOT sled_trick_", TRICK_KEYS[_trick]);
                }
#endif
            }

            _shadow.set_visible(_air > 0);
            _shadow.set_position(draw_x(_x), draw_y(SLED_Y + 8));

            int rattle = (_speed > 2 && _air == 0 && (_frames / 3) % 2 == 0) ? 1 : 0;
            _sled.set_tiles(bn::sprite_items::sled_sled.tiles_item(), frame);
            _sled.set_position(draw_x(_x), draw_y(SLED_Y + rattle - lift));
            _rider.set_position(draw_x(_x + rider_dx), draw_y(SLED_Y + rider_dy + rattle - lift));
            _sled.set_z_order(Z_SLED);
            _rider.set_z_order(Z_RIDER);

            int rider_frame = cheer ? sb::FRAME_CHEER : sb::FRAME_SIT;

            if(rider_frame != _rider_frame)
            {
                _rider_frame = rider_frame;
                _rider.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), rider_frame);
            }

            bool visible = _crash == 0 || (_crash / 4) % 2 == 0;
            _sled.set_visible(visible);
            _rider.set_visible(visible);
        }

        // Hearts (top right) and, top left, Endless's score or how far a level's finish line is (a level has no
        // score: decision 0030).
        void update_hud()
        {
            if(_endless)
            {
                int value = score();

                if(value != _shown_score)
                {
                    _shown_score = value;
                    bn::string<24> text("Score ");
                    text.append(sb::to_text(value));
                    _score_label.set(-114, -71, text, sb::text_color::WHITE);
                }
            }

            int lives = bn::max(0, HEARTS - _crash_count);

            // Just lost one: it blinks for a moment (HEART_BLINK_FRAMES).
            if(_heart_blink > 0)
            {
                --_heart_blink;

                if((_heart_blink / 5) % 2 == 1)
                {
                    ++lives;
                }
            }

            if(lives != _shown_lives)
            {
                // All three hearts: the ones you still have in red, the lost ones greyed out on the right.
                _shown_lives = lives;
                bn::string<8> hearts, lost;

                for(int i = 0; i < HEARTS; ++i)
                {
                    (i < lives ? hearts : lost).append("@");
                }

                int lost_x = 114;
                int hearts_x = lost.empty() ? lost_x : lost_x - sb::text_width(lost);

                if(hearts.empty())
                {
                    _hearts_label.clear();
                }
                else
                {
                    _hearts_label.set(hearts_x, -71, hearts, sb::text_color::RED, sb::align::RIGHT);
                }

                if(lost.empty())
                {
                    _lost_label.clear();
                }
                else
                {
                    _lost_label.set(lost_x, -71, lost, sb::text_color::GREY, sb::align::RIGHT);
                }
            }

            if(! _endless && ! _finished)
            {
                // In steps of 10 m (a label costs a little to redraw).
                int togo = bn::max(0, _finish_d - (_final_travel >= 0 ? _final_travel : _travel.integer()));
                togo = (togo / PX_PER_METRE + 9) / 10 * 10;

                if(togo != _shown_togo)
                {
                    _shown_togo = togo;

                    if(togo == 0)
                    {
                        _togo_label.clear();
                    }
                    else
                    {
                        bn::string<24> text(sb::to_text(togo));
                        text.append(" m to go");
                        _togo_label.set(-114, -71, text, sb::text_color::WHITE);
                    }
                }
            }
        }
    };

    // =============================================================================================
    // How to play: the controls pages (sb_controls.h), the first time and under "How to play" in the pause
    // menu, followed by the shared next-ornament card. The Miyoo's screen shows a piece of the hill with your
    // sled acting out each page. Worded like Jingle Flap and Ping Pong (decision 0018). Keep these in step with
    // the game (TEXT IN SYNC): GOLDEN_EVERY, HEARTS, no brake, and the points (Endless only, decision 0030:
    // GATE_POINTS_START, GATE_POINTS_RAISE, JUMP_POINTS) only on the "Endless" page.
    // =============================================================================================
    constexpr sb::controls_label STEER_LABELS[] = {
        { sb::KEY_DPAD, "", "Steer" }, { 0, "", "through gates" },
    };
    constexpr sb::controls_label JUMP_LABELS[] = {
        { sb::KEY_DPAD, "", "Ramp" }, { 0, "", "jump the log" },
    };
    constexpr sb::controls_label HEARTS_LABELS[] = {
        { sb::KEY_DPAD, "", "Dodge" }, { 0, "Crash", "-1 @" }, { 0, "Miss gate", "-1 @" },
    };
    constexpr sb::controls_label ENDLESS_LABELS[] = {
        { 0, "Gate", "+10" }, { 0, "Gold", "gates +10" }, { 0, "Jump", "+50" }, { 0, "Together", "+100" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "Change level" }, { 0, "", "How to play" },
    };
    // Two sets (decision 0065): before the skis (Endless is hidden: no Endless page, and the Pause tip doesn't
    // mention it) and after. sled_controls::kind() maps a page number to its demo for the set in use.
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Steer", STEER_LABELS, "Miss a gate and you lose a @. Dodge the trees and rocks. There's no brake!",
          sb::KEY_DPAD },
        { "Jump", JUMP_LABELS, "Every jump is a trick!", sb::KEY_DPAD },
        { "Hearts", HEARTS_LABELS, "Reach the finish before your hearts run out!", sb::KEY_DPAD },
        { "Pause", PAUSE_LABELS, "Change level or read these pages again.", sb::KEY_START },
    };
    constexpr sb::controls_page CONTROLS_PAGES_SKIS[] = {
        CONTROLS_PAGES[0],
        CONTROLS_PAGES[1],
        CONTROLS_PAGES[2],
        { "Ski Endless", ENDLESS_LABELS, "Every 10th gate is gold: gates then score 10 more. Misses cost no @. "
          "A friend skis with you now and then: jump together!", sb::KEY_DPAD },
        { "Pause", PAUSE_LABELS, "Quit Endless and your score still counts.", sb::KEY_START },
    };
    enum controls_page_kind { PAGE_STEER, PAGE_JUMP, PAGE_HEARTS, PAGE_ENDLESS, PAGE_PAUSE };

    // The pages for this save: Endless's page only once the skis are unlocked (decision 0065).
    bn::span<const sb::controls_page> controls_pages_now()
    {
        if(sb::progress::skis_unlocked())
        {
            return CONTROLS_PAGES_SKIS;
        }

        return CONTROLS_PAGES;
    }

    // The pages' animation. It hides the game's sprites (sled_game::hide_scene()) and rides a little demo of its
    // own through the Miyoo's screen: the hill background scrolled into it, and its own sled, gates, ramp, log,
    // tree, rock and finish banner at the game's zoom, using the game's (BG priority, z) pairs (Butano has 16
    // sort layers in all).
    class sled_controls : public sb::controls_animation
    {

    public:
        explicit sled_controls(sled_game& game) :
            _game(game)
        {
        }

        void open() override
        {
            _game.hide_scene();
            make_demo();
        }

        // The next-ornament card hides the demo: its palettes go to the card (there are only 16).
        void rest() override
        {
            clear_demo();
        }

        void wake() override
        {
            make_demo();
        }

        void make_demo()
        {
            const bn::sprite_affine_mat_ptr& zoom = _game.zoom();
            _trick_mat = bn::sprite_affine_mat_ptr::create();
            _trick_mat->set_scale(ZOOM);
            _sled = make(bn::sprite_items::sled_sled, 0, zoom);
            _rider = sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_SIT);
            _rider->set_bg_priority(SPRITE_PRIORITY);
            _rider->set_affine_mat(zoom);
            _rider->set_visible(false);
            _rider_frame = sb::FRAME_SIT;
            _shadow = make(bn::sprite_items::sled_course, CF_SHADOW, zoom);

            if(sb::progress::skis_unlocked())
            {
                // The Endless page skis (decision 0065): the player's ski sheet and the long skis, like the game.
                _skier = make(ski_sheet(sb::player_character()), SKI_STRAIGHT, zoom);
                _skier_skis = make(bn::sprite_items::ski_skis, 0, zoom);
                _skier_frame = SKI_STRAIGHT;
            }

            for(int i = 0; i < GATES; ++i)
            {
                int frame = i % 2 ? CF_GATE_BLUE : CF_GATE_RED;
                _flags.push_back(make(bn::sprite_items::sled_course, frame, zoom));
                _flags.push_back(make(bn::sprite_items::sled_course, frame, zoom));
            }

            _ramp = make(bn::sprite_items::sled_ramp, 0, zoom);
            _log_l = make(bn::sprite_items::sled_course, CF_LOG_L, zoom);
            _log_r = make(bn::sprite_items::sled_course, CF_LOG_R, zoom);
            _tree = make(bn::sprite_items::sled_obstacles, LOOK_BUSH, zoom);        // (the hill's other looks)
            _rock = make(bn::sprite_items::sled_obstacles, LOOK_BOULDER, zoom);
            _banner_l = make(bn::sprite_items::sled_banner, 0, zoom);
            _banner_r = make(bn::sprite_items::sled_banner, 1, zoom);
            _fx = make(bn::sprite_items::sled_fx, 0, zoom);

            for(int i = 0; i < 2; ++i)
            {
                _puffs.push_back(make(bn::sprite_items::sled_puff, 0, zoom));
            }

            _page = -1;
            _loops = 0;
        }

        sb::controls_state frame(int page, int t) override
        {
            if(page != _page || t == 0)
            {
                _page = page;
                _note.clear();
                _hearts.clear();
                _shown_hearts = -1;
                _note_timer = 0;
                _loops = 0;
                restart();
            }

            for(bn::sprite_ptr* s : all())
            {
                s->set_visible(false);
            }

            sb::controls_state state;
            _skiing = kind(page) == PAGE_ENDLESS && _skier;

            switch(kind(page))
            {
            case PAGE_STEER:
                state = gates_page(t, false);
                break;
            case PAGE_ENDLESS:
                state = gates_page(t, true);
                break;
            case PAGE_JUMP:
                state = jump_page(t);
                break;
            case PAGE_HEARTS:
                state = hearts_page(t);
                break;
            default:
                state = pause_page(t);
                break;
            }

            if(_note_timer > 0 && --_note_timer == 0)
            {
                _note.clear();
            }

            return state;
        }

        void close() override
        {
            clear_demo();
            _game.show_scene();
        }

        void clear_demo()
        {
            _sled.reset();
            _rider.reset();
            _skier.reset();
            _skier_skis.reset();
            _skiing = false;
            _shadow.reset();
            _flags.clear();
            _ramp.reset();
            _log_l.reset();
            _log_r.reset();
            _tree.reset();
            _rock.reset();
            _banner_l.reset();
            _banner_r.reset();
            _fx.reset();
            _puffs.clear();
            _trick_mat.reset();
            _note.clear();
            _hearts.clear();
            _shown_hearts = -1;
            _note_timer = 0;
        }

    private:
        static constexpr int GATES = 2;
        static constexpr int SLED_LY = 13;      // the sled's height in the Miyoo's screen (0..56 down)
        static constexpr int MID_LX = sb::CONTROLS_SCREEN_W / 2;
        static constexpr bn::fixed DEMO_SPEED = 2;

        sled_game& _game;
        bn::optional<bn::sprite_affine_mat_ptr> _trick_mat;
        bn::optional<bn::sprite_ptr> _sled, _rider, _shadow, _ramp, _log_l, _log_r, _tree, _rock, _banner_l, _banner_r,
                                     _fx, _skier, _skier_skis;
        int _skier_frame = SKI_STRAIGHT;
        bool _skiing = false;       // the Endless page: a skier instead of the sled (decision 0065)
        bn::vector<bn::sprite_ptr, GATES * 2> _flags;
        bn::vector<bn::sprite_ptr, 2> _puffs;
        sb::label _note;            // "+20" (the Endless page), "Spin!", "Paused"
        sb::label _hearts;          // the hearts page: "@@@"
        int _note_timer = 0;
        int _page = -1;
        int _loops = 0;             // how many times this page's demo has started again
        int _rider_frame = sb::FRAME_SIT;
        int _shown_hearts = -1;

        // The demo ride: course coordinates, like the game.
        bn::fixed _x, _vx, _travel, _speed;
        int _air = 0;
        int _trick = 0;
        int _crash = 0;
        int _step = 0;              // how far the page's little story has got
        bool _cheer = false;

        // Which demo a page number shows: the set without the skis has no Endless page (decision 0065).
        static int kind(int page)
        {
            if(! sb::progress::skis_unlocked() && page >= PAGE_ENDLESS)
            {
                return page + 1;
            }

            return page;
        }

        static bn::sprite_ptr make(const bn::sprite_item& item, int frame, const bn::sprite_affine_mat_ptr& zoom)
        {
            bn::sprite_ptr sprite = item.create_sprite(0, 0, frame);
            sprite.set_bg_priority(SPRITE_PRIORITY);
            sprite.set_affine_mat(zoom);
            sprite.set_visible(false);
            return sprite;
        }

        bn::vector<bn::sprite_ptr*, 24> all()
        {
            bn::vector<bn::sprite_ptr*, 24> list;
            bn::optional<bn::sprite_ptr>* singles[] = { &_sled, &_rider, &_shadow, &_ramp, &_log_l, &_log_r, &_tree,
                                                        &_rock, &_banner_l, &_banner_r, &_fx, &_skier, &_skier_skis };

            for(bn::optional<bn::sprite_ptr>* s : singles)
            {
                if(*s)
                {
                    list.push_back(&**s);
                }
            }

            for(bn::sprite_ptr& s : _flags)
            {
                list.push_back(&s);
            }

            for(bn::sprite_ptr& s : _puffs)
            {
                list.push_back(&s);
            }

            return list;
        }

        void restart()
        {
            _x = 0;
            _vx = 0;
            _travel = 0;
            _speed = DEMO_SPEED;
            _air = 0;
            _crash = 0;
            _step = 0;
            _cheer = false;
            set_flying(false);
        }

        // The sled and rider use the trick's matrix while flying.
        void set_flying(bool flying)
        {
            if(_sled && _trick_mat)
            {
                const bn::sprite_affine_mat_ptr& mat = flying ? *_trick_mat : _game.zoom();
                _sled->set_affine_mat(mat);
                _rider->set_affine_mat(mat);
            }
        }

        // Butano position of a point of the Miyoo's screen.
        static bn::fixed bx(bn::fixed lx)
        {
            return sb::CONTROLS_SCREEN_X + lx - 120;
        }

        static bn::fixed by(bn::fixed ly)
        {
            return sb::CONTROLS_SCREEN_Y + ly - 80;
        }

        // Shows a sprite at course point (x, d), as the game draws it (zoomed, the sled at SLED_LY).
        void put(bn::sprite_ptr& s, bn::fixed x, bn::fixed d, int z)
        {
            bn::fixed ly = SLED_LY + (d - _travel) * ZOOM;

            if(ly < -24 || ly > sb::CONTROLS_SCREEN_H + 24)
            {
                return;
            }

            s.set_position(bx(MID_LX + x * ZOOM), by(ly));
            s.set_z_order(z);
            s.set_visible(true);
        }

        int z_at(bn::fixed d) const
        {
            return d > _travel ? Z_FRONT : Z_BEHIND;
        }

        void put_gate(int index, int x, int d, int half, int frame)
        {
            _flags[index * 2].set_tiles(bn::sprite_items::sled_course.tiles_item(), frame);
            _flags[index * 2 + 1].set_tiles(bn::sprite_items::sled_course.tiles_item(), frame);
            put(_flags[index * 2], x - half, d, z_at(d));
            put(_flags[index * 2 + 1], x + half, d, z_at(d));
        }

        void put_banner(int d)
        {
            put(*_banner_l, -32, d, Z_FRONT);
            put(*_banner_r, 32, d, Z_FRONT);
        }

        // The hill background, scrolled with the ride (its middle in the Miyoo's screen).
        void place_hill()
        {
            bn::fixed y = -(_travel * ZOOM);
            y -= (y / 256).floor_integer() * 256;
            _game.hill().set_position(bx(MID_LX), y);
        }

        // Steers like the game (the same slide), towards x `target`. Returns the d-pad pressed.
        int steer_to(bn::fixed target)
        {
            bn::fixed ahead = _x + _vx * 8;
            int dpad = ahead > target + 2 ? -1 : ahead < target - 2 ? 1 : 0;
            bn::fixed grip = _air > 0 ? bn::fixed(1) / 3 : bn::fixed(1);

            if(dpad < 0)
            {
                _vx -= (_vx > 0 ? STEER_COUNTER_ACCEL : STEER_ACCEL) * grip;
            }
            else if(dpad > 0)
            {
                _vx += (_vx < 0 ? STEER_COUNTER_ACCEL : STEER_ACCEL) * grip;
            }
            else if(_air == 0)
            {
                _vx *= STEER_FRICTION;
            }

            _vx = bn::clamp(_vx, -STEER_MAX, STEER_MAX);
            _x += _vx;
            return dpad;
        }

        // The sled and rider (leaning with the slide, up in an arc doing a trick when flying, blinking after a
        // crash, the shadow on the snow).
        void place_sled()
        {
            if(_skiing)
            {
                // Skiing: carving with the slide, bobbing when straight (the Endless page has no jumps or crashes).
                int ski = _vx < -LEAN_THRESHOLD ? SKI_TURN_LEFT : _vx > LEAN_THRESHOLD ? SKI_TURN_RIGHT :
                          (_travel.integer() / 20) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;

                if(ski != _skier_frame)
                {
                    _skier_frame = ski;
                    _skier->set_tiles(ski_sheet(sb::player_character()).tiles_item(), ski);
                }

                _skier_skis->set_tiles(bn::sprite_items::ski_skis.tiles_item(),
                                       skis_frame_for(ski, sb::player_character()));
                put(*_skier, _x, _travel + SKI_DY, Z_RIDER);
                put(*_skier_skis, _x, _travel + SKI_DY + SKIS_DY, Z_SLED);
                return;
            }

            int frame = _vx < -LEAN_THRESHOLD ? 1 : _vx > LEAN_THRESHOLD ? 2 : 0;
            bn::fixed rider_dx = frame == 1 ? -1 : frame == 2 ? 1 : 0;
            bn::fixed rider_dy = RIDER_DY;
            bool cheer = _cheer;
            int lift = 0;

            if(_air > 0)
            {
                int t = AIR_FRAMES - _air;
                lift = AIR_HEIGHT * 4 * t * _air / (AIR_FRAMES * AIR_FRAMES);
                frame = 0;
                trick_pose(*_trick_mat, _trick, t, rider_dx, rider_dy, cheer);
                put(*_shadow, _x, _travel + 8, Z_BEHIND);
            }

            int rider_frame = cheer ? sb::FRAME_CHEER : sb::FRAME_SIT;

            if(rider_frame != _rider_frame)
            {
                _rider_frame = rider_frame;
                _rider->set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), rider_frame);
            }

            if(_crash > 0 && (_crash / 4) % 2 == 1)
            {
                return;     // blinking
            }

            _sled->set_tiles(bn::sprite_items::sled_sled.tiles_item(), frame);
            put(*_sled, _x, _travel - lift, Z_SLED);
            put(*_rider, _x + rider_dx, _travel + rider_dy - lift, Z_RIDER);
        }

        void note(const bn::string_view& text, sb::text_color color, int frames)
        {
            _note.set(bx(MID_LX).round_integer(), by(SLED_LY + 22).round_integer(), text, color, sb::align::CENTER);
            _note_timer = frames;
        }

        void show_hearts(int count)
        {
            if(count == _shown_hearts)
            {
                return;
            }

            _shown_hearts = count;
            bn::string<8> text;

            for(int i = 0; i < count; ++i)
            {
                text.append("@");
            }

            _hearts.set(bx(sb::CONTROLS_SCREEN_W - 3).round_integer(), by(7).round_integer(), text,
                        sb::text_color::RED, sb::align::RIGHT);
        }

        // ---- Steer (a level): red, blue, red, blue: no golden gate in a level (decision 0067). Endless: red, blue, a
        // golden gate that sparkles, then blue, with the points: "+10", "+10", "Gates +20!", "+20" (decision 0034).
        sb::controls_state gates_page(int t, bool points)
        {
            constexpr int COUNT = 4;
            constexpr int FIRST = 70;
            constexpr int SPACING = 90;
            constexpr int GOLD = 2;         // the third gate is golden
            auto gate_d = [&](int i) { return FIRST + i * SPACING; };
            auto gate_x = [&](int i) { return i % 2 ? -10 : 10; };

            if(_travel > gate_d(COUNT - 1) + 70)
            {
                restart();
            }

            (void) t;
            _travel += _speed;

            if(_step < COUNT && _travel >= gate_d(_step) - 6)
            {
                bool golden = points && _step == GOLD;

                if(points)
                {
                    int value = GATE_POINTS_START + (_step >= GOLD ? GATE_POINTS_RAISE : 0);
                    bn::string<16> text(golden ? "Gates +" : "+");
                    text.append(sb::to_text(value));

                    if(golden)
                    {
                        text.append("!");
                    }

                    note(text, sb::text_color::YELLOW, golden ? 60 : 40);
                }

                if(golden)
                {
                    _fx->set_tiles(bn::sprite_items::sled_fx.tiles_item(), 0);
                }

                ++_step;
            }

            sb::controls_state state;
            int next = bn::min(_step, COUNT - 1);
            state.dpad = steer_to(gate_x(next));
            place_hill();

            for(int i = 0; i < GATES; ++i)
            {
                int g = bn::max(0, _step - 1) + i;

                if(g < COUNT)
                {
                    put_gate(i, gate_x(g), gate_d(g), 26, points && g == GOLD ? CF_GATE_GOLD :
                                                          g % 2 ? CF_GATE_BLUE : CF_GATE_RED);
                }
            }

            // A sparkle over the sled right after the golden gate.
            if(points && _step > GOLD && _travel < gate_d(GOLD) + 40)
            {
                put(*_fx, _x, _travel - 14, Z_FX);
            }

            place_sled();
            return state;
        }

        // ---- Jump: a ramp with a log behind it; the sled flies over the log doing a trick (a different one each
        // time round). No points (they're on the Endless page).
        sb::controls_state jump_page(int t)
        {
            constexpr int PERIOD = 130;
            constexpr int RAMP_D = 60;
            int lt = t % PERIOD;

            if(lt == 0)
            {
                restart();
                _trick = _loops % TRICK_COUNT;
                ++_loops;
            }

            if(_air > 0 && --_air == 0)
            {
                _speed += RAMP_BONUS;
                set_flying(false);
            }
            else if(_air == 0)
            {
                _speed = bn::max(DEMO_SPEED, _speed - SPEED_EASE_DOWN);
            }

            _travel += _speed;

            if(_air == 0 && _step == 0 && _travel >= RAMP_D - 8)
            {
                _step = 1;
                _air = AIR_FRAMES;
                _speed = bn::max(_speed, LAUNCH_SPEED);
                set_flying(true);
                note(TRICK_NAMES[_trick], sb::text_color::YELLOW, AIR_FRAMES);
            }

            sb::controls_state state;
            state.dpad = steer_to(0);
            place_hill();
            put(*_ramp, 0, RAMP_D, Z_BEHIND);
            put(*_log_l, -16, RAMP_D + LOG_AFTER_RAMP, z_at(RAMP_D + LOG_AFTER_RAMP));
            put(*_log_r, 16, RAMP_D + LOG_AFTER_RAMP, z_at(RAMP_D + LOG_AFTER_RAMP));
            place_sled();
            return state;
        }

        // ---- Hearts: the sled dodges a bush, rides past a gate ("Missed!", a heart lost: decisions 0034 and 0067),
        // hits a boulder ("Crash!", another), then rides over the finish line with one left and cheers.
        sb::controls_state hearts_page(int t)
        {
            constexpr int TREE_D = 70;
            constexpr int GATE_D = 150;
            constexpr int GATE_X = -26;         // (narrower than a real gate, to fit the little screen)
            constexpr int GATE_HALF = 16;
            constexpr int ROCK_D = 240;
            constexpr int FINISH_D = 360;

            if(_travel > FINISH_D + 90)
            {
                restart();
            }

            (void) t;

            if(_crash > 0)
            {
                --_crash;
            }

            _speed = bn::min(DEMO_SPEED, _speed + SPEED_EASE_UP);
            _travel += _speed;
            sb::controls_state state;

            // Dodge the tree (steer out and back), go straight past the gate, then ride straight at the rock.
            bn::fixed target = _travel > TREE_D - 70 && _travel < TREE_D + 20 ? bn::fixed(30) : bn::fixed(0);
            state.dpad = _crash > 0 ? 0 : steer_to(target);

            if(_crash > 0)
            {
                _vx *= STEER_FRICTION;
                _x += _vx;
            }

            if(_step == 0 && _travel >= GATE_D - 6)
            {
                _step = 1;
                note("Missed!", sb::text_color::RED, 40);
            }

            if(_step == 1 && _travel >= ROCK_D - 10)
            {
                _step = 2;
                _crash = CRASH_FRAMES * 2 / 3;
                _speed *= CRASH_SPEED_FACTOR;
                _vx = -CRASH_BUMP;
                note("Crash!", sb::text_color::RED, 40);
                _fx->set_tiles(bn::sprite_items::sled_fx.tiles_item(), 2);
            }

            if(_step == 2 && _travel >= FINISH_D - 8)
            {
                _step = 3;
                _cheer = true;
                note("Finish!", sb::text_color::YELLOW, 60);
            }

            show_hearts(HEARTS - bn::min(_step, 2));
            place_hill();
            put(*_tree, 0, TREE_D, z_at(TREE_D));
            put_gate(0, GATE_X, GATE_D, GATE_HALF, CF_GATE_RED);
            put(*_rock, 0, ROCK_D, z_at(ROCK_D));
            put_banner(FINISH_D);

            if(_step == 2 && _travel < ROCK_D + 16)
            {
                put(*_fx, 0, ROCK_D - 6, Z_FX);
            }

            place_sled();
            return state;
        }

        // ---- Pause: Start, and the hill stops.
        sb::controls_state pause_page(int t)
        {
            sb::controls_state state;
            int lt = t % 100;

            if(lt == 0)
            {
                restart();
            }

            if(lt < 36)
            {
                _travel += _speed;
            }

            if(lt >= 30 && lt < 40)
            {
                state.pressed = sb::KEY_START;
            }

            place_hill();
            place_sled();

            if(lt == 36)
            {
                _note.set(bx(MID_LX).round_integer(), by(SLED_LY + 26).round_integer(), "Paused",
                          sb::text_color::WHITE, sb::align::CENTER);
                _note_timer = 0;
            }
            else if(lt == 0)
            {
                _note.clear();
            }

            return state;
        }
    };

    // The modes (sb::mode_menu): Downhill's levels (ornaments) and Endless (high score only, hidden until the skis
    // are unlocked: decision 0065).
    enum sled_mode { MODE_DOWNHILL, MODE_ENDLESS };
    constexpr sb::game_mode MODES[] = {
        { "Downhill", sb::mode_levels::LOCKED },
        { "Endless", sb::mode_levels::NONE, "High score only" },
    };

    int g_mode_choice = MODE_DOWNHILL;
    int g_level_choice = 0;

    bool choose_mode(sled_game& game)
    {
        game.wait_aside();

        // The mode headers with Easy / Medium / Hard (ornament locks) and Endless's Play, and the next ornament
        // goal below (sb_ui.h). On the right, clear of your sled (it waits at the top middle), just above the
        // goal box.
        // Endless is hidden until Cherry gives you the skis (decision 0065): only Downhill's levels before that.
        bn::span<const sb::game_mode> modes(MODES);

        if(! sb::progress::skis_unlocked())
        {
            modes = modes.first(1);
            g_mode_choice = MODE_DOWNHILL;
        }

        SB_EV("sled modes ", modes.size(), sb::progress::skis_unlocked() ? " skis" : " no_skis");
        bool chosen = sb::mode_menu(sb::GAME_SLED, modes, g_mode_choice, g_level_choice, 17, 4);
        sb::panel_clear();
        return chosen;
    }

    // The Endless best as text, "1234 by Adam" ("1234  Adam" compact; empty if nobody has ridden it yet, "---"
    // when not compact).
    bn::string<40> endless_record_text(bool compact)
    {
        bn::string<40> text;
        int value = sb::extra_score(SLED_ENDLESS_SLOT);

        if(value > 0)
        {
            text.append(sb::to_text(value));
            text.append(compact ? "  " : " by ");
            text.append(sb::extra_name(SLED_ENDLESS_SLOT));
        }
        else if(! compact)
        {
            text.append("---");
        }

        return text;
    }

    // "12 gates  2 tricks" (and, for Endless, "480 m  " in front: where the score came from; a level's metres are on
    // the line above).
    bn::string<40> breakdown_text(const sled_game& game, bool endless)
    {
        bn::string<40> text;

        if(endless)
        {
            text.append(sb::to_text(game.metres()));
            text.append(" m  ");
        }

        text.append(sb::to_text(game.gates_passed()));
        text.append(game.gates_passed() == 1 ? " gate  " : " gates  ");

        text.append(sb::to_text(game.jumps()));
        text.append(game.jumps() == 1 ? " trick" : " tricks");
        return text;
    }

    [[maybe_unused]] void log_run(const char* what, const sled_game& game, int level)
    {
        SB_EV("sled ", what, " level ", level, game.cleared() ? " cleared" : " wipeout", " score ", game.score(),
              " m ", game.metres(), " bonus ", game.bonus(), " gates ", game.gates_passed(), "/",
              game.gates_passed() + game.gates_missed(), " gold ", game.golden_passed(), " jumps ", game.jumps(),
              " crashes ", game.crash_count() - game.miss_hearts(), " miss_hearts ", game.miss_hearts(), " frames ",
              game.run_frames(), " seed ", game.seed());
        (void) what;
        (void) game;
        (void) level;
    }

    // Endless, quit from the pause menu: the score so far is saved as if the run had ended (Adam's checkpoint
    // review: quitting used to throw it away). A new record gets a short message; otherwise it goes quietly.
    void save_endless_on_quit(sled_game& game)
    {
        int score = game.score();

        if(game.run_frames() == 0 || score <= 0)
        {
            return;     // quit during the countdown
        }

        bool record = sb::submit_extra(SLED_ENDLESS_SLOT, score, sb::player_character());
        SB_EV("sled endless quit score ", score, " m ", game.metres(), " bonus ", game.bonus(), record ? " record" : "");

        if(record)
        {
            game.hide_hud();
            sb::sfx(bn::sound_items::sfx_record);
            bn::string<32> line("Score ");
            line.append(sb::to_text(score));
            sb::message("New Endless record!", line, "(saved when you quit)");
        }
    }

    // Blinks "NEW RECORD!" for a moment, then asks what next. Returns true to ride again.
    bool results_menu(bool record, const bn::string_view& again)
    {
        sb::label record_label;

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 26, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

#ifdef SB_DEV
            if(t == 10)
            {
                SB_SHOT("sled_results");
            }
#endif

            sb::update();
        }

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        const bn::string_view items[] = { again, "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }

    // Endless: the result box (score, where it came from, the best score). Returns true to ride again.
    bool show_endless_results(sled_game& game)
    {
        int score = game.score();
        // High score only: no ornament.
        bool record = sb::submit_extra(SLED_ENDLESS_SLOT, score, sb::player_character());
        log_run("endless over", game, -1);
        sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);

        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, golden, heading, best;
        title.set(0, -70, "Wipeout!", sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> text("Score ");
        text.append(sb::to_text(score));
        result.set(0, -56, text, sb::text_color::DARK, sb::align::CENTER);
        detail.set(0, -42, breakdown_text(game, true), sb::text_color::DARK, sb::align::CENTER);

        if(game.golden_passed() > 0)
        {
            bn::string<40> line(sb::to_text(game.golden_passed()));
            line.append(game.golden_passed() == 1 ? " gold gate: gates +" : " gold gates: gates +");
            line.append(sb::to_text(game.gate_value()));
            golden.set(0, -28, line, sb::text_color::DARK, sb::align::CENTER);
        }

        heading.set(0, -10, "{ Best {", sb::text_color::RED, sb::align::CENTER);
        best.set(0, 4, endless_record_text(false), sb::text_color::BLUE, sb::align::CENTER);
        return results_menu(record, "Ride again");
    }

    // A level: the result box. No score and no record (decision 0030): reached the finish (the ornament, the hearts
    // left), or wiped out (how far you got); the gates and tricks; then each level's ornament. Returns true to
    // ride again.
    bool show_level_results(sled_game& game, int level)
    {
        bool cleared = game.cleared();
        log_run("level over", game, level);
        bool banner = false;

        if(cleared)
        {
            // (The banner plays the jingle: the result box then doesn't.)
            banner = sb::award_ornament(sb::GAME_SLED, level, 1) > 0;
        }

        if(! banner)
        {
            sb::play_jingle(cleared ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        sb::panel(3, 0, 24, 14);
        sb::label title, result, kept_label, lost_label, detail, heading, lines[LEVEL_COUNT], hint;
        title.set(0, -70, cleared ? "Finish!" : "Wipeout!", sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> text(LEVELS[level].name);

        if(cleared)
        {
            // "Easy: made it!" and all three hearts: the ones you kept in red, the lost ones greyed out.
            int hearts = bn::max(1, HEARTS - game.crash_count());
            text.append(": made it! ");
            bn::string<8> kept, lost;

            for(int i = 0; i < HEARTS; ++i)
            {
                (i < hearts ? kept : lost).append("@");
            }

            int text_w = sb::text_width(text);
            int kept_w = sb::text_width(kept);
            int x = -(text_w + kept_w + (lost.empty() ? 0 : sb::text_width(lost))) / 2;
            result.set(x, -56, text, sb::text_color::DARK);
            kept_label.set(x + text_w, -56, kept, sb::text_color::RED);

            if(! lost.empty())
            {
                lost_label.set(x + text_w + kept_w, -56, lost, sb::text_color::GREY);
            }

            SB_EV("sled results hearts ", hearts, " lost ", game.crash_count());
        }
        else
        {
            text.append(": ");
            text.append(sb::to_text(game.metres()));
            text.append(" of ");
            text.append(sb::to_text(game.finish_metres()));
            text.append(" m");
            result.set(0, -56, text, sb::text_color::DARK, sb::align::CENTER);
        }

        detail.set(0, -44, breakdown_text(game, false), sb::text_color::DARK, sb::align::CENTER);
        heading.set(0, -30, "{ Ornaments {", sb::text_color::RED, sb::align::CENTER);

        // "Easy:  Bronze", "Medium:  reach the finish", "Hard:  locked".
        int earned = sb::progress::earned_tier(sb::GAME_SLED);

        for(int l = 0; l < LEVEL_COUNT; ++l)
        {
            bn::string<40> line(LEVELS[l].name);
            line.append(":  ");
            sb::text_color color = sb::text_color::DARK;

            if(earned >= l + 1)
            {
                line.append(sb::progress::tier_name(l + 1));
                color = sb::text_color::BLUE;
            }
            else if(sb::progress::level_unlocked(sb::GAME_SLED, l))
            {
                line.append("reach the finish");
            }
            else
            {
                line.append("locked");
            }

            lines[l].set(-72, -16 + l * 14, line, color);
        }

        if(! cleared)
        {
            hint.set(0, 26, "Reach the finish to clear it!", sb::text_color::DARK, sb::align::CENTER);
        }

        return results_menu(false, cleared ? "Ride again" : "Try again");
    }

#if defined(SLED_BOT_LOOP) && defined(SLED_AUTOPILOT)
    // Test builds only: the bot rides SLED_BOT_RUNS runs in a row (no menus, results or records) and logs each.
    #ifndef SLED_BOT_RUNS
        #define SLED_BOT_RUNS 30
    #endif
    void bot_loop(sled_game& game)
    {
        constexpr int mode = SLED_BOT_LOOP;

        for(int run = 0; run < SLED_BOT_RUNS; ++run)
        {
            if(mode >= LEVEL_COUNT)
            {
                game.reset_endless();
            }
            else
            {
                game.reset_level(mode);
            }

            while(! game.step())
            {
                sb::update();
            }

            log_run("bot", game, mode >= LEVEL_COUNT ? -1 : mode);
        }

        SB_EV("sled bot done");

        while(true)
        {
            sb::update();
        }
    }
#endif

    // The Endless best, as text.
    bn::string<16> record_value_text(int value)
    {
        return sb::to_text(value);
    }
}

// The best record shown on the map, the intro and the high score list (sb_games.h: game_info::best_text): Sled
// Dash's only record, Endless's best score, e.g. "Endless 1234 by Adam" (decision 0030: the levels keep none). It
// goes through level_record_text() as a single "level" called Endless, so the High scores details page shows one
// "Endless" row.
// Before the skis (decision 0065) Endless is hidden, so this is empty (no level rows: the details page shows a
// plain "Best ---", and the map says there's no record yet); the record itself is kept and shows again once the
// skis are unlocked.
bn::string<40> sb::sled_best_text(bool compact)
{
    if(! progress::skis_unlocked())
    {
        return bn::string<40>();
    }

    static constexpr const char* names[] = { "Endless" };
    return level_record_text(SLED_ENDLESS_SLOT, 1, names, record_value_text, compact);
}

// The record of the Endless mode, by its name (sb_games.h: game_info::mode_record), for the next-ornament card in
// Endless ("Best: 1234  Adam"). It is the same record as sled_best_text(), so the High scores screen doesn't list it
// again under "Other modes" (a mode named like one of the game's level rows is shown once).
bool sb::sled_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index != 0 || ! progress::skis_unlocked())      // (hidden until the skis: decision 0065)
    {
        return false;
    }

    name = "Endless";
    text = endless_record_text(true);
    return true;
}

void sb::sled_run()
{
    bn::bg_palettes::set_transparent_color(bn::color(29, 30, 31));
#ifdef SLED_TEST_PLAYER
    set_player_character(SLED_TEST_PLAYER);     // test builds: ride as character <id> (who pushes, who cheers)
#endif

    {
        sled_game game;
        game.reset_level(g_level_choice);
        play_music(bn::music_items::sled_song);
        fade_in();

        // How to play: the picture pages (sb_controls.h), the first time and under "How to play" in the pause menu.
        sled_controls controls(game);

#if defined(SLED_BOT_LOOP) && defined(SLED_AUTOPILOT)
        set_controls_pages(controls_pages_now(), &controls, GAME_SLED);
        bot_loop(game);
#endif

#if defined(SLED_TEST_FINISH) || defined(SLED_TEST_TRICK) || defined(SLED_TEST_WIPEOUT) || \
    defined(SLED_TEST_OBSTACLES) || defined(SLED_TEST_MISS) || defined(SLED_TEST_CALM)
        // Test builds: no pages or menu, straight onto the hill.
        set_controls_pages(controls_pages_now(), &controls, GAME_SLED);
        bool skip_menu = true;
        bool play = true;
    #if defined(SLED_TEST_FINISH)
        g_mode_choice = MODE_DOWNHILL;
        g_level_choice = bn::clamp(SLED_TEST_FINISH + 0, 0, LEVEL_COUNT - 1);
    #elif defined(SLED_TEST_WIPEOUT)
        g_mode_choice = SLED_TEST_WIPEOUT + 0 >= LEVEL_COUNT ? MODE_ENDLESS : MODE_DOWNHILL;
        g_level_choice = bn::clamp(SLED_TEST_WIPEOUT + 0, 0, LEVEL_COUNT - 1);
    #elif defined(SLED_TEST_MISS)
        g_mode_choice = SLED_TEST_MISS + 0 >= LEVEL_COUNT ? MODE_ENDLESS : MODE_DOWNHILL;
        g_level_choice = bn::clamp(SLED_TEST_MISS + 0, 0, LEVEL_COUNT - 1);
    #elif defined(SLED_TEST_CALM)
        g_mode_choice = MODE_ENDLESS;   // ski Endless, straight into a calm stretch (decision 0067)
        g_level_choice = 0;
    #else
        g_mode_choice = MODE_DOWNHILL;
        g_level_choice = 0;
    #endif
#else
        bool skip_menu = false;
        bool play = game_intro_pages(GAME_SLED, controls_pages_now(), controls);
#endif

        if(play)
        {
            while(skip_menu || choose_mode(game))
            {
                bool endless = g_mode_choice == MODE_ENDLESS;

                if(endless)
                {
                    game.reset_endless();
                }
                else
                {
#ifdef SLED_TEST_FINISH
                    if(skip_menu)
                    {
                        game.reset_level(g_level_choice, LEVELS[g_level_choice].length - 480);
    #ifdef SLED_TEST_FINISH_LOSE
                        game.test_finish_lose_setup(LEVELS[g_level_choice].length - 480);
    #endif
                    }
                    else
#endif
                    {
                        game.reset_level(g_level_choice);
                    }
                }

#if defined(SLED_TEST_WIPEOUT)
                if(skip_menu)
                {
                    game.test_wipeout_setup();
                }
#elif defined(SLED_TEST_OBSTACLES)
                if(skip_menu)
                {
                    game.test_obstacles_setup();
                }
#elif defined(SLED_TEST_MISS)
                if(skip_menu)
                {
                    game.test_miss_setup();
                }
#endif
                skip_menu = false;
                game.wait_aside();      // (where it waited during the menu: the countdown slides it back)

                bool quit = false;

                while(true)
                {
                    if(game.step())
                    {
                        break;
                    }

                    update();

                    if(bn::keypad::start_pressed() && ! game.wiping() && ! game.cheering())
                    {
                        game.set_hud_visible(false);
                        bool leave = game_pause();
                        game.set_hud_visible(true);

                        if(leave)
                        {
                            quit = true;
                            break;
                        }
                    }
                }

                game.end_cheer();               // (the crowd goes before the results box: palettes)

                if(quit)
                {
                    if(endless)
                    {
                        save_endless_on_quit(game);     // the score so far still counts
                    }
                    else
                    {
                        log_run("level quit", game, g_level_choice);    // nothing is kept
                    }

                    if(change_level_chosen())
                    {
                        // Start > Change level (sb_ui.h): back to the top of the hill and the mode menu.
                        game.hide_hud();
                        game.reset_level(g_level_choice);
                        continue;
                    }

                    break;
                }

                game.hide_hud();

                if(! (endless ? show_endless_results(game) : show_level_results(game, g_level_choice)))
                {
                    break;
                }

                // Ride again: back to the top of the hill before the mode menu (not over the finish line).
                game.reset_level(g_level_choice);
                play_music(bn::music_items::sled_song);
            }
        }

        fade_out();
        game.hide_hud();
        game.end_wipe();                    // (the colours back before the map)
        set_controls_pages({}, nullptr);    // the pause menu forgets the pages (and the card's mode)
    }

    panel_clear();
}
