// Ice Fishing: a chill 3-cast game (stage 3 rebuild, docs/decisions/0019-ice-fishing-casts.md; stage 4 polish,
// docs/decisions/0029-king-of-the-pond-polish.md; round 5, the Ice Shark and deeper casts, and round 6, its shadow
// warning and repeat visits, docs/decisions/0033-ice-fishing-shark.md; round 9, side to side only, no red mark,
// docs/decisions/0061-ice-fishing-shark-side-to-side.md).
//
// One run is 3 casts. One mode, no levels: the ornaments go by score (sb_progress.cpp GOALS, kind SCORE, reported
// with level 0). One record: the best score (record_slot::FISHING_BEST). (The biggest-fish record is gone,
// decision 0029: its slot 32 is retired.)
//   * Cast: a power meter swings; A casts. The bait flies out over the hole, splashes in and sinks: the more power,
//     the deeper. The gold PERFECT zone near the top (10 % of the bar) sends it all the way to the bottom.
//   * Reel up: once the bait has sunk, the hook stays still. Hold A to reel up (tap it to creep up a bit at a
//     time); Left/Right steer. Up does nothing (v0.6.1, decision 0061). Any fish the hook comes close to is hooked.
//   * A fixed set of fish per cast: when a cast starts, the water is filled once with a fair, balanced mix
//     (CAST_MIX), and nothing comes back. Waiting gains nothing; a deeper cast passes more fish. Bigger,
//     brighter, sparklier fish are worth more. Round 7 adds the Ice Smelt (5), the Candy Char (30) and, on one
//     cast of each run, the rare Star Angler (150) in the Aurora Pike's place.
//   * Obstacles (sunken branches, rocks, old nets, lost line) are mild: a bump knocks off only your newest fish.
//   * The Ice Shark (rounds 5-6, 9): 3-5 s, then every 7-10 s, of reeling with a fish on the line, its dark shadow first
//     crosses the background (the warning), then it noses in at the side of the screen ("!", a growl), keeping
//     level with the hook, and darts straight across the screen at that row (side to side only). It doesn't
//     follow the hook, so reeling up out of its row dodges it. A bite eats your newest fish ("CHOMP!", the fish goes off in its jaws, a red
//     "-points"). Never during the King's cutscene.
//   * The catch strip (round 7, docs/decisions/0042-ice-fishing-catch-strip-new-fish.md): every fish on the line
//     shows as a small icon along the top of the screen, newest on the right, with the cast's running "+N". A lost
//     fish's icon flashes red and drops off, and a red pop-up by the hook names it ("-40 Pike", "Chomp! -40 Pike").
//     The newest 3 fish also dangle on a chain under the hook. When the hook comes out of the water, the fish fly
//     into the cooler (top right), which holds the run total.
//   * King of the Pond: only with the King bait (progress::has_king_bait(), Billy gives it on the map after the
//     fishing Gold). With it the bait is golden (the hook, the worms in the HUD, sparkles on the cast). Perfect
//     cast 1 of a run: a big shadow flickers past and the pond rumbles. Perfect cast 2: a bigger, closer shadow, a
//     stronger rumble. Perfect cast 3 in the same run: the cutscene (no input; once he has been caught before,
//     holding A plays it 4x as fast). The King bites, Billy (or his stand-in: npc_role_filler(IGLOO_FISHER), so
//     Lillian when you play as Billy) runs in to help, and together they pull him up. He bursts out of the hole in
//     a white flash and a huge splash, hangs in the air in slow motion with light rays, sparkles and a big title
//     card, then everything calms down: he flops onto the ice and the normal celebration follows. KING_POINTS,
//     and the "King caught" count (progress::add_king_caught(), the map's trophy). Repeatable (the bait is kept).
//
// World layout: the background (fishing_bg, 256x1024, a big map, tools/art/make_fishing.py) is the whole pond, the
// surface scene on top. Positions in this file are "pond pixels": x is the screen x (Butano, -120..119), `py` is
// the background row (0 = top of the sky, 767 = the bottom). A camera scrolls down with the hook; _cam_py is the
// background row at the top of the screen. Sprites on the pond use the camera (world y = py - 80); the HUD doesn't.
//
// The bottom (v0.6.1): the seabed in fishing_bg has a wrecked little Titanic model, a wrecked tourist sub, an anchor,
// an old boot and a treasure chest, and two family members scuba dive in the background (never the player; see
// "The scuba divers" below). Scenery only: nothing down there touches the hook or the fish.
//
// How to play: picture pages (sb_controls.h) acted out in the pond itself (fishing_controls, at the bottom).
//
// Test builds (USERFLAGS):
//   -DSBT_FISH_BOT=<1..3>   plays by itself (1 weak, 2 average, 3 strong), run after run without the results
//                                screen, and logs "fishing: run N end ..." per run.
//   -DSBT_FISH_METER_SWEEP=<j>    the meter test: the bot casts again and again (each cast ends at once) and logs
//                                how many casts were perfect. j = 0: presses at a random moment of the swing;
//                                j > 0: aims at the middle of the gold zone, off by up to j frames either way.
//   -DSBT_FISH_PERFECT       every cast is perfect (add -DSBT_FISH_KING_BAIT for the King's hints and scene).
//   -DSBT_FISH_KING_SCENE    gives the King bait (golden), and the first cast goes straight to the cutscene.
//   -DSBT_FISH_KING_SCENE_NO_BAIT   the first cast goes straight to the cutscene, without giving the bait (the
//                                plain bait shows; the save keeps whatever bait it had).
//   -DSBT_FISH_PLAYER=<id>   plays as that character (sb::chr ids: 2 = Billy, whose stand-in helps the King).
//   -DSBT_FISH_SHARK         the Ice Shark's shadow comes soon after the first fish is hooked, then every 4 s.
//   -DSBT_FISH_SEABED        the camera stays at the bottom while the meter swings, and both scuba divers start on
//                                the screen (the seabed and the divers, v0.6.1).
//   -DSBT_FISH_NO_SHARK           no Ice Shark (for comparing bot scores with and without it).
//   -DSBT_FISH_STRIP=<n>     every cast starts reeling with n fish on the line, every kind in turn (the catch
//                                strip, decision 0042).
// Dev ROM keys while the meter swings: L+A a perfect cast, R+A the King's cutscene (with the bait as it is), L+B the
// King bait on/off.
#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_camera_ptr.h"
#include "bn_core.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_random.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_item.h"
#include "bn_sprite_palettes.h"
#include "bn_sprite_ptr.h"
#include "bn_sprites.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_unique_ptr.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_fishing_bg.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_fishing_angler.h"
#include "bn_sprite_items_fishing_aurora.h"
#include "bn_sprite_items_fishing_bait.h"
#include "bn_sprite_items_fishing_bang.h"
#include "bn_sprite_items_fishing_bobber.h"
#include "bn_sprite_items_fishing_bubble.h"
#include "bn_sprite_items_fishing_burst.h"
#include "bn_sprite_items_fishing_carp.h"
#include "bn_sprite_items_fishing_char.h"
#include "bn_sprite_items_fishing_cooler.h"
#include "bn_sprite_items_fishing_diver_adam.h"
#include "bn_sprite_items_fishing_diver_aiden.h"
#include "bn_sprite_items_fishing_diver_alyssa.h"
#include "bn_sprite_items_fishing_diver_billy.h"
#include "bn_sprite_items_fishing_diver_bo.h"
#include "bn_sprite_items_fishing_diver_charly.h"
#include "bn_sprite_items_fishing_diver_cheng.h"
#include "bn_sprite_items_fishing_diver_cherry.h"
#include "bn_sprite_items_fishing_diver_ella.h"
#include "bn_sprite_items_fishing_diver_lillian.h"
#include "bn_sprite_items_fishing_hook.h"
#include "bn_sprite_items_fishing_icon_a.h"
#include "bn_sprite_items_fishing_icon_b.h"
#include "bn_sprite_items_fishing_icon_c.h"
#include "bn_sprite_items_fishing_icon_lost.h"
#include "bn_sprite_items_fishing_king.h"
#include "bn_sprite_items_fishing_king_shadow.h"
#include "bn_sprite_items_fishing_line.h"
#include "bn_sprite_items_fishing_log.h"
#include "bn_sprite_items_fishing_marker.h"
#include "bn_sprite_items_fishing_meter.h"
#include "bn_sprite_items_fishing_minnow.h"
#include "bn_sprite_items_fishing_net.h"
#include "bn_sprite_items_fishing_perch.h"
#include "bn_sprite_items_fishing_rays.h"
#include "bn_sprite_items_fishing_rock.h"
#include "bn_sprite_items_fishing_rod.h"
#include "bn_sprite_items_fishing_salmon.h"
#include "bn_sprite_items_fishing_shark.h"
#include "bn_sprite_items_fishing_shark_shadow.h"
#include "bn_sprite_items_fishing_smelt.h"
#include "bn_sprite_items_fishing_smoke.h"
#include "bn_sprite_items_fishing_sparkle.h"
#include "bn_sprite_items_fishing_splash.h"
#include "bn_sprite_items_fishing_tangle.h"
#include "bn_sprite_items_fishing_title.h"
#include "bn_sprite_items_fishing_trout.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_scores.h"
#include "sb_text.h"
#include "sb_ui.h"

#if defined(SBT_FISH_BOT) && (SBT_FISH_BOT < 1 || SBT_FISH_BOT > 3)
    #error "SBT_FISH_BOT must be 1 (weak), 2 (average) or 3 (strong)"
#endif

#if defined(SBT_FISH_METER_SWEEP) && ! defined(SBT_FISH_BOT)
    #define SBT_FISH_BOT 2     // the sweep is a bot too (it only ever casts)
#endif

namespace
{
    // =========================================================================== tuning
    // (60 frames = 1 second; speeds in pixels per frame)

    constexpr int CASTS = 3;

    // The power meter: a value 0..100 that swings up and down until A. The gold zone is PERFECT_LO..PERFECT_HI
    // (10 % of the bar, near the top but not at it, so slamming A at the end of the swing isn't perfect).
    // Keep PERFECT_LO / _HI in sync with tools/art/make_fishing.py (it draws the gold zone).
    constexpr bn::fixed METER_SPEED = 1.6;      // per frame: one way takes ~62 frames, the gold zone ~6 frames
    constexpr int PERFECT_LO = 86;
    constexpr int PERFECT_HI = 96;
    constexpr int PERFECT_MID = (PERFECT_LO + PERFECT_HI) / 2;

    // Where the cast sinks to: SHALLOW_PY at no power .. DEEP_PY at the bottom of the gold zone (and above it);
    // a perfect cast reaches HOOK_FLOOR. Stage 4 (decision 0029): about 45-50 % more water than stage 3 (390, 476).
    // Round 5 (decision 0033): about 12 % more again (stage 4: 540, and 684 for a perfect cast).
    constexpr int SHALLOW_PY = 170;
    constexpr int DEEP_PY = 600;

    constexpr int FLY_FRAMES = 36;              // the bait's flight from the rod tip to the hole
    constexpr bn::fixed SINK_SPEED = 5;         // ... the sink (slower near the end)
    constexpr int SETTLE_FRAMES = 24;           // a breath at the bottom before the player can reel
    // v0.6.1 (decision 0061): A is the only reel, at the speed Up used to give; Up (and Down) do nothing.
    // Nothing held: the hook stays where it is.
    constexpr bn::fixed REEL_SPEED = 1.8;
    constexpr bn::fixed STEER_SPEED = 1.3;
    constexpr int BUMP_GRACE = 60;              // after a bump the hook blinks and can't be bumped again
    constexpr int LAND_FLY_FRAMES = 22;         // a fish's flight from the hole to the cooler
    constexpr int KING_POINTS = 1000;           // clearly more than a strong run of normal fish (decision 0029)

    // How close counts as a touch (Adam, stage 4: a hook just above a fish used to miss it). The fish's box grows
    // by CATCH_SIDE px at its nose and tail, CATCH_ABOVE px above it and CATCH_BELOW below it (the hook comes up
    // from below, so a fish it has just passed still counts).
    constexpr int CATCH_SIDE = 5;
    constexpr int CATCH_ABOVE = 4;
    constexpr int CATCH_BELOW = 8;

    // =========================================================================== the pond
    // Pond pixels (see the top of the file). Keep in sync with tools/art/make_fishing.py.
    constexpr int WATER_PY = 66;                // the water surface in the hole
    constexpr int HOOK_FLOOR = 758;             // the deepest the hook goes (the bait just above the sand)
    constexpr int POND_FLOOR = 774;             // the sandy floor (make_fishing.py POND_FLOOR)
    constexpr int POND_HEIGHT = 1024;           // (big maps are multiples of 256 px; rows under the floor never show)
    constexpr int CAM_MAX = POND_FLOOR - 116;   // (the camera stops before it shows much sand)
    constexpr int HOLE_X = -55;                 // the hole in the ice (the rod tip is right above it)
    constexpr int FIELD_LEFT = -112;            // the hook and the fish stay between these x
    constexpr int FIELD_RIGHT = 112;

    // The fish swim in lanes, at most one fish per lane.
    // Round 5: the same 21 lanes, spread over the deeper pond (stage 4: 28 px apart, the deepest at 664), so every
    // cast still passes the same fish (CAST_MIX); a deeper cast just has more water.
    constexpr int LANE_TOP = 104;
    constexpr int LANE_GAP = 31;
    constexpr int LANE_COUNT = 21;              // the deepest lane is at 724

    // (New fish go at the end: the order was once saved in a record, decision 0019.)
    enum fish_kind { MINNOW, PERCH, TROUT, SALMON, CARP, KING, AURORA, SMELT, CHAR, ANGLER, KIND_COUNT };
    constexpr int NO_FISH = -1;

    struct fish_type
    {
        const char* name;
        const char* short_name;     // the loss pop-up ("-40 Pike", decision 0042)
        int points;
        const bn::sprite_item* item;
        int mouth;              // px from the sprite centre to the mouth (fish face right)
        int tail;               // px from the sprite centre to the tail tip
        int half_h;             // half the body's height (the hook's touch box)
        bn::fixed speed;
        int sparkles;           // twinkles around it: the cool ones
        const bn::sprite_item* icon;    // the catch strip's 16x8 icon (decision 0042): its item and frame ...
        int icon_frame;
        int lost_frame;         // ... and its red frame in fishing_icon_lost (make_fishing.py FISH_KINDS order)
    };

    // Bigger, brighter and sparklier = worth more (Adam, stage 3). Sizes from make_fishing.py (FISH_SIZE).
    // KING is only ever caught in the cutscene, which draws him itself (fishing_king, KING_MOUTH_X / _Y): his
    // sprite and sizes in this row are never used.
    // Round 7 (decision 0042) adds the Ice Smelt (the smallest), the Candy Char (mid) and the rare Star Angler.
    const fish_type FISH_TYPES[KIND_COUNT] = {
        { "Snow Minnow",  "Minnow", 10,  &bn::sprite_items::fishing_minnow, 11, 7,  3, 0.55, 0,
          &bn::sprite_items::fishing_icon_a, 0, 0 },
        { "Pine Perch",   "Perch",  15,  &bn::sprite_items::fishing_perch,  12, 10, 4, 0.5,  0,
          &bn::sprite_items::fishing_icon_a, 1, 1 },
        { "Frost Trout",  "Trout",  25,  &bn::sprite_items::fishing_trout,  13, 13, 5, 0.6,  0,
          &bn::sprite_items::fishing_icon_a, 2, 2 },
        { "Berry Salmon", "Salmon", 40,  &bn::sprite_items::fishing_salmon, 14, 15, 5, 0.7,  0,
          &bn::sprite_items::fishing_icon_b, 0, 3 },
        { "Golden Carp",  "Carp",   60,  &bn::sprite_items::fishing_carp,   15, 15, 6, 0.55, 1,
          &bn::sprite_items::fishing_icon_b, 1, 4 },
        { "King of the Pond", "King", KING_POINTS, &bn::sprite_items::fishing_minnow, 0, 0, 0, 0, 2,
          &bn::sprite_items::fishing_icon_a, 0, 0 },
        { "Aurora Pike",  "Pike",   100, &bn::sprite_items::fishing_aurora, 15, 16, 5, 0.9,  2,
          &bn::sprite_items::fishing_icon_b, 2, 5 },
        { "Ice Smelt",    "Smelt",  5,   &bn::sprite_items::fishing_smelt,  11, 3,  2, 0.65, 0,
          &bn::sprite_items::fishing_icon_a, 3, 6 },
        { "Candy Char",   "Char",   30,  &bn::sprite_items::fishing_char,   13, 13, 5, 0.6,  0,
          &bn::sprite_items::fishing_icon_c, 0, 7 },
        { "Star Angler",  "Angler", 150, &bn::sprite_items::fishing_angler, 15, 12, 6, 0.7,  2,
          &bn::sprite_items::fishing_icon_c, 1, 8 },
    };

    // A fixed set of fish per cast (decision 0029): when a cast starts, the lanes are filled once, block by block
    // from the top (BLOCK_LANES lanes each), and nothing comes back. Each block has its own set, shuffled inside
    // the block, so every cast of the same depth passes the same fish (only their order and places change): a run
    // depends on the casts and the reeling, much less on luck. Each block mixes small, medium and valuable fish;
    // the deeper blocks hold a little more (the Aurora Pike is in the bottom one, which only a strong cast
    // reaches). NO_FISH is an empty lane. Round 7 (decision 0042): the Ice Smelt is in every block, the Candy Char
    // in the middle one, and on one cast of each run (RARE: a random one) the Star Angler takes the Aurora Pike's
    // place. Bot numbers for this mix are in decision 0042.
    constexpr int BLOCK_LANES = 7;
    constexpr int BLOCKS = 3;
    constexpr int CAST_MIX[BLOCKS][BLOCK_LANES] = {
        { SMELT, SMELT, MINNOW, PERCH, TROUT, NO_FISH, NO_FISH },         // lanes 0-6   (py 104-290): 60
        { SMELT, MINNOW, CHAR, CARP, NO_FISH, NO_FISH, NO_FISH },         // lanes 7-13  (py 321-507): 105
        { SMELT, MINNOW, AURORA, NO_FISH, NO_FISH, NO_FISH, NO_FISH },    // lanes 14-20 (py 538-724): 115
    };
    static_assert(BLOCKS * BLOCK_LANES == LANE_COUNT);
    constexpr int RARE_REPLACES = AURORA;       // on the run's rare cast, this fish ...
    constexpr int RARE_KIND = ANGLER;           // ... is this one instead

    // The King's picture is 128x64 (two 64x64 sprites, fishing_king frames: left 0, right 0, left 1, right 1).
    // His mouth, from the centre of the picture when he faces right (make_fishing.py prints KING_MOUTH).
    constexpr int KING_MOUTH_X = 55;
    constexpr int KING_MOUTH_Y = 9;

    // Obstacles: mild (Adam: a bump knocks off only your newest fish, nothing else). Never alive.
    enum obstacle_kind { OB_LOG, OB_ROCK, OB_NET, OB_TANGLE, OB_COUNT };

    struct obstacle_type
    {
        const char* name;
        const bn::sprite_item* item;
        int half_w, half_h, off_x, off_y;
    };

    const obstacle_type OBSTACLE_TYPES[OB_COUNT] = {
        { "branch",       &bn::sprite_items::fishing_log,    13, 3, 0, 0 },
        { "rock",         &bn::sprite_items::fishing_rock,   11, 9, 0, 1 },
        { "old net",      &bn::sprite_items::fishing_net,    13, 6, 0, 0 },
        { "tangled line", &bn::sprite_items::fishing_tangle,  5, 5, 0, 0 },
    };
    constexpr int OBSTACLE_COUNT = 6;
    constexpr int WRAP_LEFT = -140;             // drifting obstacles go round: out on one side, in on the other
    constexpr int WRAP_SPAN = 280;

    // The Ice Shark (rounds 5-6, decision 0033): the one bad fish. Never caught; it never follows the hook.
    //   It counts reeling time (RISE) with at least one fish on the line and the hook at least SHARK_MIN_DEPTH deep:
    //   it first comes after SHARK_FIRST_MIN..MAX frames (3-5 s) of it, then every SHARK_EVERY_MIN..MAX frames
    //   (7-10 s, from one shadow to the next) as long as the cast lasts. A reel takes about 6-12 s since v0.6.1
    //   (A reels at Up's old speed; it was about 20 s).
    //   SHADOW: first its dark silhouette crosses the BACKGROUND (behind the fish) at SHADOW_SPEED px a frame,
    //   SHADOW_ABOVE px above the bait, out on the side farther from the hook: the warning. SHARK_GAP frames later:
    //   WARN (SHARK_WARN frames): it noses in on that side, with a "!" and a growl, keeping level with the hook.
    //   Then it LOCKS on the row it's at and DASHES straight across the screen at SHARK_SPEED px a frame, side to
    //   side only (round 9, decision 0061: no red mark, and it never moves up or down in the dash).
    //   A bite (the bait inside its body box) eats your newest fish (SHARK_EATS): it swims off with it in its jaws.
    constexpr int SHARK_FIRST_MIN = 180;
    constexpr int SHARK_FIRST_MAX = 300;
    constexpr int SHARK_EVERY_MIN = 420;
    constexpr int SHARK_EVERY_MAX = 600;
    constexpr bn::fixed SHADOW_SPEED = bn::fixed(2.5);
    constexpr int SHADOW_ABOVE = 34;
    constexpr int SHARK_GAP = 24;
    constexpr int SHARK_MIN_DEPTH = WATER_PY + 60;
    constexpr int SHARK_WARN = 56;
    constexpr bn::fixed SHARK_SPEED = 3.5;
    constexpr int SHARK_EATS = 1;
    constexpr int SHARK_MOUTH_X = 26;           // its mouth, from the centre of its 64x32 picture (make_fishing.py)
    constexpr int SHARK_MOUTH_Y = 3;
    // Its bite box (round 9): its body, without the fins and the tail, in px from the centre of its picture
    // (facing its way): nose 28 ahead, 12 behind the centre where the body narrows to the tail, rows -5..+8
    // (make_fishing.py make_shark: x 20-60, y 11-24 of 64x32). The bait (a small worm) counts inside it with
    // SHARK_BAIT_PAD px to spare. As it only moves side to side, it's one fixed band of rows.
    constexpr int SHARK_BODY_FRONT = 28;
    constexpr int SHARK_BODY_BACK = 12;
    constexpr int SHARK_BODY_TOP = 5;
    constexpr int SHARK_BODY_BOTTOM = 8;
    constexpr int SHARK_BAIT_PAD = 1;
    constexpr int SHARK_REST_X = 124;           // WARN: its centre at the end of the nosing in (head on the screen)

