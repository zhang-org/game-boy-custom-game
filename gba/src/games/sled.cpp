// Snow Dash: ride down Cascade Mountain to the finish line, plus an Endless ride.
//
// Two modes (the mode picker, sb::mode_menu; docs/decisions/0016-mode-menu-one-list.md):
// - Downhill (the main mode, ornaments): pick a level (Easy, Medium or Hard) and ride to the finish line at the
//   bottom of the hill with HEARTS hearts. A crash costs a heart and most of your speed; losing the last one is a
//   wipeout. A level has red and blue gates again (decision 0067, LEVEL_GATES; 0065 had taken them out): riding past
//   one costs a heart too (MISSED_GATE_COSTS_HEART). (The golden gates are gone everywhere: decision 0069.)
//   Reaching the finish clears the level: Bronze = Easy, Silver = Medium, Gold = Hard. No timer, no ghost.
//   Every ride is a new random hill, laid out from the level's row in LEVELS (length, speed, difficulty tiers),
//   so it's never the same ride twice; the safe line (see "The hill") keeps it passable. A level has no points
//   and no score (stage 4, docs/decisions/0030-sled-level-scoring-removed.md): the tricks are there for fun, and
//   the results box shows how far you got, not a score.
// - Endless (high score only): the same random hill with no end. It speeds up (ENDLESS_PACES) and gets tighter (a tier
//   every ENDLESS_TIER_EVERY pixels), HEARTS hearts (only crashes cost one: a missed gate just scores nothing). Quitting
//   from the pause menu keeps the score. Hidden until the skis are unlocked
//   (sb::progress::skis_unlocked(), decision 0065): not in the mode menu, no Endless how-to page
//   (controls_pages_now()), no record on the map or the High scores screen (sled_best_text(), sled_mode_record()).
//   Endless is skied (decision 0065, "skiing" below): the player rides their ski sheet instead of the sled. Cherry (who
//   gave them the skis on the map) leads them off at the start and leaves by a path through the trees; every VISIT_GATES
//   gates they ride through she comes by for a jump together (a visit, decision 0069: VISIT_SETUPS ramps, PAIR_TRICKS);
//   at a wipeout she skis round everything to them and helps them up. Playing as Cherry: Charly, Billy and Bo.
// The banks (decision 0069): the forest on both sides is background, put together at random while you ride from the
//   pieces in sled_hill.bmp (sled_bank.h): forest, clearings, a path in, a path out, open snow below a level's finish.
//   Everyone who comes by comes and goes on a path, a real gap in the trees, and is drawn until they're off the screen.
// Family on the sides (decision 0034): now and then someone in the family (every other time a brother or sister) comes
//   down a path and waves, or sleds alongside for a bit and goes out by another path. Just for show.
// The family (decision 0034): at the top of a level the player's brother or sister pushes the sled off during the
//   countdown and "GO!" (family_pushers(): a Wang gets the other two, Cherry gets Charly, Bo and Billy: decision
//   0063; on skis Cherry leads instead, or Charly, Billy and Bo for Cherry: decision 0067); at a level's finish line
//   everyone else runs in from both sides and cheers
//   at the bottom (finish_cheer(); A skips to the results).
// Scoring, Endless only (decisions 0023, 0030 and 0069): a point per metre (PX_PER_METRE pixels), a gate you ride
//   through is GATE_POINTS_START (+10), a jump JUMP_POINTS, and a jump together with a friend TOGETHER_POINTS, once a
//   visit; it makes every gate after it GATE_POINTS_RAISE more (+20, +30 ...: gate_value()). In the air the rider does a
//   trick in both modes (trick_pose()).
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
// Test switches (make USERFLAGS=..., with -DSBT_CORE_GAME=2; DEVELOPMENT_NOTES section 10):
//   SBT_SLED_BOT=1|2|3       a bot steers (weak / average / strong)
//   SBT_SLED_BOT_LOOP=0|1|2|3      with SBT_SLED_BOT: rides level 0-2 (or 3 = Endless) SBT_SLED_BOT_RUNS times in a row
//                              with no menus, logging "EV sled bot ..." per run, then "EV sled bot done"
//   SBT_SLED_FINISH=0|1|2     starts that level a few seconds before its finish line (banner, celebration, the
//                              results and the ornament), "SHOT sled_finish" as you cross it
//   SBT_SLED_FINISH_LOSE=<digits>  with SBT_SLED_FINISH: a crash (1) or a missed test gate (2) per digit on the
//                              run-in, to check the hearts at the finish (test_finish_lose_setup())
//   SBT_SLED_TRICK=0..3 | 9   starts Easy with a ramp straight ahead after every section: that trick (spin, flip,
//                              hands, roll) on every jump, or 9 = each in turn; "SHOT sled_trick_<name>" mid-air
//   SBT_SLED_NO_LAUNCH        the old jumps that landed on the log, to compare
//   SBT_SLED_WIPEOUT=0..3     starts that level (3 = Endless) with one heart left and a rock straight ahead: the
//                              wipeout scene ("SHOT sled_wipeout_slowmo" / _tumble / _landed / _stamp), then the
//                              results box
//   SBT_SLED_OBSTACLES        starts Easy with every obstacle look in rows across the hill ("SHOT sled_obstacles")
//   SBT_SLED_MISS=0..3        starts that level (3 = Endless) with three gates far off the sled's straight way down:
//                              a level loses a heart at each ("SHOT sled_missed"), the third is the wipeout; Endless
//                              loses none.
//   SBT_SLED_SKIS               (sb_progress.cpp) the skis are always unlocked: Endless in the menu, pages, records
//   SBT_SLED_PLAYER=<id>      rides as that character (sb::chr): who pushes at the top, who cheers at the finish
// The family (decision 0034): every run, the dev ROM logs "EV sled push <names>" and "SHOT sled_push"; a level's
//   finish "EV sled finish crowd 9", "SHOT sled_cheer_run" (twice, mid run-in) and "SHOT sled_cheer"; a level's
//   results box "SHOT sled_results".
//
//   SBT_SLED_SKIS with SBT_SLED_WIPEOUT=3 / SBT_SLED_MISS=3: straight onto skis. Every Endless run logs
//   "EV sled ski teacher ...", "SHOT sled_ski_teacher" / "sled_ski_wave"; a ski wipeout "EV sled ski <name> skis in to
//   help you up" and "SHOT sled_ski_helper_coming" / "sled_ski_helper" / "sled_ski_helper_pull" / "sled_ski_helper_up".
//   SBT_SLED_CALM (decision 0069): ski Endless with no teacher and one friend's visit after another (open sections between,
//   ramps at x 0, for a skier who isn't steered). SBT_SLED_TOGETHER=0..3 (match, five, switch, mirror) and
//   SBT_SLED_SETUP=0..3 (side, big, follow, triple) pick the trick and the ramps. A visit logs "EV sled visit earned",
//   "... laid <setup> <trick>", "... <name> skis in", "... jumps <n>", "... pair <trick> <setup>", "EV sled together <n>",
//   "... <name> gone ... together|missed", "SHOT sled_visit" (SBT_SLED_CALM only: every 12 frames, every frame of the trick),
//   "sled_visit_points" and "sled_gates_now".
//   SBT_SLED_SEED=<n>: every run is hill <n>.
//   SBT_SLED_WIPE_SEED=<runs> (decision 0069): that many ski wipeouts in a row, each somewhere else (the same ones every
//   time; with SBT_SLED_CALM in the middle of a visit), logging "EV sled wipe seed ... helper ok|NO WAY over <n>" and
//   "EV sled wipe done". In every dev ROM "CHECK FAIL sled buddy over something" means a skier was drawn over something.
//   The side family's paths: "SHOT sled_side_path_in" / "sled_side_path_out" / "sled_side_walk_in".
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
#include "bn_sound_items.h"
#include "bn_sprite_items_sled_banner.h"
#include "bn_sprite_items_sled_course.h"
#include "bn_sprite_items_sled_fx.h"
#include "bn_sprite_items_sled_obstacles.h"
#include "bn_sprite_items_sled_puff.h"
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
#include "sb_scores.h"
#include "sb_snow.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_variants.h"
#include "sled_bank.h"

namespace
{
    using sled::course_random;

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
    // Tuned with the bots (SBT_SLED_BOT_LOOP; numbers in decision 0023): Easy is cleared by nearly everyone, Hard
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
        { "Hard",     7200,  { 2.25,  0.15, 1400,  2.85 }, 4, 6 },    // (25% slower since decision 0088)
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

    // Scoring (Endless only; decisions 0023, 0030 and 0069). Riding scores a point per metre: about 12 a second at the
    // start, 24 at the top speed. A gate starts at GATE_POINTS_START; every Together! jump you land with a friend makes
    // all the gates after it worth GATE_POINTS_RAISE more (+10, then +20, +30 ...). Riding through VISIT_GATES gates
    // brings the friend (a miss doesn't count, and doesn't start the count again). Any other jump is JUMP_POINTS. The
    // levels score nothing.
    constexpr int PX_PER_METRE = 10;
    constexpr int GATE_POINTS_START = 10;       // TEXT IN SYNC: the "Ski Endless" how-to page says "Gate +10" ...
    constexpr int GATE_POINTS_RAISE = 10;       // ... and "gates then score 10 more"
    constexpr int VISIT_GATES = 10;             // ... never told to the player (decision 0080)
    constexpr int JUMP_POINTS = 50;             // ... "Jump +50"
    constexpr int TOGETHER_POINTS = 100;        // ... "Together +100": once a visit, instead of JUMP_POINTS

    constexpr int AIR_FRAMES = 42;              // time in the air after a ramp
    constexpr int AIR_HEIGHT = 16;              // how high the sled flies
    constexpr bn::fixed RAMP_BONUS = 0.5;       // extra speed when you land
    constexpr bn::fixed SPEED_EASE_UP = bn::fixed(1) / 50;   // how quickly you pick up speed
    constexpr bn::fixed SPEED_EASE_DOWN = bn::fixed(1) / 16; // ... and lose it
#ifdef SBT_SLED_NO_LAUNCH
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
    // The ramps (an IT_RAMP's variant). All but the plain one are a friend's visit's (decision 0069).
    enum ramp_kind { RAMP_PLAIN, RAMP_BIG, RAMP_SMALL, RAMP_SMALL_LAST, RAMP_KIND_COUNT };

    struct ramp_def
    {
        int half;               // hit it within this many pixels of its middle
        int air;                // frames in the air
        int height;             // how high
        int art_half, art_top;  // what it covers on the snow (for laying things out clear of it)
    };

    constexpr ramp_def RAMPS[RAMP_KIND_COUNT] = {
        { RAMP_HALF, AIR_FRAMES, AIR_HEIGHT, 23, -13 },
        { 46, AIR_FRAMES, 22, 51, -17 },        // the big one you share
        { RAMP_HALF, 24, 8, 22, 2 },            // three in a row: two quick hops ...
        { RAMP_HALF, 36, 14, 22, 2 },           // ... and the last, a bit higher
    };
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
    constexpr int START_CLEAR_SKI = 340;        // ... on skis: room for the friends who lead you off to turn away and
                                                // leave by their path (decision 0069)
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
    constexpr int CROWD_AFTER = 44;             // the crowd stands this far below where the sled stops ...
    constexpr int CROWD_SPACING = 20;           // ... in a shallow V, this far apart
    constexpr int CROWD_RUN_FROM = 160;         // they run in from this far out to the sides (off screen)
    constexpr bn::fixed CROWD_RUN_SPEED = bn::fixed(5) / 2;
    // Family on the sides (decision 0034): now and then there's a path through the trees on one side (decision 0069:
    // a real gap, sled_bank.h) and someone in the family comes down it: walks in, waves as you go by and walks back up
    // it, or sleds alongside you past a clearing and goes out by another path. Just for show: no collision, no effect
    // on the run, always out at the bank (never among the obstacles). The player's brothers and sisters come every
    // other time (side_family_pick()).
    constexpr bool SIDE_FAMILY = true;
    constexpr int OPEN_FIRST = 600;             // the first one is at least this far down the hill
    constexpr int OPEN_SLED_LEN = 320;          // a sledder's way out starts this far below the top of the way in (or a
                                                // piece further)
    constexpr int OPEN_GAP_MIN = 650;           // from the end of one to the start of the next ...
    constexpr int OPEN_GAP_MAX = 1000;          // ... (a ride: Easy 3, Medium about 4, Hard 5)
    constexpr int OPEN_END_BEFORE = 600;        // a level: none starts closer than this to the finish
    constexpr int SIDE_SPOT_X = 104;            // where a walker stands and a sledder rides (course x, either side;
                                                // the sled reaches 84, the bank's trees start at 109)
    constexpr bn::fixed SIDE_WALK_SPEED = bn::fixed(5) / 4;
    // The paths (decision 0069): a way in or out runs PATH_LEN down the hill, between x PATH_OUT_X (off the screen) and
    // PATH_IN_X (the side of the hill, where a walker stands and a sledder rides). make_sled.py draws them to match
    // (path_mid()). Everyone who comes by uses them, and nobody goes before they're off the screen.
    constexpr int PATH_LEN = 80;
    constexpr int PATH_OUT_X = 172;
    constexpr int PATH_IN_X = SIDE_SPOT_X;
    // The wipeout scene after the last crash (wipe_step()), in frames from the crash.
    constexpr int WIPE_GREY_FRAMES = 30;        // the hill fades to grey (the rider keeps its colours)
    constexpr int WIPE_TUMBLE_FRAMES = 72;      // the rider tumbles through the air ...
    constexpr int WIPE_STAMP = 100;             // ... lands, and here "WIPED OUT" stamps down (with the sting)
    constexpr int WIPE_SKIP_FROM = 60;          // A skips from here on (to the stamp, or after it to the results)
    constexpr int WIPE_END = 176;               // the results box (a level: on skis it's WIPE_SKI_END, decision 0067)
    constexpr int WIPE_THROW = 56;              // the rider lands this far down the hill from the sled ...
    constexpr int WIPE_SIDE = 28;               // ... and this far to the side, if there's nothing there (else the
                                                // nearest clear spot: plan_wipeout(), decision 0069)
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
                                                // hill_generate()). The trees along the edges are background.

    // ------------------------------------------------------------------------ Endless
    // Record: extra record slot SLED_ENDLESS_SLOT, the best score (higher = better, 0 = none). It's Snow Dash's
    // only record (decision 0030): the levels keep none, and slots SLED_FIRST .. +2 are unused.
    constexpr int SLED_ENDLESS_SLOT = sb::record_slot::SLED_ENDLESS;
    constexpr int HILL_AHEAD = 520;             // lay out sections until this far below the sled
    constexpr int ENDLESS_TIER_EVERY = 2400;    // pixels (240 m) per difficulty tier
    constexpr int TIER_MAX = 6;
#ifdef SBT_SLED_REBASE
    constexpr int ENDLESS_REBASE = SBT_SLED_REBASE / 320 * 320;    // test builds: move distances back often, to test it
#else
    constexpr int ENDLESS_REBASE = 16320;       // distances are moved back by this once the sled passes 2x it (a
                                                // multiple of 320: 256 background px, the banks' map stays put)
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
    // (A friend's visit in ski Endless is laid out by lay_visit(), decision 0069.)
    enum section_type { SEC_OPEN, SEC_SLALOM, SEC_JUMP, SEC_FOREST, SEC_CHUTE, SEC_COUNT };
    [[maybe_unused]] constexpr const char* SECTION_NAMES[SEC_COUNT] = { "open", "slalom", "jump", "forest", "chute" };