    // Z orders: only a few values (Butano has 16 sprite sort layers in all).
    constexpr int Z_FRONT = -2;     // "!", sparkles, splash, the flying fish
    constexpr int Z_TACKLE = 0;     // hook, line, bobber, HUD
    constexpr int Z_KING = 1;       // the King and his helper: in front of every fish, also ones that swim in later
    constexpr int Z_FISH = 2;       // fish, people
    constexpr int Z_BACK = 3;       // obstacles, smoke, the King's shadow
    constexpr int Z_DIVER = 4;      // the scuba divers, behind everything else (v0.6.1)

    // =========================================================================== layout (screen and surface)
    constexpr int CHAR_X = -84;         // the player on the stool (pond pixels, at the surface)
    constexpr int CHAR_PY = 44;
    constexpr int ROD_X = -68;
    constexpr int ROD_PY = 42;
    constexpr int ROD_TIP_X[3] = { -55, -75, -55 };
    constexpr int ROD_TIP_PY[3] = { 30, 26, 38 };
    enum rod_frame { ROD_OUT = 0, ROD_RAISED, ROD_BENT };
    constexpr int HOOK_HANG = 18;       // the hook hangs this far below the rod tip out of the water
    constexpr int SMOKE_X = 65;
    constexpr int SMOKE_PY = 24;
    constexpr int SMOKE_COUNT = 4;
    constexpr int HELPER_STOP_X = -30;  // the King's helper stands here (right of the hole, facing left)

    constexpr int METER_X = -48;        // the power meter's left edge (3 pieces of 32x16) and centre y (screen)
    constexpr int METER_Y = -62;
    constexpr int METER_TRACK_X0 = 4;   // the track inside it (make_fishing.py: TRACK_X0, TRACK_W)
    constexpr int METER_TRACK_W = 88;
    constexpr int COOLER_X = 102;       // the cooler, top right (screen)
    constexpr int COOLER_Y = -62;
    constexpr int TOTAL_X = 84;         // the run total, right-aligned left of the cooler
    constexpr int TOTAL_Y = -58;
    constexpr int BAIT_X = -112;        // the casts left (worms), top left
    constexpr int BAIT_Y = -72;
    constexpr int HINT_Y = 70;          // the hint line at the bottom of the screen
    constexpr int PERFECT_Y = -44;      // "Perfect!" under the meter

    constexpr int LINE_PIECE = 16;      // fishing_line pieces are 16x16
    constexpr int MAX_LINE_PIECES = 12;
    constexpr int BUBBLE_COUNT = 5;     // (the King's arrival sends up a stream of them)
    constexpr int GLINT_COUNT = 8;      // golden sparkles: the King bait's cast, and the King's reveal
    constexpr int BURST_COUNT = 3;      // the big splashes when the King bursts out of the hole
    constexpr int DROP_COUNT = 8;       // flying water drops then
    constexpr int CHAIN_SHOWN = 3;      // fish dangling under the hook: the newest three (the strip shows them all)
    constexpr int STRIP_X0 = -80;       // the catch strip (decision 0042, screen): the oldest icon's centre, ...
    constexpr int STRIP_X1 = 38;        // ... the newest one's at most (with many fish they squeeze up), ...
    constexpr int STRIP_Y = -72;        // ... their row (the worms' row) ...
    constexpr int STRIP_STEP = 12;      // ... and the gap between them when there's room
    constexpr int STRIP_MAX = 16;       // icons on the strip at most (more than a cast ever has: 12)
    constexpr int STRIP_POINTS_X = 82;  // the cast's running "+N", right-aligned above the run total
    constexpr int LOST_MAX = 2;         // lost fish leaving the strip at the same time
    constexpr int LOST_FLASH = 20;      // a lost fish's icon flashes red this long on the strip, ...
    constexpr int LOST_FRAMES = 48;     // ... then drops off it and is gone
    constexpr int MAX_CHAIN = 40;
    constexpr int MAX_ESCAPEES = 3;

    // The scuba divers (v0.6.1): family members diving near the bottom, in the background (bg priority 3 and
    // Z_DIVER: behind the fish, the hook, the obstacles and the shadows; only the pond is behind them). Two at a
    // time, never the player and never the same person twice at once. They swim slowly across the pond (whether
    // the camera is down there or not), and each time one has left the screen a new random person takes their place
    // after a pause. They never touch anything. (The seabed's wrecks are part of fishing_bg.)
    constexpr int DIVER_COUNT = 2;
    constexpr int DIVER_TOP = 684;      // their centres swim in these rows (the deepest view: 658..818; under the meter)
    constexpr int DIVER_BOTTOM = 742;
    constexpr int DIVER_GAP = 26;       // the two keep at least this far apart up and down
    constexpr int DIVER_EDGE = 140;     // they come in and leave this far off the side of the screen
    constexpr int DIVER_BUBBLE_EVERY = 150;     // a breath of bubbles from the regulator every 2.5 s ...
    constexpr int DIVER_BUBBLE_LIFE = 70;       // ... rising for just over a second
    constexpr int CAM_LEAD = 72;        // while rising the camera keeps the hook this far below the top

    // 0..100 power -> the row the bait sinks to.
    int depth_for_power(int power, bool perfect)
    {
        if(perfect)
        {
            return HOOK_FLOOR;
        }

        int p = bn::min(power, PERFECT_LO);
        return SHALLOW_PY + (DEEP_PY - SHALLOW_PY) * p / PERFECT_LO;
    }

    // =========================================================================== state
    enum class phase { READY, FLY, SINK, SETTLE, RISE, LAND, KING, OVER };
    enum class fish_mode { SWIM, GONE };
    // The King's cutscene: ARRIVE (rumbles, his shadow, then himself), BITE, CALL ("Help!"), HELP (the helper runs
    // in), PULL, BURST (out of the hole: flash, splash), REVEAL (slow motion: rays, sparkles, the title card),
    // CALM (back to reality: he flops onto the ice), CHEER (the celebration box).
    enum class king_step { ARRIVE, BITE, CALL, HELP, PULL, BURST, REVEAL, CALM, CHEER };
    // The Ice Shark: NONE, SHADOW (its silhouette crosses the background), WARN (noses in at the side), DASH
    // (straight at the spot it locked onto, then away).
    enum class shark_step { NONE, SHADOW, WARN, DASH };

    const char* phase_name(phase p)
    {
        switch(p)
        {
        case phase::READY: return "READY";
        case phase::FLY: return "FLY";
        case phase::SINK: return "SINK";
        case phase::SETTLE: return "SETTLE";
        case phase::RISE: return "RISE";
        case phase::LAND: return "LAND";
        case phase::KING: return "KING";
        default: return "OVER";
        }
    }

    struct fish
    {
        int kind = MINNOW;
        int lane_py = 0;
        bn::fixed x;
        int py = 0;
        int dir = 1;
        fish_mode mode = fish_mode::SWIM;
        int anim = 0;
        int shown_frame = -1;
        bn::optional<bn::sprite_ptr> sprite;
    };

    // A fish knocked off the chain: it swims off the screen and is gone.
    struct escapee
    {
        int kind = MINNOW;
        bn::fixed x;
        bn::fixed py;
        int dir = 1;
        int anim = 0;
        int shown_frame = -1;
        bn::optional<bn::sprite_ptr> sprite;
    };

    // A scuba diver in the background (v0.6.1).
    struct diver
    {
        int character = -1;
        bn::fixed x;
        int py = 0;
        int dir = 1;
        bn::fixed speed;
        int wait = 0;           // frames until they come in (0: swimming)
        int anim = 0;
        int shown_frame = -1;
        bn::optional<bn::sprite_ptr> sprite;
        int bubble_t = -1;      // frames since their last breath's bubble left (-1: none rising)
        bn::fixed bubble_x;
        bn::fixed bubble_py;
        bn::optional<bn::sprite_ptr> bubble;
    };

    // Each character's diver, in sb::chr order (tools/art/make_fishing.py make_divers()).
    const bn::sprite_item* const DIVER_ITEMS[sb::character_count] = {
        &bn::sprite_items::fishing_diver_adam, &bn::sprite_items::fishing_diver_charly,
        &bn::sprite_items::fishing_diver_billy, &bn::sprite_items::fishing_diver_bo,
        &bn::sprite_items::fishing_diver_cherry, &bn::sprite_items::fishing_diver_lillian,
        &bn::sprite_items::fishing_diver_cheng, &bn::sprite_items::fishing_diver_ella,
        &bn::sprite_items::fishing_diver_aiden, &bn::sprite_items::fishing_diver_alyssa,
    };

    // A fish's icon on the catch strip (decision 0042).
    struct strip_icon
    {
        int kind = MINNOW;
        bn::fixed x;
        int age = 0;
        bool shown_red = false;     // (show_icon())
        bn::optional<bn::sprite_ptr> sprite;
    };

    // A lost fish's icon: it flashes red, then drops off the strip.
    struct lost_icon
    {
        int kind = MINNOW;
        bn::fixed x, y, vy;
        int t = 0;
        bool shown_red = false;     // (show_icon())
        bool shark = false;     // eaten by the shark (else knocked off by an obstacle; only for the dev shots)
        bn::optional<bn::sprite_ptr> sprite;
    };

    struct obstacle
    {
        int kind = OB_LOG;
        int home_x = 0;
        bn::fixed x;
        int py = 0;
        bn::fixed drift;        // px per frame, round and round (0: still)
        int amp = 0;            // swaying side to side (px), period `period` frames
        int period = 1;
        int variant = 0;
        int shown_frame = -1;
        bn::optional<bn::sprite_ptr> sprite;
    };

    // A water drop flying out of the King's splash.
    struct drop
    {
        bn::fixed x, py, vx, vy;
        bool live = false;
    };

    struct smoke_puff
    {
        bn::sprite_ptr sprite;
        bn::fixed x, py;
        int age = 0;
    };

    // What the player (or the autopilot) does this frame.
    struct controls
    {
        bool left = false, right = false, a_held = false;              // held (A reels, Left/Right steer)
        bool a = false, b = false;                                      // pressed
        bool l_held = false, r_held = false;                            // (dev keys)
    };

#ifdef SBT_FISH_BOT
    struct bot_skill
    {
        int meter_jitter;       // frames off the gold zone's middle, either way (-1: a random moment)
        int look;               // px above the hook it looks for fish
        int wait_min;           // lets go of A to wait for a fish worth at least this coming its way (0: never)
        bool dodges;            // steers round obstacles
        int lapse;              // chance per 1000 frames of looking away for a moment
    };

    constexpr bot_skill BOT_SKILLS[3] = {
        { -1, 50,  0,  false, 25 },  // 1 weak: presses A at any moment, keeps reeling, doesn't plan
        { 5,  90,  25, true,  8 },   // 2 average: aims, a little late or early; waits for the good ones
        { 2,  120, 10, true,  0 },   // 3 strong: waits for every fish it can reach
    };
    constexpr int BOT_PATIENCE = 240;       // frames it waits for one fish before it reels on
    constexpr int BOT_PAUSE_REACH = 80;     // px to the side it will stop reeling and steer for a good fish

    #ifdef SBT_FISH_METER_SWEEP
        constexpr int SWEEP_JITTER = SBT_FISH_METER_SWEEP == 0 ? -1 : SBT_FISH_METER_SWEEP;
    #endif

    constexpr const bot_skill& BOT = BOT_SKILLS[SBT_FISH_BOT - 1];
#endif

    // =========================================================================== the game
    class fishing_game
    {
    public:
        fishing_game() :
            _camera(bn::camera_ptr::create(0, 0)),
            _bg(bn::regular_bg_items::fishing_bg.create_bg(8, POND_HEIGHT / 2 - 80)),
            _player(sb::character_sprite(sb::player_character()).create_sprite(CHAR_X, CHAR_PY - 80,
                                                                                 sb::FRAME_SIDE_SIT)),
            _rod(bn::sprite_items::fishing_rod.create_sprite(ROD_X, ROD_PY - 80, ROD_OUT)),
            _bobber(bn::sprite_items::fishing_bobber.create_sprite(0, 0)),
            _hook(bn::sprite_items::fishing_hook.create_sprite(0, 0)),
            _bang(bn::sprite_items::fishing_bang.create_sprite(0, 0)),
            _splash(bn::sprite_items::fishing_splash.create_sprite(0, 0)),
            _marker(bn::sprite_items::fishing_marker.create_sprite(0, METER_Y)),
            _cooler(bn::sprite_items::fishing_cooler.create_sprite(COOLER_X, COOLER_Y, 0)),
            _flyer(bn::sprite_items::fishing_minnow.create_sprite(0, 0))
        {
            _bg.set_priority(3);
            _bg.set_camera(_camera);

            for(bn::sprite_ptr* s : { &_player, &_rod, &_bobber, &_hook, &_bang, &_splash })
            {
                s->set_camera(_camera);
            }

            _player.set_bg_priority(2);
            _player.set_z_order(Z_FISH);
            _rod.set_bg_priority(2);
            _rod.set_z_order(Z_TACKLE);
            setup(_bobber, 2, Z_TACKLE);
            setup(_hook, 2, Z_TACKLE);
            setup(_bang, 2, Z_FRONT);
            setup(_splash, 2, Z_FRONT);
            setup(_marker, 1, Z_FRONT);
            setup(_flyer, 1, Z_FRONT);
            _cooler.set_bg_priority(1);
            _cooler.set_z_order(Z_TACKLE);

            for(int i = 0; i < SMOKE_COUNT; ++i)
            {
                bn::sprite_ptr sprite = bn::sprite_items::fishing_smoke.create_sprite(SMOKE_X, SMOKE_PY - 80);
                sprite.set_camera(_camera);
                setup(sprite, 3, Z_BACK);
                _smoke.push_back({ sprite, SMOKE_X, SMOKE_PY, -i * 30 });
            }

            for(int i = 0; i < 2; ++i)
            {
                bn::sprite_ptr s = bn::sprite_items::fishing_sparkle.create_sprite(0, 0);
                s.set_camera(_camera);
                setup(s, 2, Z_FRONT);
                _sparkles.push_back(s);
            }

            for(int i = 0; i < CASTS; ++i)
            {
                bn::sprite_ptr bait = bn::sprite_items::fishing_bait.create_sprite(BAIT_X + i * 10, BAIT_Y, 0);
                bait.set_bg_priority(1);
                bait.set_z_order(Z_TACKLE);
                _bait_icons.push_back(bait);
            }

            for(int i = 0; i < BUBBLE_COUNT; ++i)
            {
                bn::sprite_ptr bubble = bn::sprite_items::fishing_bubble.create_sprite(0, 0);
                bubble.set_camera(_camera);
                setup(bubble, 2, Z_TACKLE);
                _bubbles.push_back(bubble);
                _bubble_py[i] = -1;
            }

            for(int i = 0; i < GLINT_COUNT; ++i)
            {
                bn::sprite_ptr glint = bn::sprite_items::fishing_sparkle.create_sprite(0, 0);
                glint.set_camera(_camera);
                setup(glint, 2, Z_FRONT);
                _glints.push_back(glint);
            }

            create_line();
            create_meter();
            create_chain();

            for(int i = 0; i < DIVER_COUNT; ++i)
            {
                _divers.push_back(diver());
#ifdef SBT_FISH_SEABED
                _divers[i].wait = 1;
#else
                _divers[i].wait = 1 + i * 240;      // (the second one comes in a bit later)
#endif
            }

            reset();
        }

        // A new run (also "Fish again").
        void reset()
        {
            ++_run;
            _score = 0;
            _new_best.start(sb::extra_score(sb::record_slot::FISHING_BEST));
            _shown_total = 0;
            _casts = 0;
            _rare_cast = sb::rand_range(0, CASTS - 1);
            _perfects = 0;
            _perfects_run = 0;
            _catches = 0;
            _knocked = 0;
            _sharks = 0;
            _shark_bites = 0;
            _shark_eaten = 0;
            _king_landed = false;
            _run_frames = 0;
            _cast_points = 0;
#ifdef SBT_FISH_BOT
            _cpu_peak = 0;
#endif
#ifdef SB_DEV
            _sprite_peak = 0;
            _palette_peak = 0;
#endif
            _shown_total_text = -1;
            _shown_bait = -1;
            _hint_text = "";
            _hint_timer = 0;
            _perfect_timer = 0;
            _perfect_label.clear();
            _pop_label.clear();
            _pop_timer = 0;
            _cam_py = 0;
            _cam_fixed = 0;
            _shake = 0;
            _chain.clear();
            _strip.clear();
            _lost.clear();
            _strip_red = 0;
            _escapees.clear();
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_SIDE_SIT);
            _player.set_position(CHAR_X, CHAR_PY - 80);
            _rod.set_visible(true);
            _cooler.set_tiles(bn::sprite_items::fishing_cooler.tiles_item(), 0);
            _flyer.set_visible(false);
            clear_king_scene();
            _helper.reset();
            _helper_label.clear();
            sb::panel_clear();
            _title_label.clear();
            _points_label.clear();
            _detail_label.clear();
            place_obstacles();

            for(int i = 0; i < BUBBLE_COUNT; ++i)
            {
                _bubble_py[i] = -1;
                _bubbles[i].set_visible(false);
            }

#ifdef SBT_FISH_KING_SCENE
            sb::progress::give_king_bait();
            _test_king_scene = true;
#endif
#ifdef SBT_FISH_KING_SCENE_NO_BAIT
            _test_king_scene = true;
#endif
            _golden = sb::progress::has_king_bait();
            _shown_golden = -1;

            if(_golden && _run == 1)
            {
                hint("Golden King bait on!", 150);
            }

            enter(phase::READY);
            update_camera(true);
            update_hud();
            draw();
            BN_LOG("fishing: run ", _run, " start, king bait ", sb::progress::has_king_bait() ? 1 : 0);
        }

        // Plays one frame. Returns false when the run is over.
        bool frame()
        {
            restore_after_pages();
#ifdef SBT_FISH_BOT
            if(_run_frames > 2)
            {
                _cpu_peak = bn::max(_cpu_peak, bn::core::last_cpu_usage());
            }
#endif
            ++_t;
            ++_run_frames;
#ifdef SB_DEV
            _sprite_peak = bn::max(_sprite_peak, bn::sprites::used_items_count());
            _palette_peak = bn::max(_palette_peak, (bn::sprite_palettes::used_colors_count() + 15) / 16);
#endif
            _in = read_controls();

            // The King's cutscene: once he has been caught before, holding A plays it 4x as fast.
            int steps = _phase == phase::KING && _king_fast && _in.a_held ? 4 : 1;

            for(int i = 0; i < steps; ++i)
            {
                update_phase();
                move_fish();
                move_escapees();
                update_drops();

                // (The controls are read once a frame: once the cutscene is over, the same A mustn't also cast.)
                if(_phase != phase::KING)
                {
                    break;
                }
            }

            show_world();
            update_divers();
            update_bubbles();
            update_glints();
            update_smoke();
            update_camera(false);

            if(_hint_timer > 0 && --_hint_timer == 0)
            {
                _hint_text = "";
            }

            update_hud();
            draw();
            return _phase != phase::OVER;
        }

        // The cutscene can't be paused (its celebration uses the text box).
        bool can_pause() const
        {
            return _phase != phase::KING && _phase != phase::OVER;
        }

        void prepare_pause()
        {
            restore_after_pages();
        }

        // Hides the HUD while the intro, pause and results boxes are up.
        void set_hud_visible(bool visible)
        {
            _hud_visible = visible;
            _total_label.set_visible(visible);
            _new_best.set_visible(visible);
            _hint_label.set_visible(visible);
            _perfect_label.set_visible(visible);
            _pop_label.set_visible(visible);
            _strip_label.set_visible(visible);
            _cooler.set_visible(visible);

            for(bn::sprite_ptr& s : _bait_icons)
            {
                s.set_visible(visible);
            }

            if(! visible)
            {
                set_meter_visible(false);
                _flyer.set_visible(false);
                drop_strip_sprites();   // (draw_strip() makes them again once the HUD is back)
            }
        }

        int score() const { return _score; }
        int catches() const { return _catches; }
        bool king_landed() const { return _king_landed; }
        int perfects() const { return _perfects_run; }
        int run_frames() const { return _run_frames; }

        bn::string<40> detail() const
        {
            bn::string<40> text;

            int fish = _catches - (_king_landed ? 1 : 0);

            if(_king_landed)
            {
                text.append(sb::to_text(fish));
                text.append(" fish and the King!");
            }
            else if(fish == 0)
            {
                text = "No fish this time!";
            }
            else
            {
                text.append(sb::to_text(fish));
                text.append(" fish caught!");
            }

            return text;
        }

        void log_run_end() const
        {
            BN_LOG("fishing: run ", _run, " end score ", _score, " fish ", _catches, " perfect ", _perfects_run,
                   " knocked ", _knocked, " king ", _king_landed ? 1 : 0, " frames ", _run_frames, " sharks ", _sharks,
                   " bites ", _shark_bites, " eaten ", _shark_eaten);
#ifdef SBT_FISH_BOT
            BN_LOG("fishing: run ", _run, " cpu peak ", _cpu_peak);
#endif
#ifdef SB_DEV
            BN_LOG("fishing: run ", _run, " sprites peak ", _sprite_peak, "/128 palettes peak ", _palette_peak, "/16");
#endif
        }

        // ------------------------------------------------------------------ the how-to pages (fishing_controls)
        void pages_open();
        sb::controls_state pages_frame(int page, int t);
        void pages_close();

    private:
        bn::camera_ptr _camera;
        bn::regular_bg_ptr _bg;
        bn::sprite_ptr _player;
        bn::sprite_ptr _rod;
        bn::sprite_ptr _bobber;
        bn::sprite_ptr _hook;
        bn::sprite_ptr _bang;
        bn::sprite_ptr _splash;
        bn::sprite_ptr _marker;
        bn::sprite_ptr _cooler;
        bn::sprite_ptr _flyer;                  // a fish flying from the hole into the cooler
        bn::vector<smoke_puff, SMOKE_COUNT> _smoke;
        bn::vector<bn::sprite_ptr, 2> _sparkles;
        bn::vector<bn::sprite_ptr, MAX_LINE_PIECES> _line;
        bn::vector<bn::sprite_ptr, 3> _meter;
        bn::vector<bn::sprite_ptr, CHAIN_SHOWN> _dangle;
        bn::vector<bn::sprite_ptr, CASTS> _bait_icons;
        bn::vector<bn::sprite_ptr, BUBBLE_COUNT> _bubbles;
        bn::vector<bn::sprite_ptr, GLINT_COUNT> _glints;
        bn::vector<bn::sprite_ptr, BURST_COUNT> _bursts;    // (only during the King's burst)
        bn::vector<bn::sprite_ptr, DROP_COUNT> _drop_sprites;
        drop _drops[DROP_COUNT];
        int _bubble_x[BUBBLE_COUNT] = {};
        bn::fixed _bubble_py[BUBBLE_COUNT];
        bn::vector<fish, LANE_COUNT> _fish;
        bn::vector<escapee, MAX_ESCAPEES> _escapees;
        bn::vector<obstacle, OBSTACLE_COUNT> _obstacles;
        bn::vector<diver, DIVER_COUNT> _divers;
        bn::random _diver_rng;          // (its own: the divers never change the game's random rolls)
        bn::optional<bn::sprite_ptr> _shadow;   // the King's shadow (the hints, and his arrival)
        bn::optional<bn::sprite_ptr> _king;     // the King himself: the left and right half of his 128x64 picture
        bn::optional<bn::sprite_ptr> _king_r;
        bn::vector<bn::sprite_ptr, 4> _rays;    // the reveal's light rays: four quarters of a sunburst (blended)
        bn::vector<bn::sprite_ptr, 2> _title;   // the reveal's title card (two halves, no camera)
        bn::optional<bn::sprite_affine_mat_ptr> _title_mat;     // its stamp (scales down onto the screen)
        bn::optional<bn::sprite_ptr> _helper;   // Billy (or his stand-in) in the cutscene
        bn::optional<bn::sprite_ptr> _shark;    // the Ice Shark
        bn::optional<bn::sprite_ptr> _shark_shadow;     // its silhouette in the background (the warning)
        bn::optional<bn::sprite_ptr> _prey;     // the fish it ate, in its jaws
        int _shark_shown_frame = -1, _shadow_shown_frame = -1, _prey_shown_frame = -1;
        sb::new_best_banner _new_best;      // "New high score!" (decision 0090)
        sb::label _total_label, _hint_label, _perfect_label, _pop_label, _strip_label, _helper_label;
        sb::label _title_label, _points_label, _detail_label;

        controls _in;
        phase _phase = phase::READY;
        int _phase_t = 0;
        int _t = 0;
        int _run = 0;
        int _run_frames = 0;
        bool _hud_visible = true;

        // The run
        int _score = 0;
        int _shown_total = 0;       // the cooler's number counts up to _score as the fish land
        int _casts = 0;
        int _rare_cast = 0;         // the cast (0..2) whose water has the rare fish (decision 0042)
        int _perfects = 0;          // perfect casts towards the King this run (1st, 2nd: a hint; 3rd: the King)
        int _perfects_run = 0;      // perfect casts this run (for the log)
        int _catches = 0;
        int _knocked = 0;
        bool _king_landed = false;
        bool _golden = false;       // the King bait is on: a golden hook, golden worms, sparkles
        int _shown_golden = -1;
        int _cast_points = 0;

        // The cast
        bn::fixed _meter_pos;
        int _meter_dir = 1;
        int _power = 0;
        bool _perfect = false;
        int _target_py = 0;
        int _rod_frame = ROD_OUT;
        bn::fixed _hook_x = HOLE_X;
        bn::fixed _hook_py;
        bool _hook_wet = false;
        bn::fixed _fly_x0, _fly_py0;
        int _splash_t = -1;
        int _grace = 0;
        int _hint_level = 0;        // the King hint playing in SETTLE (0: none, 1, 2)
        bn::vector<int, MAX_CHAIN> _chain;      // the fish on the line, oldest first
        int _land_index = 0;        // LAND: the fish flying now (index into _chain), and its flight frame
        int _land_t = 0;
        bn::fixed _shadow_x;
        king_step _king_step = king_step::ARRIVE;
        int _king_t = 0;
        bn::fixed _king_x, _king_py;    // the centre of his 128x64 picture
        bool _king_left = true;         // facing left (he swims in from the right)
        int _king_frame = 0;
        bool _king_fast = false;        // he has been caught before: holding A speeds the cutscene up
        int _flash = 0;                 // a white flash fading out (frames left of FLASH_FRAMES)
        int _flash_frames = 1;
        bn::fixed _rays_alpha;
        int _helper_x = 0;
        int _helper_character = -1;
#if defined(SBT_FISH_KING_SCENE) || defined(SBT_FISH_KING_SCENE_NO_BAIT)
        bool _test_king_scene = false;
#endif
        bool _dev_king = false;     // dev ROM: R+A asked for the cutscene on this cast

        // The Ice Shark (it comes back every 10-15 s of reeling)
        shark_step _shark_step = shark_step::NONE;
        int _shark_wait = -1;           // reeling frames (with a fish on) until its shadow shows; -1: none
        int _shark_t = 0;
        int _shark_side = 1;            // the side of the screen it comes from (1: right); it faces -_shark_side
        int _shark_offset = 0;          // WARN: how far below (or above) the bait it keeps
        bn::fixed _shark_x, _shark_py;  // the centre of its picture (DASH: _shark_py stays put)
        int _lock_x = 0, _lock_py = 0;  // where the bait was when it locked on (for the log)
        bool _shark_bit = false;        // this dash has bitten (it only bites once)
        bn::fixed _sshadow_x;           // SHADOW: its silhouette's centre (pond x)
        int _prey_kind = -1;            // the fish in its jaws (-1: none)
        int _bite_t = 0;                // DASH: the frame it bit
        int _shark_visit_t = 0;         // frames since its shadow showed (this visit)
        bn::string<32> _chomp_text;     // "CHOMP! Lost your Frost Trout" (the hint points at it)
        int _sharks = 0;                // this run: sharks that came, bites, fish they ate (for the log)
        int _shark_bites = 0;
        int _shark_eaten = 0;
        int _reel_t = 0;            // frames reeling in a row (the reel's clicks)

        // Camera and look
        int _cam_py = 0;
        bn::fixed _cam_fixed;
        int _shake = 0;

        // Text
        const char* _hint_text = "";
        int _hint_timer = 0;
        bn::string<32> _shown_hint;
        int _shown_total_text = -1;
        int _shown_bait = -1;
        int _perfect_timer = 0;
        int _pop_timer = 0;
        bn::vector<strip_icon, STRIP_MAX> _strip;   // the catch strip: the newest fish on the line, oldest first
        bn::vector<lost_icon, LOST_MAX> _lost;
        int _shown_strip_points = -1;   // the "+N" shown (-1: none), and red for a moment after a loss
        bool _shown_strip_red = false;
        int _strip_red = 0;
#ifdef SB_DEV
        int _sprite_peak = 0;           // the most sprites in a frame of this run (logged at the end)
        int _palette_peak = 0;          // ... and sprite palettes
#endif

        // The how-to pages' own sprites (pages_open() .. pages_close()).
        bool _hud_before_pages = false;
        // pages_close() leaves the line, the meter and the HUD text for the next frame(): when it runs, the shared
        // pages code still holds its page's text sprites (and may open the pages again for the ornament card).
        bool _restore_pending = false;
        bn::optional<bn::sprite_ptr> _p_hook, _p_fish_a, _p_fish_b, _p_fish_c, _p_obstacle, _p_sparkle, _p_marker;
        bn::optional<bn::sprite_ptr> _p_shark, _p_shadow;
        bn::vector<bn::sprite_ptr, 4> _p_line;
        bn::vector<bn::sprite_ptr, 2> _p_meter;
        sb::label _p_text;
        const char* _p_text_shown = nullptr;

#ifdef SBT_FISH_BOT
        int _bot_press_at = 0;          // READY: the frame it presses A
        int _bot_lapse = 0;
        int _bot_wait = 0;              // frames it has been waiting for one fish
#ifdef SBT_FISH_METER_SWEEP
        int _sweep_casts = 0;
        int _sweep_perfect = 0;
#endif
        bn::fixed _cpu_peak;            // the busiest frame of the run (logged at the end)
#endif

        static void setup(bn::sprite_ptr& sprite, int priority, int z)
        {
            sprite.set_bg_priority(priority);
            sprite.set_z_order(z);
            sprite.set_visible(false);
        }

        void create_line()
        {
            for(int i = _line.size(); i < MAX_LINE_PIECES; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_line.create_sprite(0, 0);
                piece.set_camera(_camera);
                setup(piece, 2, Z_TACKLE);
                _line.push_back(piece);
            }
        }

        void create_meter()
        {
            for(int i = _meter.size(); i < 3; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_meter.create_sprite(METER_X + 16 + i * 32, METER_Y,
                                                                                    i);
                setup(piece, 1, Z_TACKLE);
                _meter.push_back(piece);
            }
        }

        void create_chain()
        {
            for(int i = _dangle.size(); i < CHAIN_SHOWN; ++i)
            {
                bn::sprite_ptr s = bn::sprite_items::fishing_minnow.create_sprite(0, 0);
                s.set_camera(_camera);
                setup(s, 2, Z_FISH);
                _dangle.push_back(s);
            }
        }

        void restore_after_pages()
        {
            if(! _restore_pending)
            {
                return;
            }

            _restore_pending = false;
            create_line();
            create_meter();
            create_chain();
            _shown_total_text = -1;
            _shown_strip_points = -1;
            _shown_hint = "-";      // (no hint is ever "-": the hint label is made again)
            update_hud();
            show_world();
            draw();
        }

        // ------------------------------------------------------------------ setting up a run
        // The cast's water (decision 0029): every lane gets its fish once, from CAST_MIX, block by block, shuffled
        // inside each block. Nothing comes back during the cast. A lane on the screen gets its fish from the side
        // (so none pops up in view); the others start anywhere across the pond.
        void fill_cast_water()
        {
            _fish.clear();

            for(int block = 0; block * BLOCK_LANES < LANE_COUNT; ++block)
            {
                int kinds[BLOCK_LANES];

                for(int i = 0; i < BLOCK_LANES; ++i)
                {
                    kinds[i] = CAST_MIX[block][i];

                    if(kinds[i] == RARE_REPLACES && _casts == _rare_cast)
                    {
                        kinds[i] = RARE_KIND;
                    }
                }

                for(int i = BLOCK_LANES - 1; i > 0; --i)
                {
                    int j = sb::rand_range(0, i);
                    int k = kinds[i];
                    kinds[i] = kinds[j];
                    kinds[j] = k;
                }

                for(int i = 0; i < BLOCK_LANES; ++i)
                {
                    int lane = block * BLOCK_LANES + i;

                    if(lane >= LANE_COUNT)
                    {
                        break;
                    }

                    fish& f = _fish.emplace_back();
                    f.lane_py = LANE_TOP + lane * LANE_GAP;
                    f.py = f.lane_py;
                    f.kind = kinds[i];
                    f.mode = kinds[i] == NO_FISH ? fish_mode::GONE : fish_mode::SWIM;
                    f.dir = sb::rand_range(0, 1) ? 1 : -1;
                    bool from_side = near_screen(f.lane_py, 8);
                    f.x = from_side ? bn::fixed(f.dir > 0 ? FIELD_LEFT - 24 - i * 12 : FIELD_RIGHT + 24 + i * 12) :
                                      bn::fixed(sb::rand_range(FIELD_LEFT + 16, FIELD_RIGHT - 16));
                    f.anim = sb::rand_range(0, 63);
                }
            }

            int value = 0;

            for(const fish& f : _fish)
            {
                value += f.mode == fish_mode::SWIM ? FISH_TYPES[f.kind].points : 0;
            }

            BN_LOG("fishing: cast water ", _fish.size(), " lanes, worth ", value, " rare ", _casts == _rare_cast ? 1 : 0);
        }

        // A few obstacles between the lanes (never in the top ones, where every cast ends).
        void place_obstacles()
        {
            _obstacles.clear();
            int used = 0;       // a bit per gap between lanes, so two never share one

            while(_obstacles.size() < OBSTACLE_COUNT)
            {
                int gap = sb::rand_range(2, LANE_COUNT - 2);

                if(used & (1 << gap))
                {
                    continue;
                }

                used |= 1 << gap;
                obstacle& o = _obstacles.emplace_back();
                o.kind = sb::rand_range(0, OB_COUNT - 1);
                o.py = LANE_TOP + gap * LANE_GAP + LANE_GAP / 2;
                o.variant = sb::rand_range(0, 1);

                switch(o.kind)
                {
                case OB_ROCK:       // by a wall
                    o.home_x = sb::rand_range(0, 1) ? sb::rand_range(70, 100) : sb::rand_range(-100, -70);
                    break;

                case OB_NET:        // sways in the current
                    o.home_x = sb::rand_range(-60, 60);
                    o.amp = sb::rand_range(14, 26);
                    o.period = sb::rand_range(160, 240);
                    break;

                default:            // a branch or a tangle drifts slowly round
                    o.home_x = sb::rand_range(-100, 100);
                    o.drift = bn::fixed(sb::rand_range(15, 35)) / 100 * (sb::rand_range(0, 1) ? 1 : -1);
                    break;
                }

                o.x = o.home_x;
            }
        }

        // Where obstacle o is at frame t of the run.
        static bn::fixed x_at(const obstacle& o, int t)
        {
            if(o.drift != 0)
            {
                bn::fixed pos = bn::fixed(o.home_x - WRAP_LEFT) + o.drift * t;
                pos -= WRAP_SPAN * (pos / WRAP_SPAN).floor_integer();
                return pos + WRAP_LEFT;
            }

            if(o.amp)
            {
                int angle = (t % o.period) * 360 / o.period;
                return o.home_x + bn::degrees_lut_sin(angle) * o.amp;
            }

            return o.home_x;
        }

        // ------------------------------------------------------------------ input
        controls read_controls()
        {
#ifdef SBT_FISH_BOT
            return bot_controls();
#else
            controls c;
            c.left = bn::keypad::left_held();
            c.right = bn::keypad::right_held();
            c.a_held = bn::keypad::a_held();
            c.a = bn::keypad::a_pressed();
            c.b = bn::keypad::b_pressed();
            c.l_held = bn::keypad::l_held();
            c.r_held = bn::keypad::r_held();
            return c;
#endif
        }

        // ------------------------------------------------------------------ helpers
        int hook_py() const { return _hook_py.integer(); }
        int bait_py() const { return _hook_py.integer() + 5; }

        int tip_x() const { return ROD_TIP_X[_rod_frame]; }
        int tip_py() const { return ROD_TIP_PY[_rod_frame]; }

        // How far the hook can be from the hole sideways at its depth (the line hangs from the hole).
        static int reach(int py)
        {
            return bn::max(0, py - WATER_PY);
        }

        void clamp_hook_x()
        {
            int r = reach(hook_py());
            bn::fixed lo = bn::max(bn::fixed(FIELD_LEFT), bn::fixed(HOLE_X - r));
            bn::fixed hi = bn::min(bn::fixed(FIELD_RIGHT), bn::fixed(HOLE_X + r));
            _hook_x = bn::max(lo, bn::min(hi, _hook_x));
        }

        void hint(const char* text, int frames)
        {
            _hint_text = text;
            _hint_timer = frames;
        }

        void enter(phase p)
        {
            _phase = p;
            _phase_t = 0;
            BN_LOG("fishing: phase ", phase_name(p), " py ", hook_py(), " f=", sb::frame_count());

#ifdef SBT_FISH_STRIP
            // The catch strip test (decision 0042): every cast starts reeling with this many fish already on.
            if(p == phase::RISE)
            {
                constexpr int kinds[] = { SMELT, MINNOW, PERCH, TROUT, CHAR, SALMON, CARP, AURORA, ANGLER };

                for(int i = 0; i < SBT_FISH_STRIP && ! _chain.full(); ++i)
                {
                    int kind = kinds[i % 9];
                    _chain.push_back(kind);
                    _cast_points += FISH_TYPES[kind].points;
                    strip_add(kind);
                }
            }
#endif

            if(p == phase::READY)
            {
                _rod_frame = ROD_OUT;
                _hook_x = HOLE_X;
                _hook_py = tip_py() + HOOK_HANG;
                _hook_wet = false;
                _meter_pos = 0;
                _meter_dir = 1;
                _grace = 0;
                _cast_points = 0;
                _dev_king = false;
                _chain.clear();
                fill_cast_water();
                plan_shark();
#ifdef SBT_FISH_BOT
                bot_plan_cast();
#endif
            }
        }

        // ------------------------------------------------------------------ phases
        void update_phase()
        {
            ++_phase_t;

            if(bn::keypad::start_pressed() && can_pause())
            {
                return;     // the caller pauses
            }

            if(_grace > 0)
            {
                --_grace;
            }

            switch(_phase)
            {
            case phase::READY:
                update_ready();
                break;

            case phase::FLY:
                update_fly();
                break;

            case phase::SINK:
                update_sink();
                break;

            case phase::SETTLE:
                update_settle();
                break;

            case phase::RISE:
                update_rise();
                break;

            case phase::LAND:
                update_land();
                break;

            case phase::KING:
                update_king();
                break;

            default:
                break;
            }
        }

        void update_ready()
        {
            if(_hint_timer == 0)
            {
                _hint_text = _casts == CASTS - 1 ? "Last cast!  A: cast" : "A: cast";
            }

            _meter_pos += METER_SPEED * _meter_dir;

            if(_meter_pos >= 100)
            {
                _meter_pos = 100;
                _meter_dir = -1;
            }
            else if(_meter_pos <= 0)
            {
                _meter_pos = 0;
                _meter_dir = 1;
            }

#ifdef SB_DEV
            // Dev ROM: L+B gives (or takes) the King bait.
            if(_in.b && _in.l_held)
            {
                bool bait = ! sb::progress::has_king_bait();
                sb::progress::dev_set_king_bait(bait);
                _golden = bait;
                SB_EV("fishing dev king bait ", bait ? 1 : 0);
                hint(bait ? "Dev: King bait ON" : "Dev: King bait OFF", 90);
            }
#endif

            if(_in.a)
            {
                cast();
            }
        }

        void cast()
        {
            _power = _meter_pos.round_integer();
            bool forced = false;
#ifdef SBT_FISH_PERFECT
            forced = true;
#endif
#ifdef SB_DEV
            if(_in.l_held || _in.r_held)
            {
                forced = true;      // dev ROM: L+A a perfect cast, R+A the King's cutscene
                _dev_king = _in.r_held;
            }
#endif
#if defined(SBT_FISH_KING_SCENE) || defined(SBT_FISH_KING_SCENE_NO_BAIT)
            if(_test_king_scene)
            {
                forced = true;
                _dev_king = true;
                _test_king_scene = false;
            }
#endif
            if(forced)
            {
                _power = PERFECT_MID;
                _meter_pos = PERFECT_MID;
            }

            _perfect = _power >= PERFECT_LO && _power < PERFECT_HI;
            _target_py = depth_for_power(_power, _perfect);
            ++_casts;

            if(_perfect)
            {
                ++_perfects;
                ++_perfects_run;
            }

            if(_dev_king)
            {
                // (the bait stays as it is: L+B, or SBT_FISH_KING_SCENE, gives it)
                _perfects = bn::max(_perfects, 3);
                SB_EV("fishing dev king scene bait ", _golden ? 1 : 0);
            }

            sb::sfx(bn::sound_items::sfx_cast);
            _hint_text = "";
            _hint_timer = 0;
            _rod_frame = ROD_RAISED;
            _fly_x0 = tip_x();
            _fly_py0 = tip_py() + 2;
            _hook_x = _fly_x0;
            _hook_py = _fly_py0;
            BN_LOG("fishing: cast ", _casts, " power ", _power, " perfect ", _perfect ? 1 : 0, " to py ", _target_py);
            SB_EV("fishing cast ", _casts, " power ", _power, " perfect ", _perfect ? 1 : 0, " depth ", _target_py,
                  " perfects ", _perfects);

            if(_perfect)
            {
                sb::sfx(bn::sound_items::sfx_perfect);
                _perfect_label.set(0, PERFECT_Y, "Perfect!", sb::text_color::YELLOW, sb::align::CENTER);
                _perfect_label.set_visible(_hud_visible);
                _perfect_timer = 75;
                SB_SHOT("fishing_cast_perfect");
            }

#ifdef SBT_FISH_METER_SWEEP
            ++_sweep_casts;
            _sweep_perfect += _perfect;

            if(_sweep_casts % 100 == 0)
            {
                BN_LOG("fishing: sweep jitter ", SBT_FISH_METER_SWEEP, " casts ", _sweep_casts, " perfect ",
                       _sweep_perfect);
            }

            _casts = 0;         // the sweep never ends a run: straight back to the meter
            _perfects = 0;
            enter(phase::READY);
            return;
#endif
            enter(phase::FLY);
        }