    // ------------------------------------------------------------------------ skiing (decisions 0065, 0067, 0069)
    // Endless is skied, not sledded: the player rides their ski sheet (graphics/ski, tools/art/make_ski.py; the Santa
    // hat copy while their hat is on, decision 0058), one 32x32 sprite instead of the sled and the sitting rider. The
    // physics, hitbox, gates and scoring are Endless's, unchanged. Cherry, who gave you the skis, skis ahead of you
    // at the start as your teacher (the family push is for the sled), then leaves by a path through the trees; every
    // VISIT_GATES gates she comes by and jumps with you (a visit); at a wipeout she skis in and helps you up. Playing as
    // Cherry, her three Sled pushers do it (decision 0067): Charly, Billy and Bo lead her off in a V and leave in a
    // line, then take turns at the visits, and the last one (or Charly) helps her up.
    enum ski_frame
    {
        SKI_STRAIGHT, SKI_STRAIGHT_B, SKI_TURN_LEFT, SKI_TURN_RIGHT, SKI_JUMP, SKI_TRICK, SKI_CRASH, SKI_SPRAWL,
        SKI_WAVE_A, SKI_WAVE_B, SKI_STOP,
        SKI_SIT,        // sitting up after a wipeout, the screen-right hand up to be pulled up (decision 0067)
        SKI_REACH,      // snowplough, the screen-right hand held out low to help someone up (decision 0067)
        SKI_FIVE        // in the air, the screen-right arm up and out for a high five (decision 0069)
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

    // The skier's sheet, with their own Santa hat if it's on (decision 0091; Cherry: hers).
    const bn::sprite_item& ski_sheet(int character)
    {
        const ski_sheets& s = SKI_SHEETS[character];
        return sb::progress::santa_hat_on(character) ? s.hat : s.plain;
    }

    // Who skis with you: Cherry (decision 0065). When you are Cherry, her three Sled pushers (family_pushers(),
    // decision 0063) instead (decision 0067): all three lead her off at the start, and they take turns in this order
    // at a friend's visits and at a wipeout.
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
                                                // before the first section, START_CLEAR_SKI), drifting ahead ...
    constexpr int TEACH_WEAVE = 18;             // ... in easy swings this wide, either side of the middle ...
    constexpr int TEACH_AHEAD_END = 60;         // ... to here, then turns off and leaves by the path (decision 0069)
    constexpr int TEACH_LINE_AHEAD = 112;       // Cherry's three: the front one drifts ahead to here, the others line up
    constexpr int TEACH_LINE_GAP = 36;          // behind this far apart, and all take the same path, one by one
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
    // A friend's visit in ski Endless (decision 0069, replacing 0067's random calm stretches): VISIT_GATES gates bring
    // it, right away (lay_visit() lays it out from just below the screen in place of what was there). Your friend comes
    // in along a path through the trees, skis beside you, jumps with you off one of the VISIT_SETUPS and, if you take
    // the ramp too, you do one of the PAIR_TRICKS: "Together!" (TOGETHER_POINTS, and every gate is worth more). Then
    // they leave by another path. Few obstacles, all on the other half of the hill, no gates, no logs; the speed and the
    // tier stay what your distance says. The friend is just for show: no collision.
    constexpr int VISIT_RAMP_X = 56;            // the friend's ramp (on their side of the hill) ...
    constexpr int VISIT_YOUR_RAMP_MAX = 12;     // ... yours on the safe line, no further over to their side than this
    constexpr int VISIT_LANE_MIN = 46;          // they ski on their own side, this far out from the middle ...
    constexpr int VISIT_BESIDE = 40;            // ... this far beside you if they can ...
    constexpr int VISIT_APART = 28;             // ... and if you crowd them, they go ahead a little instead
    constexpr int VISIT_AWAY = 30;              // the obstacles stand at least this far over on the other side
    constexpr int VISIT_FOLLOW = 48;            // follow the leader: at least this far ahead of you ...
    constexpr int VISIT_FOLLOW_FRAMES = 15;     // ... or this many frames
    constexpr bn::fixed VISIT_OUT_SLOPE = 0.6;  // how steeply they turn off to the way out (sideways px per px down)

    // How the ramps are laid out (never the same twice in a row).
    //   SIDE: two ramps side by side, then another two (a second chance, or a plain jump). BIG: one big ramp you share.
    //   FOLLOW: one ramp; the friend jumps just ahead of you and hangs in the air until you land. TRIPLE: three quick
    //   small ones side by side; the last one is the Together! jump.
    enum visit_setup { SETUP_SIDE, SETUP_BIG, SETUP_FOLLOW, SETUP_TRIPLE, SETUP_COUNT };
    [[maybe_unused]] constexpr const char* SETUP_KEYS[SETUP_COUNT] = { "side", "big", "follow", "triple" };

    // What you do together in the air (never the same twice in a row). MATCH: the same spin, flip or roll at the same
    // time. FIVE: you drift together, slap hands and drift apart. SWITCH: the friend flies over you and lands on your
    // other side. MIRROR: you spin one way, they spin the other. FOLLOW only goes with MATCH and MIRROR (one behind the
    // other, there's no hand to slap and no side to switch). Only drawn: your real place and hitbox never move.
    enum pair_trick { PAIR_MATCH, PAIR_FIVE, PAIR_SWITCH, PAIR_MIRROR, PAIR_COUNT };
    [[maybe_unused]] constexpr const char* PAIR_KEYS[PAIR_COUNT] = { "match", "five", "switch", "mirror" };
    constexpr int SWITCH_OVER = 20;             // switching sides: the friend flies this high (just inside the screen)
    constexpr int FIVE_HANDS = 11;              // a high five: the hand is this far from the body's middle

    constexpr bool setup_fits(int setup, int trick)
    {
        return setup != SETUP_FOLLOW || trick == PAIR_MATCH || trick == PAIR_MIRROR;
    }

    // ------------------------------------------------------------------------ tricks
    // In the air after a ramp the rider does a trick, picked at random (never the same one twice in a row). They
    // are poses of the sled and rider sprites (trick_pose()): no extra art.
    enum trick_kind { TRICK_SPIN, TRICK_FLIP, TRICK_HANDS, TRICK_ROLL, TRICK_COUNT };
    constexpr const char* TRICK_NAMES[TRICK_COUNT] = { "Spin!", "Flip!", "No hands!", "Barrel roll!" };
    [[maybe_unused]] constexpr const char* TRICK_KEYS[TRICK_COUNT] = { "spin", "flip", "hands", "roll" };

    // ------------------------------------------------------------------------ art layout
    constexpr int SPRITE_PRIORITY = 2;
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

    enum course_frame { CF_GATE_RED = 0, CF_GATE_BLUE, CF_LOG_L, CF_LOG_R, CF_SHADOW };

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

    // What things cover on the hill (their art, from their middle): for laying things out clear of each other
    // (sled_game::crowded()) and for the way round them at a wipeout (decision 0069).
    struct art_box
    {
        int left, right, top, bottom;
    };

    constexpr art_box look_art(int look)
    {
        switch(look)
        {
        case LOOK_PINE:
        case LOOK_SNOWY_PINE:
            return { -14, 14, -15, 14 };
        case LOOK_ROCKS:
            return { -15, 15, -5, 14 };
        case LOOK_SNOWMAN:
            return { -10, 10, -13, 14 };
        default:
            return { -12, 12, -7, 14 };
        }
    }

    constexpr art_box SKIER_ART = { -10, 10, -17, 18 };     // a skier on the snow (their long skis too)
    constexpr art_box LYING_ART = { -14, 14, -8, 12 };      // ... and lying in it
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
                        // half width (bits 2-7)
    };

    int gate_half(const course_item& it)
    {
        return static_cast<unsigned char>(it.variant) >> 2;
    }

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
        int near[MAX_PUSHERS] = { -1, -1, -1 };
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

    // Someone skiing with you (decisions 0065, 0067 and 0069): Cherry, or for Cherry Charly, Billy and Bo.
    struct ski_buddy
    {
        bn::optional<bn::sprite_ptr> body, skis;
        int character = sb::chr::CHERRY;
        bn::fixed x, d;             // course x, and distance down the hill (the wipeout: course y on the screen)
        bn::fixed form_x, form_d;   // the start: her place in the teachers' V
        int frame = SKI_STOP;
        int shown = -1;             // (the frame on the sprite)
        int mat = 0;                // (its matrix: 0 the zoom, 1 flipped, 2 the trick's)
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

    // A friend's visit laid out on the hill (decision 0069).
    struct visit_plan
    {
        bool pending = false;       // laid out, the friend hasn't come yet
        int setup = 0, trick = 0;
        int side = 1;               // they come in on this side ...
        int in_d = 0;               // ... down the path that starts here
        int out_d[2] = {};          // the ways out start here (left, right: only the ones it needs; 0: none)
        int ramp_d[3] = {};         // the friend's ramps ...
        int ramp_x = 0;             // ... at this x
        int ramps = 0;
    };

    // The sled and rider in the air, `t` frames after take-off: sets `mat` (the zoom plus the trick's turn) and
    // gives the rider's offset from the sled (course pixels) and whether the rider waves both arms (FRAME_CHEER).
    // Used by the game and by the how-to pages, so they look the same.
    //   Spin: a full turn, flat. Flip: head over heels (squashed upside down and back). Barrel roll: a sideways
    //   roll (squashed mirror image and back). No hands: the rider stands up, arms in the air, the sled wobbles.
    // `air`: the jump's frames; `mirrored`: a spin goes the other way round (a friend's, decision 0069).
    void trick_pose(bn::sprite_affine_mat_ptr& mat, int trick, int t, bn::fixed& rider_dx, bn::fixed& rider_dy,
                    bool& cheer, int air = AIR_FRAMES, bool mirrored = false)
    {
        constexpr int T0 = 4;                   // the trick starts 4 frames after take-off ...
        int T1 = air - 6;                       // ... and is done 6 frames before landing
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

            if(mirrored && angle > 0)
            {
                angle = 360 - angle;
            }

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
            _bg(sled::hill_map::create()),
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
            // (The banks end at the finish line: open snow below it, for the family's crowd.)
            reset_banks(start_d, def.length, def.length - OPEN_END_BEFORE);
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
            _gen_d = START_CLEAR_SKI;
            _finish_d = 0x3fffffff;
            reset_banks(0, -1, 0x3fffffff);
            plan_teachers_way_out();
#ifdef SBT_SLED_CALM
            _visit_due = true;
#endif
            SB_EV("sled endless start seed ", _seed, " pace ", _pace);
            hill_generate();
            spawn_items();
            place_sled();
        }

        bool endless() const
        {
            return _endless;
        }