        // The bait's flight: up from the rod tip and over into the hole, higher with more power.
        void update_fly()
        {
            if(_phase_t == 8)
            {
                _rod_frame = ROD_OUT;
            }

            int t = bn::min(_phase_t, FLY_FRAMES);
            bn::fixed f = bn::fixed(t) / FLY_FRAMES;
            int apex = 14 + _power * 30 / 100;
            _hook_x = _fly_x0 + (bn::fixed(HOLE_X) - _fly_x0) * f;
            // a parabola: from the tip, up `apex` px, down into the water
            bn::fixed straight = _fly_py0 + (bn::fixed(WATER_PY) - _fly_py0) * f;
            _hook_py = straight - bn::fixed(apex) * 4 * f * (1 - f);

            if(t >= FLY_FRAMES)
            {
                _hook_x = HOLE_X;
                _hook_py = WATER_PY;
                _hook_wet = true;
                _splash_t = 0;
                sb::sfx(bn::sound_items::sfx_splash);
                enter(phase::SINK);
            }
        }

        // Down to the depth the power set (all the way with a perfect cast), slowing at the end.
        void update_sink()
        {
            bn::fixed left = bn::fixed(_target_py) - _hook_py;
            bn::fixed step = bn::max(bn::fixed(0.8), bn::min(SINK_SPEED, left / 10));
            _hook_py += step;

            if(_hook_py >= _target_py)
            {
                _hook_py = _target_py;
                _hint_level = 0;

                if(_dev_king || (_perfect && sb::progress::has_king_bait()))
                {
                    if(_perfects >= 3)
                    {
                        start_king();
                        return;
                    }

                    _hint_level = bn::min(_perfects, 2);
                    start_hint();
                }

                enter(phase::SETTLE);
            }
        }

        // The King's hint after a perfect cast with the bait: his shadow flickers past, the pond rumbles.
        void start_hint()
        {
            sb::sfx(bn::sound_items::sfx_rumble);
            _shake = _hint_level == 2 ? 50 : 0;
            _shadow_x = _hint_level == 1 ? -170 : 180;
            make_shadow(_hint_level == 2 ? bn::fixed(1.5) : bn::fixed(1));

            hint(_hint_level == 1 ? "Something big swam by..." : "Was that... the King?!", 150);
            SB_EV("fishing king hint ", _hint_level);
        }

        int settle_frames() const
        {
            return _hint_level == 1 ? 130 : _hint_level == 2 ? 190 : SETTLE_FRAMES;
        }

        void update_settle()
        {
            if(_hint_level && _shadow)
            {
                // Hint 1: small, quick and far away (left to right). Hint 2: big and slow, closer (right to left).
                bool second = _hint_level == 2;
                _shadow_x += second ? bn::fixed(-1.9) : bn::fixed(3);
                int py = second ? HOOK_FLOOR - 26 : HOOK_FLOOR - 44;
                _shadow->set_position(_shadow_x, py - 80);
                _shadow->set_horizontal_flip(second);
                _shadow->set_visible(second ? (_phase_t / 3) % 4 != 0 : (_phase_t / 2) % 3 != 0);

                if(second && _phase_t == 70)
                {
                    sb::sfx(bn::sound_items::sfx_rumble);
                    _shake = 40;
                }

                if(_phase_t == (second ? 90 : 58))
                {
                    SB_SHOT(second ? "fishing_hint2" : "fishing_hint1");
                }
            }

            if(_phase_t >= settle_frames())
            {
                _shadow.reset();
                _hint_level = 0;
                enter(phase::RISE);
            }
        }

        void steer()
        {
            if(_in.left)
            {
                _hook_x -= STEER_SPEED;
            }
            else if(_in.right)
            {
                _hook_x += STEER_SPEED;
            }

            clamp_hook_x();
        }

        // Reeling (decisions 0029, 0061 v0.6.1): the hook stays still unless A is held; Left / Right steer.
        void update_rise()
        {
            steer();

            if(_in.a_held)
            {
                _hook_py -= REEL_SPEED;
                ++_reel_t;

                if(_reel_t % 16 == 1)
                {
                    sb::sfx(bn::sound_items::sfx_reel);
                }
            }
            else
            {
                _reel_t = 0;
            }

            // The first cast of a run says the controls once at the bottom of the screen.
            if(_casts == 1 && _run == 1 && _phase_t == 1)
            {
                hint("Hold A: reel    <>: steer", 300);
            }

            check_fish();
            check_obstacles();
            update_shark(true);

            if(_hook_py <= WATER_PY)
            {
                _hook_py = WATER_PY;
                start_land();
            }
        }

        // Any fish the hook (the bait) touches is hooked.
        void check_fish()
        {
            int bx = _hook_x.integer();
            int by = bait_py();

            for(fish& f : _fish)
            {
                if(f.mode != fish_mode::SWIM || bn::abs(f.py - by) > 16)
                {
                    continue;
                }

                const fish_type& type = FISH_TYPES[f.kind];
                int cx = f.x.integer();
                int front = f.dir > 0 ? cx + type.mouth : cx + type.tail;
                int back = f.dir > 0 ? cx - type.tail : cx - type.mouth;
                int dy = f.py - by;     // > 0: the fish is below the bait

                if(bx >= back - CATCH_SIDE && bx <= front + CATCH_SIDE && dy >= -(type.half_h + CATCH_ABOVE) &&
                   dy <= type.half_h + CATCH_BELOW)
                {
                    hook_fish(f);
                }
            }
        }

        void hook_fish(fish& f)
        {
            const fish_type& type = FISH_TYPES[f.kind];

            if(! _chain.full())
            {
                _chain.push_back(f.kind);
                _cast_points += type.points;
                strip_add(f.kind);
            }

            BN_LOG("fishing: hooked ", type.name, " py ", f.py, " chain ", _chain.size());
            SB_EV("fishing hook ", type.name, " chain ", _chain.size(), " cast ", _casts);
            sb::sfx(bn::sound_items::sfx_bite);
            f.mode = fish_mode::GONE;      // (nothing comes back this cast)
            f.sprite.reset();
            f.shown_frame = -1;

            if(_chain.size() == 1 || _chain.size() == 5 || _chain.size() == 10)
            {
                strip_shot();
            }
        }

        // An obstacle the hook bumps knocks off the newest fish on the line (and nothing else).
        void check_obstacles()
        {
            if(_grace > 0)
            {
                return;
            }

            int bx = _hook_x.integer();
            int by = bait_py();

            for(obstacle& o : _obstacles)
            {
                if(bn::abs(o.py - by) > 30)
                {
                    continue;
                }

                const obstacle_type& type = OBSTACLE_TYPES[o.kind];
                o.x = x_at(o, _run_frames);
                int cx = o.x.integer() + type.off_x;
                int cy = o.py + type.off_y;

                if(bn::abs(cx - bx) <= type.half_w + 1 && bn::abs(cy - by) <= type.half_h + 1)
                {
                    bump(type);
                    return;
                }
            }
        }

        void bump(const obstacle_type& type)
        {
            _grace = BUMP_GRACE;
            sb::sfx(bn::sound_items::sfx_bump);

            if(_chain.empty())
            {
                BN_LOG("fishing: bumped ", type.name, " (no fish)");
                SB_EV("fishing bump ", type.name, " chain 0");
                return;
            }

            int kind = _chain.back();
            _chain.pop_back();
            _cast_points -= FISH_TYPES[kind].points;
            ++_knocked;
            strip_lose(false);
            loss_popup("", kind, _hook_x < 0 ? 1 : -1);
            hint("Bump! It got away", 90);
            BN_LOG("fishing: bumped ", type.name, ", lost ", FISH_TYPES[kind].name);
            SB_EV("fishing knock ", FISH_TYPES[kind].name, " on ", type.name, " chain ", _chain.size());
            sb::sfx(bn::sound_items::sfx_miss);
            SB_SHOT("fishing_strip_bump");

            if(_escapees.full())
            {
                _escapees.erase(_escapees.begin());
            }

            escapee& e = _escapees.emplace_back();
            e.kind = kind;
            e.x = _hook_x;
            e.py = _hook_py + 12 + 22 * bn::min(_chain.size(), CHAIN_SHOWN - 1);   // (the newest dangles lowest)
            e.dir = _hook_x < 0 ? 1 : -1;
        }

        // ------------------------------------------------------------------ the Ice Shark (decision 0033)
        // Reeling frames (with a fish on, deep enough) until its next shadow: 5-9 s for the first of a cast, then
        // 10-15 s from one shadow to the next (`spent`: the frames its last visit took, shadow to gone).
        int next_shark_wait(bool first, int spent) const
        {
#if defined(SBT_FISH_NO_SHARK)
            (void) first;
            (void) spent;
            return -1;
#elif defined(SBT_FISH_SHARK)
            (void) spent;
            return first ? 30 : 240;
#else
            if(first)
            {
                return sb::rand_range(SHARK_FIRST_MIN, SHARK_FIRST_MAX);
            }

            return bn::max(120, sb::rand_range(SHARK_EVERY_MIN, SHARK_EVERY_MAX) - spent);
#endif
        }

        // Called when a cast starts.
        void plan_shark()
        {
            _shark_step = shark_step::NONE;
            _shark_bit = false;
            _prey_kind = -1;
            _shark_wait = next_shark_wait(true, 0);
        }

        int shark_dir() const { return -_shark_side; }

        // The bite box: is (x, py) inside its body (fins and tail left out), with the bait's own size to spare?
        bool in_shark_body(int x, int py) const
        {
            int along = (x - _shark_x.integer()) * shark_dir();     // > 0: ahead of its centre
            int down = py - _shark_py.integer();
            return along <= SHARK_BODY_FRONT + SHARK_BAIT_PAD && along >= -SHARK_BODY_BACK - SHARK_BAIT_PAD &&
                   down >= -SHARK_BODY_TOP - SHARK_BAIT_PAD && down <= SHARK_BODY_BOTTOM + SHARK_BAIT_PAD;
        }
        bn::fixed shark_mouth_x() const { return _shark_x + SHARK_MOUTH_X * shark_dir(); }
        bn::fixed shark_mouth_py() const { return _shark_py + SHARK_MOUTH_Y; }

        // WARN: the row it keeps (its centre): level with the bait, a little above or below, never in the sand.
        int shark_level() const
        {
            return bn::min(bait_py() + _shark_offset, POND_FLOOR - 10) - SHARK_MOUTH_Y;
        }

        // SHADOW: the row of its silhouette, above the bait (clear of the fish hanging under it), under the ice.
        int shadow_level() const
        {
            return bn::max(bait_py() - SHADOW_ABOVE, WATER_PY + 16);
        }

        // The warning: its shadow crosses the background, out on the side it will come back from.
        void start_shadow()
        {
            _shark_step = shark_step::SHADOW;
            _shark_t = 0;
            _shark_wait = -1;
            _shark_bit = false;
            _prey_kind = -1;
            _shark_side = _hook_x < 0 ? 1 : -1;     // it goes out (and comes back) on the side farther from the hook
            _sshadow_x = -(SHARK_REST_X + 40) * _shark_side;
            _shark_visit_t = 0;
            _shark_py = shadow_level();
            ++_sharks;
            hint("A shark's shadow! It's coming", 170);
            BN_LOG("fishing: shark shadow side ", _shark_side, " hook ", _hook_x.integer(), ",", bait_py());
            SB_EV("fishing shark shadow side ", _shark_side, " chain ", _chain.size(), " cast ", _casts);
        }

        void start_shark()
        {
            _shark_step = shark_step::WARN;
            _shark_t = 0;
            _shark_offset = sb::rand_range(-14, 18);
            _shark_x = (SHARK_REST_X + 40) * _shark_side;
            _shark_py = shark_level();
            sb::sfx(bn::sound_items::sfx_shark);
            hint("Shark! Get out of its way!", 120);
            BN_LOG("fishing: shark warn side ", _shark_side, " hook ", _hook_x.integer(), ",", bait_py());
            SB_EV("fishing shark warn side ", _shark_side, " chain ", _chain.size(), " cast ", _casts);
        }

        // One frame of the shark. `can_bite`: the hook is still reeling (RISE).
        void update_shark(bool can_bite)
        {
            if(_shark_step == shark_step::NONE)
            {
                // Waiting for its moment: reeling time with a fish on the line, the hook deep enough.
                if(can_bite && _shark_wait >= 0 && ! _chain.empty() && hook_py() >= SHARK_MIN_DEPTH &&
                   --_shark_wait < 0)
                {
                    start_shadow();
                }

                return;
            }

            ++_shark_t;
            ++_shark_visit_t;

            if(_shark_step == shark_step::SHADOW)
            {
                // Its silhouette glides across behind everything (it keeps above the bait as the camera moves),
                // then SHARK_GAP frames after it has gone, the shark itself comes back from that side.
                bn::fixed edge = SHARK_REST_X + 40;

                if(_sshadow_x * _shark_side < edge)
                {
                    _sshadow_x += SHADOW_SPEED * _shark_side;
                    _shark_py += (shadow_level() - _shark_py) / 8;

                    if(_sshadow_x * _shark_side >= edge)
                    {
                        _shark_t = 0;       // gone: count the gap
                    }
                    else if(_shark_t == 62)
                    {
                        SB_SHOT("fishing_shark_shadow");
                    }
                }
                else if(_shark_t >= SHARK_GAP)
                {
                    start_shark();
                }

                return;
            }

            if(_shark_step == shark_step::WARN)
            {
                // It noses in from the side and keeps level with the bait (it's sizing you up) ...
                int t = bn::min(_shark_t, 28);
                int in = 40 - 40 * t * (56 - t) / (28 * 28);       // eases from 40 px out to 0
                bool revving = _shark_t > SHARK_WARN - 14;
                int rev = revving ? ((_shark_t / 2) % 2) * 2 + 2 : 0;    // ... revs up ...
                _shark_x = (SHARK_REST_X + in + rev) * _shark_side;

                if(revving)
                {
                    _shark_offset -= _shark_offset / 3;     // (lines up with the bait as it revs up)
                }

                bn::fixed want = shark_level();
                _shark_py += (want - _shark_py) / (revving ? 4 : 8);

                if(_shark_t == SHARK_WARN / 2)
                {
                    SB_SHOT("fishing_shark_warn");
                }

                if(_shark_t >= SHARK_WARN)
                {
                    // ... and locks on its row: straight across, side to side only, whatever you do next.
                    _lock_x = _hook_x.integer();
                    _lock_py = bait_py();
                    _shark_py = _shark_py.round_integer();
                    _shark_step = shark_step::DASH;
                    _shark_t = 0;
                    sb::sfx(bn::sound_items::sfx_whoosh);
                    BN_LOG("fishing: shark dash row ", _shark_py.integer(), " bait ", _lock_x, ",", _lock_py);
                    SB_EV("fishing shark lock ", _lock_x, " ", _lock_py, " row ", _shark_py.integer());
                }

                return;
            }

            // DASH: straight across at its row and off the other side.
            _shark_x += SHARK_SPEED * shark_dir();

            if(_shark_t == 8)
            {
                SB_SHOT("fishing_shark_dash");
            }

            if(can_bite && ! _shark_bit && _hook_wet)
            {
                if(in_shark_body(_hook_x.integer(), bait_py()))
                {
                    shark_bite();
                }
            }

            if((_shark_x - (SHARK_REST_X + 40) * shark_dir()) * shark_dir() >= 0)
            {
                if(! _shark_bit && can_bite)
                {
                    hint(_chain.empty() ? "Phew! It missed." : "Phew! Dodged it!", 70);
                    SB_EV("fishing shark dodged chain ", _chain.size());
                }

                _shark_step = shark_step::NONE;
                _prey_kind = -1;
                _shark_wait = next_shark_wait(false, _shark_visit_t);   // back 10-15 s after this shadow
            }
            else if(_shark_t == 24 && ! _shark_bit)
            {
                SB_SHOT("fishing_shark_pass");
            }
            else if(_shark_bit && _shark_t == _bite_t + 14)
            {
                SB_SHOT("fishing_shark_ate");
            }
        }

        // The bite: it eats your newest fish (SHARK_EATS of them) and swims off with it in its jaws; a red
        // "-points" pops up where it bit, and the hook blinks like after a bump.
        void shark_bite()
        {
            _shark_bit = true;
            _bite_t = _shark_t;
            ++_shark_bites;
            _prey.reset();          // (made again with the eaten fish's own picture and palette)
            _prey_shown_frame = -1;
            _grace = BUMP_GRACE;
            _shake = 24;
            sb::sfx(bn::sound_items::sfx_chomp);
            int eaten = 0;
            int lost = 0;

            for(int i = 0; i < SHARK_EATS && ! _chain.empty(); ++i)
            {
                int kind = _chain.back();
                _chain.pop_back();
                _cast_points -= FISH_TYPES[kind].points;
                lost += FISH_TYPES[kind].points;
                _prey_kind = kind;
                strip_lose(true);
                ++eaten;
                BN_LOG("fishing: shark ate ", FISH_TYPES[kind].name);
                SB_EV("fishing shark ate ", FISH_TYPES[kind].name, " chain ", _chain.size());
            }

            _shark_eaten += eaten;

            if(eaten)
            {
                _chomp_text = "CHOMP! Lost your ";            // (29 characters at most: "Berry Salmon")
                _chomp_text.append(FISH_TYPES[_prey_kind].name);
                hint(_chomp_text.c_str(), 130);

                // "Chomp! -25 Trout" in red where it bit (decision 0042; with SHARK_EATS = 1, `lost` is that fish).
                (void) lost;
                loss_popup("Chomp! ", _prey_kind, shark_dir());
            }
            else
            {
                hint("CHOMP! Nothing to eat.", 100);
            }

            SB_SHOT("fishing_shark_bite");
        }

        // Its sprites (made, moved or dropped): show_world().
        void show_shark()
        {
            // The warning: its silhouette in the background (behind the fish, the obstacles and the line).
            bool shadow = _shark_step == shark_step::SHADOW && _sshadow_x * _shark_side < SHARK_REST_X + 40 &&
                          near_screen(_shark_py.integer(), 24);
            bool fresh = ! _shark_shadow;
            show_sprite(_shark_shadow, _shadow_shown_frame, bn::sprite_items::fishing_shark_shadow,
                        (_shark_t / 10) % 2, _sshadow_x, _shark_py, _shark_side < 0, Z_BACK, shadow);

            if(fresh && _shark_shadow)
            {
                _shark_shadow->set_bg_priority(3);      // (the King's shadow's pair: behind all the other sprites)
            }

            bool shark = (_shark_step == shark_step::WARN || _shark_step == shark_step::DASH) &&
                         near_screen(_shark_py.integer(), 24);
            int frame = _shark_step == shark_step::DASH ? (_shark_t / 3) % 2 : (_shark_t / 10) % 2;
            // (Behind the fish on the line: it goes for the bait.)
            show_sprite(_shark, _shark_shown_frame, bn::sprite_items::fishing_shark, frame, _shark_x, _shark_py,
                        shark_dir() < 0, Z_BACK, shark);

            // The fish it ate, wriggling in its jaws (in front of it) until it's gone.
            bool prey = shark && _prey_kind >= 0;
            show_sprite(_prey, _prey_shown_frame, *FISH_TYPES[prey ? _prey_kind : 0].item, (_t / 3) % 2,
                        shark_mouth_x() - 4 * shark_dir(), shark_mouth_py() + ((_t / 4) % 2), shark_dir() < 0,
                        Z_FISH, prey);

        }

        // ------------------------------------------------------------------ landing the cast
        void start_land()
        {
            if(_shark_step == shark_step::SHADOW || _shark_step == shark_step::WARN)
            {
                _shark_step = shark_step::NONE;     // out of the water before it locked on: it turns away
                SB_EV("fishing shark gone landed");
            }

            _shark_wait = -1;

            _hook_wet = false;
            _splash_t = 0;
            sb::sfx(bn::sound_items::sfx_splash);
            _land_index = 0;
            _land_t = -10;
            BN_LOG("fishing: land cast ", _casts, " fish ", _chain.size(), " points ", _cast_points);
            SB_EV("fishing land cast ", _casts, " fish ", _chain.size(), " points ", _cast_points, " total ",
                  _score + _cast_points);
            enter(phase::LAND);
        }

        int land_fly_frames() const
        {
            return _chain.size() > 5 ? LAND_FLY_FRAMES * 2 / 3 : LAND_FLY_FRAMES;
        }

        // The hook comes up out of the hole, then the fish fly into the cooler one by one and add up.
        void update_land()
        {
            update_shark(false);        // (a shark still dashing swims on off the screen; it can't bite now)
            int top = tip_py() + HOOK_HANG;

            if(_hook_py > top)
            {
                _hook_py = bn::max(bn::fixed(top), _hook_py - 2);
                _hook_x = HOLE_X;
            }

            ++_land_t;

            if(_land_t < 0)
            {
                return;
            }

            if(_land_index < _chain.size())
            {
                if(_land_t >= land_fly_frames())
                {
                    land_one(_chain[_land_index]);
                    ++_land_index;
                    _land_t = 0;
                }

                return;
            }

            if(_land_t == 1)
            {
                if(_chain.empty())
                {
                    hint("No fish this cast", 70);
                }
                else
                {
                    SB_SHOT("fishing_land");
                }
            }

            if(_land_t >= (_chain.empty() ? 70 : 40))
            {
                _chain.clear();
                end_cast();
            }
        }

        void land_one(int kind)
        {
            const fish_type& type = FISH_TYPES[kind];
            _score += type.points;
            ++_catches;

            sb::sfx(bn::sound_items::sfx_point);
            bn::string<16> text("+");
            text.append(sb::to_text(type.points));
            _pop_label.set(COOLER_X - 4, COOLER_Y + 24, text, sb::text_color::YELLOW, sb::align::CENTER);
            _pop_label.set_visible(_hud_visible);
            _pop_timer = 30;
            int fill = _catches >= 10 ? 3 : _catches >= 4 ? 2 : 1;
            _cooler.set_tiles(bn::sprite_items::fishing_cooler.tiles_item(), fill);
        }

        void end_cast()
        {
            _rod_frame = ROD_OUT;
            enter(_casts >= CASTS ? phase::OVER : phase::READY);
        }

        // ------------------------------------------------------------------ the King of the Pond (no input)
        // Where things go in the cutscene (pond pixels: the centre of his 128x64 picture).
        static constexpr int KING_APEX_X = 48;          // the slow-motion reveal, up in the sky (right of the helper)
        static constexpr int KING_APEX_PY = 36;
        static constexpr int KING_LAND_X = 50;          // on the ice, right of the helper, looking at the player
        static constexpr int KING_LAND_PY = 40;
        static constexpr int TITLE_Y = 46;              // the title card (screen, no camera)
        static constexpr int ARRIVE_FRAMES = 270;
        static constexpr int PULL_FRAMES = 270;
        static constexpr int BURST_FRAMES = 40;
        static constexpr int REVEAL_FRAMES = 240;
        static constexpr int CALM_LAND = 60;            // CALM: the frame he lands on the ice

        void make_shadow(bn::fixed scale)
        {
            _shadow = bn::sprite_items::fishing_king_shadow.create_sprite(0, 0);
            _shadow->set_camera(_camera);
            _shadow->set_bg_priority(3);
            _shadow->set_z_order(Z_BACK);
            _shadow->set_visible(false);

            if(scale != 1)
            {
                _shadow->set_scale(scale);
            }
        }

        // His two halves (left, right of the picture); flipped when he faces left.
        void make_king()
        {
            for(bn::optional<bn::sprite_ptr>* half : { &_king, &_king_r })
            {
                *half = bn::sprite_items::fishing_king.create_sprite(0, 0);
                (*half)->set_camera(_camera);
                (*half)->set_bg_priority(2);
                (*half)->set_z_order(Z_KING);
            }

            _king_frame = 0;
            place_king();
        }

        void place_king()
        {
            if(! _king)
            {
                return;
            }

            const bn::sprite_tiles_item& tiles = bn::sprite_items::fishing_king.tiles_item();
            int first = _king_frame * 2;
            _king->set_tiles(tiles, first + (_king_left ? 1 : 0));
            _king_r->set_tiles(tiles, first + (_king_left ? 0 : 1));
            _king->set_horizontal_flip(_king_left);
            _king_r->set_horizontal_flip(_king_left);
            _king->set_position(_king_x - 32, _king_py - 80);
            _king_r->set_position(_king_x + 32, _king_py - 80);
        }

        // Everything the cutscene made, gone (and the screen's fade and blending as before).
        void clear_king_scene()
        {
            _shadow.reset();
            _king.reset();
            _king_r.reset();
            _rays.clear();
            _title.clear();
            _title_mat.reset();
            _bursts.clear();
            _drop_sprites.clear();

            for(drop& d : _drops)
            {
                d.live = false;
            }

            for(bn::sprite_ptr& g : _glints)
            {
                g.set_visible(false);
            }

            if(_flash > 0)
            {
                _flash = 0;
                bn::bg_palettes::set_fade_intensity(0);
                bn::sprite_palettes::set_fade_intensity(0);
            }

            bn::blending::set_transparency_alpha(1);
        }

        // A white flash that fades out over `frames`.
        void flash(int frames)
        {
            _flash = frames;
            _flash_frames = frames;
            update_flash();
        }

        void update_flash()
        {
            if(_flash <= 0)
            {
                return;
            }

            --_flash;
            bn::fixed intensity = bn::fixed(_flash) / _flash_frames;
            bn::bg_palettes::set_fade(bn::color(31, 31, 31), intensity);
            bn::sprite_palettes::set_fade(bn::color(31, 31, 31), intensity);
        }

        // The cooler, its total and the worms (top corners), hidden while he hangs in the air above them.
        void show_hud_corners(bool shown)
        {
            bool visible = shown && _hud_visible;
            _cooler.set_visible(visible);
            _total_label.set_visible(visible);
            _new_best.set_visible(visible);

            for(bn::sprite_ptr& s : _bait_icons)
            {
                s.set_visible(visible);
            }
        }

        void start_king()
        {
            _helper_character = sb::npc_role_filler(sb::npc_role::IGLOO_FISHER, sb::player_character());

            if(_helper_character < 0)
            {
                _helper_character = sb::player_character() == sb::chr::BILLY ? sb::chr::LILLIAN : sb::chr::BILLY;
            }

            _king_fast = sb::progress::king_caught_count() > 0;
            BN_LOG("fishing: the King bites! helper ", sb::character_name(_helper_character), " skippable ",
                   _king_fast ? 1 : 0);
            SB_EV("fishing king scene helper ", sb::character_name(_helper_character), " stood_in ",
                  sb::npc_role_stood_in(sb::npc_role::IGLOO_FISHER, sb::player_character()) ? 1 : 0, " bait ",
                  _golden ? 1 : 0, " skippable ", _king_fast ? 1 : 0);
            _king_left = true;          // swims in from the right, facing left
            _king_x = king_x_on_hook() + 230;
            _king_py = king_py_on_hook();
            _king_step = king_step::ARRIVE;
            _king_t = 0;
            _hint_text = "";
            _hint_timer = 0;
            enter(phase::KING);
        }

        void next_king_step(king_step s)
        {
            _king_step = s;
            _king_t = 0;
        }

        // His mouth on the hook (he faces left, so his mouth is on his left).
        bn::fixed king_x_on_hook() const
        {
            return _hook_x + 1 + KING_MOUTH_X;
        }

        bn::fixed king_py_on_hook() const
        {
            return bait_py() + 1 - KING_MOUTH_Y;
        }

        void update_king()
        {
            ++_king_t;
            int t = _king_t;
            bool shaking = false;       // he's on the hook: he thrashes

            switch(_king_step)
            {
            case king_step::ARRIVE:
                // The music stops. The pond rumbles, bubbles stream up, a HUGE shadow glides past behind, a second
                // rumble shakes the screen, then he himself swims slowly up to the bait.
                if(t == 1)
                {
                    sb::stop_music();
                    sb::sfx(bn::sound_items::sfx_rumble);
                    _shake = 40;
                    make_shadow(2);
                    _shadow_x = -200;
                }

                if(_shadow)
                {
                    _shadow_x += 3;
                    _shadow->set_position(_shadow_x, king_py_on_hook() - 40 - 80);
                    _shadow->set_visible((t / 3) % 5 != 0);

                    if(_shadow_x > 200)
                    {
                        _shadow.reset();
                    }
                }

                if(t == 100)
                {
                    sb::sfx(bn::sound_items::sfx_rumble);
                    _shake = 60;
                }

                if(t == 120)
                {
                    make_king();
                }

                if(t > 120)
                {
                    _king_x = bn::max(king_x_on_hook(), _king_x - bn::fixed(1.6));
                    _king_frame = (t / 14) % 2;
                }

                if(t == 200)
                {
                    SB_SHOT("fishing_king_arrive");
                }

                if(t >= ARRIVE_FRAMES)
                {
                    _king_x = king_x_on_hook();
                    sb::sfx(bn::sound_items::sfx_bite);
                    flash(12);
                    _shake = 20;
                    hint("WHOA! It bites!", 90);
                    next_king_step(king_step::BITE);
                }
                break;

            case king_step::BITE:
                _rod_frame = ROD_BENT;
                shaking = true;

                if(t == 12)
                {
                    SB_SHOT("fishing_king_bite");
                }

                if(t >= 70)
                {
                    next_king_step(king_step::CALL);
                }
                break;

            case king_step::CALL:
                // Up at the surface the player hangs on and calls for help.
                shaking = true;

                if(t == 30)
                {
                    _helper_label.set(CHAR_X, -60, "Help!", sb::text_color::YELLOW, sb::align::CENTER);
                }

                if(t >= 80)
                {
                    _helper_x = 136;
                    _helper = sb::character_sprite(_helper_character).create_sprite(_helper_x, CHAR_PY - 80,
                                                                                     sb::FRAME_SIDE_WALK_A);
                    _helper->set_camera(_camera);
                    _helper->set_bg_priority(2);
                    _helper->set_z_order(Z_KING);     // (made after the King: in front of him)
                    _helper->set_horizontal_flip(true);
                    next_king_step(king_step::HELP);
                }
                break;

            case king_step::HELP:
            {
                // Billy (or his stand-in) runs in from the right, all excited, and grabs the rod with you. They
                // don't explain anything: it just happens. They call the player by name (as Billy, Lillian says
                // "Billy": he's the one fishing).
                shaking = true;
                _helper_x = bn::max(HELPER_STOP_X, _helper_x - 2);
                bool arrived = _helper_x == HELPER_STOP_X;
                _helper->set_x(_helper_x);
                _helper->set_tiles(sb::character_sprite(_helper_character).tiles_item(),
                                   arrived ? sb::FRAME_SIDE : (t / 6) % 2 ? sb::FRAME_SIDE_WALK_A :
                                                                             sb::FRAME_SIDE_WALK_B);

                if(t == 20)
                {
                    _helper_label.clear();
                }

                if(arrived && t > 20 && _helper_label.empty())
                {
                    bn::string<40> shout("Whoa! Hold on, ");
                    shout.append(sb::character_name(sb::player_character()));
                    shout.append("!");
                    _helper_label.set(-12, -72, shout, sb::text_color::YELLOW, sb::align::CENTER);
                }

                if(t == 110)
                {
                    SB_SHOT("fishing_king_help");
                }

                if(t == 140)
                {
                    _helper_label.set(HELPER_STOP_X, -72, "Pull!", sb::text_color::YELLOW, sb::align::CENTER);
                }

                if(t >= 170)
                {
                    _helper_label.clear();
                    next_king_step(king_step::PULL);
                }
                break;
            }

            case king_step::PULL:
            {
                // Together they pull him up, heave by heave. The pond rumbles as he nears the top.
                shaking = true;
                bn::fixed f = bn::fixed(bn::min(t, PULL_FRAMES)) / PULL_FRAMES;
                int heave = ((t / 20) % 2) ? 3 : 0;
                _hook_py = bn::fixed(HOOK_FLOOR) - bn::fixed(HOOK_FLOOR - WATER_PY - 4) * f - heave;
                _hook_x += (bn::fixed(HOLE_X) - _hook_x) / 40;
                int pose = (t / 20) % 2 ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE;
                _helper->set_tiles(sb::character_sprite(_helper_character).tiles_item(), pose);

                if(t % 40 == 0)
                {
                    sb::sfx(bn::sound_items::sfx_reel);
                }

                if(t == PULL_FRAMES - 40)
                {
                    sb::sfx(bn::sound_items::sfx_rumble);
                    _shake = 50;
                }

                if(t >= PULL_FRAMES)
                {
                    start_burst();
                    next_king_step(king_step::BURST);
                }
                break;
            }

            case king_step::BURST:
            {
                // He bursts out of the hole: a white flash, three big splashes, water everywhere, and up he goes.
                bn::fixed u = bn::fixed(bn::min(t, BURST_FRAMES)) / BURST_FRAMES;
                bn::fixed ease = 1 - (1 - u) * (1 - u) * (1 - u);
                bn::fixed x0 = HOLE_X + 1 + KING_MOUTH_X, py0 = WATER_PY + 30;
                _king_x = x0 + (bn::fixed(KING_APEX_X) - x0) * ease;
                _king_py = py0 + (bn::fixed(KING_APEX_PY) - py0) * ease;
                _king_frame = (t / 4) % 2;

                for(int i = 0; i < _bursts.size(); ++i)
                {
                    int fr = bn::min(2, (t + i * 3) / 12);
                    _bursts[i].set_tiles(bn::sprite_items::fishing_burst.tiles_item(), fr);
                    _bursts[i].set_visible(t < 36 + i * 3);
                }

                if(t == 6)
                {
                    SB_SHOT("fishing_king_burst");
                }

                if(t >= BURST_FRAMES)
                {
                    _bursts.clear();
                    start_reveal();
                    next_king_step(king_step::REVEAL);
                }
                break;
            }

            case king_step::REVEAL:
            {
                // Slow motion: he hangs in the air, slowly wagging, light rays turning behind him, sparkles
                // circling, and the title card stamps down: KING OF THE POND.
                _king_x = KING_APEX_X;
                _king_py = KING_APEX_PY + bn::degrees_lut_sin((t * 3) % 360) * 2;
                _king_frame = (t / 24) % 2;
                _rays_alpha = bn::min(bn::fixed(0.75), bn::fixed(t) / 50);
                update_rays(t);
                orbit_glints(t, true);

                if(t == 50)
                {
                    stamp_title();
                }

                if(_title_mat && t >= 50)
                {
                    bn::fixed scale = bn::max(bn::fixed(1), bn::fixed(2) - bn::fixed(t - 50) / 10);
                    place_title(scale);
                }

                if(t == 90)
                {
                    SB_SHOT("fishing_king_reveal");
                }

                if(t >= REVEAL_FRAMES)
                {
                    next_king_step(king_step::CALM);
                }
                break;
            }

            case king_step::CALM:
            {
                // Back to reality: the rays and the card fade away, the sparkles go out, and he flops down onto
                // the ice with a thud. Then the normal catch and celebration.
                _rays_alpha = bn::max(bn::fixed(0), bn::fixed(0.75) - bn::fixed(t) / 40);
                update_rays(t);
                orbit_glints(t, t < 30 && t % 2 == 0);

                if(t == 30)
                {
                    _rays.clear();
                    bn::blending::set_transparency_alpha(1);
                }

                if(_title_mat)
                {
                    bn::fixed scale = bn::fixed(1) - bn::fixed(bn::min(t, 18)) / 20;
                    place_title(scale);

                    if(t >= 18)
                    {
                        _title.clear();
                        _title_mat.reset();
                    }
                }

                if(t >= 10 && t <= CALM_LAND)
                {
                    bn::fixed f = bn::fixed(t - 10) / (CALM_LAND - 10);
                    _king_x = bn::fixed(KING_APEX_X) + bn::fixed(KING_LAND_X - KING_APEX_X) * f;
                    _king_py = bn::fixed(KING_APEX_PY) + bn::fixed(KING_LAND_PY - KING_APEX_PY) * f -
                               bn::fixed(24) * 4 * f * (1 - f);
                    _king_frame = (t / 8) % 2;
                }

                if(t == CALM_LAND)
                {
                    land_king();
                }

                if(t == CALM_LAND + 14)
                {
                    SB_SHOT("fishing_king_landed");
                }

                if(t > CALM_LAND)
                {
                    _king_frame = (t / 30) % 2;     // a last flap of the tail now and then
                }

                if(t >= CALM_LAND + 70)
                {
                    start_celebration();
                    next_king_step(king_step::CHEER);
                }
                break;
            }

            case king_step::CHEER:
                if((t > 100 && _in.a) || t >= 260)
                {
                    end_celebration();
                    return;
                }

                if(t == 20)
                {
                    SB_SHOT("fishing_king_celebrate");
                }
                break;

            default:
                break;
            }

            if(shaking)
            {
                // On the hook: his mouth stays on it, and he thrashes.
                _king_x = king_x_on_hook() + ((t / 4) % 2) * 2;
                _king_py = king_py_on_hook();
                _king_frame = (t / 5) % 2;
            }
            else if(_king_step == king_step::ARRIVE)
            {
                _king_py = king_py_on_hook();
            }

            if(_king_step != king_step::CHEER)
            {
                place_king();
            }

            update_flash();

            // The player hangs on (shaking a little) from the bite until he's out of the water.
            bool hanging_on = _king_step >= king_step::BITE && _king_step <= king_step::PULL;
            _player.set_x(CHAR_X + (hanging_on ? (_king_t / 3) % 2 : 0));
        }

        void start_burst()
        {
            _hook_wet = false;
            _hook_x = HOLE_X;
            _rod_frame = ROD_OUT;
            _splash_t = 0;
            sb::sfx(bn::sound_items::sfx_splash);
            sb::sfx(bn::sound_items::sfx_whoosh);
            flash(30);
            _shake = 40;
            show_hud_corners(false);
            _hint_text = "";
            _hint_timer = 0;
            constexpr int burst_dx[BURST_COUNT] = { -22, 0, 22 };

            for(int i = 0; i < BURST_COUNT; ++i)
            {
                bn::sprite_ptr b = bn::sprite_items::fishing_burst.create_sprite(HOLE_X + 1 + burst_dx[i],
                                                                                 WATER_PY - 14 - (i == 1 ? 6 : 0) - 80);
                b.set_camera(_camera);
                b.set_bg_priority(2);
                b.set_z_order(Z_FRONT);
                b.set_horizontal_flip(i == 2);
                _bursts.push_back(b);
            }

            for(int i = 0; i < DROP_COUNT; ++i)
            {
                drop& d = _drops[i];
                d.live = true;
                d.x = HOLE_X + sb::rand_range(-6, 6);
                d.py = WATER_PY - 4;
                d.vx = bn::fixed(sb::rand_range(-24, 24)) / 10;
                d.vy = -bn::fixed(sb::rand_range(30, 55)) / 10;
                bn::sprite_ptr s = bn::sprite_items::fishing_bubble.create_sprite(d.x, d.py - 80);
                s.set_camera(_camera);
                s.set_bg_priority(2);
                s.set_z_order(Z_FRONT);
                _drop_sprites.push_back(s);
            }
        }

        void update_drops()
        {
            for(int i = 0; i < _drop_sprites.size(); ++i)
            {
                drop& d = _drops[i];

                if(! d.live)
                {
                    _drop_sprites[i].set_visible(false);
                    continue;
                }

                d.vy += bn::fixed(0.16);
                d.x += d.vx;
                d.py += d.vy;

                if(d.py > WATER_PY + 2 && d.vy > 0)
                {
                    d.live = false;
                }

                _drop_sprites[i].set_position(d.x, d.py - 80);
            }
        }

        void start_reveal()
        {
            sb::sfx(bn::sound_items::sfx_whoosh);

            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr r = bn::sprite_items::fishing_rays.create_sprite(0, 0);
                r.set_camera(_camera);
                r.set_bg_priority(2);
                r.set_z_order(Z_BACK);
                r.set_horizontal_flip(i % 2 == 1);
                r.set_vertical_flip(i >= 2);
                r.set_blending_enabled(true);
                _rays.push_back(r);
            }