        // 3, 2, 1 at the top of the hill
        bool counting() const
        {
            return _countdown > 0;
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

        // Endless: Together! jumps landed with a friend (decision 0069).
        int together() const
        {
            return _together;
        }

        int jumps() const
        {
            return _jumps;
        }

        // Endless: what a gate is worth now. +10 to start, +10 more for every Together! jump (decision 0069; golden
        // gates did it before). (A level scores nothing.)
        int gate_value() const
        {
            return GATE_POINTS_START + GATE_POINTS_RAISE * _together;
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
            _new_best.clear();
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
            _new_best.set_visible(visible);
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

            _puffs.clear();             // (their sprites: show_scene() makes the pool again)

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

            make_puffs();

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

#ifdef SBT_SLED_WIPE_SEED
        // SBT_SLED_WIPE_SEED (decision 0069): a ski wipeout somewhere else for every seed. Riding straight down from a
        // place and a tier picked from the seed into whatever comes first (one heart left); with SBT_SLED_CALM the wipeout
        // comes at some point of a friend's visit instead. test_wipe_result() logs how the help-up went.
        void test_wipe_setup(int n)
        {
            _crash_count = HEARTS - 1;
            _countdown = 1;
            _test_n = n;
            _test_at = 200 + (n * 97) % 900;
            _base = (n % 7) * ENDLESS_TIER_EVERY;       // (every tier; the hill from here on is laid out for it)
        }

        void test_wipe_step()
        {
            if(_wipe >= 0 || _travel < _test_at)
            {
                if(_crash_count >= HEARTS)
                {
                    return;
                }

                _crash_count = HEARTS - 1;
                _crash = _travel < _test_at ? 2 : 0;       // (nothing to hit until the place)
                return;
            }

    #ifdef SBT_SLED_CALM
            _speed = _speed / 4;
            _crash_count = HEARTS;
            wipeout();
    #else
            if(! _test_there)
            {
                _test_there = true;
                _x = (_test_n * 53) % 161 - 80;
            }
    #endif
        }

        void test_wipe_result()
        {
            SB_EV("sled wipe seed ", _seed, " n ", _test_n, " x ", _wipe_x.integer(), " lies ", _wipe_lie_x, " ",
                  _wipe_throw, " helper ", _help_ok ? "ok" : "NO WAY", " over ", _test_over);
        }
#endif

#if defined(SBT_SLED_WIPEOUT) || defined(SBT_SLED_OBSTACLES) || defined(SBT_SLED_MISS) || defined(SBT_SLED_FINISH_LOSE)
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

        // SBT_SLED_WIPEOUT: one heart left and a boulder straight ahead (the sled rides straight down at x 0).
        void test_wipeout_setup()
        {
            _crash_count = HEARTS - 1;
            test_item(160, 0, IT_ROCK, LOOK_BOULDER);
            spawn_items();
            update_hud();
        }

        // SBT_SLED_MISS: three gates well off to the side of the sled's way down (it rides straight at x 0): a
        // level loses a heart at each ("Missed!"), the third is a wipeout; Endless loses none.
        void test_miss_setup()
        {
            test_item(140, 60, IT_GATE, 20);
            test_item(260, -60, IT_GATE, 20);
            test_item(380, 60, IT_GATE, 20);
            spawn_items();
        }

#ifdef SBT_SLED_FINISH_LOSE
        // SBT_SLED_FINISH_LOSE=<digits> (with SBT_SLED_FINISH): on the run-in to the finish, one thing per digit,
        // 80 px apart from 140 px below the start (the line is 480 below it): 1 = a rock straight ahead (a crash),
        // 2 = a gate far to the side (a miss), anything else = nothing there (e.g. 99992: just a miss 20 px above
        // the line, its heart still blinking as you cross it).
        void test_finish_lose_setup(int start_d)
        {
            int digits[8];
            int count = 0;

            for(int code = SBT_SLED_FINISH_LOSE; code > 0 && count < 8; code /= 10)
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

        // SBT_SLED_OBSTACLES: every look, in rows either side of the sled's way down.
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

            if(_visit_due && _buddy_phase == BUDDY_NONE && ! _visit.pending)
            {
                lay_visit();
            }

            if(_endless && _travel.integer() > 2 * ENDLESS_REBASE)
            {
                endless_rebase(ENDLESS_REBASE);
            }

            update_speed();
            steer();
            scroll_world();
            spawn_items();
            update_side();
            spawn_tracks();
            check_course();

            if(_wipe >= 0)
            {
                return false;       // the last crash: the wipeout scene takes over from the next frame
            }

            update_fx();
            update_pushers();
            update_visit();
            _snow.update(0, -_speed * bn::fixed(7) / 10 * ZOOM);
            place_sled();
            update_hud();
#if defined(SB_DEV) && defined(SBT_SLED_OBSTACLES)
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
        sled::bank _banks[2];                   // the forest, left and right (sled_bank.h, decision 0069)
        bn::vector<world_obj, OBJECT_POOL> _objects;
        bn::vector<track, TRACK_POOL> _tracks;
        bn::vector<puff, PUFF_POOL> _puffs;
        bn::vector<spark, SPARK_POOL> _sparks;
        sb::new_best_banner _new_best;          // Endless: "New high score!" (decision 0090)
        sb::label _score_label, _hearts_label, _lost_label, _togo_label, _popup, _count_label;

        bool _endless = false;
        int _level = 0;
        int _pace = 0;                          // Endless: ENDLESS_PACES row
        pace_def _pace_def = {};
        bn::fixed _cruise;                      // the top speed now
        int _next_speedup = 0;                  // distance (from the very start) of the next speed-up
        int _finish_d = 0;                      // a level's finish line (Endless: out of reach)
        int _next_item = 0;
        bn::fixed _pop_in_from;                 // (dev ROM: where the run started, check_pop_in())
        bn::fixed _x, _vx, _speed, _travel, _bg_y, _next_track;
        int _frames = 0;
        int _time_frames = 0;
        int _gates_passed = 0;
        int _gates_missed = 0;
        int _bonus = 0;                         // gate and jump points
        int _crash = 0;                         // blinking after a crash (frames left)
        int _crash_count = 0;                   // hearts lost this run (crashes, and a level's missed gates)
        int _miss_hearts = 0;                   // ... of them, for missed gates
        int _heart_blink = 0;                   // the lost heart blinks in the HUD (frames left)
        int _crashed_d = 0, _crashed_x = 0;     // the last thing you hit (it can't hit you again)
        int _jumps = 0;
        int _air = 0;
        int _air_len = AIR_FRAMES;              // ... of this many (the ramp's: RAMPS)
        int _air_height = AIR_HEIGHT;
        int _trick = 0;                         // (-1: a small hop, no trick)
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
        bool _fx_rides = false;                 // (a high five's sparkle: it stays with you, not with the hill)
        int _fx_frame = 0;
        int _popup_timer = 0;
        int _shown_score = -1;
        int _shown_lives = -1;
        int _shown_togo = -1;

        // Skiing (Endless, decisions 0065 and 0067): the player rides their ski sheet (no sled); Cherry (Charly, Billy
        // and Bo for Cherry) leads at the start, skis beside you at the visits and helps you up at a wipeout.
        enum buddy_phase
        {
            BUDDY_NONE, BUDDY_WAIT, BUDDY_LEAD, BUDDY_LEAVE,    // the start (the teachers)
            BUDDY_VISIT_IN, BUDDY_VISIT_ALONG, BUDDY_VISIT_OUT, // a visit
            BUDDY_WIPE                                          // the help-up
        };
        static constexpr int MAX_BUDDIES = CHERRY_SKI_BUDDY_COUNT;
        bool _ski = false;
        bn::optional<bn::sprite_ptr> _skis;     // the player's long skis (ski_skis)
        bn::vector<ski_buddy, MAX_BUDDIES> _buddies;
        int _buddy_phase = BUDDY_NONE;
        int _buddy_t = 0;
        bn::fixed _lead_x, _lead_d;             // the start: the teachers' V (its front)
        int _way_out_side = 1;                  // ... they all leave on this side ...
        int _way_out_d = 0;                     // ... by the path that starts here ...
        bn::fixed _leave_x, _leave_d;           // ... turning off from here (the front one, when they start to leave)
        bn::optional<bn::sprite_affine_mat_ptr> _buddy_mat;     // a visiting friend's trick in the air
        bn::optional<bn::sprite_ptr> _buddy_shadow;
        int _buddy_air = 0;                     // a visiting friend in the air (frames left) ...
        int _buddy_air_len = AIR_FRAMES;        // ... of this many
        int _buddy_height = AIR_HEIGHT;
        int _takeoff_frame = -1000;             // when you last took off (_frames)
        int _takeoff_d = -1000;                 // ... and off which ramp
        int _together = 0;                      // jumps together this run
        int _depth_line = SLED_Y + SLED_FOOT_OFFSET;    // depth_z(): your foot ...
        int _buddy_line = DEPTH_NONE;           // ... and the first buddy's (DEPTH_NONE: none on the hill)
        // The visits (decision 0069)
        visit_plan _visit;
        int _visit_gates = 0;                   // gates ridden through since the last visit was earned
        bool _visit_due = false;                // VISIT_GATES: lay one out as soon as nobody else is skiing with you
        bool _visit_scored = false;             // this visit's Together! is done
        int _visit_count = 0;                   // visits this run (Cherry's buddies take turns)
        int _visitor = sb::chr::CHARLY;         // who came last
        int _visit_ramp = 0;                    // the friend's next ramp
        int _visit_side = 1;                    // the side they're on now (they can switch)
        bn::fixed _visit_lead;                  // how far ahead of you they are
        bn::fixed _visit_from_x, _visit_from_d; // where they turned off for the way out
        int _last_pair = -1, _last_setup = -1;
        bool _pair = false;                     // the two of you are doing a trick together right now ...
        int _pair_kind = 0;                     // ... MATCH: which trick
        int _pair_dir = 1;                      // ... the friend is on your right (1) or left (-1)
        bn::fixed _pair_from, _pair_to;         // ... SWITCH: their x from your x, at the start and the end
        bool _raise_popup = false;              // "Gates now +20!" after "Together! +100"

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
        course_random _side_rnd = { 1 };        // ... where they come
        int _open_next = 0;                     // ... the next path from here on ...
        int _open_last = 0;                     // ... unless that's past here (a level: well above the finish)

        // The wipeout scene (wipe_step())
        int _wipe = -1;                         // frames since the last crash (-1: not wiping)
        int _wipe_side = 1;                     // the rider is thrown to this side
        bn::fixed _wipe_x;                      // where the rider came off ...
        int _wipe_lie_x = 0;                    // ... where they land ...
        int _wipe_throw = WIPE_THROW;           // ... this far down the hill
        bn::fixed _wipe_cam;                    // how far the hill has scrolled since the crash
        bn::vector<bn::sprite_palette_ptr, 8> _greys;      // the palettes the scene turns grey
        bn::optional<bn::bg_palette_ptr> _grey_bg;
        bn::vector<bn::sprite_ptr, 3> _stamp;   // "WIPED OUT"
        bn::optional<bn::sprite_affine_mat_ptr> _stamp_mat;

        // The help-up's way round everything (decision 0069): the friend's x at every ROUTE_STEP px down the hill
        static constexpr int ROUTE_STEP = 4;
        static constexpr int ROUTE_COLUMNS = 43;        // x -84 .. 84
        static constexpr int ROUTE_ROWS = 56;
        bool _help_ok = false;                  // there's a way ...
        bool _help_tight = false;               // ... a tight one
        int _help_side = 1;                     // they stop on this side of you ...
        int _help_col = 0, _help_row = 0;       // ... here
        int _help_first = 0;                    // the way's first row (0: above the screen)
        int _route_d = 0;                       // row 0's distance down the hill
        signed char _route[ROUTE_ROWS] = {};    // the way: a column per row
#ifdef SB_DEV
        bool _visit_here = false;               // the helper was skiing with you
        bool _over_warned = false;              // check_buddy_clear() has spoken for this one
#endif
#ifdef SBT_SLED_WIPE_SEED
        int _test_n = 0, _test_at = 0, _test_over = 0;
        unsigned _test_seed = 0;
        bool _test_there = false;
#endif

        // The hill (see "The hill" below)
        unsigned _seed = 0;
        course_random _gen = { 1 };             // lays out the sections
        int _base = 0;                          // Endless: how far every distance has been moved back
        int _gen_d = 0, _gen_x = 0;             // where the next section starts, and the safe line's x there
        bool _gen_done = false;                 // a level: the finish line is laid out
        int _gates_made = 0;                    // gates laid out so far (red, blue, red ...)
        int _last_section = -1;
        int _sections = 0;
        int _section_first = 0;                 // the first item of the section being laid out (crowded())
        safe_line _line;                        // the last section's safe line ...
        safe_line _lines_before[2];             // ... and the two before it (line_at())
#ifdef SB_DEV
        bool _pool_warned = false;
#endif
#ifdef SBT_SLED_BOT
        static constexpr int BOT_SKILL = SBT_SLED_BOT + 0 < 1 ? 2 : SBT_SLED_BOT + 0 > 3 ? 3 : SBT_SLED_BOT + 0;
    #ifdef SBT_SLED_BOT_LAG
        static constexpr int AUTOPILOT_LAG = SBT_SLED_BOT_LAG;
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
#ifdef SBT_SLED_SEED
            _seed = unsigned(SBT_SLED_SEED) | 1;    // test builds: the same hill every run
#elif defined(SBT_SLED_WIPE_SEED)
            _seed = (++_test_seed * 7919u) | 1;     // test builds: the same hills every time
#endif
            _gen = { _seed };
            _pace_def = pace;
            _cruise = pace.start;
            _next_speedup = start_d + pace.every;
            _items.clear();
            _next_item = 0;
            _x = 0;
            _vx = 0;
            _speed = 0;
            _travel = start_d;
            _pop_in_from = start_d;
            _frames = 0;
            _time_frames = 0;
            _gates_passed = 0;
            _gates_missed = 0;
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
            _new_best.start(sb::extra_score(SLED_ENDLESS_SLOT));
            _shown_score = -1;
            _shown_lives = -1;
            _shown_togo = -1;
            _raise_popup = false;
            _base = 0;
            _gen_d = start_d + START_CLEAR;
            _gen_x = 0;
            _gen_done = false;
            _gates_made = 0;
            _last_section = -1;
            _sections = 0;
            _line = safe_line();
            _lines_before[0] = safe_line();
            _lines_before[1] = safe_line();
#ifdef SB_DEV
            _pool_warned = false;
            _over_warned = false;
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
            end_wipe();
            _pushers.clear();
            _push_t = -1;
            _pushers_hidden = false;
            clear_buddy();
            _visit = visit_plan();
            _visit_gates = 0;
            _visit_due = false;
            _visit_scored = false;
            _visit_count = 0;
            _last_pair = -1;
            _last_setup = -1;
            _pair = false;
            _together = 0;
            _takeoff_frame = -1000;
            _takeoff_d = -1000;
            _help_ok = false;
#ifdef SBT_SLED_WIPE_SEED
            _test_over = 0;
            _test_there = false;
#endif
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

#ifdef SBT_SLED_BOT
            // Test builds only (make USERFLAGS=-DSBT_SLED_BOT=1..3): see autopilot_target(). Like a person, the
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
            update_hill_map();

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

        // The background where the sled is, and the next pieces of the banks (sled_bank.h). Worked out from _travel, so
        // the trees and paths keep exactly in step with the people and things on the hill.
        void update_hill_map()
        {
            int travel = _travel.integer();
            bool changed = _banks[0].update(travel);

            if(_banks[1].update(travel))
            {
                changed = true;
            }

            if(changed)
            {
                show_hill_map();
            }

            bn::fixed down = bn::fixed::from_data(_travel.data() * 4 / 5);      // (ZOOM, with nothing lost)
            _bg_y = 128 + SLED_DRAW_Y - (down - down.floor_integer() / 256 * 256);
            _bg.set_y(_bg_y);
        }

        // A new run's banks, from the sled down to `end` (a level's finish line; -1: never), with family coming by until
        // `last_open`.
        void reset_banks(int start_d, int end, int last_open)
        {
            _banks[0].reset(-1, _seed * 2654435761u, start_d, end);
            _banks[1].reset(1, _seed * 2654435761u ^ 0x5bd1e995u, start_d, end);
            _side_rnd = { _seed ^ 0x9e3779b9u };
            _open_next = start_d + OPEN_FIRST + _side_rnd.range(0, 200);
            _open_last = SIDE_FAMILY ? last_open : -1;
            _banks[0].update(start_d);          // (the pieces at the top, before the way out below them is asked for)
            _banks[1].update(start_d);
            update_hill_map();
            show_hill_map();
        }

        void show_hill_map()
        {
            bn::regular_bg_map_ptr map = _bg.map();
            map.reload_cells_ref();
        }

        sled::bank& bank_at(int side)
        {
            return _banks[side < 0 ? 0 : 1];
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
                o.a->set_position(draw_x(o.b ? it.x - 32 : int(it.x)), draw_y(o.y));

                if(o.b)
                {
                    o.b->set_position(draw_x(it.x + 32), draw_y(o.y));
                }

                // You ride on top of it (and so does a friend further up the hill).
                z = _buddy_line != DEPTH_NONE && _buddy_line < _depth_line - DEPTH_SAME ? Z_FAR : Z_BEHIND;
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
#ifdef SB_DEV
            check_pop_in(it);
#endif
            return true;
        }

#ifdef SB_DEV
        // Nothing may appear on the screen out of nowhere (decision 0086): when a thing gets its sprites, all of it must
        // still be below the bottom of the screen. (Not at the top of the hill, where the screen starts out full.)
        void check_pop_in(const course_item& it) const
        {
            int top = draw_y(screen_y(it.d)).integer() - 16;

            if(_travel > _pop_in_from && top < 80)
            {
                SB_CHECK(false, "sled pop-in type ", int(it.type), " ", 80 - top, " px on screen, ahead ",
                         it.d - _travel.integer(), " at ", _base + _travel.integer(), _endless ? " endless" : "");
            }
        }
#endif

        // The sprites of an item (when it comes on screen, and again after the how-to pages).
        void make_sprites(world_obj& o)
        {
            const course_item& it = o.it;

            switch(it.type)
            {
            case IT_GATE:
            {
                int frame = (it.variant & 1) ? CF_GATE_BLUE : CF_GATE_RED;
                o.a = make_sprite(bn::sprite_items::sled_course, frame);
                o.b = make_sprite(bn::sprite_items::sled_course, frame);
                break;
            }
            case IT_RAMP:
                // (sled_ramp: the plain one, the big one's halves, the small one.)
                o.a = make_sprite(bn::sprite_items::sled_ramp, it.variant == RAMP_PLAIN ? 0 :
                                                               it.variant == RAMP_BIG ? 1 : 3);

                if(it.variant == RAMP_BIG)
                {
                    o.b = make_sprite(bn::sprite_items::sled_ramp, 2);
                }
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
                    // (bn::fixed cuts a divisor below 1/64 to 0: never divide by a speed that small)
                    bn::fixed slope = _speed > bn::fixed(0.1) ? _vx / _speed : bn::fixed(0);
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
            // Just below the sled (it rides at SLED_DRAW_Y); while you follow a friend down the hill, below them too
            int y = visiting() && _visit.setup == SETUP_FOLLOW ? 28 : -24;
            _popup.set(0, y, text, color, sb::align::CENTER);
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
                        gate(bn::abs(_x - it.x) < gate_half(it) - GATE_MARGIN, it.x);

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

                        if(_air == 0 && _crash == 0 && bn::abs(_x - it.x) < RAMPS[int(it.variant)].half)
                        {
                            take_off(it.variant, it.d);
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

        // A gate reached the sled: through it (between the poles) or past it. Endless scores it, and VISIT_GATES of them
        // bring a friend (decision 0069: a missed one doesn't count, and doesn't start the count again); a level has no
        // points (decision 0030): a gate just chimes. In a level a MISSED gate costs a heart (decision 0034: "Missed!",
        // the hearts blink), except while you're still blinking from a crash (you can't steer then). Endless never takes
        // a heart for a gate: a miss there just scores nothing.
        void gate(bool passed, [[maybe_unused]] int gx)
        {
            if(passed)
            {
                ++_gates_passed;
                sb::sfx(bn::sound_items::sfx_select);

                if(_endless)
                {
                    _bonus += gate_value();
                    popup_points("", gate_value());

                    if(_ski && ++_visit_gates >= VISIT_GATES)
                    {
                        _visit_gates -= VISIT_GATES;
                        _visit_due = true;
                        SB_EV("sled visit earned at ", metres(), " m frame ", _time_frames);
                    }
                }

                return;
            }

            ++_gates_missed;
            sb::sfx(bn::sound_items::sfx_miss);

            if(_endless)
            {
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
#if defined(SB_DEV) && defined(SBT_SLED_MISS)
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

        // Up a ramp (its kind: RAMPS; laid out at distance d): into the air, with a trick (never the same one twice in a
        // row; a small hop has none).
        void take_off(int kind, int d)
        {
            const ramp_def& ramp = RAMPS[kind];
            _air = ramp.air;
            _air_len = ramp.air;
            _air_height = ramp.height;
            _speed = bn::max(_speed, LAUNCH_SPEED);    // (it doesn't slow down in the air)
            ++_jumps;

            if(kind == RAMP_SMALL)
            {
                _trick = -1;
            }
            else
            {
#if defined(SBT_SLED_TRICK)
                _trick = SBT_SLED_TRICK >= 0 && SBT_SLED_TRICK < TRICK_COUNT ? SBT_SLED_TRICK : (_jumps - 1) % TRICK_COUNT;
#else
                _trick = sb::rand_range(0, TRICK_COUNT - 2);

                if(_last_trick >= 0 && _trick >= _last_trick)
                {
                    ++_trick;
                }
#endif
                _last_trick = _trick;
            }

            _takeoff_frame = _frames;
            _takeoff_d = d;
            _tricking = true;
            _sled.set_affine_mat(_trick_mat);
            _rider.set_affine_mat(_trick_mat);
            SB_EV("sled jump ", _jumps, " trick ", _trick >= 0 ? TRICK_KEYS[_trick] : "hop", " speed ", _speed, " at ",
                  _travel.integer());
            sb::sfx(bn::sound_items::sfx_whoosh);

            if(_trick >= 0)
            {
                popup(TRICK_NAMES[_trick], sb::text_color::YELLOW);
            }

            // (With a friend it can be a Together! jump: update_visit(), right after this.)
        }

        void land()
        {
            end_trick();
            sb::sfx(bn::sound_items::sfx_land);
            spawn_puff(_x - 10, -1);
            spawn_puff(_x + 10, 1);

            if(_trick >= 0)
            {
                _speed += RAMP_BONUS;       // (not after a small hop: the next one is right there)
            }

            if(! _endless)
            {
                return;     // (a level: the trick is just for fun)
            }

            if(! _pair)
            {
                _bonus += JUMP_POINTS;
                popup_points("", JUMP_POINTS);
                return;
            }

            // Landed a jump with your friend (decision 0069): the points once, and every gate from here on is worth more.
            _pair = false;

            if(! _buddies.empty())
            {
                buddy_lands(_buddies[0]);
            }

            ++_together;
            _bonus += TOGETHER_POINTS;
            popup_points("Together! ", TOGETHER_POINTS);
            _raise_popup = true;
            sb::sfx(bn::sound_items::sfx_pp_perfect);
            show_fx(_x.integer(), SLED_Y - 6, 0);
            SB_EV("sled together ", _together, " at ", metres(), " m gates now ", gate_value());
#ifdef SB_DEV
            SB_SHOT("sled_visit_points");
#endif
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
            _raise_popup = false;
            _pair = false;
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
            _visit.pending = false;
            _visit_due = false;
            plan_wipeout();     // where you land, and how your friend gets to you
            SB_EV("sled wipeout at ", metres(), " m", _endless ? " endless" : "");

#if defined(SBT_SLED_BOT_LOOP) && defined(SBT_SLED_BOT)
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
                bn::fixed ry = SLED_Y + _wipe_throw + 8 - _wipe_cam;

                for(int i = 0; i < 3; ++i)
                {
                    spawn_puff_at(_wipe_lie_x - 10 + i * 10, ry, bn::fixed(i - 1) / 2);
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
            bn::fixed forward = _wipe_throw * ease;
            bn::fixed side = (_wipe_lie_x - _wipe_x) * ease;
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

#if defined(SB_DEV) && defined(SBT_SLED_FINISH)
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
            bn::fixed drawn_dx = 0;         // (a high five: only drawn, never your real x)

            if(_air > 0)
            {
                int t = _air_len - _air;
                lift = _air_height * 4 * t * _air / (_air_len * _air_len);

                if(_pair)
                {
                    if(_visit.trick == PAIR_SWITCH)
                    {
                        lift /= 4;          // (a low hop, under your friend: there's little room at the top of the screen)
                    }

                    frame = pair_pose(true, t, _air_len, _trick_mat, drawn_dx);
                }
                else if(_trick < 0)
                {
                    plain_pose(_trick_mat, false);
                    frame = SKI_JUMP;
                }
                else
                {
                    bn::fixed dx, dy;
                    bool cheer;
                    trick_pose(_trick_mat, _trick, t, dx, dy, cheer, _air_len);
                    frame = cheer ? SKI_TRICK : SKI_JUMP;
                }
#if defined(SB_DEV) && defined(SBT_SLED_TRICK)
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
            _rider.set_position(draw_x(_x + drawn_dx), draw_y(SLED_Y + SKI_DY - lift));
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
        // Who comes to the next visit: Cherry, or (for Cherry) Charly, Billy and Bo in turn (the next one, if that one is
        // out at the side of the hill right now).
        int visit_character() const
        {
            if(sb::player_character() != sb::chr::CHERRY)
            {
                return sb::chr::CHERRY;
            }

            int who = CHERRY_SKI_BUDDIES[_visit_count % CHERRY_SKI_BUDDY_COUNT];

            if(_side.phase > side_cameo::WAITING && _side.character == who)
            {
                who = CHERRY_SKI_BUDDIES[(_visit_count + 1) % CHERRY_SKI_BUDDY_COUNT];
            }

            return who;
        }

        // Who helps you up at a wipeout: Cherry, or (for Cherry) the last one who skied beside her (Charly before any).
        int helper_character() const
        {
            if(sb::player_character() != sb::chr::CHERRY)
            {
                return sb::chr::CHERRY;
            }

            return _visit_count > 0 ? _visitor : sb::chr::CHARLY;
        }

        // A ski friend (on skis: Cherry; when you're her, Charly, Billy and Bo, out with you now or not): never at the
        // side, cheering or on a sled (decision 0086).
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

            int friends[MAX_PUSHERS];

            if(sb::player_character() == sb::chr::CHERRY)
            {
                for(int i = family_pushers(sb::chr::CHERRY, friends) - 1; i >= 0; --i)
                {
                    if(friends[i] == character)
                    {
                        return true;
                    }
                }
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
        void place_buddy_at(ski_buddy& b, bn::fixed y, bool flip, int lift = 0, bool air = false, bn::fixed drawn_dx = 0)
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

            b.body->set_position(draw_x(b.x + drawn_dx), draw_y(y - lift));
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

        // The teachers (start) or a visiting friend (riding), not the help-up.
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
            // (the frame's hand is on the right: flipped when she's on your left).
            bool flip = frame == SKI_SPRAWL ? _wipe_side < 0 : frame == SKI_SIT ? _help_side < 0 : false;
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

        // The last heart (decision 0069): where you land, and on skis the way your friend takes to you. You're thrown
        // WIPE_THROW down the hill and WIPE_SIDE over, or to the nearest spot with nothing on it. Your friend comes down
        // from above the screen (or from where they are, if they were skiing with you) round every tree, rock, log, ramp
        // and gate pole, never over one: a map of the free places is worked out row by row from where they start, and the
        // spot is one they can reach, on whichever side of you is free.
        void plan_wipeout()
        {
            bn::fixed end = _travel;
            bn::fixed v = _speed;

            for(int i = 0; i < WIPE_HELP_FROM; ++i)     // (as wipe_step() slows down)
            {
                v = v * bn::fixed(92) / 100;
                end += v;
            }

            _route_d = end.integer() - 62;              // (a skier there is just off the top of the screen)
            _help_first = 0;
            _help_ok = false;
            _help_side = _x > 0 ? -1 : 1;

            bool here = _ski && visiting() && _buddy_phase != BUDDY_VISIT_OUT;
            int start_d = 0, start_x = 0;

            if(here)
            {
                // They were skiing with you: they slow down with you and start from there (or from the foot of their path).
                const ski_buddy& b = _buddies[0];
                bool in = _buddy_phase == BUDDY_VISIT_IN;
                start_d = in ? _visit.in_d + PATH_LEN + 12 : (end + b.d - _travel).integer();
                start_x = in ? _visit.side * 80 : b.x.integer();
                _help_first = bn::clamp((start_d - _route_d) / ROUTE_STEP, 0, ROUTE_ROWS - 1);
            }

            // Easy turns and plenty of room first; if that won't do, steeper turns, closer to the trees, and further from
            // where you came off.
            uint64_t reached[ROUTE_ROWS];
            int steps = 1;

            for(int attempt = 0; attempt < 3 && ! _help_ok; ++attempt)
            {
                steps = (here ? 2 : 1) + attempt;       // (sideways steps a row: 1 is a slope of 45 degrees)
                uint64_t stops[ROUTE_ROWS];
                map_routes(here, start_x, steps, attempt ? 2 : 0, reached, stops);
                pick_landing(here, attempt, stops);
                _help_tight = attempt > 0;
            }

            if(! _help_ok)
            {
                // (Nowhere at all: you get up on your own.)
                _wipe_lie_x = bn::clamp(_wipe_x.integer() + _wipe_side * WIPE_SIDE, -76, 76);
                _wipe_throw = WIPE_THROW;
                SB_EV("sled help no way seed ", _seed);
                return;
            }

            _wipe_side = _wipe_lie_x < _wipe_x ? -1 : 1;

            if(! _ski)
            {
                return;
            }

            // The way, from the end back up: easy swings round the spot, wherever there's room for them.
            int c = _help_col;
            _route[_help_row] = static_cast<signed char>(c);

            for(int r = _help_row - 1; r >= _help_first; --r)
            {
                int up = _help_row - r;
                int swing = here ? 0 : (bn::degrees_lut_sin((up * 17) % 360) * bn::min(up, 12) / 4 *
                                        (_help_col > ROUTE_COLUMNS / 2 ? -1 : 1)).integer();
                int want = _help_col + swing;
                int best = -1;

                for(int n = bn::max(0, c - steps); n <= bn::min(ROUTE_COLUMNS - 1, c + steps); ++n)
                {
                    if(((reached[r] >> n) & 1) && (best < 0 || bn::abs(n - want) < bn::abs(best - want)))
                    {
                        best = n;
                    }
                }

                c = best;
                _route[r] = static_cast<signed char>(c);
            }
        }

        // The help-up's map: in `reached`, a bit per column for every place a skier can get to without touching anything
        // (`tight` px less room), row by row down the hill; in `stops`, where they can stop. Someone who was skiing with
        // you may ride over a ramp (they can be on one), but never stops on it.
        void map_routes(bool here, int start_x, int steps, int tight, uint64_t* reached, uint64_t* stops) const
        {
            constexpr uint64_t ALL = (uint64_t(1) << ROUTE_COLUMNS) - 1;
            uint64_t blocked[ROUTE_ROWS] = {};
            uint64_t ramps[ROUTE_ROWS] = {};

            for(int r = 0; r < ROUTE_ROWS; ++r)
            {
                reached[r] = 0;
                stops[r] = 0;
            }

            for(const world_obj& thing : _objects)
            {
                if(! _ski || ! thing.active)
                {
                    continue;
                }

                uint64_t* map = thing.it.type == IT_RAMP && here ? ramps : blocked;
                int d = thing.it.d - _route_d;
                each_art(thing.it, [&](int ox, const art_box& o) {
                    int r0 = bn::max(0, (d + o.top - SKIER_ART.bottom + tight) / ROUTE_STEP);
                    int r1 = bn::min(ROUTE_ROWS - 1, (d + o.bottom - SKIER_ART.top - tight) / ROUTE_STEP);
                    int c0 = bn::max(0, (ox + o.left - SKIER_ART.right + tight + 84) / ROUTE_STEP);
                    int c1 = bn::min(ROUTE_COLUMNS - 1, (ox + o.right - SKIER_ART.left - tight + 84) / ROUTE_STEP);

                    if(ox + o.right - SKIER_ART.left - tight < -84 || d + o.bottom - SKIER_ART.top - tight < 0)
                    {
                        return;
                    }

                    for(int r = r0; r <= r1; ++r)
                    {
                        for(int c = c0; c <= c1; ++c)
                        {
                            map[r] |= uint64_t(1) << c;
                        }
                    }
                });
            }

            uint64_t m = here ? uint64_t(1) << bn::clamp((start_x + 86) / ROUTE_STEP, 0, ROUTE_COLUMNS - 1) :
                                ALL & ~blocked[0];

            for(int r = _help_first; r < ROUTE_ROWS; ++r)
            {
                if(r > _help_first)
                {
                    for(int i = 0; i < steps; ++i)
                    {
                        m |= (m << 1) | (m >> 1);
                    }

                    m &= ALL & ~blocked[r];
                }

                reached[r] = m;
                stops[r] = m & ~blocked[r] & ~ramps[r];
            }
        }

        // Where you land, and where your friend stops beside you (_help_*, _wipe_lie_x, _wipe_throw). A level (no friend):
        // just a clear spot.
        void pick_landing(bool here, int attempt, const uint64_t* stops)
        {
            constexpr int throws[] = { WIPE_THROW, 64, 48, 72, 40, 84, 32, 98, 24, 110, 122 };
            constexpr int sides[] = { WIPE_SIDE, 18, 38, 8, 50, 62, 78, 94, 112 };
            int base = _travel.integer();
            int side_count = attempt ? 9 : 6;

            for(int i = 0; i < (attempt ? 11 : 9) * side_count * 2; ++i)
            {
                int down = throws[i / (side_count * 2)];
                int side = i % 2 ? -_wipe_side : _wipe_side;
                int x = _wipe_x.integer() + side * sides[i % (side_count * 2) / 2];

                if(x < -76 || x > 76 || (attempt < 2 && ! lying_clear(x, base + down)))
                {
                    continue;
                }

                for(int k = 0; k < 2; ++k)
                {
                    int hs = here ? (_buddies[0].x < x ? -1 : 1) : x > 0 ? -1 : 1;
                    hs = k ? -hs : hs;
                    int hx = x + hs * WIPE_HELP_SIDE;
                    int c = (hx + 86) / ROUTE_STEP;
                    int r = (base + down + WIPE_HELP_BELOW - _route_d + 2) / ROUTE_STEP;

                    if(! _ski || (hx >= -84 && hx <= 84 && r < ROUTE_ROWS && r >= _help_first && ((stops[r] >> c) & 1)))
                    {
                        _help_ok = true;
                        _help_side = hs;
                        _help_col = c;
                        _help_row = r;
                        _wipe_lie_x = x;
                        _wipe_throw = down;
                        return;
                    }
                }
            }
        }

        // Calls f(x, d, box) for everything on the hill right now (gates: each pole).
        template<typename F>
        void each_thing(F&& f) const
        {
            for(const world_obj& o : _objects)
            {
                if(o.active)
                {
                    each_art(o.it, [&](int x, const art_box& box) { f(x, o.it.d, box); });
                }
            }
        }

        bool lying_clear(int x, int d) const
        {
            bool clear = true;
            each_thing([&](int ox, int od, const art_box& o) {
                if(x + LYING_ART.right > ox + o.left && x + LYING_ART.left < ox + o.right &&
                   d + LYING_ART.bottom > od + o.top && d + LYING_ART.top < od + o.bottom)
                {
                    clear = false;
                }
            });
            return clear;
        }

#ifdef SB_DEV
        // Test: a ski buddy on the snow is never drawn over a tree, rock, log or gate pole (or, at a wipeout, a ramp).
        void check_buddy_clear(const ski_buddy& b, bn::fixed d)
        {
            int x = b.x.integer();
            int dd = d.integer();
            constexpr int OK = 3;
            each_thing([&](int ox, int od, const art_box& o) {
                if(o.right - o.left > 40 && o.right != 31 && (_wipe < 0 || (_wipe < WIPE_HELP_ARRIVE && _visit_here)))
                {
                    return;     // (a ramp: they ride over it)
                }

                if(x + SKIER_ART.right - OK > ox + o.left && x + SKIER_ART.left + OK < ox + o.right &&
                   dd + SKIER_ART.bottom - OK > od + o.top && dd + SKIER_ART.top + OK < od + o.bottom)
                {
    #ifdef SBT_SLED_WIPE_SEED
                    ++_test_over;
    #endif
                    if(! _over_warned)
                    {
                        _over_warned = true;
                        SB_CHECK(false, "sled buddy over something x ", x, " d ", dd, " thing ", ox, " ", od, " phase ",
                                 _buddy_phase, " wipe ", _wipe, " seed ", _seed);
                    }
                }
            });
        }
#endif

        // The way's x at row position `pos` (smoothed: the rows either side count too, fewer where it's tight).
        bn::fixed route_x(bn::fixed pos) const
        {
            bn::fixed sum = 0;
            int reach_rows = _help_tight ? 0 : 2;

            for(int i = -reach_rows; i <= reach_rows; ++i)
            {
                bn::fixed p = bn::clamp(pos + i, bn::fixed(_help_first), bn::fixed(_help_row));
                int r = p.integer();
                int next = bn::min(r + 1, _help_row);
                sum += _route[r] + (p - r) * (_route[next] - _route[r]);
            }

            return sum * ROUTE_STEP / (2 * reach_rows + 1) - 84;
        }

        // Your friend (Cherry; for Cherry, whoever skied with her last, or Charly) skis down the way plan_wipeout() found,
        // slowing down, stops in a snowplough beside you, holds out a hand, pulls you up and waves. The results box comes
        // next as usual. Until they set off, someone who was skiing with you slows down with you, and someone on their
        // way out goes on out.
        void wipe_place_helper(int t)
        {
            if(! _buddies.empty() && _buddy_phase != BUDDY_WIPE)
            {
                if(_buddy_phase == BUDDY_VISIT_OUT || _buddy_phase <= BUDDY_LEAVE)
                {
                    if(_buddy_phase == BUDDY_VISIT_OUT)
                    {
                        visit_out(_buddies[0]);
                    }
                    else
                    {
                        update_teacher();
                    }

                    if(! _buddies.empty())
                    {
                        return;
                    }
                }
                else if(t < WIPE_HELP_FROM || ! _help_ok)
                {
                    wipe_friend_stops(_buddies[0], t);
                    return;
                }
                else
                {
                    _buddy_phase = BUDDY_WIPE;
#ifdef SB_DEV
                    _visit_here = true;
#endif

                    if(_buddy_shadow)
                    {
                        _buddy_shadow->set_visible(false);
                    }

                    SB_EV("sled ski ", sb::character_name(_buddies[0].character), " comes over to help you up");
                }
            }

            if(t < WIPE_HELP_FROM || ! _help_ok)
            {
                return;
            }

            if(_buddies.empty())
            {
                clear_buddy();
#ifdef SB_DEV
                _visit_here = false;
#endif
                add_buddy(helper_character(), SKI_STRAIGHT);
                _buddy_phase = BUDDY_WIPE;
                _buddies[0].x = route_x(_help_first);
                SB_EV("sled ski ", sb::character_name(_buddies[0].character), " skis in to help you up");
            }

            ski_buddy& b = _buddies[0];
            constexpr int K = WIPE_HELP_ARRIVE - WIPE_HELP_FROM;
            bn::fixed p = bn::fixed(bn::min(t, WIPE_HELP_ARRIVE) - WIPE_HELP_FROM) / K;
            bn::fixed ease = 1 - (1 - p) * (1 - p);
            bn::fixed pos = _help_first + (_help_row - _help_first) * ease;
            bn::fixed before = b.x;
            b.x = approach(b.x, route_x(pos), 4);
            b.d = _route_d + pos * ROUTE_STEP;
            bn::fixed vx = b.x - before;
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
                b.frame = SKI_REACH;            // (the frame reaches right: flipped when you're on their left)
                flip = _help_side > 0;
            }
            else
            {
                b.frame = ((t - WIPE_HELP_UP) / 9) % 2 ? SKI_WAVE_B : SKI_WAVE_A;
            }

            place_buddy_at(b, SLED_Y + SKI_DY + b.d - _travel, flip);
#ifdef SB_DEV
            check_buddy_clear(b, b.d);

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

        // Your last heart went while a friend was skiing with you: they slow down with you (land first, or come off their
        // path first) and wait to come over.
        void wipe_friend_stops(ski_buddy& b, int t)
        {
            int lift = 0;
            bool air = _buddy_air > 0;

            if(air)
            {
                int up = _buddy_air_len - _buddy_air;
                lift = _buddy_height * 4 * up * _buddy_air / (_buddy_air_len * _buddy_air_len);
                plain_pose(*_buddy_mat, false);
                b.frame = SKI_JUMP;
                --_buddy_air;
            }
            else if(_buddy_phase == BUDDY_VISIT_IN && b.d < _visit.in_d + PATH_LEN + 12)
            {
                b.d = bn::min(b.d + 2, bn::fixed(_visit.in_d + PATH_LEN + 12));
                b.x = b.d < _visit.in_d + PATH_LEN ? path_in_x(_visit.side, _visit.in_d, b.d) :
                                                     approach(b.x, _visit.side * 80, 4);
                b.frame = _visit.side > 0 ? SKI_TURN_LEFT : SKI_TURN_RIGHT;
                _visit_lead = b.d - _travel;
            }
            else
            {
                b.frame = t < WIPE_HELP_FROM ? SKI_STOP : (t / 9) % 2 ? SKI_WAVE_B : SKI_WAVE_A;
            }

            if(_buddy_phase != BUDDY_VISIT_IN)
            {
                b.d = _travel + _visit_lead;
            }

            if(_buddy_shadow)
            {
                _buddy_shadow->set_visible(air);
                _buddy_shadow->set_position(draw_x(b.x), draw_y(SLED_Y + 8 + b.d - _travel));
            }

            place_buddy_at(b, SLED_Y + SKI_DY + b.d - _travel, false, lift, air);
        }

        // ---- The teachers at the start (decision 0065; Cherry's three, decision 0067; leaving in a line, 0069)
        // Laid out with the hill: the path they leave by, on either side.
        void plan_teachers_way_out()
        {
            bool cherry = sb::player_character() == sb::chr::CHERRY;
            _way_out_side = _side_rnd.range(0, 1) ? 1 : -1;
            // (Room to turn off from where they'll be after TEACH_LEAD frames: about 190 px down, Cherry's front one 240.)
            int d = bank_at(_way_out_side).earliest(cherry ? 270 : 230);
            bank_at(_way_out_side).add_path(d, true);
            _way_out_d = d + sled::PATH_OUT_START;
        }

        // The countdown starts (skiing): Cherry waits just down the hill in a snowplough. Playing as Cherry, Charly waits
        // there with Billy and Bo either side of him, a little further up (a V).
        void start_teacher()
        {
            clear_buddy();
            _push_t = -1;
#if defined(SBT_SLED_CALM) || defined(SBT_SLED_WIPE_SEED) || defined(SBT_SLED_WIPEOUT)
            SB_EV("sled ski teacher none: test");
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

            // (One behind the other they can just touch: the one further down the hill is in front.)
            for(int i = count - 1; i >= 0; --i)
            {
                _buddies[i].body->put_above();
            }

            place_buddies();
            SB_EV(cherry ? "sled ski teachers Charly Billy Bo" : "sled ski teacher Cherry");
        }

        // The way the teachers turn off (decision 0069): from where the front one was when they started to leave, in one
        // long curve to the side of the hill, then out by the path, all along the same line.
        bn::fixed leave_x(bn::fixed d) const
        {
            if(d >= _way_out_d)
            {
                return path_out_x(_way_out_side, _way_out_d + PATH_LEN, d);
            }

            bn::fixed len = _way_out_d - _leave_d;
            bn::fixed p = bn::clamp((d - _leave_d) / len, bn::fixed(0), bn::fixed(1));
            bn::fixed p2 = p * p;
            bn::fixed p3 = p2 * p;
            bn::fixed in = 3 * p2 - 2 * p3;
            bn::fixed slope = bn::fixed(PATH_OUT_X - PATH_IN_X) / PATH_LEN;     // (it runs into the path's slope)
            return _leave_x + (_way_out_side * PATH_IN_X - _leave_x) * in + (p3 - p2) * len * slope * _way_out_side;
        }

        // After "GO!" they lead in easy swings for TEACH_LEAD frames, drawing ahead (Cherry's three line up), then turn
        // off and leave by the path, one behind the other, until they're off the screen.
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
                int from = TEACH_AHEAD + (count > 1 ? TEACH_FRONT_EXTRA : 0);
                int to = count > 1 ? TEACH_LINE_AHEAD : TEACH_AHEAD_END;
                bn::fixed p = bn::fixed(_buddy_t) / TEACH_LEAD;
                int a = (_buddy_t * 4) % 360;
                _lead_x = TEACH_WEAVE * bn::degrees_lut_sin(a);
                _lead_d = _travel + from + (to - from) * p;
                bn::fixed c = bn::degrees_lut_cos(a);
                bn::fixed line = bn::max(bn::fixed(0), 2 * p - 1);      // (the V closes up in the second half)

                for(int i = 0; i < count; ++i)
                {
                    ski_buddy& b = _buddies[i];
                    b.x = _lead_x + b.form_x * (1 - line);
                    b.d = _lead_d + b.form_d + (-i * TEACH_LINE_GAP - b.form_d) * p;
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
                    _buddy_phase = BUDDY_LEAVE;
                    _buddy_t = 0;
                    _leave_x = _lead_x;
                    _leave_d = _lead_d;
                    SB_EV("sled ski teacher leaves ", _way_out_side > 0 ? "right" : "left", " at ", _travel.integer());
                }
                break;
            }
            case BUDDY_LEAVE:
            {
                ++_buddy_t;
                bool gone = true;

                for(int i = 0; i < count; ++i)
                {
                    ski_buddy& b = _buddies[i];
                    bn::fixed before = b.x;
                    b.d += bn::max(_speed, bn::fixed(2)) + bn::fixed(1) / 2;
                    b.x = leave_x(b.d);
                    bn::fixed vx = b.x - before;
                    b.frame = vx < -bn::fixed(1) / 2 ? SKI_TURN_LEFT : vx > bn::fixed(1) / 2 ? SKI_TURN_RIGHT :
                              ((_buddy_t + i * 5) / 10) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;

                    if(b.d < _way_out_d + PATH_LEN)
                    {
                        gone = false;       // (the path's end is off the screen)
                    }
#ifdef SB_DEV
                    check_buddy_clear(b, b.d);
#endif
                }
#ifdef SB_DEV
                if(_buddy_t % 12 == 0)
                {
                    SB_SHOT("sled_ski_leave");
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

        // ---- A friend's visit (ski Endless, decision 0069)
        // Here, or coming or going.
        bool visiting() const
        {
            return _buddy_phase >= BUDDY_VISIT_IN && _buddy_phase <= BUDDY_VISIT_OUT;
        }

        // VISIT_GATES gates: lays out a visit from just below the screen, in place of the hill that was laid out there
        // (nobody has seen it yet), so your friend comes within a few seconds.
        void lay_visit()
        {
            int travel = _travel.integer();
            int d0 = travel + SPAWN_AHEAD + 5;
            int x0 = line_at(d0);
            int t = tier_at(d0);
            int clear = 30 - t;
            int v100 = ((_cruise + bn::fixed(1) / 2) * 100).integer();
            auto px = [v100](int frames) { return v100 * frames / 100; };      // how far you go in so many frames
            _visit_due = false;
            _visit_scored = false;
            _visit = visit_plan();
            _items.erase(_items.begin() + _next_item, _items.end());
            _section_first = _items.size();

            // The trick and the ramps: never the same as last time.
            do
            {
                _visit.trick = sb::rand_range(0, PAIR_COUNT - 1);
            }
            while(_visit.trick == _last_pair);
#ifdef SBT_SLED_TOGETHER
            _visit.trick = SBT_SLED_TOGETHER;
#endif
            do
            {
                _visit.setup = sb::rand_range(0, SETUP_COUNT - 1);
            }
            while(_visit.setup == _last_setup || ! setup_fits(_visit.setup, _visit.trick));
#ifdef SBT_SLED_SETUP
            _visit.setup = SBT_SLED_SETUP;
#endif
            _last_pair = _visit.trick;
            _last_setup = _visit.setup;

            // The side: not where one of the family is right now. (Someone on their way who isn't here yet stays home.)
            int side = _gen.range(0, 1) ? 1 : -1;

            if(_side.phase > side_cameo::WAITING)
            {
                side = -_side.side;
            }
            else if(_side.phase == side_cameo::WAITING)
            {
                SB_EV("sled side ", sb::character_name(_side.character), " stays home");
                clear_side();
            }

            _visit.side = side;
            int in = bank_at(side).earliest(travel + sled::BANK_AHEAD);
            bank_at(side).add_path(in, false);
            _visit.in_d = in + sled::PATH_IN_START;

            // The ramps. The friend needs a moment to get beside you (or ahead of you).
            safe_line line;
            line.add(d0, x0);
            int join = _visit.in_d + PATH_LEN;
            int r1 = join + 20 + px(_visit.setup == SETUP_FOLLOW ? 52 : 30);
            int rx = reach(x0, side * 4, r1 - d0, 30);
            rx = side > 0 ? bn::min(rx, VISIT_YOUR_RAMP_MAX) : bn::max(rx, -VISIT_YOUR_RAMP_MAX);
#ifdef SBT_SLED_CALM
            rx = 0;                             // test builds: straight ahead of a skier who isn't steered
#endif
            int air = AIR_FRAMES;
            int turn_off = VISIT_RAMP_X;        // where the friend is when it's time to go
            line.add(r1, rx);
            _visit.ramp_d[0] = r1;
            _visit.ramp_x = side * VISIT_RAMP_X;
            _visit.ramps = 1;

            switch(_visit.setup)
            {
            case SETUP_BIG:
                // (A little over to the friend's side of your line: you on one half, they on the other.)
                _visit.ramp_x = rx + side * 16;
                add_item(r1, _visit.ramp_x, IT_RAMP, RAMP_BIG);
                turn_off = 30;
                break;
            case SETUP_FOLLOW:
                _visit.ramp_x = rx;
                add_item(r1, rx, IT_RAMP, RAMP_PLAIN);
                turn_off = 0;
                break;
            case SETUP_TRIPLE:
            {
                int gap = px(RAMPS[RAMP_SMALL].air) + 44;

                for(int i = 0; i < 3; ++i)
                {
                    int kind = i < 2 ? RAMP_SMALL : RAMP_SMALL_LAST;
                    _visit.ramp_d[i] = r1 + i * gap;
                    add_item(_visit.ramp_d[i], rx, IT_RAMP, kind);
                    add_item(_visit.ramp_d[i], _visit.ramp_x, IT_RAMP, kind);
                }

                _visit.ramps = 3;
                air = RAMPS[RAMP_SMALL_LAST].air;
                break;
            }
            default:    // SETUP_SIDE
            {
                int gap = px(AIR_FRAMES + 26) + 30;

                for(int i = 0; i < 2; ++i)
                {
                    _visit.ramp_d[i] = r1 + i * gap;
                    add_item(_visit.ramp_d[i], rx, IT_RAMP, RAMP_PLAIN);
                    add_item(_visit.ramp_d[i], _visit.ramp_x, IT_RAMP, RAMP_PLAIN);
                }

                _visit.ramps = 2;
                break;
            }
            }

            if(_visit.trick == PAIR_SWITCH)
            {
                turn_off = bn::min(turn_off, VISIT_LANE_MIN);
            }

            // The way out, where the friend can get to in time after the last jump. (SWITCH: one on each side, for
            // whichever side they end up on.)
            int last = _visit.ramp_d[_visit.ramps - 1];
            int out = last + px(air) + 16 + (bn::fixed(PATH_IN_X - turn_off) / VISIT_OUT_SLOPE).integer();
            int end = 0;

            for(int s = -1; s <= 1; s += 2)
            {
                if(s == side || _visit.trick == PAIR_SWITCH)
                {
                    int d = bank_at(s).earliest(out - sled::PATH_OUT_START);
                    bank_at(s).add_path(d, true);
                    _visit.out_d[s < 0 ? 0 : 1] = d + sled::PATH_OUT_START;
                    end = bn::max(end, d + sled::PATH_OUT_START);
                }
            }

            line.add(end, rx);

            // A few obstacles, all on the other half of the hill (SWITCH: only before the jump).
            int obstacles_end = _visit.trick == PAIR_SWITCH ? r1 - 50 : end - 60;

            for(int i = 1 + t / 3; i > 0; --i)
            {
                scatter(line, d0 + 60, obstacles_end, clear + 8, false, side);
            }

            sort_items(_next_item);
            _visit.pending = true;
            _gen_d = end;
            _gen_x = rx;
            keep_line(line);
            _last_section = -1;
            ++_sections;
            _open_next = bn::max(_open_next, end + sled::PATH_BLOCK_LEN + 300);
            SB_EV("sled visit laid ", SETUP_KEYS[_visit.setup], " ", PAIR_KEYS[_visit.trick], " at ", (_base + d0) / PX_PER_METRE,
                  " m length ", end - d0, " in ", _visit.in_d - travel, " ramp ", r1 - travel);
        }

        // The friend comes down their path (at your height on the hill, so they slide in from the edge as the path goes
        // by), skis beside you on their side of the hill, takes the ramps with you, and leaves by the path out.
        void update_visit()
        {
            if(_visit.pending && _travel >= _visit.in_d && _buddy_phase == BUDDY_NONE)
            {
                _visit.pending = false;
                clear_buddy();
                _visitor = visit_character();
                ++_visit_count;
                ski_buddy& b = add_buddy(_visitor, _visit.side > 0 ? SKI_TURN_LEFT : SKI_TURN_RIGHT);
                b.x = _visit.side * PATH_OUT_X;
                _buddy_phase = BUDDY_VISIT_IN;
                _visit_ramp = 0;
                _visit_side = _visit.side;
                _visit_lead = 0;
                SB_EV("sled visit ", sb::character_name(_visitor), " skis in ", _visit.side < 0 ? "left" : "right", " at ",
                      metres(), " m frame ", _time_frames, " n ", _visit_count);
            }

            if(! visiting() || _buddies.empty())
            {
                return;
            }

            ski_buddy& b = _buddies[0];
            ++_buddy_t;
#ifdef SBT_SLED_CALM
            if(_buddy_t % 12 == 0 || _pair)
            {
                SB_SHOT("sled_visit");
            }
#endif

            if(_buddy_phase == BUDDY_VISIT_OUT)
            {
                visit_out(b);
                return;
            }

            bn::fixed before = b.x;

            if(_buddy_phase == BUDDY_VISIT_IN)
            {
                b.d = _travel;
                b.x = path_in_x(_visit.side, _visit.in_d, b.d);

                if(b.d >= _visit.in_d + PATH_LEN)
                {
                    _buddy_phase = BUDDY_VISIT_ALONG;
                }
            }
            else
            {
                visit_along(b);
            }

            int lift = 0;
            bool air = _buddy_air > 0;
            bn::fixed drawn_dx = 0;

            if(air)
            {
                if(_pair)
                {
                    _buddy_air = _air;          // (you land together)
                }

                int t = _buddy_air_len - _buddy_air;
                lift = _buddy_height * 4 * t * _buddy_air / (_buddy_air_len * _buddy_air_len);

                if(_pair)
                {
                    int pt = _air_len - _air;   // (exactly your moment of the trick)
                    b.frame = pair_pose(false, pt, _air_len, *_buddy_mat, drawn_dx);

                    if(_visit.trick == PAIR_SWITCH)
                    {
                        // Up and over you, in a higher arc, to your other side.
                        bn::fixed p = bn::fixed(pt) / _air_len;
                        b.x = bn::clamp(_x + _pair_from + (_pair_to - _pair_from) * (3 * p * p - 2 * p * p * p),
                                        bn::fixed(-SLED_X_LIMIT), bn::fixed(SLED_X_LIMIT));
                        bn::fixed over = bn::degrees_lut_sin(180 * p);
                        lift = (SWITCH_OVER * over).integer();
                        _buddy_mat->set_scale(ZOOM + (1 - ZOOM) * over);    // (nearer to you up there: bigger)
                    }
                }
                else
                {
                    if(_visit_scored)
                    {
                        bn::fixed dx, dy;
                        bool cheer;
                        trick_pose(*_buddy_mat, TRICK_HANDS, t, dx, dy, cheer, _buddy_air_len);
                        b.frame = cheer ? SKI_TRICK : SKI_JUMP;
                    }
                    else
                    {
                        plain_pose(*_buddy_mat, false);     // (you're not up there with them: no trick)
                        b.frame = SKI_JUMP;
                    }

                    if(--_buddy_air == 0)
                    {
                        buddy_lands(b);
                    }
                }
            }
            else
            {
                bn::fixed vx = b.x - before;
                b.frame = vx < -bn::fixed(3) / 4 ? SKI_TURN_LEFT : vx > bn::fixed(3) / 4 ? SKI_TURN_RIGHT :
                          ((_frames + 5) / 10) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;
#ifdef SB_DEV
                check_buddy_clear(b, b.d);
#endif
            }

            place_buddy_at(b, SLED_Y + SKI_DY + b.d - _travel, false, lift, air, drawn_dx);

            if(air && _pair && _visit.trick == PAIR_SWITCH)
            {
                b.body->set_z_order(Z_NEAR_BUDDY);      // (over you)
            }

            if(air)
            {
                if(! _buddy_shadow)
                {
                    _buddy_shadow = make_sprite(bn::sprite_items::sled_course, CF_SHADOW);
                    _buddy_shadow->set_z_order(Z_BEHIND);
                }

                _buddy_shadow->set_position(draw_x(b.x), draw_y(SLED_Y + 8 + b.d - _travel));
                _buddy_shadow->set_visible(true);
            }
            else if(_buddy_shadow)
            {
                _buddy_shadow->set_visible(false);
            }
        }

        // Beside you: the friend keeps VISIT_BESIDE px away on their own side of the hill (the obstacles are on the other
        // one; if you crowd them they go ahead a little), lines up with their ramp as it comes, and jumps.
        void visit_along(ski_buddy& b)
        {
            int s = _visit_side;
            bn::fixed lead = 0;
            bn::fixed target = _x + s * VISIT_BESIDE;
            target = s > 0 ? bn::clamp(target, bn::fixed(VISIT_LANE_MIN), bn::fixed(SLED_X_LIMIT)) :
                             bn::clamp(target, bn::fixed(-SLED_X_LIMIT), bn::fixed(-VISIT_LANE_MIN));
            bool ramp_next = _visit_ramp < _visit.ramps && s == _visit.side;
            int ramp_d = ramp_next ? _visit.ramp_d[_visit_ramp] : 0;
            int kind = _visit.setup == SETUP_BIG ? RAMP_BIG : _visit.setup != SETUP_TRIPLE ? RAMP_PLAIN :
                       _visit_ramp < 2 ? RAMP_SMALL : RAMP_SMALL_LAST;

            if(bn::abs(target - _x) < VISIT_APART)
            {
                lead = 40;
            }

            if(_visit.setup == SETUP_FOLLOW)
            {
                lead = bn::max(bn::fixed(VISIT_FOLLOW), _cruise * VISIT_FOLLOW_FRAMES);

                if(ramp_next && _visit_lead > VISIT_FOLLOW - 10)
                {
                    target = _visit.ramp_x;
                }
            }
            else if(ramp_next && ramp_d - b.d < 170)
            {
                target = _visit.ramp_x;
                lead = 0;

                if(_visit.setup == SETUP_BIG)
                {
                    // Their half of it: the side they're on, unless you're well over there.
                    bn::fixed you = (_x - _visit.ramp_x) * s;
                    target = bn::clamp(_x + (you > 14 ? -s : s) * 34, bn::fixed(_visit.ramp_x - 40),
                                       bn::fixed(_visit.ramp_x + 40));
                }
            }

            _visit_lead = approach(_visit_lead, lead, bn::fixed(8) / 5);
            b.d = _travel + _visit_lead;

            if(_buddy_air == 0)
            {
                b.x = approach(b.x, target, 2);
            }

            if(ramp_next && (bn::fixed(SLED_Y) + (bn::fixed(ramp_d) - b.d)).integer() <= SLED_Y + 8)    // (as yours)
            {
                if(_buddy_air == 0 && bn::abs(b.x - _visit.ramp_x) < RAMPS[kind].half)
                {
                    _buddy_air = RAMPS[kind].air;
                    _buddy_height = RAMPS[kind].height;

                    if(_visit.setup == SETUP_FOLLOW)
                    {
                        // They hang in the air until you've followed them up and come down.
                        _buddy_air += (_visit_lead / bn::max(_speed, bn::fixed(2))).integer();
                        _buddy_height += 4;
                    }

                    _buddy_air_len = _buddy_air;
                    SB_EV("sled visit ", sb::character_name(b.character), " jumps ", _visit_ramp, " at ", metres(), " m");
                }

                ++_visit_ramp;
            }

            // Both off the Together! ramp: the same moment, or (follow the leader) you right after them.
            bool last_ramp = _visit_ramp == _visit.ramps;

            if(_buddy_air > 0 && _air > 0 && _takeoff_frame == _frames && ! _visit_scored && _visit_ramp > 0 &&
               _takeoff_d == _visit.ramp_d[_visit_ramp - 1] && (_visit.setup != SETUP_TRIPLE || last_ramp) &&
               (_visit.setup == SETUP_FOLLOW || (_buddy_air == _buddy_air_len && bn::abs(b.x - _x) > 18)))
            {
                start_pair(b);
            }

            // Time to go: off to the side in a straight line, then down the path.
            int out = _visit.out_d[s < 0 ? 0 : 1];

            if(_buddy_air == 0 && ! ramp_next &&
               b.d >= out - ((PATH_IN_X - bn::abs(b.x)) / VISIT_OUT_SLOPE))
            {
                _buddy_phase = BUDDY_VISIT_OUT;
                _visit_from_x = b.x;
                _visit_from_d = b.d;
            }
        }

        // Out: at their own speed (you may have crashed), until they're off the screen.
        void visit_out(ski_buddy& b)
        {
            int s = _visit_side;
            int out = _visit.out_d[s < 0 ? 0 : 1];
            b.d += bn::max(_speed, _cruise);

            if(b.d >= out + PATH_LEN)
            {
                SB_EV("sled visit ", sb::character_name(b.character), " gone at ", metres(), " m", _visit_scored ?
                      " together" : " missed");
                clear_buddy();
#ifdef SBT_SLED_CALM
                _visit_due = _wipe < 0;
#endif
                return;
            }

            b.x = b.d >= out ? path_out_x(s, out + PATH_LEN, b.d) :
                  _visit_from_x + (s * PATH_IN_X - _visit_from_x) * (b.d - _visit_from_d) /
                                  bn::max(out - _visit_from_d, bn::fixed(1));
            b.frame = s > 0 ? SKI_TURN_RIGHT : SKI_TURN_LEFT;
#ifdef SB_DEV
            check_buddy_clear(b, b.d);
#endif
            place_buddy_at(b, SLED_Y + SKI_DY + b.d - _travel, false);
        }

        void buddy_lands(const ski_buddy& b)
        {
            _buddy_air = 0;
            spawn_puff(b.x - 10, -1);
            spawn_puff(b.x + 10, 1);
        }

        // ---- The tricks you do together (pair_trick)
        void start_pair(ski_buddy& b)
        {
            constexpr int matching[] = { TRICK_SPIN, TRICK_FLIP, TRICK_ROLL };
            _pair = true;
            _visit_scored = true;       // (once a visit; nothing can stop you landing it)
            _pair_dir = b.x > _x ? 1 : -1;
            _pair_kind = matching[sb::rand_range(0, 2)];

            if(_visit.setup == SETUP_FOLLOW)
            {
                // Follow the leader: they come down when you do.
                int t = _buddy_air_len - _buddy_air;
                _buddy_air = _air;
                _buddy_air_len = t + _air;
            }

            if(_visit.trick == PAIR_SWITCH)
            {
                // Room for them to land on your other side? (If you're drifting that way to the edge, there isn't.)
                bn::fixed lands = _x + _vx * _air_len - _pair_dir * VISIT_BESIDE;

                if(_visit.out_d[_pair_dir > 0 ? 0 : 1] != 0 && bn::abs(lands) <= SLED_X_LIMIT)
                {
                    _pair_from = b.x - _x;
                    _pair_to = -_pair_dir * VISIT_BESIDE;
                    _visit_side = -_pair_dir;
                }
                else
                {
                    _visit.trick = PAIR_MATCH;
                }
            }

            popup("Together!", sb::text_color::YELLOW);
            SB_EV("sled visit pair ", PAIR_KEYS[_visit.trick], " ", SETUP_KEYS[_visit.setup], " at ", metres(), " m");
        }

        // Upright in the air at the zoom, mirrored or not.
        static void plain_pose(bn::sprite_affine_mat_ptr& mat, bool flip)
        {
            mat.set_rotation_angle(0);
            mat.set_scale(ZOOM);
            mat.set_vertical_flip(false);
            mat.set_horizontal_flip(flip);
        }

        // You (or your friend) `t` frames into a trick together of `len` frames: sets the matrix, gives how far to the
        // side they're drawn (`dx`: back to 0 by the landing) and returns the frame.
        int pair_pose(bool you, int t, int len, bn::sprite_affine_mat_ptr& mat, bn::fixed& dx)
        {
            bn::fixed rider_dx, rider_dy;
            bool cheer;
            dx = 0;

            switch(_visit.trick)
            {
            case PAIR_MATCH:
                trick_pose(mat, _pair_kind, t, rider_dx, rider_dy, cheer, len);
                return SKI_JUMP;
            case PAIR_MIRROR:
                trick_pose(mat, TRICK_SPIN, t, rider_dx, rider_dy, cheer, len, ! you);
                return SKI_JUMP;
            case PAIR_FIVE:
            {
                int dir = you ? _pair_dir : -_pair_dir;     // towards the other one
                plain_pose(mat, dir < 0);
                // Together until the hands meet (you a little, your friend the rest), a moment there, apart again.
                bn::fixed gap = _buddies.empty() ? bn::fixed(0) : bn::abs(_buddies[0].x - _x) - 2 * FIVE_HANDS;
                bn::fixed yours = bn::clamp(gap / 2, bn::fixed(0), bn::fixed(16));
                bn::fixed close = bn::min(bn::fixed(1), bn::degrees_lut_sin(bn::fixed(180) * t / len) * bn::fixed(1.15));
                dx = dir * (you ? yours : gap - yours) * close;

                if(you && t == len / 2)
                {
                    show_fx((_x + dir * (yours + FIVE_HANDS)).integer(), SLED_Y - _air_height - 6, 0);
                    _fx_rides = true;
                    sb::sfx(bn::sound_items::sfx_paddle);
                }

                return t > len / 6 && t < len * 5 / 6 ? SKI_FIVE : SKI_JUMP;
            }
            default:    // PAIR_SWITCH: the friend flies over you, arms up
                plain_pose(mat, false);
                return ! you && t > 4 && t < len - 6 ? SKI_TRICK : SKI_JUMP;
            }
        }

        // ---- Family on the sides (decision 0034; their paths: decisions 0067 and 0069): now and then there's a path
        // through the trees and someone in the family comes down it. A walker walks down to the edge of the run, waves
        // both arms as you go by and walks back up it; a sledder sleds down it onto the side of the hill, rides along
        // beside you past a clearing and goes out by another path. Just for show: no collision, nothing to do with the
        // run.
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

        // The next family member at the side: picks who, and puts the paths in the bank (a walker: one; a sledder: a way
        // in, a clearing to ride past, a way out).
        void plan_side(int travel)
        {
            side_cameo& c = _side;
            int side = _side_rnd.range(0, 1) ? 1 : -1;
            sled::bank& bank = bank_at(side);
            bool sledding = ((_side_count + _side_count / 2 + _side_kind) & 1) != 0;    // (siblings take turns too)
            int in_d = bank.earliest(bn::max(_open_next, travel + sled::BANK_AHEAD));
            int out_d = in_d + OPEN_SLED_LEN + (_side_rnd.range(0, 1) ? sled::BANK_PIECE_LEN : 0);

            if(! _endless && out_d + sled::PATH_BLOCK_LEN > _finish_d)
            {
                _open_next = 0x3fffffff;        // (too near a level's finish)
                return;
            }

            bank.add_path(in_d, false);

            if(sledding)
            {
                bank.add_clearing(in_d + sled::PATH_BLOCK_LEN, out_d);
                bank.add_path(out_d, true);
            }

            _open_next = (sledding ? out_d : in_d) + sled::PATH_BLOCK_LEN + _side_rnd.range(OPEN_GAP_MIN, OPEN_GAP_MAX);
            c.phase = side_cameo::WAITING;
            c.d0 = in_d + sled::PATH_IN_START;
            c.d1 = out_d + sled::PATH_OUT_START + PATH_LEN;
            c.side = side;
            c.character = side_family_pick(sb::player_character(), _side_count, _side_last);

            // Skiing: your ski friends are only ever on skis, never at the side (decision 0086): Cherry, or for Cherry
            // her three. (The odd picks are never her three.)
            while(skiing_with_you(c.character))
            {
                c.character = side_family_pick(sb::player_character(), 1, _side_last);
            }

            c.sledding = sledding;
            _side_last = c.character;
            ++_side_count;
            SB_EV("sled side ", sb::character_name(c.character), c.sledding ? " sleds" : " walks", " at ",
                  _base + c.d0, side < 0 ? " left" : " right");
        }

        // One riding frame: plans who comes by next; then they come, stay and go.
        void update_side()
        {
            side_cameo& c = _side;
            int travel = _travel.integer();

            if(c.phase == side_cameo::NONE && _open_next - travel <= sled::BANK_AHEAD + 100 && _open_next <= _open_last &&
               ! _visit_due && ! _visit.pending && ! visiting())
            {
                plan_side(travel);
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
            clear_side();               // (long gone by now: nobody comes by near the finish)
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
            _fx_rides = false;
        }

        void update_fx()
        {
            if(_fx_timer > 0)
            {
                --_fx_timer;

                if(! _fx_rides)
                {
                    _fx_y -= _speed;
                }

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

                if(_raise_popup)
                {
                    _raise_popup = false;
                    bn::string<24> text("Gates now +");
                    text.append(sb::to_text(gate_value()));
                    text.append("!");
                    popup(text, sb::text_color::YELLOW);
                    _popup_timer = 70;
#ifdef SB_DEV
                    SB_SHOT("sled_gates_now");
#endif
                }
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
            _takeoff_d -= by;
            _open_next -= _open_next < 0x3fffffff ? by : 0;
            _banks[0].shift(by);
            _banks[1].shift(by);

            if(_side.phase != side_cameo::NONE)
            {
                _side.d0 -= by;
                _side.d1 -= by;
                _side.d -= by;
            }

            _visit.in_d -= by;
            _visit.out_d[0] -= by;
            _visit.out_d[1] -= by;
            _visit_from_d -= by;

            for(int& rd : _visit.ramp_d)
            {
                rd -= by;
            }

            for(safe_line* line : { &_line, &_lines_before[0], &_lines_before[1] })
            {
                for(int& ld : line->d)
                {
                    ld -= by;
                }
            }

            if(buddies_riding())
            {
                _lead_d -= by;
                _leave_d -= by;
                _way_out_d -= by;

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
                    _section_first = _items.size();
                    finish_section();
                    sort_items(_next_item);     // (it wasn't sorted: its gates held back the obstacles above them, which
                    break;                      // then popped up on the screen; decision 0086)
                }

                int first = _items.size();
                _section_first = first;
                hill_section();
                sort_items(first);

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

                sort_items(_next_item);     // (all that's still to come, in case a section reaches into the one before)
            }
        }

        // Sorts the items from `first` on by distance (the sections follow each other, so the list stays sorted).
        void sort_items(int first)
        {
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
        }

        // The safe line at distance d (laid out already: in one of the last three sections).
        int line_at(int d) const
        {
            if(d >= _line.d[0] || _lines_before[0].count == 0)
            {
                return _line.at(d);
            }

            return d >= _lines_before[0].d[0] || _lines_before[1].count == 0 ? _lines_before[0].at(d) :
                                                                              _lines_before[1].at(d);
        }

        void keep_line(const safe_line& line)
        {
            _lines_before[1] = _lines_before[0];
            _lines_before[0] = _line;
            _line = line;
        }

        // What an item covers on the hill (art_box): calls f(x, box) for each part (a gate: its two poles). Not the finish.
        template<typename F>
        static void each_art(const course_item& it, F&& f)
        {
            switch(it.type)
            {
            case IT_GATE:
                f(it.x - gate_half(it), art_box{ -3, 11, -14, 14 });
                f(it.x + gate_half(it), art_box{ -3, 11, -14, 14 });
                break;
            case IT_RAMP:
            {
                const ramp_def& ramp = RAMPS[int(it.variant)];
                f(it.x, art_box{ -ramp.art_half, ramp.art_half, ramp.art_top, 14 });
                break;
            }
            case IT_LOG:
                f(it.x, art_box{ -31, 31, 1, 14 });
                break;
            case IT_FINISH:
                break;
            default:
                f(it.x, look_art(obstacle_look(it.variant)));
                break;
            }
        }

        // Would an obstacle with this look at (d, x) be drawn half over something already laid out in this section (or
        // the end of the last)? (Decision 0069: a tree's tip may just reach the foot of what's above it.)
        bool crowded(int look, int d, int x) const
        {
            constexpr int SIDE_OK = 2;
            constexpr int TIP_OK = 5;
            art_box a = look_art(look);
            bool over = false;

            for(int i = _items.size() - 1, last = bn::max(0, _section_first - 8); i >= last && ! over; --i)
            {
                const course_item& it = _items[i];
                int dd = d - it.d;

                if(dd > 32 || dd < -32)
                {
                    continue;
                }

                each_art(it, [&](int ox, const art_box& o) {
                    if(x + a.right - SIDE_OK > ox + o.left && x + a.left + SIDE_OK < ox + o.right &&
                       dd + a.bottom - TIP_OK > o.top && dd + a.top + TIP_OK < o.bottom)
                    {
                        over = true;
                    }
                });
            }

            return over;
        }

        void add_item(int d, int x, int type, int variant)
        {
            BN_ASSERT(! _items.full(), "Sled has more than MAX_ITEMS items ahead");
            _items.push_back({ d, short(x), char(type), char(variant) });
        }

        // A gate: red, blue, red ... (the golden ones are gone: decision 0069).
        void gate_item(int d, int x, int half)
        {
            BN_ASSERT(half > 0 && half < 64, "Sled gate half width ", half);

            if(! _endless && ! LEVEL_GATES)
            {
                return;
            }

            ++_gates_made;
            add_item(d, x, IT_GATE, (half << 2) | (_gates_made % 2));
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

        // One obstacle between d0 and d1, at least `clear` (plus its own half width) from the safe line, and not drawn half
        // over something else (crowded()). With `away` (-1 or 1: a friend's side), on the other half of the hill. False if
        // there was no room in 10 tries (a crowded spot only counts as half a try).
        bool scatter(const safe_line& line, int d0, int d1, int clear, bool forest, int away = 0)
        {
            if(d1 <= d0)
            {
                return false;
            }

            int type = pick_obstacle(forest);
            int half = obstacle_boxes[type].half_w;

            for(int attempt = 0; attempt < 20; ++attempt)
            {
                int od = _gen.range(d0, d1);
                int ox = _gen.range(-82, 82);

                if((away && ox * away > -VISIT_AWAY) || bn::abs(ox - line.at(od)) < clear + half)
                {
                    ++attempt;
                    continue;
                }

                int look = look_for(type, od, ox, _seed, forest);

                if(crowded(look, od, ox))
                {
                    continue;
                }

                int flip = _gen.range(0, 1);
                add_item(od, ox, type, obstacle_variant(look, flip));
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
                // Forest from tier 1, chute from tier 2; never the same kind twice in a row.
                do
                {
                    int roll = _gen.range(0, 99);
                    type = roll < 16 ? SEC_OPEN : roll < 44 ? SEC_SLALOM : roll < 62 ? SEC_JUMP :
                           roll < 82 ? SEC_FOREST : SEC_CHUTE;
                }
                while(type == _last_section || (type == SEC_FOREST && t < 1) || (type == SEC_CHUTE && t < 2));
            }

#ifdef SBT_SLED_CALM
            type = SEC_OPEN;                    // test builds: one friend's visit after another
#endif

#ifdef SBT_SLED_TRICK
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
#ifdef SBT_SLED_CALM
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
#ifdef SBT_SLED_TRICK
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
                            int flip = _gen.range(0, 1);

                            if(! crowded(look_for(outside, rd + 23, ox, _seed, true), rd + 23, ox))
                            {
                                tree_item(rd + 23, ox, outside, flip);
                            }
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
            keep_line(line);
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

#ifdef SBT_SLED_BOT
        // Test builds only: where the autopilot wants to be. It tries x positions across the hill and picks the
        // one with the fewest obstacles in the next `look` pixels, near the next gate or ramp.
        // SBT_SLED_BOT=1 (weak: looks 80 px ahead, ignores gates, reacts 14 frames late), 2 (average, 9 frames),
        // 3 (strong: looks further, chases gates, 5 frames). SBT_SLED_BOT_LAG=<frames> sets the lag for any skill.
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
                int t = _air_len - _air;        // (a level only has plain ramps)
                lift = _air_height * 4 * t * _air / (_air_len * _air_len);
                frame = 0;
                trick_pose(_trick_mat, _trick, t, rider_dx, rider_dy, cheer, _air_len);
#if defined(SB_DEV) && defined(SBT_SLED_TRICK)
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
                _new_best.update(value, 8, -72);    // (in the top row, between the score and the hearts)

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
    // the game (TEXT IN SYNC): HEARTS, no brake, and the points (Endless only, decision 0030: GATE_POINTS_START,
    // GATE_POINTS_RAISE, JUMP_POINTS, TOGETHER_POINTS) only on the "Ski Endless" page. What brings a friend
    // (VISIT_GATES) is for the player to find out: not on the page, not on the HUD (decision 0080).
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
        { 0, "Gate", "+10" }, { 0, "Jump", "+50" }, { 0, "Together", "+100" },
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
        { "Ski Endless", ENDLESS_LABELS, "Do tricks with your friend and every gate is worth more! Misses cost "
          "no @.", sb::KEY_DPAD },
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
                // ... and the friend who jumps with you (decision 0069).
                _friend = make(ski_sheet(friend_character()), SKI_STRAIGHT, zoom);
                _friend_skis = make(bn::sprite_items::ski_skis, 0, zoom);
                _friend_frame = SKI_STRAIGHT;
                _friend_ramp = make(bn::sprite_items::sled_ramp, 0, zoom);
                _friend_shadow = make(bn::sprite_items::sled_course, CF_SHADOW, zoom);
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
                state = gates_page();
                break;
            case PAGE_ENDLESS:
                state = endless_page();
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
            _friend.reset();
            _friend_skis.reset();
            _friend_ramp.reset();
            _friend_shadow.reset();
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
                                     _fx, _skier, _skier_skis, _friend, _friend_skis, _friend_ramp, _friend_shadow;
        int _skier_frame = SKI_STRAIGHT;
        int _friend_frame = SKI_STRAIGHT;
        bool _skiing = false;       // the Endless page: a skier instead of the sled (decision 0065)
        bn::vector<bn::sprite_ptr, GATES * 2> _flags;
        bn::vector<bn::sprite_ptr, 2> _puffs;
        sb::label _note;            // "+20" (the Ski Endless page), "Spin!", "Paused"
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

        static int friend_character()
        {
            return sb::player_character() == sb::chr::CHERRY ? CHERRY_SKI_BUDDIES[0] : sb::chr::CHERRY;
        }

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
                                                        &_rock, &_banner_l, &_banner_r, &_fx, &_skier, &_skier_skis,
                                                        &_friend, &_friend_skis, &_friend_ramp, &_friend_shadow };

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

                if(_skier)
                {
                    _skier->set_affine_mat(mat);
                    _friend->set_affine_mat(mat);       // (the same matrix: the same trick at the same time)
                }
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
                // Skiing: carving with the slide, bobbing when straight, up in an arc with the trick when flying.
                int lift = 0;

                if(_air > 0)
                {
                    int t = AIR_FRAMES - _air;
                    lift = AIR_HEIGHT * 4 * t * _air / (AIR_FRAMES * AIR_FRAMES);
                    bn::fixed dx, dy;
                    bool arms;
                    trick_pose(*_trick_mat, _trick, t, dx, dy, arms);
                    put(*_shadow, _x, _travel + 8, Z_BEHIND);
                }

                int ski = _air > 0 ? SKI_JUMP : _vx < -LEAN_THRESHOLD ? SKI_TURN_LEFT : _vx > LEAN_THRESHOLD ? SKI_TURN_RIGHT :
                          (_travel.integer() / 20) % 2 ? SKI_STRAIGHT_B : SKI_STRAIGHT;

                if(ski != _skier_frame)
                {
                    _skier_frame = ski;
                    _skier->set_tiles(ski_sheet(sb::player_character()).tiles_item(), ski);
                }

                put(*_skier, _x, _travel + SKI_DY - lift, Z_RIDER);

                if(_air == 0)
                {
                    _skier_skis->set_tiles(bn::sprite_items::ski_skis.tiles_item(),
                                           skis_frame_for(ski, sb::player_character()));
                    put(*_skier_skis, _x, _travel + SKI_DY + SKIS_DY, Z_SLED);
                }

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

        // ---- Steer (a level): red, blue, red, blue.
        sb::controls_state gates_page()
        {
            constexpr int COUNT = 4;
            constexpr int FIRST = 70;
            constexpr int SPACING = 90;
            auto gate_d = [&](int i) { return FIRST + i * SPACING; };
            auto gate_x = [&](int i) { return i % 2 ? -10 : 10; };

            if(_travel > gate_d(COUNT - 1) + 70)
            {
                restart();
            }

            _travel += _speed;

            if(_step < COUNT && _travel >= gate_d(_step) - 6)
            {
                ++_step;
            }

            sb::controls_state state;
            state.dpad = steer_to(gate_x(bn::min(_step, COUNT - 1)));
            place_hill();

            for(int i = 0; i < GATES; ++i)
            {
                int g = bn::max(0, _step - 1) + i;

                if(g < COUNT)
                {
                    put_gate(i, gate_x(g), gate_d(g), 26, g % 2 ? CF_GATE_BLUE : CF_GATE_RED);
                }
            }

            place_sled();
            return state;
        }

        // ---- Ski Endless (decision 0069): a gate ("+10"), a friend skis in, you both jump ("Together!", "+100"), and the
        // next gate scores more ("+20").
        sb::controls_state endless_page()
        {
            constexpr int GATE_D[] = { 60, 400 };
            constexpr int GATE_X[] = { 6, -14 };
            constexpr int RAMP_D = 240;
            constexpr int YOURS = -24;
            constexpr int FRIENDS = 25;
            constexpr int FRIEND_FROM = 90;         // the friend skis in from here ...
            constexpr int FRIEND_TO = 320;          // ... and off again from here

            if(_travel > GATE_D[1] + 70)
            {
                restart();
                ++_loops;
            }

            if(_air > 0 && --_air == 0)
            {
                set_flying(false);
                note("+100", sb::text_color::YELLOW, 40);
            }

            _travel += _speed;

            if(_step < 2 && _travel >= GATE_D[_step] - 6)
            {
                bn::string<16> text("+");
                text.append(sb::to_text(GATE_POINTS_START + _step * GATE_POINTS_RAISE));
                note(text, sb::text_color::YELLOW, 40);
                ++_step;
            }

            if(_air == 0 && _travel >= RAMP_D - 8 && _travel < RAMP_D - 8 + _speed)
            {
                constexpr int tricks[] = { TRICK_SPIN, TRICK_FLIP, TRICK_ROLL };
                _trick = tricks[_loops % 3];
                _air = AIR_FRAMES;
                set_flying(true);
                note("Together!", sb::text_color::YELLOW, AIR_FRAMES);
            }

            sb::controls_state state;
            state.dpad = steer_to(_travel < GATE_D[0] ? GATE_X[0] : _travel < FRIEND_TO ? YOURS : GATE_X[1]);
            place_hill();
            put_gate(0, GATE_X[0], GATE_D[0], 22, CF_GATE_RED);
            put_gate(1, GATE_X[1], GATE_D[1], 22, CF_GATE_BLUE);
            put(*_ramp, YOURS, RAMP_D, Z_BEHIND);
            put(*_friend_ramp, FRIENDS, RAMP_D, Z_BEHIND);

            if(_travel > FRIEND_FROM && _travel < FRIEND_TO + 70)
            {
                // In from the right, beside you, and off to the right again.
                bn::fixed in = bn::max(bn::fixed(0), 70 - (_travel - FRIEND_FROM));
                bn::fixed out = bn::max(bn::fixed(0), _travel - FRIEND_TO);
                bn::fixed x = FRIENDS + in + out;
                int lift = _air > 0 ? AIR_HEIGHT * 4 * (AIR_FRAMES - _air) * _air / (AIR_FRAMES * AIR_FRAMES) : 0;
                int frame = _air > 0 ? SKI_JUMP : in > 0 ? SKI_TURN_LEFT : out > 0 ? SKI_TURN_RIGHT :
                            (_travel.integer() / 20) % 2 ? SKI_STRAIGHT : SKI_STRAIGHT_B;

                if(frame != _friend_frame)
                {
                    _friend_frame = frame;
                    _friend->set_tiles(ski_sheet(friend_character()).tiles_item(), frame);
                }

                put(*_friend, x, _travel + SKI_DY - lift, Z_RIDER);

                if(_air > 0)
                {
                    put(*_friend_shadow, x, _travel + 8, Z_BEHIND);
                }
                else
                {
                    _friend_skis->set_tiles(bn::sprite_items::ski_skis.tiles_item(),
                                            skis_frame_for(frame, friend_character()));
                    put(*_friend_skis, x, _travel + SKI_DY + SKIS_DY, Z_SLED);
                }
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
              game.gates_passed() + game.gates_missed(), " together ", game.together(), " jumps ", game.jumps(),
              " crashes ", game.crash_count() - game.miss_hearts(), " miss_hearts ", game.miss_hearts(), " frames ",
              game.run_frames(), " seed ", game.seed());
        (void) what;
        (void) game;
        (void) level;
    }

    // Endless, quit from the pause menu: the score so far is saved as if the run had ended (Adam's checkpoint
    // review: quitting used to throw it away). A run in the top 5 shows it; otherwise it goes quietly.
    void save_endless_on_quit(sled_game& game)
    {
        int score = game.score();

        if(game.run_frames() == 0 || score <= 0)
        {
            return;     // quit during the countdown
        }

        [[maybe_unused]] bool record = sb::submit_extra(SLED_ENDLESS_SLOT, score, sb::player_character());
        SB_EV("sled endless quit score ", score, " m ", game.metres(), " bonus ", game.bonus(), record ? " record" : "");

        game.hide_hud();
        sb::show_top5_place();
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
        sb::show_top5_place();
        sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);

        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, together, heading, best;
        title.set(0, -70, "Wipeout!", sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> text("Score ");
        text.append(sb::to_text(score));
        result.set(0, -56, text, sb::text_color::DARK, sb::align::CENTER);
        detail.set(0, -42, breakdown_text(game, true), sb::text_color::DARK, sb::align::CENTER);

        if(game.together() > 0)
        {
            // "2 jumps together: gates +30"
            bn::string<40> line(sb::to_text(game.together()));
            line.append(game.together() == 1 ? " jump together: gates +" : " jumps together: gates +");
            line.append(sb::to_text(game.gate_value()));
            together.set(0, -28, line, sb::text_color::DARK, sb::align::CENTER);
        }

        heading.set(0, -10, "{ Best {", sb::text_color::RED, sb::align::CENTER);
        best.set(0, 4, endless_record_text(false), sb::text_color::BLUE, sb::align::CENTER);
        return results_menu(record, "Ski again");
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
            hint.set(0, 26, "Save a heart for the finish!", sb::text_color::DARK, sb::align::CENTER);
        }

        return results_menu(false, cleared ? "Ride again" : "Try again");
    }

#if defined(SBT_SLED_BOT_LOOP) && defined(SBT_SLED_BOT)
    // Test builds only: the bot rides SBT_SLED_BOT_RUNS runs in a row (no menus, results or records) and logs each.
    #ifndef SBT_SLED_BOT_RUNS
        #define SBT_SLED_BOT_RUNS 30
    #endif
    void bot_loop(sled_game& game)
    {
        constexpr int mode = SBT_SLED_BOT_LOOP;

        for(int run = 0; run < SBT_SLED_BOT_RUNS; ++run)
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

#ifdef SBT_SLED_WIPE_SEED
    // Test builds only (decision 0069): ski wipeout after ski wipeout, each on another hill at another place.
    void wipe_loop(sled_game& game)
    {
        for(int run = 0; run < SBT_SLED_WIPE_SEED; ++run)
        {
            game.reset_endless();
            game.test_wipe_setup(run);

            while(! game.step())
            {
                game.test_wipe_step();
                sb::update();
            }

            game.test_wipe_result();
        }

        SB_EV("sled wipe done");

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
#ifdef SBT_SLED_PLAYER
    set_player_character(SBT_SLED_PLAYER);     // test builds: ride as character <id> (who pushes, who cheers)
#endif

    {
        sled_game game;
        game.reset_level(g_level_choice);
        play_music(bn::music_items::sled_song);
        fade_in();

        // How to play: the picture pages (sb_controls.h), the first time and under "How to play" in the pause menu.
        sled_controls controls(game);

#if defined(SBT_SLED_BOT_LOOP) && defined(SBT_SLED_BOT)
        set_controls_pages(controls_pages_now(), &controls, GAME_SLED);
        bot_loop(game);
#endif

#ifdef SBT_SLED_WIPE_SEED
        set_controls_pages(controls_pages_now(), &controls, GAME_SLED);
        wipe_loop(game);
#endif

#if defined(SBT_SLED_FINISH) || defined(SBT_SLED_TRICK) || defined(SBT_SLED_WIPEOUT) || \
    defined(SBT_SLED_OBSTACLES) || defined(SBT_SLED_MISS) || defined(SBT_SLED_CALM)
        // Test builds: no pages or menu, straight onto the hill.
        set_controls_pages(controls_pages_now(), &controls, GAME_SLED);
        bool skip_menu = true;
        bool play = true;
    #if defined(SBT_SLED_FINISH)
        g_mode_choice = MODE_DOWNHILL;
        g_level_choice = bn::clamp(SBT_SLED_FINISH + 0, 0, LEVEL_COUNT - 1);
    #elif defined(SBT_SLED_WIPEOUT)
        g_mode_choice = SBT_SLED_WIPEOUT + 0 >= LEVEL_COUNT ? MODE_ENDLESS : MODE_DOWNHILL;
        g_level_choice = bn::clamp(SBT_SLED_WIPEOUT + 0, 0, LEVEL_COUNT - 1);
    #elif defined(SBT_SLED_MISS)
        g_mode_choice = SBT_SLED_MISS + 0 >= LEVEL_COUNT ? MODE_ENDLESS : MODE_DOWNHILL;
        g_level_choice = bn::clamp(SBT_SLED_MISS + 0, 0, LEVEL_COUNT - 1);
    #elif defined(SBT_SLED_CALM)
        g_mode_choice = MODE_ENDLESS;   // ski Endless, straight into a friend's visit (decision 0069)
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
#ifdef SBT_SLED_FINISH
                    if(skip_menu)
                    {
                        game.reset_level(g_level_choice, LEVELS[g_level_choice].length - 480);
    #ifdef SBT_SLED_FINISH_LOSE
                        game.test_finish_lose_setup(LEVELS[g_level_choice].length - 480);
    #endif
                    }
                    else
#endif
                    {
                        game.reset_level(g_level_choice);
                    }
                }

#if defined(SBT_SLED_WIPEOUT)
                if(skip_menu)
                {
                    game.test_wipeout_setup();
                }
#elif defined(SBT_SLED_OBSTACLES)
                if(skip_menu)
                {
                    game.test_obstacles_setup();
                }
#elif defined(SBT_SLED_MISS)
                if(skip_menu)
                {
                    game.test_miss_setup();
                }
#endif
                skip_menu = false;
                game.wait_aside();      // (where it waited during the menu: the countdown slides it back)

                bool quit = false;
                bool banked = false;

                while(true)
                {
                    if(game.step())
                    {
                        break;
                    }

                    if(! endless && game.cleared() && ! banked)
                    {
                        bank_ornament(GAME_SLED, g_level_choice, 1);    // saved now; its banner comes after the cheering
                        banked = true;
                    }

                    update();

                    if(bn::keypad::start_pressed() && ! game.wiping() && ! game.cheering())
                    {
                        game.set_hud_visible(false);
                        bool leave = game_pause(! game.counting());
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