            _rays_alpha = 0;
            update_rays(0);
        }

        // The four quarters of the sunburst round the King's middle, shimmering between their two frames.
        void update_rays(int t)
        {
            if(_rays.empty())
            {
                return;
            }

            bn::blending::set_transparency_alpha(bn::max(bn::fixed(0.01), _rays_alpha));
            int frame = (t / 16) % 2;

            for(int i = 0; i < _rays.size(); ++i)
            {
                int dx = i % 2 ? 32 : -32;
                int dy = i >= 2 ? 32 : -32;
                _rays[i].set_tiles(bn::sprite_items::fishing_rays.tiles_item(), frame);
                _rays[i].set_position(_king_x + dx, _king_py + dy - 80);
                _rays[i].set_visible(_rays_alpha > 0);
            }
        }

        // The golden sparkles circling him in the reveal.
        void orbit_glints(int t, bool shown)
        {
            for(int i = 0; i < _glints.size(); ++i)
            {
                bn::sprite_ptr& g = _glints[i];

                if(! shown)
                {
                    g.set_visible(false);
                    continue;
                }

                int angle = (t * 2 + i * 45) % 360;
                int r = 52 + (i % 2) * 14;
                g.set_position(_king_x + bn::degrees_lut_cos(angle) * r,
                               _king_py + bn::degrees_lut_sin(angle) * (r / 2) - 80);
                g.set_tiles(bn::sprite_items::fishing_sparkle.tiles_item(), (t / 6 + i) % 2);
                g.set_visible(true);
            }
        }

        void stamp_title()
        {
            _title_mat = bn::sprite_affine_mat_ptr::create();

            for(int i = 0; i < 2; ++i)
            {
                bn::sprite_ptr s = bn::sprite_items::fishing_title.create_sprite(0, TITLE_Y, i);
                s.set_bg_priority(1);
                s.set_z_order(Z_FRONT);
                s.set_affine_mat(*_title_mat);
                _title.push_back(s);
            }

            place_title(2);
            sb::sfx(bn::sound_items::sfx_perfect);
            sb::play_jingle(bn::music_items::jingle_record);
            flash(14);
            _shake = 14;
        }

        void place_title(bn::fixed scale)
        {
            if(! _title_mat)
            {
                return;
            }

            bn::fixed s = bn::max(bn::fixed(0.05), scale);
            _title_mat->set_scale(s);

            for(int i = 0; i < _title.size(); ++i)
            {
                _title[i].set_position((i ? 32 : -32) * s, TITLE_Y);
            }
        }

        // He lands on the ice: caught! (The count is saved now: the map's trophy, decision 0029.)
        void land_king()
        {
            sb::sfx(bn::sound_items::sfx_land);
            _shake = 12;
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_CHEER);
            _helper->set_tiles(sb::character_sprite(_helper_character).tiles_item(), sb::FRAME_CHEER);
            _rod_frame = ROD_OUT;
            sb::progress::add_king_caught();
            _king_landed = true;
            ++_catches;
        }

        // The celebration: a box with the King, big and sparkling, and his points.
        void start_celebration()
        {
            _score += KING_POINTS;
            _cast_points += KING_POINTS;
            _cooler.set_tiles(bn::sprite_items::fishing_cooler.tiles_item(), 3);
            sb::panel(4, 0, 22, 15);
            _total_label.set_visible(false);
            _cooler.set_visible(false);

            for(bn::optional<bn::sprite_ptr>* half : { &_king, &_king_r })
            {
                (*half)->remove_camera();
                (*half)->set_bg_priority(0);
                (*half)->set_z_order(Z_FRONT);
            }

            _king_left = false;
            _king_frame = 0;
            _king_x = 0;
            _king_py = -30 + 80;        // (place_king() takes pond rows: without the camera, screen y + 80)
            place_king();
            _title_label.set(0, -68, "King of the Pond!", sb::text_color::BLUE, sb::align::CENTER);
            bn::string<24> points("+");
            points.append(sb::to_text(KING_POINTS));
            _points_label.set(0, 12, points, sb::text_color::GREEN, sb::align::CENTER);
            bn::string<40> with("Landed with ");
            with.append(sb::character_name(_helper_character));
            with.append("!");
            _detail_label.set(0, 26, with, sb::text_color::DARK, sb::align::CENTER);
            sb::sfx(bn::sound_items::sfx_record);
            BN_LOG("fishing: King landed, caught ", sb::progress::king_caught_count(), " times, score ", _score);
            SB_EV("fishing king landed count ", sb::progress::king_caught_count(), " score ", _score);
        }

        void end_celebration()
        {
            sb::panel_clear();
            show_hud_corners(true);
            _title_label.clear();
            _points_label.clear();
            _detail_label.clear();
            clear_king_scene();
            _helper.reset();
            _helper_label.clear();
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_SIDE_SIT);
            _player.set_x(CHAR_X);
            _hook_x = HOLE_X;
            _hook_py = tip_py() + HOOK_HANG;
            _perfects = 0;      // the next King needs 3 more perfect casts
            sb::play_music(bn::music_items::fishing_song);
            end_cast();
        }

        // ------------------------------------------------------------------ fish and obstacles
        bool near_screen(int py, int margin = 40) const
        {
            return py > _cam_py - margin && py < _cam_py + 160 + margin;
        }

        // Creates, moves or drops an on-demand sprite (only things near the screen have one).
        void show_sprite(bn::optional<bn::sprite_ptr>& sprite, int& shown_frame, const bn::sprite_item& item,
                         int frame, bn::fixed x, bn::fixed py, bool flip, int z, bool visible)
        {
            if(! visible)
            {
                sprite.reset();
                shown_frame = -1;
                return;
            }

            if(! sprite)
            {
                sprite = item.create_sprite(x, py - 80, frame);
                sprite->set_camera(_camera);
                sprite->set_bg_priority(2);
                sprite->set_z_order(z);
                shown_frame = frame;
            }
            else
            {
                sprite->set_position(x, py - 80);

                if(frame != shown_frame)
                {
                    sprite->set_tiles(item.tiles_item(), frame);
                    shown_frame = frame;
                }
            }

            sprite->set_horizontal_flip(flip);
        }

        void move_fish()
        {
            for(fish& f : _fish)
            {
                ++f.anim;

                if(f.mode != fish_mode::SWIM)
                {
                    continue;
                }

                const fish_type& type = FISH_TYPES[f.kind];
                f.x += type.speed * f.dir;

                if((f.x > FIELD_RIGHT && f.dir > 0) || (f.x < FIELD_LEFT && f.dir < 0) ||
                   sb::rand_range(0, 699) == 0)
                {
                    f.dir = -f.dir;
                }

                f.py = f.lane_py + (((f.anim / 32) % 4 == 1) ? 1 : ((f.anim / 32) % 4 == 3) ? -1 : 0);
            }
        }

        void move_escapees()
        {
            for(int i = 0; i < _escapees.size(); )
            {
                escapee& e = _escapees[i];
                ++e.anim;
                e.x += 2 * e.dir;
                e.py += bn::fixed(0.3);

                if(e.x < -150 || e.x > 150)
                {
                    _escapees.erase(_escapees.begin() + i);
                    continue;
                }

                ++i;
            }
        }

        // The sprites of the fish and obstacles near the screen (made, moved or dropped). Moving obstacles are
        // placed from the run's frame (x_at), so this can run again at any time with the same result.
        void show_world()
        {
            int sparkle = 0;
            bool celebrating = _phase == phase::KING && _king_step == king_step::CHEER;

            for(fish& f : _fish)
            {
                const fish_type& type = FISH_TYPES[f.kind];
                bool visible = f.mode == fish_mode::SWIM && near_screen(f.py) && f.x > -140 && f.x < 140;
                show_sprite(f.sprite, f.shown_frame, *type.item, (f.anim / 12) % 2, f.x, f.py, f.dir < 0, Z_FISH,
                            visible);

                // The cool ones twinkle (2 twinkles on screen at most).
                if(visible && type.sparkles && sparkle < _sparkles.size() && near_screen(f.py, -8) && ! celebrating)
                {
                    int k = (f.anim / 14) % 4;
                    int dx = k == 0 ? -8 : k == 1 ? 6 : k == 2 ? 10 : -2;
                    int dy = k == 0 ? -6 : k == 1 ? -5 : k == 2 ? 3 : 5;
                    bn::sprite_ptr& s = _sparkles[sparkle++];
                    s.set_position(f.x + dx * f.dir, f.py + dy - 80);
                    s.set_tiles(bn::sprite_items::fishing_sparkle.tiles_item(), (f.anim / 7) % 2);
                    s.set_visible(true);
                }
            }

            for(int i = sparkle; i < _sparkles.size(); ++i)
            {
                _sparkles[i].set_visible(false);
            }

            for(escapee& e : _escapees)
            {
                show_sprite(e.sprite, e.shown_frame, *FISH_TYPES[e.kind].item, (e.anim / 4) % 2, e.x, e.py,
                            e.dir < 0, Z_FISH, true);
            }

            for(int i = 0; i < _obstacles.size(); ++i)
            {
                obstacle& o = _obstacles[i];
                bool visible = near_screen(o.py, 24);

                if(visible)
                {
                    o.x = x_at(o, _run_frames);
                    visible = o.x > -140 && o.x < 140;
                }

                int frame = o.kind == OB_ROCK ? o.variant :
                            o.kind == OB_NET || o.kind == OB_TANGLE ? ((_run_frames + i * 5) / 24) % 2 : 0;
                show_sprite(o.sprite, o.shown_frame, *OBSTACLE_TYPES[o.kind].item, frame, o.x, o.py, false, Z_BACK,
                            visible);
            }

            show_shark();
        }

        // Frees the on-demand sprites (show_world() makes them again).
        void drop_world_sprites()
        {
            for(fish& f : _fish)
            {
                f.sprite.reset();
                f.shown_frame = -1;
            }

            for(obstacle& o : _obstacles)
            {
                o.sprite.reset();
                o.shown_frame = -1;
            }

            for(escapee& e : _escapees)
            {
                e.sprite.reset();
                e.shown_frame = -1;
            }

            _shark.reset();
            _shark_shown_frame = -1;
            _shark_shadow.reset();
            _shadow_shown_frame = -1;
            _prey.reset();
            _prey_shown_frame = -1;

            for(diver& d : _divers)
            {
                d.sprite.reset();
                d.shown_frame = -1;
                d.bubble.reset();
            }
        }

        // ------------------------------------------------------------------ the scuba divers (v0.6.1)
        int diver_rand(int min, int max)
        {
            return min + _diver_rng.get_int(max - min + 1);
        }

        // A diver comes in: a random person (not the player, not the other diver), from a random side, at a depth
        // away from the other diver.
        void start_diver(int index)
        {
            diver& d = _divers[index];
            const diver& other = _divers[1 - index];
            int player = sb::player_character();
            int choices[sb::character_count];
            int count = 0;

            for(int c = 0; c < sb::character_count; ++c)
            {
                if(c != player && c != other.character)
                {
                    choices[count++] = c;
                }
            }

            d.character = choices[diver_rand(0, count - 1)];
            d.dir = diver_rand(0, 1) ? 1 : -1;
            d.x = -d.dir * DIVER_EDGE;
            d.speed = bn::fixed(diver_rand(18, 32)) / 100;
            d.anim = diver_rand(0, 60);
            d.bubble_t = -1;

            for(int tries = 0; tries < 8; ++tries)
            {
                d.py = diver_rand(DIVER_TOP, DIVER_BOTTOM);

                if(other.wait > 0 || bn::abs(d.py - other.py) >= DIVER_GAP)
                {
                    break;
                }
            }

#ifdef SBT_FISH_SEABED
            d.x = index == 0 ? -40 : 50;    // (test: both on the screen straight away)
            d.py = index == 0 ? 690 : 726;
#endif
        }

        void update_divers()
        {
            for(int i = 0; i < _divers.size(); ++i)
            {
                diver& d = _divers[i];

                if(d.wait > 0)
                {
                    if(--d.wait == 0)
                    {
                        start_diver(i);
                    }
                }
                else
                {
                    d.x += d.speed * d.dir;
                    ++d.anim;

                    if(d.x * d.dir > DIVER_EDGE)
                    {
                        d.wait = diver_rand(60, 420);      // gone: someone else comes in after a pause
                        d.character = -1;
                    }
                }

                // A slow up-and-down drift, and the legs kicking.
                int bob = (d.anim / 30) % 4;
                int py = d.py + (bob == 1 || bob == 2 ? 1 : 0);
                bool visible = d.wait == 0 && near_screen(py, 16);
                bool fresh = ! d.sprite;

                if(visible)
                {
                    show_sprite(d.sprite, d.shown_frame, *DIVER_ITEMS[d.character], (d.anim / 16) % 2, d.x, py,
                                d.dir < 0, Z_DIVER, true);

                    if(fresh)
                    {
                        d.sprite->set_bg_priority(3);
                    }
                }
                else
                {
                    d.sprite.reset();
                    d.shown_frame = -1;
                }

                // Now and then a breath: a bubble rises from the regulator (in front of their face).
                if(d.bubble_t < 0 && visible && d.anim % DIVER_BUBBLE_EVERY == DIVER_BUBBLE_EVERY - 1)
                {
                    d.bubble_t = 0;
                    d.bubble_x = d.x + 14 * d.dir;
                    d.bubble_py = py + 2;
                }

                if(d.bubble_t >= 0)
                {
                    ++d.bubble_t;
                    d.bubble_py -= bn::fixed(0.45);

                    if(d.bubble_t > DIVER_BUBBLE_LIFE || ! near_screen(d.bubble_py.integer(), 8))
                    {
                        d.bubble_t = -1;
                        d.bubble.reset();
                    }
                    else
                    {
                        if(! d.bubble)
                        {
                            d.bubble = bn::sprite_items::fishing_bubble.create_sprite(0, 0);
                            d.bubble->set_camera(_camera);
                            d.bubble->set_bg_priority(3);
                            d.bubble->set_z_order(Z_DIVER);
                        }

                        int wobble = (d.bubble_t / 12) % 2;
                        d.bubble->set_position(d.bubble_x + wobble, d.bubble_py - 80);
                    }
                }
            }
        }

        void update_bubbles()
        {
            // While the King comes up, a stream of bubbles (all of them); otherwise one now and then (the first 3).
            bool stream = _phase == phase::KING && _king_step <= king_step::PULL;
            int period = stream ? 20 : 75;
            int used = stream ? BUBBLE_COUNT : 3;

            for(int i = 0; i < BUBBLE_COUNT; ++i)
            {
                if(_bubble_py[i] < 0)
                {
                    // A new bubble now and then from a hook in the water.
                    if(_hook_wet && i < used && (_t + i * period / used) % period == 0)
                    {
                        _bubble_x[i] = _hook_x.integer() + sb::rand_range(stream ? -20 : -3, stream ? 40 : 3);
                        _bubble_py[i] = _hook_py + 2;
                    }
                    else
                    {
                        _bubbles[i].set_visible(false);
                        continue;
                    }
                }

                _bubble_py[i] -= bn::fixed(0.6);

                if(_bubble_py[i] < WATER_PY + 8 || _bubble_py[i] < _cam_py - 8)
                {
                    _bubble_py[i] = -1;
                    _bubbles[i].set_visible(false);
                    continue;
                }

                int wobble = ((_t + i * 20) / 20) % 2;
                _bubbles[i].set_position(_bubble_x[i] + wobble, _bubble_py[i] - 80);
                _bubbles[i].set_visible(true);
            }
        }

        // The King bait's golden sparkles: a trail behind the bait as it flies, a ring of them when it splashes in,
        // and now and then a twinkle at the hook. (The King's reveal moves them itself: orbit_glints().)
        void update_glints()
        {
            if(_phase == phase::KING)
            {
                return;
            }

            for(int i = 0; i < _glints.size(); ++i)
            {
                bn::sprite_ptr& g = _glints[i];
                bool shown = false;
                bn::fixed x, py;

                if(_golden && _phase == phase::FLY && i < 4)
                {
                    // a trail: where the bait was a few frames ago
                    int back = _phase_t - (i + 1) * 3;
                    shown = back > 0;
                    bn::fixed f = bn::fixed(bn::min(back, FLY_FRAMES)) / FLY_FRAMES;
                    int apex = 14 + _power * 30 / 100;
                    x = _fly_x0 + (bn::fixed(HOLE_X) - _fly_x0) * f;
                    py = _fly_py0 + (bn::fixed(WATER_PY) - _fly_py0) * f - bn::fixed(apex) * 4 * f * (1 - f);
                }
                else if(_golden && _phase == phase::SINK && _phase_t < 24 && i < 6)
                {
                    // a ring flying out of the hole as the golden bait splashes in
                    int angle = 200 + i * 28;
                    bn::fixed r = bn::fixed(_phase_t) * bn::fixed(1.4);
                    x = bn::fixed(HOLE_X) + bn::degrees_lut_cos(angle % 360) * r;
                    py = bn::fixed(WATER_PY - 4) + bn::degrees_lut_sin(angle % 360) * r;
                    shown = true;
                }
                else if(_golden && _hook_wet && i == 0 && (_t % 50) < 14 &&
                        (_phase == phase::SINK || _phase == phase::SETTLE || _phase == phase::RISE))
                {
                    x = _hook_x + 4;
                    py = _hook_py + 2;
                    shown = true;
                }

                g.set_visible(shown && _hud_visible);

                if(shown)
                {
                    g.set_position(x, py - 80);
                    g.set_tiles(bn::sprite_items::fishing_sparkle.tiles_item(), (_t / 4 + i) % 2);
                }
            }
        }

        void update_smoke()
        {
            for(smoke_puff& p : _smoke)
            {
                ++p.age;

                if(p.age == 0)
                {
                    p.x = SMOKE_X;
                    p.py = SMOKE_PY;
                }

                if(p.age < 0)
                {
                    continue;
                }

                p.x += bn::fixed(0.2);
                p.py -= bn::fixed(0.3);
                p.sprite.set_visible(p.age < 110 && _cam_py < 60);
                p.sprite.set_position(p.x, p.py - 80);
                p.sprite.set_tiles(bn::sprite_items::fishing_smoke.tiles_item(), bn::min(p.age / 36, 2));

                if(p.age >= 120)
                {
                    p.age = 0;
                    p.x = SMOKE_X;
                    p.py = SMOKE_PY;
                }
            }
        }

        void update_camera(bool snap)
        {
            int target = 0;

            switch(_phase)
            {
            case phase::SINK:
            case phase::SETTLE:
                target = hook_py() - 96;
                break;

            case phase::RISE:
                target = hook_py() - CAM_LEAD;
                break;

            case phase::KING:
                // (CALL, HELP and from BURST on: up at the surface)
                if(_king_step == king_step::ARRIVE || _king_step == king_step::BITE)
                {
                    target = hook_py() - 96;
                }
                else if(_king_step == king_step::PULL)
                {
                    target = hook_py() - 80;
                }
                break;

            default:
#ifdef SBT_FISH_SEABED
                target = CAM_MAX;       // (test: the meter swings with the camera at the bottom)
#endif
                break;
            }

            target = bn::max(0, bn::min(CAM_MAX, target));
            bn::fixed diff = bn::fixed(target) - _cam_fixed;

            if(snap || bn::abs(diff) < 1)
            {
                _cam_fixed = target;
            }
            else
            {
                bn::fixed max_step = _phase == phase::KING ? 12 : 8;
                _cam_fixed += bn::max(-max_step, bn::min(max_step, diff / 6));
            }

            _cam_py = _cam_fixed.integer();
            int shake_x = 0;

            if(_shake > 0)
            {
                --_shake;
                shake_x = (_shake / 2) % 2 ? 1 : -1;
            }

            _camera.set_position(shake_x, _cam_py);
        }

        // ------------------------------------------------------------------ drawing
        void set_meter_visible(bool visible)
        {
            for(bn::sprite_ptr& piece : _meter)
            {
                piece.set_visible(visible);
            }

            _marker.set_visible(visible);
        }

        void update_hud()
        {
            if(_hud_visible && _phase != phase::KING)
            {
                _new_best.update(_score, 0, 4);
            }

            // The cooler's total counts up to the score (the fish add up as they land).
            if(_shown_total < _score)
            {
                _shown_total = bn::min(_score, _shown_total + bn::max(1, (_score - _shown_total) / 8));
            }
            else
            {
                _shown_total = _score;
            }

            if(_shown_total != _shown_total_text)
            {
                _shown_total_text = _shown_total;
                _total_label.set(TOTAL_X, TOTAL_Y, sb::to_text(_shown_total), sb::text_color::WHITE,
                                 sb::align::RIGHT);
                // (hidden from the King's burst out of the hole to the end of his celebration box)
                _total_label.set_visible(_hud_visible && ! (_phase == phase::KING && _king_step >= king_step::BURST));
            }

            int bait_left = CASTS - _casts;

            if(int(_golden) != _shown_golden)
            {
                // The King bait: golden worms in the HUD and a golden hook (decision 0029).
                _shown_golden = _golden;
                _shown_bait = -1;
                _hook.set_tiles(bn::sprite_items::fishing_hook.tiles_item(), _golden ? 1 : 0);
            }

            if(bait_left != _shown_bait)
            {
                _shown_bait = bait_left;

                for(int i = 0; i < CASTS; ++i)
                {
                    _bait_icons[i].set_tiles(bn::sprite_items::fishing_bait.tiles_item(),
                                             i >= bait_left ? 1 : _golden ? 2 : 0);
                }
            }

            if(_perfect_timer > 0 && --_perfect_timer == 0)
            {
                _perfect_label.clear();
            }

            if(_pop_timer > 0 && --_pop_timer == 0)
            {
                _pop_label.clear();
            }

            bn::string_view text(_hint_text);

            if(text != _shown_hint)
            {
                _shown_hint = text;

                if(text.empty())
                {
                    _hint_label.clear();
                }
                else
                {
                    _hint_label.set(0, HINT_Y, text, sb::text_color::WHITE, sb::align::CENTER);
                    _hint_label.set_visible(_hud_visible);
                }
            }
        }

        // The fish on the line: the newest CHAIN_SHOWN dangle mouth up, one under the other (the newest at the
        // bottom); the catch strip at the top shows all of them. In LAND they leave from the top, one by one, into
        // the cooler.
        void draw_chain(bool shown)
        {
            int attach = hook_py() + 7;
            int x = _hook_x.integer() + 1;
            int first = _phase == phase::LAND ? (_land_t >= 0 ? _land_index + 1 : 0) :
                                                bn::max(0, _chain.size() - CHAIN_SHOWN);

            for(int i = 0; i < CHAIN_SHOWN; ++i)
            {
                bn::sprite_ptr& s = _dangle[i];
                int index = first + i;

                if(! shown || index >= _chain.size())
                {
                    s.set_visible(false);
                    continue;
                }

                const fish_type& type = FISH_TYPES[_chain[index]];
                int center = attach + type.mouth;
                int wiggle = ((_t + i * 9) / 6) % 4;
                s.set_item(*type.item, (_t / 8 + i) % 2);
                s.set_rotation_angle(wiggle == 0 ? 82 : wiggle == 2 ? 98 : 90);
                s.set_position(x + (i % 2), center - 80);
                s.set_visible(_grace == 0 || (_grace / 4) % 2 == 0);
                attach = center + type.tail + 1;
            }
        }

        // ------------------------------------------------------------------ the catch strip (decision 0042)
        // Every fish on the line this cast, as a small icon along the top of the screen, oldest on the left and
        // newest on the right, with the cast's running "+N" at the right end (above the run total). A lost fish's
        // icon flashes red and drops off; in LAND the icons leave from the left as their fish fly into the cooler.
        void strip_add(int kind)
        {
            if(_strip.full())
            {
                _strip.erase(_strip.begin());   // (never in a real cast: it has at most 12 fish)
            }

            strip_icon& icon = _strip.emplace_back();
            icon.kind = kind;
            icon.x = strip_x(_strip.size() - 1, _strip.size());
            icon.age = 0;
        }

        // The newest fish's icon leaves the strip: it flashes red, then drops off.
        void strip_lose(bool shark)
        {
            if(_strip.empty())
            {
                return;
            }

            if(_lost.full())
            {
                _lost.erase(_lost.begin());
            }

            strip_icon& icon = _strip.back();
            lost_icon& lost = _lost.emplace_back();
            lost.kind = icon.kind;
            lost.x = icon.x;
            lost.y = STRIP_Y;
            lost.vy = 0;
            lost.t = 0;
            lost.shark = shark;
            lost.shown_red = icon.shown_red;
            lost.sprite = bn::move(icon.sprite);
            _strip.pop_back();
            _strip_red = 60;
        }

        // A lost fish named by the hook, in red: "-40 Pike", "Chomp! -40 Pike" (screen; the camera follows the
        // hook, so it stays by it). `dir`: the side of the hook it goes on.
        void loss_popup(const char* prefix, int kind, int dir)
        {
            const fish_type& type = FISH_TYPES[kind];
            bn::string<24> text(prefix);
            text.append("-");
            text.append(sb::to_text(type.points));
            text.append(" ");
            text.append(type.short_name);
            int half = text.size() * 3 + 4;
            int x = bn::max(-116 + half, bn::min(116 - half, _hook_x.integer() + (half + 6) * dir));
            int y = bn::max(-60, bait_py() - 80 - _cam_py - 14);
            _pop_label.set(x, y, text, sb::text_color::RED, sb::align::CENTER);
            _pop_label.set_visible(_hud_visible);
            _pop_timer = 75;
        }

        // Where icon i of n sits: STRIP_STEP apart, squeezed up when n of them don't fit.
        static bn::fixed strip_x(int i, int n)
        {
            bn::fixed step = STRIP_STEP;

            if(n > 1 && (n - 1) * STRIP_STEP > STRIP_X1 - STRIP_X0)
            {
                step = bn::fixed(STRIP_X1 - STRIP_X0) / (n - 1);
            }

            return STRIP_X0 + step * i;
        }

        void strip_shot() const
        {
#ifdef SB_DEV
            switch(_chain.size())
            {
            case 1:
                SB_SHOT("fishing_strip_1");
                break;

            case 5:
                SB_SHOT("fishing_strip_5");
                break;

            default:
                SB_SHOT("fishing_strip_10");
                break;
            }
#endif
        }

        void drop_strip_sprites()
        {
            for(strip_icon& icon : _strip)
            {
                icon.sprite.reset();
            }

            for(lost_icon& lost : _lost)
            {
                lost.sprite.reset();
            }
        }

        // `red`: the lost fish's red frame. The tiles only change when the icon does (set_item() every frame for a
        // strip of 12 cost ~0.4 CPU).
        static void show_icon(bn::optional<bn::sprite_ptr>& sprite, bool& shown_red, int kind, bool red,
                              bn::fixed x, bn::fixed y)
        {
            const fish_type& type = FISH_TYPES[kind];
            const bn::sprite_item& item = red ? bn::sprite_items::fishing_icon_lost : *type.icon;
            int frame = red ? type.lost_frame : type.icon_frame;

            if(! sprite)
            {
                sprite = item.create_sprite(x, y, frame);
                sprite->set_bg_priority(1);         // (the HUD's pair, like the meter)
                sprite->set_z_order(Z_TACKLE);
                shown_red = red;
                return;
            }

            if(red != shown_red)
            {
                sprite->set_item(item, frame);
                shown_red = red;
            }

            sprite->set_position(x, y);
        }

        void draw_strip(bool shown)
        {
            // The fish still on the line (in LAND: not yet flying into the cooler), the newest STRIP_MAX of them.
            int first = _phase == phase::LAND ? (_land_t >= 0 ? _land_index + 1 : _land_index) : 0;
            int left = shown ? bn::max(0, _chain.size() - first) : 0;
            int want = bn::min(left, STRIP_MAX);

            while(_strip.size() > want && _phase == phase::LAND)
            {
                _strip.erase(_strip.begin());   // (its fish is flying into the cooler: the rest slide left)
            }

            bool same = _strip.size() == want;

            for(int i = 0; same && i < want; ++i)
            {
                same = _strip[i].kind == _chain[_chain.size() - want + i];
            }

            if(! same)
            {
                // (a new cast, or anything else the events above didn't cover: build it again, no animation)
                _strip.clear();

                for(int i = 0; i < want; ++i)
                {
                    strip_add(_chain[_chain.size() - want + i]);
                    _strip.back().age = 99;
                }
            }

            bool visible = shown && _hud_visible;
            int n = _strip.size();

            for(int i = 0; i < n; ++i)
            {
                strip_icon& icon = _strip[i];
                bn::fixed target = strip_x(i, n);
                bn::fixed diff = target - icon.x;
                icon.x = bn::abs(diff) < bn::fixed(0.5) ? target : icon.x + diff / 3;
                icon.age = bn::min(icon.age + 1, 99);

                if(! visible)
                {
                    icon.sprite.reset();
                    continue;
                }

                // A new one hops in: up 3 px and back down.
                int hop = icon.age < 8 ? 3 - bn::abs(icon.age - 4) : 0;
                show_icon(icon.sprite, icon.shown_red, icon.kind, false, icon.x, STRIP_Y - bn::max(0, hop));
            }

            for(int i = 0; i < _lost.size(); )
            {
                lost_icon& lost = _lost[i];
                ++lost.t;
#ifdef SB_DEV
                if(lost.t == 12)    // (the icon flashing red, the pop-up up: the strip's loss shots)
                {
                    if(lost.shark)
                    {
                        SB_SHOT("fishing_strip_lost_shark");
                    }
                    else
                    {
                        SB_SHOT("fishing_strip_lost_bump");
                    }
                }
#endif

                if(lost.t >= LOST_FRAMES)
                {
                    _lost.erase(_lost.begin() + i);
                    continue;
                }

                if(lost.t >= LOST_FLASH)
                {
                    lost.vy += bn::fixed(0.25);
                    lost.y += lost.vy;
                }

                if(! _hud_visible)
                {
                    lost.sprite.reset();
                }
                else
                {
                    bool red = lost.t >= LOST_FLASH || (lost.t / 4) % 2 == 0;
                    show_icon(lost.sprite, lost.shown_red, lost.kind, red, lost.x, lost.y);
                }

                ++i;
            }

            // The cast's running "+N" (red for a moment after a loss).
            int points = 0;

            for(int i = first; i < _chain.size() && left > 0; ++i)
            {
                points += FISH_TYPES[_chain[i]].points;
            }

            if(_strip_red > 0)
            {
                --_strip_red;
            }

            bool red = _strip_red > 0;
            int shown_points = left > 0 || (red && shown) ? points : -1;

            if(shown_points != _shown_strip_points || red != _shown_strip_red)
            {
                _shown_strip_points = shown_points;
                _shown_strip_red = red;

                if(shown_points >= 0)
                {
                    bn::string<8> text("+");
                    text.append(sb::to_text(points));
                    _strip_label.set(STRIP_POINTS_X, STRIP_Y, text,
                                     red ? sb::text_color::RED : sb::text_color::YELLOW, sb::align::RIGHT);
                    _strip_label.set_visible(_hud_visible);
                }
                else
                {
                    _strip_label.clear();
                }
            }
        }

        void draw()
        {
            int lx = _hook_x.integer();
            int bottom = hook_py();
            int top_py = tip_py() + 1;
            bool flying = _phase == phase::FLY;
            bool celebrating = _phase == phase::KING && _king_step >= king_step::BURST;    // he's out: no line

            _rod.set_tiles(bn::sprite_items::fishing_rod.tiles_item(), _rod_frame);
            _rod.set_visible(! (_phase == phase::KING && _king_landed));     // (the player cheers, arms up)

            // The line: straight down from the rod tip to the water (or to the hook while it's out of the water),
            // then leaning from the hole to the hook. Only the pieces near the screen are drawn. None in the air
            // while the bait flies.
            int piece = 0;
            int view_top = _cam_py - LINE_PIECE;
            int view_bottom = _cam_py + 160 + LINE_PIECE;

            if(! flying && ! celebrating)
            {
                int air_bottom = bn::min(bottom, WATER_PY);

                for(int y = top_py; y < air_bottom && piece < _line.size(); y += LINE_PIECE)
                {
                    int yy = bn::max(top_py, bn::min(y, air_bottom - LINE_PIECE));

                    if(yy + LINE_PIECE >= view_top && yy <= view_bottom)
                    {
                        place_line(_line[piece++], tip_x(), yy, 0);
                    }
                }

                if(bottom > WATER_PY)
                {
                    int x0 = HOLE_X, y0 = WATER_PY;
                    int dx_total = lx - x0, dy_total = bottom - y0;
                    int first = y0 + bn::max(0, (view_top - y0) / LINE_PIECE) * LINE_PIECE;

                    for(int y = first; y < bottom && y <= view_bottom && piece < _line.size(); y += LINE_PIECE)
                    {
                        int yy = bn::max(y0, bn::min(y, bottom - LINE_PIECE));
                        int xa = x0 + dx_total * (yy - y0) / dy_total;
                        int xb = x0 + dx_total * bn::min(yy + LINE_PIECE - y0, dy_total) / dy_total;
                        place_line(_line[piece++], xa, yy, xb - xa);
                    }
                }
            }

            for(; piece < _line.size(); ++piece)
            {
                _line[piece].set_visible(false);
            }

            // The hook (with bait) at the end of the line; it blinks after a bump.
            bool king_on = _phase == phase::KING && _king_step >= king_step::BITE;
            _hook.set_visible(! celebrating && ! king_on && (_grace == 0 || (_grace / 4) % 2 == 0));
            _hook.set_position(lx + 1, bottom + 4 - 80);

            // The bobber floats in the hole while the hook is in the water.
            _bobber.set_visible(! celebrating && ! flying);
            int bob_py = _hook_wet ? WATER_PY - 2 : bn::max(top_py + 3, bottom - 10);
            int bob_frame = 0;

            if(_hook_wet)
            {
                if(king_on || (_phase == phase::RISE && _grace > BUMP_GRACE - 12))
                {
                    bob_py += 3 + ((_t / 4) % 2);
                    bob_frame = 1;
                }
                else
                {
                    bob_py += (_t / 30) % 2;
                }
            }

            _bobber.set_position(HOLE_X + 1, bob_py - 80);
            _bobber.set_tiles(bn::sprite_items::fishing_bobber.tiles_item(), bob_frame);

            // "!" by the hook when the King bites, and over the Ice Shark's head while it noses in.
            bool bite = _phase == phase::KING && _king_step == king_step::BITE;
            bool shark = _shark_step == shark_step::WARN && _hud_visible;
            _bang.set_visible(bite || shark);

            if(bite)
            {
                _bang.set_position(lx + 4, bottom - 18 - 80);
                _bang.set_tiles(bn::sprite_items::fishing_bang.tiles_item(), (_t / 6) % 2);
            }
            else if(shark)
            {
                int bang_x = (_shark_x + 14 * shark_dir()).integer();
                _bang.set_position(bn::max(-112, bn::min(112, bang_x)), _shark_py - 22 - 80);
                _bang.set_tiles(bn::sprite_items::fishing_bang.tiles_item(), (_t / 6) % 2);
            }

            // Splash in the hole.
            if(_splash_t >= 0)
            {
                int fr = _splash_t / 5;

                if(fr >= 3)
                {
                    _splash_t = -1;
                    _splash.set_visible(false);
                }
                else
                {
                    _splash.set_visible(true);
                    _splash.set_position(HOLE_X + 1, WATER_PY - 8 - 80);
                    _splash.set_tiles(bn::sprite_items::fishing_splash.tiles_item(), fr);
                    ++_splash_t;
                }
            }
            else
            {
                _splash.set_visible(false);
            }

            // The power meter while it swings (and frozen for a moment after the cast).
            bool meter = _hud_visible && (_phase == phase::READY || (_phase == phase::FLY && _phase_t < 24));
            set_meter_visible(meter);

            if(meter)
            {
                int p = _meter_pos.round_integer();
                int needle = METER_X + METER_TRACK_X0 + p * METER_TRACK_W / 100;
                _marker.set_position(needle + 1, METER_Y);
            }

            draw_chain(_phase == phase::RISE || _phase == phase::LAND);
            draw_strip(_phase == phase::RISE || _phase == phase::LAND);
            draw_flyer();
        }

        // LAND: the fish flying from the hole to the cooler (screen coordinates: the camera is at the top).
        void draw_flyer()
        {
            if(_phase != phase::LAND || _land_t < 0 || _land_index >= _chain.size() || ! _hud_visible)
            {
                _flyer.set_visible(false);
                return;
            }

            int frames = land_fly_frames();
            bn::fixed f = bn::fixed(bn::min(_land_t, frames)) / frames;
            bn::fixed x0 = HOLE_X + 1, y0 = WATER_PY - 10 - _cam_py - 80;
            bn::fixed x1 = COOLER_X, y1 = COOLER_Y - 4;
            const fish_type& type = FISH_TYPES[_chain[_land_index]];
            _flyer.set_item(*type.item, (_t / 4) % 2);
            _flyer.set_position(x0 + (x1 - x0) * f, y0 + (y1 - y0) * f - bn::fixed(40) * 4 * f * (1 - f));
            _flyer.set_visible(true);
        }

        // One 16x16 piece of the line, from (x, py) leaning dx px over its 16 rows.
        static void place_line(bn::sprite_ptr& s, int x, int py, int dx)
        {
            int k = bn::min(bn::abs(dx), LINE_PIECE - 1);
            s.set_tiles(bn::sprite_items::fishing_line.tiles_item(), k);
            s.set_horizontal_flip(dx < 0);
            s.set_position(dx < 0 ? x - 7 : x + 8, py + 8 - 80);
            s.set_visible(true);
        }

#ifdef SBT_FISH_BOT
        // ------------------------------------------------------------------ the autopilot
        void bot_plan_cast()
        {
            // The marker starts at 0 going up: it reaches value v after v / METER_SPEED frames.
            int sweep = (bn::fixed(100) / METER_SPEED).integer();
#ifdef SBT_FISH_METER_SWEEP
            int jitter = SWEEP_JITTER;
#else
            int jitter = BOT.meter_jitter;
#endif

            if(jitter < 0)
            {
                _bot_press_at = sb::rand_range(1, sweep * 2);       // any moment of one full swing up and down
            }
            else
            {
                int aim = (bn::fixed(PERFECT_MID) / METER_SPEED).round_integer();
                _bot_press_at = bn::max(1, aim + sb::rand_range(-jitter, jitter));
            }
        }

        controls bot_controls()
        {
            controls c;

            if(_phase == phase::READY)
            {
                c.a = _phase_t == _bot_press_at;
                return c;
            }

            if(_phase != phase::RISE)
            {
                return c;
            }

            if(_bot_lapse > 0)
            {
                --_bot_lapse;
                return c;
            }

            if(sb::rand_range(0, 999) < BOT.lapse)
            {
                _bot_lapse = sb::rand_range(20, 60);
            }

            int hx = _hook_x.integer();
            int by = bait_py();

            // The fish worth going for: above the hook, within reach before the line passes its lane. Since
            // v0.6.1 A only reels at full speed, so a bot that waits (the average and strong ones) also goes for a
            // good fish it can't steer to in time while reeling: it lets go of A and steers first (best_pause).
            int best = -1;
            int best_score = 0;
            int best_x = hx;
            bool best_pause = false;

            for(int i = 0; i < _fish.size(); ++i)
            {
                const fish& f = _fish[i];

                if(f.mode != fish_mode::SWIM)
                {
                    continue;
                }

                int dy = by - f.py;

                if(dy < -2 || dy > BOT.look)
                {
                    continue;
                }

                // Where the fish will be when the line gets to its lane (reeling with A).
                int frames = (bn::fixed(dy) / REEL_SPEED).integer();
                int fx = (f.x + FISH_TYPES[f.kind].speed * f.dir * frames).integer();
                fx = bn::max(FIELD_LEFT + 8, bn::min(FIELD_RIGHT - 8, fx));
                int reach_x = (STEER_SPEED * frames).integer() + 6;
                bool pause = bn::abs(fx - hx) > reach_x;

                if(pause && (! BOT.wait_min || FISH_TYPES[f.kind].points < BOT.wait_min ||
                             bn::abs(f.x.integer() - hx) > BOT_PAUSE_REACH))
                {
                    continue;
                }

                int value = FISH_TYPES[f.kind].points * 4 - dy - bn::abs(fx - hx) / 2;

                if(best < 0 || value > best_score)
                {
                    best = i;
                    best_score = value;
                    best_x = pause ? f.x.integer() : fx;
                    best_pause = pause;
                }
            }

            int goal_x = best >= 0 ? best_x : hx;

            // Dodge: an obstacle just above the hook (only while carrying fish; a bump with none costs nothing).
            if(BOT.dodges && ! _chain.empty())
            {
                for(const obstacle& o : _obstacles)
                {
                    int dy = by - o.py;

                    if(dy < -4 || dy > 26)
                    {
                        continue;
                    }

                    const obstacle_type& type = OBSTACLE_TYPES[o.kind];
                    int ox = x_at(o, _run_frames).integer();

                    if(bn::abs(ox - goal_x) <= type.half_w + 6)
                    {
                        goal_x = ox + (hx < ox ? -(type.half_w + 10) : type.half_w + 10);
                    }
                }
            }

            // The Ice Shark: once it has locked on, get the bait out of its row (reel up with A, no steering).
            // The weak bot doesn't watch for it (it keeps reeling, which often gets away by luck).
            if(BOT.dodges && _shark_step == shark_step::DASH && ! _shark_bit &&
               (hx - _shark_x.integer()) * shark_dir() >= -SHARK_BODY_BACK - 4 &&
               by - _shark_py.integer() >= -SHARK_BODY_TOP - 6 && by - _shark_py.integer() <= SHARK_BODY_BOTTOM + 6)
            {
                _bot_wait = 0;
                c.a_held = true;
                return c;
            }

            if(goal_x < hx - 1)
            {
                c.left = true;
            }
            else if(goal_x > hx + 1)
            {
                c.right = true;
            }

            c.a_held = true;        // reels ...

            if(best >= 0)
            {
                // ... but lets go (the hook stays) for a good fish in its lane right here that's still on its way.
                int dy = by - _fish[best].py;
                bool want = best_pause || (BOT.wait_min && FISH_TYPES[_fish[best].kind].points >= BOT.wait_min &&
                                           dy <= 3 && bn::abs(best_x - hx) > 4);
                _bot_wait = want ? _bot_wait + 1 : 0;
                c.a_held = ! want || _bot_wait >= BOT_PATIENCE;     // (out of patience: reels on past it)
            }
            else
            {
                _bot_wait = 0;
            }

            return c;
        }
#endif
    };

    // =========================================================================== how to play (picture pages)
    // Keep these in step with the game when it changes (Adam's rule: the pages, the goal texts and the results
    // all say the same thing). Wording per decision 0018: headers 1-2 words, a button + 1-2 words, ~8-word tips.
    constexpr sb::controls_label CAST_LABELS[] = {
        { sb::KEY_A, "A", "Cast" }, { 0, "", "gold: Perfect!" },
    };
    constexpr sb::controls_label REEL_LABELS[] = {
        { sb::KEY_A, "Hold A", "Reel" }, { 0, "", "let go: stop" },
        { sb::KEY_DPAD, "<>", "Steer" },
    };
    constexpr sb::controls_label BUMP_LABELS[] = {
        { sb::KEY_DPAD, "", "Steer clear" },
    };
    constexpr sb::controls_label SHARK_LABELS[] = {
        { sb::KEY_A, "Hold A", "Reel up" }, { 0, "", "out of its way" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Cast", CAST_LABELS, "More power, deeper cast. You get 3!", sb::KEY_A },
        { "Reel", REEL_LABELS, "Just touch a fish to hook it.", sb::KEY_A | sb::KEY_DPAD },
        { "Bumps", BUMP_LABELS, "A bump knocks off your newest fish.", sb::KEY_DPAD },
        { "Shark", SHARK_LABELS, "See its shadow? It's coming to eat a fish!", sb::KEY_A },
        { "Pause", PAUSE_LABELS, "Bigger, shinier fish score more!", sb::KEY_START },
    };
    enum controls_page_index { PAGE_CAST, PAGE_REEL, PAGE_BUMP, PAGE_SHARK, PAGE_PAUSE };

    // The part of the pond each page shows through the Miyoo's screen (pond x and row of its top-left corner).
    constexpr int PAGE_VIEW[5][2] = { { -104, 14 }, { -36, 220 }, { -60, 300 }, { -60, 460 }, { -60, 380 } };

    // Butano position (camera-free) of point (lx, ly) of the Miyoo's screen.
    constexpr int screen_bx(int lx) { return sb::CONTROLS_SCREEN_X + lx - 120; }
    constexpr int screen_by(int ly) { return sb::CONTROLS_SCREEN_Y + ly - 80; }

    void fishing_game::pages_open()
    {
        if(! _restore_pending)
        {
            _hud_before_pages = _hud_visible;   // (closed and opened again for the card: the HUD is still hidden)
        }

        set_hud_visible(false);

        // Sprite budget: the pages (with their text) take ~45 sprites, so the game frees what it can make again
        // in restore_after_pages(): the fish and obstacles, the line, the meter, the chain and the HUD text.
        drop_world_sprites();
        _line.clear();
        _meter.clear();
        _dangle.clear();
        _total_label.clear();
        _new_best.clear();
        _hint_label.clear();
        _strip_label.clear();
        _shown_strip_points = -1;
        drop_strip_sprites();
        _helper_label.clear();

        for(bn::sprite_ptr* s : { &_player, &_rod, &_bobber, &_hook, &_bang, &_splash, &_flyer, &_marker })
        {
            s->set_visible(false);
        }

        for(bn::sprite_ptr& s : _sparkles)
        {
            s.set_visible(false);
        }

        for(smoke_puff& p : _smoke)
        {
            p.sprite.set_visible(false);
        }

        for(bn::sprite_ptr& b : _bubbles)
        {
            b.set_visible(false);
        }

        for(bn::sprite_ptr& g : _glints)
        {
            g.set_visible(false);       // (update_glints() shows them again in the next frame())
        }

        // The pages' own sprites, on the pond (camera), at (priority, z) pairs the game already uses.
        auto make = [this](const bn::sprite_item& item, int z) {
            bn::sprite_ptr s = item.create_sprite(0, 0);
            s.set_camera(_camera);
            s.set_bg_priority(2);
            s.set_z_order(z);
            s.set_visible(false);
            return s;
        };

        _p_hook = make(bn::sprite_items::fishing_hook, Z_TACKLE);
        _p_fish_a = make(bn::sprite_items::fishing_trout, Z_FISH);
        _p_fish_b = make(bn::sprite_items::fishing_carp, Z_FISH);
        _p_fish_c = make(bn::sprite_items::fishing_aurora, Z_FISH);
        _p_obstacle = make(bn::sprite_items::fishing_log, Z_BACK);
        _p_sparkle = make(bn::sprite_items::fishing_sparkle, Z_FRONT);
        _p_shark = make(bn::sprite_items::fishing_shark, Z_BACK);
        _p_shadow = make(bn::sprite_items::fishing_shark_shadow, Z_BACK);
        _p_shadow->set_bg_priority(3);      // (behind everything, like in the game)

        for(int i = 0; i < _p_line.max_size(); ++i)
        {
            _p_line.push_back(make(bn::sprite_items::fishing_line, Z_TACKLE));
        }

        // A short meter (its middle and right pieces, with the gold zone) on the Miyoo's screen, no camera.
        for(int i = 0; i < 2; ++i)
        {
            bn::sprite_ptr s = bn::sprite_items::fishing_meter.create_sprite(screen_bx(4 + 16 + i * 32), screen_by(7),
                                                                            i + 1);
            s.set_bg_priority(2);
            s.set_z_order(Z_TACKLE);
            s.set_visible(false);
            _p_meter.push_back(s);
        }

        _p_marker = bn::sprite_items::fishing_marker.create_sprite(0, screen_by(7));
        _p_marker->set_bg_priority(2);
        _p_marker->set_z_order(Z_FRONT);
        _p_marker->set_visible(false);
        _p_text_shown = nullptr;
    }

    void fishing_game::pages_close()
    {
        _p_hook.reset();
        _p_fish_a.reset();
        _p_fish_b.reset();
        _p_fish_c.reset();
        _p_obstacle.reset();
        _p_sparkle.reset();
        _p_marker.reset();
        _p_shark.reset();
        _p_shadow.reset();
        _p_line.clear();
        _p_meter.clear();
        _p_text.clear();
        _p_text_shown = nullptr;

        // The game as it was. Only sprites that still exist come back here: what pages_open() freed is made again
        // by the next frame() (restore_after_pages()), once the shared pages code has freed its own text.
        _camera.set_position(0, _cam_py);
        _restore_pending = true;
        _player.set_visible(true);
        _player.set_position(CHAR_X, CHAR_PY - 80);
        _rod.set_tiles(bn::sprite_items::fishing_rod.tiles_item(), _rod_frame);
        _rod.set_visible(true);

        for(smoke_puff& p : _smoke)
        {
            p.sprite.set_visible(p.age >= 0 && p.age < 110 && _cam_py < 60);
        }

        set_hud_visible(_hud_before_pages);
    }

    // The pages' scenes. Times are frames; each page loops.
    sb::controls_state fishing_game::pages_frame(int page, int t)
    {
        sb::controls_state state;
        const int view_x = PAGE_VIEW[page][0];
        const int view_py = PAGE_VIEW[page][1];
        _camera.set_position(view_x + 107, view_py - 28);   // pond (view_x, view_py) at the Miyoo screen's corner

        for(bn::sprite_ptr* s : { &*_p_hook, &*_p_fish_a, &*_p_fish_b, &*_p_fish_c, &*_p_obstacle, &*_p_sparkle,
                                  &*_p_marker, &*_p_shark, &*_p_shadow })
        {
            s->set_visible(false);
        }

        for(bn::sprite_ptr& s : _p_line)
        {
            s.set_visible(false);
        }

        for(bn::sprite_ptr& s : _p_meter)
        {
            s.set_visible(false);
        }

        _player.set_visible(false);
        _rod.set_visible(false);
        const char* text = nullptr;
        sb::text_color text_color = sb::text_color::WHITE;
        int text_lx = sb::CONTROLS_SCREEN_W / 2;     // where the text goes in the Miyoo's screen (its centre)
        int text_ly = 48;

        // The line from the top of the view down to the hook at (hx, hpy).
        auto line_to = [this, view_py](int hx, int hpy) {
            int y = view_py - 8;
            int i = 0;

            while(y < hpy && i < _p_line.size())
            {
                int yy = bn::min(y, hpy - LINE_PIECE);
                place_line(_p_line[i++], hx, yy, 0);
                y += LINE_PIECE;
            }
        };

        auto put = [](bn::optional<bn::sprite_ptr>& s, bn::fixed x, bn::fixed py) {
            s->set_position(x, py - 80);
            s->set_visible(true);
        };

        // A fish hanging from the hook at hx, its mouth at row `attach`; returns the next fish's attach row.
        auto dangle = [](bn::optional<bn::sprite_ptr>& s, int kind, int hx, int attach, int anim) {
            const fish_type& type = FISH_TYPES[kind];
            int center = attach + type.mouth;
            s->set_item(*type.item, (anim / 8) % 2);
            s->set_rotation_angle(90);
            s->set_horizontal_flip(false);
            s->set_position(hx + 1, center - 80);
            s->set_visible(true);
            return center + type.tail + 1;
        };

        auto swim = [](bn::optional<bn::sprite_ptr>& s, int kind, bn::fixed x, int py, bool left, int anim) {
            s->set_item(*FISH_TYPES[kind].item, (anim / 12) % 2);
            s->remove_affine_mat();
            s->set_horizontal_flip(left);
            s->set_position(x, py - 80);
            s->set_visible(true);
        };

        switch(page)
        {
        case PAGE_CAST:
        {
            // The meter swings, A in the gold, the bait flies into the hole: "Perfect!".
            int k = t % 130;
            constexpr int press = 48;
            _player.set_visible(true);
            _player.set_position(CHAR_X, CHAR_PY - 80);
            _rod.set_visible(true);
            int meter = k < press ? 30 + (PERFECT_MID - 30) * k / press : PERFECT_MID;
            bool meter_shown = k < press + 10;

            for(bn::sprite_ptr& s : _p_meter)
            {
                s.set_visible(meter_shown);
            }

            // The short meter shows 32..100 (its first piece is left out): x of value v.
            int needle = screen_bx(4) - 32 + METER_TRACK_X0 + meter * METER_TRACK_W / 100;
            _p_marker->set_position(needle + 1, screen_by(7));
            _p_marker->set_visible(meter_shown && needle > screen_bx(2));

            if(k >= press - 4 && k < press + 4)
            {
                state.pressed = sb::KEY_A;
            }

            _rod.set_tiles(bn::sprite_items::fishing_rod.tiles_item(), k >= press && k < press + 8 ? ROD_RAISED :
                                                                                                     ROD_OUT);

            if(k < press)
            {
                put(_p_hook, ROD_TIP_X[0] + 1, ROD_TIP_PY[0] + HOOK_HANG + 4);
                line_to(ROD_TIP_X[0], ROD_TIP_PY[0] + HOOK_HANG);
            }
            else if(k < press + FLY_FRAMES)
            {
                bn::fixed f = bn::fixed(k - press) / FLY_FRAMES;
                bn::fixed x = ROD_TIP_X[0] + (bn::fixed(HOLE_X) - ROD_TIP_X[0]) * f;
                bn::fixed py = ROD_TIP_PY[0] + (bn::fixed(WATER_PY) - ROD_TIP_PY[0]) * f -
                               bn::fixed(40) * 4 * f * (1 - f);
                put(_p_hook, x + 1, py + 4);
            }

            if(k >= press + 10 && k < press + 70)
            {
                text = "Perfect!";
                text_color = sb::text_color::YELLOW;
                text_ly = 7;
            }
            break;
        }

        case PAGE_REEL:
        {
            // Hold A: the line comes up (v0.6.1: A is the only reel) while > steers to a fish: hooked. Let go:
            // the hook stays still and the next fish swims over into it. Hold A again: up and away.
            int k = t % 200;
            int hx = 0;
            bn::fixed hpy = view_py + 44;

            if(k < 50)
            {
                hpy -= bn::fixed(bn::min(k, 25)) * bn::fixed(0.6);     // A for 25 frames, then only > steers
                hx = -30 + k * 3 / 5;
                state.pressed = k < 25 ? sb::KEY_A | sb::KEY_DPAD : sb::KEY_DPAD;
                state.dpad = 1;
            }
            else if(k < 120)
            {
                hpy -= 15;      // nothing pressed: the hook stays
            }
            else
            {
                hpy -= 15 + bn::fixed(k - 120) * bn::fixed(0.6);
                state.pressed = sb::KEY_A;
            }

            int hook = hpy.integer();
            put(_p_hook, hx + 1, hook + 4);
            line_to(hx, hook);
            int attach = hook + 7;

            // Fish 1 swims into the hook at k 50, fish 2 comes over while the hook waits (k 70..105).
            if(k < 50)
            {
                swim(_p_fish_a, TROUT, 42 - k * 3 / 5, view_py + 34, true, t);
            }
            else
            {
                attach = dangle(_p_fish_a, TROUT, hx, attach, t);
            }

            if(k < 105)
            {
                swim(_p_fish_b, CARP, k < 50 ? 80 : 80 - (k - 50) * 65 / 55, view_py + 34, true, t);
            }
            else
            {
                dangle(_p_fish_b, CARP, hx, attach, t);
            }

            if(k >= 120)
            {
                text = "Hold A: reel";
                text_ly = 8;
            }
            else if(k >= 60)
            {
                text = "Let go: stop";
                text_ly = 8;
            }
            else if(k >= 25)
            {
                text = "> steer";
                text_ly = 8;
            }
            else
            {
                text = "Hold A: reel";
                text_ly = 8;
            }
            break;
        }

        case PAGE_BUMP:
        {
            // Two fish on the line; the hook bumps a branch: the newest one swims away ("-40 Salmon").
            int k = t % 160;
            int hx = -24;
            int hook = view_py + 44 - bn::min(k, 50) * 2 / 5;
            put(_p_hook, hx + 1, hook + 4);
            line_to(hx, hook);
            put(_p_obstacle, hx + 4, view_py + 20);
            int attach = dangle(_p_fish_a, PERCH, hx, hook + 7, t);

            if(k < 50)
            {
                dangle(_p_fish_b, SALMON, hx, attach, t);
            }
            else
            {
                swim(_p_fish_b, SALMON, hx + (k - 50) * 2, attach + 14, false, t);
                text = "-40 Salmon";            // (the game's loss pop-up, decision 0042)
                text_color = sb::text_color::RED;
                text_ly = 8;
            }
            break;
        }

        case PAGE_SHARK:
        {
            // A trout on the line. First the shark's shadow glides past in the background, left to right ("Its
            // shadow..."). Then the Ice Shark noses in from the right level with the bait ("Shark!") and darts
            // straight left at that row (no red mark, round 9); A reels the hook up out of its way and the shark
            // shoots past below: "Phew!".
            constexpr int shadow_frames = 80;   // the shadow's pass, then a short gap
            constexpr int intro = 92;
            int kk = t % (intro + 180);
            int k = kk < intro ? 0 : kk - intro;
            constexpr int lock = 40;            // it locks on (you reel up) ...
            constexpr int dash = 66;            // ... and darts
            int hx = -24;
            int hook = view_py + 34;
            int target = hook + 5;              // (the bait's row when it locked on: the shark's row)

            if(k >= lock)
            {
                hook -= bn::min(k - lock, 30) * 11 / 10;    // A held: up, 33 px (the trout clears its row too)
            }

            if(k >= lock && k < lock + 30)
            {
                state.pressed = sb::KEY_A;
            }

            put(_p_hook, hx + 1, hook + 4);
            line_to(hx, hook);
            dangle(_p_fish_a, TROUT, hx, hook + 7, t);

            // The shadow: 3/4 size, 2 px a frame, behind everything (the trout too), clear of the text.
            if(kk < shadow_frames)
            {
                _p_shadow->set_tiles(bn::sprite_items::fishing_shark_shadow.tiles_item(), (kk / 10) % 2);
                put(_p_shadow, -104 + kk * 2, hook + 10);
            }

            // The shark: nosing in at the right edge, then straight left along its row at the game's speed.
            int sx = k < dash ? 56 - bn::min(k, 30) : 26 - ((SHARK_SPEED * (k - dash)).integer());
            bool shark_shown = sx > -140 && kk >= intro;
            _p_shark->set_item(bn::sprite_items::fishing_shark, k < dash ? (k / 10) % 2 : (k / 3) % 2);
            _p_shark->set_horizontal_flip(true);
            _p_shark->set_position(sx, target - SHARK_MOUTH_Y - 80);
            _p_shark->set_visible(shark_shown);

            if(kk < shadow_frames)
            {
                text = "Its shadow...";
                text_ly = 8;
            }
            else if(kk >= intro && k < lock)
            {
                text = "Shark!";
                text_ly = 8;
            }
            else if(k >= dash + 20)
            {
                text = "Phew!";
                text_ly = 8;
            }
            break;
        }

        default:
        {
            // The cool ones: small and plain, then gold, then glowing. Start pauses.
            int k = t % 140;
            swim(_p_fish_a, MINNOW, -40, view_py + 14, false, t);
            swim(_p_fish_b, CARP, -14, view_py + 30, false, t);
            swim(_p_fish_c, AURORA, -36, view_py + 46, true, t);
            int s = (t / 14) % 3;
            put(_p_sparkle, s == 0 ? -4 : s == 1 ? -46 : -22, view_py + (s == 0 ? 24 : s == 1 ? 40 : 52));
            _p_sparkle->set_tiles(bn::sprite_items::fishing_sparkle.tiles_item(), (t / 6) % 2);

            if(k >= 70 && k < 80)
            {
                state.pressed = sb::KEY_START;
            }

            if(k >= 76)
            {
                text = "Paused";
                text_ly = 6;
            }
            break;
        }
        }

#ifdef SB_DEV
        if(t == 2)
        {
            BN_LOG("fishing: how-to page ", page, " sprites ", bn::sprites::used_items_count(), "/128");
        }
#endif

        // One short line of text in the Miyoo's screen (made again only when it changes).
        if(text != _p_text_shown)
        {
            _p_text_shown = text;

            if(text)
            {
                _p_text.set(screen_bx(text_lx), screen_by(text_ly), text, text_color, sb::align::CENTER);
            }
            else
            {
                _p_text.clear();
            }
        }

        return state;
    }

    class fishing_controls : public sb::controls_animation
    {

    public:
        explicit fishing_controls(fishing_game& game) :
            _game(game)
        {
        }

        void open() override
        {
            _game.pages_open();
        }

        sb::controls_state frame(int page, int t) override
        {
            return _game.pages_frame(page, t);
        }

        void close() override
        {
            _game.pages_close();
        }

    private:
        fishing_game& _game;
    };

    // The result box. Returns true to fish again.
    [[maybe_unused]] bool show_results(const fishing_game& game)
    {
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose it. (The banner plays the jingle: then we don't.) One record:
        // the best score (the biggest fish is no longer kept, decision 0029).
        bool record = sb::submit_extra(sb::record_slot::FISHING_BEST, game.score(), sb::player_character());
        bool banner = sb::award_ornament(sb::GAME_FISHING, 0, game.score()) > 0;
        sb::show_top5_place();

        if(! banner)
        {
            sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13) so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, best, record_label;
        title.set(0, -71, game.king_landed() ? "King of the Pond!" : "3 casts done!", sb::text_color::BLUE,
                  sb::align::CENTER);

        bn::string<40> text("Score: ");
        text.append(sb::to_text(game.score()));
        result.set(0, -55, text, sb::text_color::DARK, sb::align::CENTER);
        detail.set(0, -39, game.detail(), sb::text_color::DARK, sb::align::CENTER);

        // The record: the best score.
        bn::string<48> best_text("Best score: ");
        bn::string<40> record_text = sb::fishing_best_text(false);
        best_text.append(record_text.empty() ? bn::string_view("---") : bn::string_view(record_text));
        best.set(0, -15, best_text, sb::text_color::RED, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 10, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        SB_SHOT("fishing_results");
        constexpr bn::string_view items[] = { "Fish again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }
}

// The best record on the map, the intro and the high score list (sb_games.h: game_info::best_text):
// "420 by Adam" (compact: "420  Adam"). Ice Fishing has no levels, so no level name.
bn::string<40> sb::fishing_best_text(bool compact)
{
    bn::string<40> text;
    int value = extra_score(record_slot::FISHING_BEST);

    if(value > 0)
    {
        text.append(to_text(value));
        text.append(compact ? "  " : " by ");
        text.append(extra_name(record_slot::FISHING_BEST));
    }

    return text;
}

void sb::fishing_run()
{
#ifdef SBT_FISH_PLAYER
    set_player_character(SBT_FISH_PLAYER);      // test builds: play as this character id (2 = Billy)
#endif

    {
        // On the heap (EWRAM): the game object doesn't belong on the small stack.
        bn::unique_ptr<fishing_game> game_ptr = bn::make_unique<fishing_game>();
        fishing_game& game = *game_ptr;
        fishing_controls controls(game);
        play_music(bn::music_items::fishing_song);

        if(bn::bg_palettes::fade_intensity() > 0)
        {
            fade_in();
        }

        game.set_hud_visible(false);

        if(game_intro_pages(GAME_FISHING, CONTROLS_PAGES, controls))
        {
            bool first = true;

            while(true)
            {
                if(! first)
                {
                    game.reset();
                }

                first = false;
                game.set_hud_visible(true);

                // Swallow the A press that started the run so it doesn't cast at once.
                update();
                sfx(bn::sound_items::sfx_go);
                bool quit = false;

                while(true)
                {
                    if(bn::keypad::start_pressed() && game.can_pause())
                    {
                        game.prepare_pause();
                        game.set_hud_visible(false);
                        bool leave = game_pause();
                        game.set_hud_visible(true);

                        if(leave)
                        {
                            quit = true;
                            break;
                        }
                    }

                    if(! game.frame())
                    {
                        break;
                    }

                    update();
                }

                if(quit)
                {
                    // Quit mid-run: the score so far still counts (decision 0090: it may have said "New high score!").
                    if(game.score() > 0)
                    {
                        game.set_hud_visible(false);
                        submit_extra(record_slot::FISHING_BEST, game.score(), player_character());

                        // ... and so does an ornament it already reached (as in Jingle Flap and Gingerbread Jump).
                        if(progress::tier_for_result(GAME_FISHING, 0, game.score()) > progress::earned_tier(GAME_FISHING))
                        {
                            award_ornament(GAME_FISHING, 0, game.score());
                        }

                        show_top5_place();
                    }

                    break;
                }

                game.log_run_end();
                SB_EV("fishing run end score ", game.score(), " fish ", game.catches(), " perfect ", game.perfects(),
                      " king ", game.king_landed() ? 1 : 0, " frames ", game.run_frames());
                game.set_hud_visible(false);

#ifdef SBT_FISH_BOT
                continue;       // the autopilot plays run after run
#else
                if(! show_results(game))
                {
                    break;
                }

                play_music(bn::music_items::fishing_song);
#endif
            }
        }

        set_controls_pages({}, nullptr);    // the pause menu forgets the pages before the game goes
        game.set_hud_visible(false);
        fade_out();
    }

    panel_clear();
}
