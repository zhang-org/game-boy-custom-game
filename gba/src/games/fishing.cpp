// Ice Fishing: depth and bait (docs/decisions/0008-game-redesigns.md, team F; stage 2 from Adam's playtest).
//
// One run, no timer and no levels. You have 6 bait, and EVERY cast uses one, whatever it brings up.
//   * Way down: A (or Down) drops the line through the hole in the ice. The hook sinks by itself through 5 zones,
//     each darker than the last (Shallows, Reeds, Rocks, Dark Water, Abyss). Left/Right steer, Down sinks faster,
//     A stops the hook so the fish there can bite (A or Down again sinks on), B reels the line back in.
//   * Obstacles: rows of drifting ice, reeds, rocks, sunken branches, old nets and tangles of lost line, with gaps
//     that get narrower deeper down; many rows drift or sway. Touching one snags the hook: that cast brings up
//     nothing. Obstacles are never alive (Adam's rule): fish are ONLY ever caught, nothing that swims snags.
//   * Junk (a tin can, an old boot) comes up on the hook for 0 points.
//   * Way up: only the timing bar. Press A when the marker is in the green. The green shrinks and the marker
//     speeds up with depth. A miss lets the fish slip down; the third miss and it gets away (0 points).
//   * So a cast brings up at most one fish: the deep fish are worth far more, but the way down is harder. Each
//     zone holds only a few fish (no new ones come). Old Frostjaw, the legendary fish (300), waits on the floor.
//   * The run ends when the 6th cast is over. Medals go by score at any level, like Jingle Flap (sb_progress.cpp
//     GOALS, kind SCORE, reported with level 0). Records (docs/decisions/0017-record-slots.md): the best score
//     (record_slot::FISHING_BEST) and the biggest single fish (record_slot::FISHING_BIGGEST, fishing_mode_record).
//
// World layout: the background (fishing_bg, a 256x1024 big map drawn by tools/art/make_fishing.py) is the whole
// pond, the surface scene on top. Positions in this file are "pond pixels": x is the screen x (Butano, -120..119),
// `py` is the background row (0 = top of the sky, 1023 = the bottom). A camera scrolls down with the hook;
// _cam_py is the background row at the top of the screen. Sprites on the pond use the camera (world y = py - 80);
// the HUD doesn't. Fish, obstacles and junk only have a sprite while they're near the screen.
//
// How to play: picture pages (sb_controls.h) acted out in the pond itself: the camera moves so the right part of
// the pond shows through the Miyoo's screen (fishing_controls, at the bottom of the namespace).
//
// Test builds: make USERFLAGS=-DFISHING_AUTOPILOT=<1..3> plays by itself (1 weak, 2 average, 3 strong; a bare
// -DFISHING_AUTOPILOT is 1), runs after runs without the results screen, and logs "fishing: run N end ..." per run.
// Dev ROM: while the hook sinks, R skips it down to the next zone (to reach the deep zones quickly).
#include "bn_bg_palettes.h"
#include "bn_camera_ptr.h"
#include "bn_color.h"
#include "bn_core.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_utility.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_item.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_sprites.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_unique_ptr.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_fishing_bg.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_fishing_bait.h"
#include "bn_sprite_items_fishing_bang.h"
#include "bn_sprite_items_fishing_bar.h"
#include "bn_sprite_items_fishing_bobber.h"
#include "bn_sprite_items_fishing_boot.h"
#include "bn_sprite_items_fishing_bubble.h"
#include "bn_sprite_items_fishing_bucket.h"
#include "bn_sprite_items_fishing_can.h"
#include "bn_sprite_items_fishing_carp.h"
#include "bn_sprite_items_fishing_dots.h"
#include "bn_sprite_items_fishing_gauge.h"
#include "bn_sprite_items_fishing_gauge_mark.h"
#include "bn_sprite_items_fishing_hook.h"
#include "bn_sprite_items_fishing_ice.h"
#include "bn_sprite_items_fishing_legend.h"
#include "bn_sprite_items_fishing_line.h"
#include "bn_sprite_items_fishing_log.h"
#include "bn_sprite_items_fishing_marker.h"
#include "bn_sprite_items_fishing_minnow.h"
#include "bn_sprite_items_fishing_net.h"
#include "bn_sprite_items_fishing_perch.h"
#include "bn_sprite_items_fishing_reed.h"
#include "bn_sprite_items_fishing_rock.h"
#include "bn_sprite_items_fishing_rod.h"
#include "bn_sprite_items_fishing_salmon.h"
#include "bn_sprite_items_fishing_smoke.h"
#include "bn_sprite_items_fishing_sparkle.h"
#include "bn_sprite_items_fishing_splash.h"
#include "bn_sprite_items_fishing_tangle.h"
#include "bn_sprite_items_fishing_trout.h"
#include "bn_sprite_items_fishing_zone.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_save.h"
#include "sb_text.h"
#include "sb_ui.h"

#if defined(FISHING_AUTOPILOT) && (FISHING_AUTOPILOT < 1 || FISHING_AUTOPILOT > 3)
    #error "FISHING_AUTOPILOT is 1 (weak), 2 (average) or 3 (strong)"
#endif

namespace
{
    // =========================================================================== tuning
    // (60 frames = 1 second; speeds in pixels per frame)

    constexpr int START_BAIT = 6;                   // one per cast, whatever the cast brings up

    // The way down
    constexpr bn::fixed SINK_SPEED = 1.2;           // the hook sinks by itself
    constexpr bn::fixed SINK_FAST = 3;              // ... with Down held
    constexpr bn::fixed STEER_SPEED = 1.5;          // Left/Right
    constexpr bn::fixed DROP_SPEED = 3;             // through the air, from the rod tip to the water
    constexpr int WAIT_MIN = 40;                    // frames after stopping before a fish comes over ...
    constexpr int WAIT_MAX = 110;                   // ... at most
    constexpr bn::fixed APPROACH_SPEED = 1.5;       // a fish swimming to the hook
    constexpr int BITE_FRAMES = 24;                 // the "!" shows this long, then the reel starts
    constexpr int SNAG_FRAMES = 60;                 // the hook shakes on a snag before it's reeled in

    // The way up (the timing bar: a marker sweeps over a 112 px track, press A in the green). A little easier than
    // at the checkpoint (Adam: the risk should be on the way down): a wider green, a slower marker, more slack.
    constexpr int TRACK_WIDTH = 112;
    constexpr int GREEN_SHALLOW = 52;               // px of green at the surface ...
    constexpr int GREEN_DEEP = 22;                  // ... and at the bottom
    constexpr bn::fixed MARKER_SHALLOW = 1.1;       // marker speed at the surface ...
    constexpr bn::fixed MARKER_DEEP = 2.6;          // ... and at the bottom
    constexpr int REEL_TOLERANCE = 3;               // px of slack either side of the green
    constexpr int MISSES_TO_ESCAPE = 3;             // the third miss and the fish gets away
    constexpr int SHOW_FRAMES = 80;                 // the "You caught..." box (A closes it after SHOW_SKIP)
    constexpr int SHOW_SKIP = 15;

    // =========================================================================== the pond
    // Pond pixels (see the top of the file). Keep in sync with tools/art/make_fishing.py.
    constexpr int ZONE_COUNT = 5;
    constexpr int ZONE_TOP[ZONE_COUNT + 1] = { 72, 264, 456, 648, 840, 1000 };    // [5] = the abyss floor
    constexpr int WATER_PY = 66;                    // the water surface in the hole
    constexpr int HOOK_FLOOR = 990;                 // the deepest the hook goes (on the floor)
    constexpr int LEGEND_REACH = 950;               // Old Frostjaw only bites a hook this deep (on the floor)
    constexpr int POND_HEIGHT = 1024;
    constexpr int CAM_MAX = POND_HEIGHT - 160;
    constexpr int CAM_LEAD = 56;                    // the camera keeps the hook this far below the top of the screen
    constexpr int HOLE_X = -55;                     // the hole in the ice (the rod tip is right above it)
    constexpr int FIELD_LEFT = -106;                // the hook and the fish stay between these x
    constexpr int FIELD_RIGHT = 90;                 // (the depth gauge is on the right)
    constexpr int WRAP_LEFT = -136;                 // drifting obstacles go round: out on one side, in on the other
    constexpr int WRAP_SPAN = 272;

    enum fish_kind { MINNOW, PERCH, TROUT, SALMON, CARP, LEGEND, KIND_COUNT };

    const char* const ZONE_NAMES[ZONE_COUNT] = { "Shallows", "Reeds", "Rocks", "Dark Water", "Abyss" };

    struct fish_type
    {
        const char* name;
        int points;
        const bn::sprite_item* item;
        int mouth;              // x of the mouth from the sprite centre (fish face right)
        bn::fixed speed;
        int reel_hits;          // green hits to land it
    };

    const fish_type FISH_TYPES[KIND_COUNT] = {
        { "Snow Minnow",  10,  &bn::sprite_items::fishing_minnow, 10, 0.5,  2 },
        { "Pine Perch",   20,  &bn::sprite_items::fishing_perch,  11, 0.45, 3 },
        { "Frost Trout",  35,  &bn::sprite_items::fishing_trout,  13, 0.6,  3 },
        { "Berry Salmon", 60,  &bn::sprite_items::fishing_salmon, 14, 0.7,  4 },
        { "Golden Carp",  100, &bn::sprite_items::fishing_carp,   13, 0.4,  5 },
        { "Old Frostjaw", 300, &bn::sprite_items::fishing_legend, 28, 0.35, 6 },
    };

    // Where the fish swim: each in a lane between two rows of obstacles (see ROWS), so a hook stopped next to a fish
    // is out of the way of the drifting rows. Old Frostjaw is added after these, on the floor.
    struct fish_spot
    {
        int zone;
        int kind;
        int py;
    };

    constexpr fish_spot FISH_SPOTS[] = {
        { 0, MINNOW, 140 }, { 0, MINNOW, 170 }, { 0, MINNOW, 236 },
        { 1, PERCH, 272 },  { 1, PERCH, 350 },  { 1, PERCH, 385 },
        { 2, TROUT, 512 },  { 2, TROUT, 558 },  { 2, TROUT, 606 },
        { 3, SALMON, 693 }, { 3, SALMON, 732 }, { 3, SALMON, 808 },
        { 4, CARP, 885 },   { 4, CARP, 914 },
    };
    constexpr int LEGEND_PY = 978;

    // Obstacles and junk. Hit boxes are half sizes around the sprite centre plus an offset. None of them is alive:
    // anything that swims is a fish, and fish are only ever caught.
    enum hazard_kind { HZ_ICE, HZ_REED, HZ_ROCK, HZ_LOG, HZ_NET, HZ_TANGLE, HZ_CAN, HZ_BOOT, HZ_COUNT };

    struct hazard_type
    {
        const char* name;
        const bn::sprite_item* item;
        int half_w, half_h, off_x, off_y;
        bool junk;
    };

    const hazard_type HAZARD_TYPES[HZ_COUNT] = {
        { "drifting ice", &bn::sprite_items::fishing_ice,    11, 4,  0, 0, false },
        { "reeds",        &bn::sprite_items::fishing_reed,    6, 27, 0, 3, false },
        { "rock",         &bn::sprite_items::fishing_rock,   11, 9,  0, 1, false },
        { "branch",       &bn::sprite_items::fishing_log,    13, 3,  0, 0, false },
        { "old net",      &bn::sprite_items::fishing_net,    13, 6,  0, 0, false },
        { "tangled line", &bn::sprite_items::fishing_tangle,  5, 5,  0, 0, false },
        { "tin can",      &bn::sprite_items::fishing_can,     5, 4,  0, 0, true  },
        { "old boot",     &bn::sprite_items::fishing_boot,    9, 5, -1, 1, true  },
    };

    // The rows of obstacles, top to bottom. A row is a line of one kind of obstacle across the pond with gaps
    // between them (random widths from gap_min to gap_max, new each run). STILL rows stay put, DRIFT rows go
    // round and round (speed px/frame, + right), SWAY rows swing from side to side (amp px, period frames).
    // Deeper = more rows, narrower gaps and more of them moving (Adam: "the way down is too easy").
    enum class motion { STILL, DRIFT, SWAY };

    struct row_def
    {
        int zone;
        int py;
        int kind;
        int gap_min, gap_max;
        motion move;
        bn::fixed speed;
        int amp;
        int period;
    };

    constexpr row_def ROWS[] = {
        // Shallows: drifting ice just under the hole (watch it before you drop the line), a drifting branch.
        { 0, 88,  HZ_ICE,    70, 100, motion::DRIFT, 0.55, 0, 0 },
        { 0, 108, HZ_ICE,    64, 90,  motion::DRIFT, -0.7, 0, 0 },
        { 0, 200, HZ_LOG,    56, 84,  motion::DRIFT, 0.45, 0, 0 },
        // Reeds: walls of reeds, a drifting branch between them.
        { 1, 306, HZ_REED,   34, 52,  motion::STILL, 0, 0, 0 },
        { 1, 366, HZ_LOG,    44, 66,  motion::DRIFT, -0.6, 0, 0 },
        { 1, 424, HZ_REED,   30, 44,  motion::STILL, 0, 0, 0 },
        // Rocks: boulders, a swaying branch, a drifting tangle of line.
        { 2, 486, HZ_ROCK,   28, 38,  motion::STILL, 0, 0, 0 },
        { 2, 534, HZ_LOG,    28, 38,  motion::SWAY,  0, 24, 180 },
        { 2, 582, HZ_ROCK,   25, 34,  motion::STILL, 0, 0, 0 },
        { 2, 630, HZ_TANGLE, 34, 50,  motion::DRIFT, 1.0, 0, 0 },
        // Dark Water: everything moves: drifting and swaying branches, nets and tangles.
        { 3, 674, HZ_LOG,    26, 34,  motion::DRIFT, -0.5, 0, 0 },
        { 3, 712, HZ_NET,    26, 34,  motion::SWAY,  0, 28, 150 },
        { 3, 752, HZ_TANGLE, 26, 40,  motion::DRIFT, -1.2, 0, 0 },
        { 3, 790, HZ_LOG,    23, 30,  motion::SWAY,  0, 20, 170 },
        { 3, 828, HZ_NET,    30, 40,  motion::DRIFT, 0.8, 0, 0 },
        // Abyss: rock spires with narrow gaps, a swaying net, fast tangles. Old Frostjaw is on the floor below.
        { 4, 866, HZ_ROCK,   22, 27,  motion::STILL, 0, 0, 0 },
        { 4, 898, HZ_NET,    23, 28,  motion::SWAY,  0, 32, 120 },
        { 4, 930, HZ_ROCK,   20, 25,  motion::STILL, 0, 0, 0 },
        { 4, 956, HZ_TANGLE, 24, 34,  motion::DRIFT, 1.5, 0, 0 },
    };
    constexpr int ROW_COUNT = int(sizeof(ROWS) / sizeof(ROWS[0]));

    // Junk lying in the lanes (x is random each run).
    struct junk_spot
    {
        int kind;
        int zone;
        int py;
    };

    constexpr junk_spot JUNK_SPOTS[] = {
        { HZ_CAN, 0, 222 }, { HZ_BOOT, 1, 386 }, { HZ_CAN, 2, 560 }, { HZ_BOOT, 3, 772 },
    };

    // Z orders: only a few values (Butano has 16 sprite sort layers in all).
    constexpr int Z_FRONT = -2;     // "!", sparkles, splash
    constexpr int Z_TACKLE = 0;     // hook, line, bobber
    constexpr int Z_FISH = 1;       // fish
    constexpr int Z_BACK = 2;       // obstacles, junk, smoke

    // =========================================================================== layout (screen and surface)
    constexpr int CHAR_X = -84;         // the player on the stool (pond pixels, at the surface)
    constexpr int CHAR_PY = 44;
    constexpr int ROD_X = -68;
    constexpr int ROD_PY = 42;
    constexpr int ROD_TIP_X[3] = { -55, -75, -55 };
    constexpr int ROD_TIP_PY[3] = { 30, 26, 38 };
    enum rod_frame { ROD_OUT = 0, ROD_RAISED, ROD_BENT };
    constexpr int HOOK_HANG = 18;       // the hook hangs this far below the rod tip out of the water
    constexpr int BUCKET_X = -106;
    constexpr int BUCKET_PY = 50;
    constexpr int SMOKE_X = 65;
    constexpr int SMOKE_PY = 24;
    constexpr int SMOKE_COUNT = 4;

    constexpr int BAR_X = -34;          // the reel bar's left edge (4 pieces of 32 px) and centre y (screen)
    constexpr int BAR_Y = -52;
    constexpr int TRACK_X0 = BAR_X + 8;
    constexpr int MAX_GREEN_PIECES = 7;

    constexpr int GAUGE_X = 114;        // the depth gauge (4 pieces of 8x32) on the right (screen)
    constexpr int GAUGE_TOP = -56;
    constexpr int GAUGE_H = 128;
    constexpr int MARK_X = 106;
    constexpr int DOTS_X = 100;
    constexpr int BAIT_X = 4;           // the bait icons, top middle (clear of the chimney smoke on the right)
    constexpr int BAIT_Y = -72;
    constexpr int HINT_Y_LOW = 70;      // the hint line at the bottom of the screen ...
    constexpr int HINT_Y_HIGH = -50;    // ... or under the score when the hook is low on the screen (on the floor)

    constexpr int TROPHY_X = -18;       // the catch box's fish (screen)
    constexpr int TROPHY_Y = -40;

    constexpr int LINE_PIECE = 16;      // fishing_line pieces are 16x16
    constexpr int MAX_LINE_PIECES = 13;
    constexpr int BUBBLE_COUNT = 3;
    constexpr int MAX_HAZARDS = 128;
    constexpr int MAX_FISH = 16;

    // Darker deeper: the fish and the obstacles fade towards this colour as the camera goes down.
    constexpr bn::color DEEP_COLOR(1, 3, 8);

    int zone_of(int py)
    {
        int zone = 0;

        for(int z = 1; z < ZONE_COUNT; ++z)
        {
            if(py >= ZONE_TOP[z])
            {
                zone = z;
            }
        }

        return zone;
    }

    // Gauge row (0 .. GAUGE_H - 1) of a pond row.
    int gauge_row(int py)
    {
        int row = (py - ZONE_TOP[0]) * GAUGE_H / (ZONE_TOP[ZONE_COUNT] - ZONE_TOP[0]);
        return bn::max(0, bn::min(GAUGE_H - 1, row));
    }

    // 0 at the surface .. 1 at the floor.
    bn::fixed depth_fraction(int py)
    {
        int d = bn::max(0, bn::min(HOOK_FLOOR - WATER_PY, py - WATER_PY));
        return bn::fixed(d) / (HOOK_FLOOR - WATER_PY);
    }

    // =========================================================================== state
    enum class phase { READY, DROP, SINK, WAIT, BITE, REEL, LAND, SHOW, SNAG, RETRIEVE, OVER };
    enum class fish_mode { SWIM, APPROACH, HOOKED, FLEE, CAUGHT };

    const char* phase_name(phase p)
    {
        switch(p)
        {
        case phase::READY: return "READY";
        case phase::DROP: return "DROP";
        case phase::SINK: return "SINK";
        case phase::WAIT: return "WAIT";
        case phase::BITE: return "BITE";
        case phase::REEL: return "REEL";
        case phase::LAND: return "LAND";
        case phase::SHOW: return "SHOW";
        case phase::SNAG: return "SNAG";
        case phase::RETRIEVE: return "RETRIEVE";
        default: return "OVER";
        }
    }

    struct fish
    {
        int kind = MINNOW;
        int zone = 0;
        bn::fixed x;
        bn::fixed py;
        int home_py = 0;
        int dir = 1;
        fish_mode mode = fish_mode::SWIM;
        int timer = 0;
        int anim = 0;
        int shown_frame = -1;
        bn::optional<bn::sprite_ptr> sprite;
    };

    struct hazard
    {
        int kind = HZ_ROCK;
        int zone = 0;
        int row = -1;           // index in ROWS (-1 for junk)
        bn::fixed x;            // now (moving rows: from home_x and the run's frame, see x_at())
        int py = 0;
        int home_x = 0;
        int variant = 0;        // which picture, for the ones with two (ice, rocks)
        bool gone = false;      // junk that was fished out
        int shown_frame = -1;
        bn::optional<bn::sprite_ptr> sprite;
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
        bool left = false, right = false, down = false;     // held
        bool a = false, b = false, r = false;               // pressed
    };

    // Where hazard h is at frame t of the run (moving rows move as one, so their gaps keep their size).
    bn::fixed x_at(const hazard& h, int t)
    {
        if(h.row < 0)
        {
            return h.home_x;
        }

        const row_def& r = ROWS[h.row];

        switch(r.move)
        {
        case motion::DRIFT:
        {
            bn::fixed pos = bn::fixed(h.home_x - WRAP_LEFT) + r.speed * t;
            pos -= WRAP_SPAN * (pos / WRAP_SPAN).floor_integer();
            return pos + WRAP_LEFT;
        }

        case motion::SWAY:
        {
            int angle = (t % r.period) * 360 / r.period;
            return h.home_x + bn::degrees_lut_sin(angle) * r.amp;
        }

        default:
            return h.home_x;
        }
    }

#ifdef FISHING_AUTOPILOT
    struct bot_skill
    {
        int look_ahead;     // px below the bait it looks for obstacles
        int margin;         // px it keeps clear of an obstacle's edge
        int jitter;         // timing error on the bar, in tenths of a frame either way
        bool use_down;      // sinks fast when the way is clear
        int lapse;          // chance per 1000 frames of looking away for a moment (no steering)
        bool predicts;      // works out where moving obstacles will be when the hook gets there
        int zone_min, zone_max;     // where it fishes (the strong one goes for Old Frostjaw first)
    };

    constexpr bot_skill BOT_SKILLS[3] = {
        { 14, 1, 75, false, 30, false, 0, 2 },  // 1 weak
        { 34, 3, 40, true,  8,  true,  1, 3 },  // 2 average
        { 56, 4, 16, true,  0,  true,  3, 4 },  // 3 strong
    };

    constexpr const bot_skill& BOT = BOT_SKILLS[FISHING_AUTOPILOT - 1];
#endif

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
            _marker(bn::sprite_items::fishing_marker.create_sprite(0, BAR_Y)),
            _splash(bn::sprite_items::fishing_splash.create_sprite(0, 0)),
            _sparkle(bn::sprite_items::fishing_sparkle.create_sprite(0, 0)),
            _trophy(bn::sprite_items::fishing_minnow.create_sprite(TROPHY_X, TROPHY_Y)),
            _bucket(bn::sprite_items::fishing_bucket.create_sprite(BUCKET_X, BUCKET_PY - 80, 0)),
            _mark(bn::sprite_items::fishing_gauge_mark.create_sprite(MARK_X, GAUGE_TOP))
        {
            _bg.set_priority(3);
            _bg.set_camera(_camera);

            // The palettes that darken with depth (the fish; the obstacles a little), held so the fade stays while
            // no sprite uses them.
            _dark_palettes.push_back(bn::sprite_items::fishing_minnow.palette_item().create_palette());
            _dark_palettes.push_back(bn::sprite_items::fishing_perch.palette_item().create_palette());
            _dark_palettes.push_back(bn::sprite_items::fishing_rock.palette_item().create_palette());

            _player.set_camera(_camera);
            _rod.set_camera(_camera);
            _bobber.set_camera(_camera);
            _hook.set_camera(_camera);
            _bang.set_camera(_camera);
            _splash.set_camera(_camera);
            _bucket.set_camera(_camera);

            _player.set_bg_priority(2);
            _player.set_z_order(Z_FISH);
            _rod.set_bg_priority(2);
            _rod.set_z_order(Z_TACKLE);
            setup(_bobber, 2, Z_TACKLE);
            setup(_hook, 2, Z_TACKLE);
            setup(_bang, 2, Z_FRONT);
            setup(_splash, 2, Z_FRONT);
            setup(_sparkle, 2, Z_FRONT);
            _bucket.set_bg_priority(2);
            _bucket.set_z_order(Z_TACKLE);
            setup(_marker, 1, Z_FRONT);
            _trophy.set_bg_priority(0);
            _trophy.set_visible(false);
            _mark.set_bg_priority(1);
            _mark.set_z_order(Z_FRONT);

            for(int i = 0; i < SMOKE_COUNT; ++i)
            {
                bn::sprite_ptr sprite = bn::sprite_items::fishing_smoke.create_sprite(SMOKE_X, SMOKE_PY - 80);
                sprite.set_camera(_camera);
                sprite.set_bg_priority(3);
                sprite.set_z_order(Z_BACK);
                sprite.set_visible(false);
                _smoke.push_back({ sprite, SMOKE_X, SMOKE_PY, -i * 30 });
            }

            create_line();
            create_bar();

            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_gauge.create_sprite(GAUGE_X, GAUGE_TOP + 16 + i * 32,
                                                                                    i);
                piece.set_bg_priority(1);
                piece.set_z_order(Z_TACKLE);
                _gauge.push_back(piece);
            }

            for(int z = 0; z < ZONE_COUNT; ++z)
            {
                int middle = (gauge_row(ZONE_TOP[z]) + gauge_row(ZONE_TOP[z + 1])) / 2;
                bn::sprite_ptr dots = bn::sprite_items::fishing_dots.create_sprite(DOTS_X, GAUGE_TOP + middle, 0);
                dots.set_bg_priority(1);
                dots.set_z_order(Z_TACKLE);
                _dots.push_back(dots);
            }

            for(int i = 0; i < START_BAIT; ++i)
            {
                bn::sprite_ptr bait = bn::sprite_items::fishing_bait.create_sprite(BAIT_X + i * 9, BAIT_Y, 0);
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

            reset();
        }

        // A new run (also "Fish again").
        void reset()
        {
            ++_run;
            _score = 0;
            _bait = START_BAIT;
            _casts = 0;
            _catches = 0;
            _best_kind = -1;
            _deepest_zone = 0;
            _legend_landed = false;
            _snags = 0;
            _escapes = 0;
            _junk = 0;
            _empty = 0;
            _run_frames = 0;
#ifdef FISHING_AUTOPILOT
            _cpu_peak = 0;
#endif
#ifdef SB_DEV
            _sprite_peak = 0;
#endif
            _shown_score = -1;
            _shown_depth = -1;
            _shown_bait = -1;
            _hint_text = "";
            _hint_timer = 0;
            _banner_timer = 0;
            _banner_label.clear();
            _active = -1;
            _carried = -1;
            _cam_py = 0;
            _cam_fixed = 0;
            _fade_step = -1;
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_SIDE_SIT);
            _rod.set_visible(true);
            _trophy.set_visible(false);
            _trophy_sparkle = false;
            _bucket.set_tiles(bn::sprite_items::fishing_bucket.tiles_item(), 0);
            sb::panel_clear();
            _title_label.clear();
            _points_label.clear();
            place_fish();
            place_hazards();

            for(int i = 0; i < BUBBLE_COUNT; ++i)
            {
                _bubble_py[i] = -1;
                _bubbles[i].set_visible(false);
            }

            enter(phase::READY);
            update_camera(true);
            update_hud();
            draw();
            BN_LOG("fishing: run ", _run, " start");
        }

        // Plays one frame. Returns false when the run is over.
        bool frame()
        {
            restore_after_pages();
#ifdef FISHING_AUTOPILOT
            if(_run_frames > 2)
            {
                _cpu_peak = bn::max(_cpu_peak, bn::core::last_cpu_usage());
            }
#endif
            ++_t;
            ++_run_frames;
#ifdef SB_DEV
            _sprite_peak = bn::max(_sprite_peak, bn::sprites::used_items_count());
#endif
            _in = read_controls();
            update_phase();
            move_fish();
            show_world();
            update_bubbles();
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

        // Start was pressed: clears what would show through or around the pause box (the catch box ends as if A
        // closed it, the points are already counted; the reel bar is wider than the pause box).
        void prepare_pause()
        {
            restore_after_pages();

            if(_phase == phase::SHOW)
            {
                end_show();
                draw();
            }

            set_bar_visible(false);
        }

        // Hides the HUD while the intro, pause and results boxes are up.
        void set_hud_visible(bool visible)
        {
            _hud_visible = visible;
            _score_label.set_visible(visible);
            _hint_label.set_visible(visible);
            _banner_label.set_visible(visible);

            for(bn::sprite_ptr& s : _gauge)
            {
                s.set_visible(visible);
            }

            for(bn::sprite_ptr& s : _dots)
            {
                s.set_visible(visible);
            }

            for(bn::sprite_ptr& s : _bait_icons)
            {
                s.set_visible(visible);
            }

            _mark.set_visible(visible);

            if(! visible)
            {
                set_bar_visible(false);
            }
        }

        int score() const { return _score; }
        int best_kind() const { return _best_kind; }        // the biggest fish this run (-1: none)
        int catches() const { return _catches; }
        bool legend_landed() const { return _legend_landed; }
        int deepest_zone() const { return _deepest_zone; }
        int run_frames() const { return _run_frames; }
        int lost() const { return _snags + _escapes; }
        int junk() const { return _junk; }
        int empty() const { return _empty; }

        bn::string<40> detail() const
        {
            bn::string<40> text;

            if(_catches == 0)
            {
                text = "No fish this time!";
            }
            else
            {
                text.append("Caught ");
                text.append(sb::to_text(_catches));
                text.append("! Top fish: ");
                text.append(FISH_TYPES[_best_kind].name);
            }

            return text;
        }

        void log_run_end() const
        {
            BN_LOG("fishing: run ", _run, " end score ", _score, " fish ", _catches, " casts ", _casts, " legend ",
                   _legend_landed ? 1 : 0, " frames ", _run_frames, " deepest ", _deepest_zone, " snags ", _snags,
                   " escapes ", _escapes, " junk ", _junk, " empty ", _empty);
#ifdef FISHING_AUTOPILOT
            BN_LOG("fishing: run ", _run, " cpu peak ", _cpu_peak);
#endif
#ifdef SB_DEV
            BN_LOG("fishing: run ", _run, " sprites peak ", _sprite_peak, "/128");
#endif
        }

        // ------------------------------------------------------------------ the how-to pages (fishing_controls)
        // The pages act the game out in the pond itself: the camera moves so the right part shows through the
        // Miyoo's screen, and a few sprites of their own play the scene. Everything of the game is put away first
        // (the on-demand sprites and the line are freed: the pages need the room, see "sprite budget" in the PR).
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
        bn::sprite_ptr _marker;
        bn::sprite_ptr _splash;
        bn::sprite_ptr _sparkle;
        bn::sprite_ptr _trophy;
        bn::sprite_ptr _bucket;
        bn::sprite_ptr _mark;
        bn::vector<bn::sprite_palette_ptr, 3> _dark_palettes;     // fish A, fish B, obstacles
        bn::vector<smoke_puff, SMOKE_COUNT> _smoke;
        bn::vector<bn::sprite_ptr, MAX_LINE_PIECES> _line;
        bn::vector<bn::sprite_ptr, 4> _bar;
        bn::vector<bn::sprite_ptr, MAX_GREEN_PIECES> _green;
        bn::vector<bn::sprite_ptr, 4> _gauge;
        bn::vector<bn::sprite_ptr, ZONE_COUNT> _dots;
        bn::vector<bn::sprite_ptr, START_BAIT> _bait_icons;
        bn::vector<bn::sprite_ptr, BUBBLE_COUNT> _bubbles;
        int _bubble_x[BUBBLE_COUNT] = {};
        bn::fixed _bubble_py[BUBBLE_COUNT];
        bn::vector<fish, MAX_FISH> _fish;
        bn::vector<hazard, MAX_HAZARDS> _hazards;
        sb::label _score_label, _hint_label, _banner_label, _title_label, _points_label;

        controls _in;
        phase _phase = phase::READY;
        int _phase_t = 0;
        int _t = 0;
        int _run = 0;
        int _run_frames = 0;
        bool _hud_visible = true;

        // The run
        int _score = 0;
        int _bait = START_BAIT;
        int _casts = 0;
        int _catches = 0;
        int _best_kind = -1;
        int _deepest_zone = 0;
        bool _legend_landed = false;
        int _snags = 0, _escapes = 0, _junk = 0, _empty = 0;

        // The hook: _hook_x, _hook_py = the end of the line (the hook's eye); the bait hangs 4 px lower.
        int _rod_frame = ROD_OUT;
        bn::fixed _hook_x = HOLE_X;
        bn::fixed _hook_py;
        bool _hook_wet = false;
        int _dive_zone = -1;        // deepest zone reached on this dive (for the zone banner)
        int _wait_timer = 0;
        int _active = -1;           // the fish coming for the hook / on the line
        int _carried = -1;          // the junk on the hook (hazard index)
        int _splash_t = -1;

        // The reel
        int _reel_start_py = 0;
        int _reel_target_py = 0;
        int _hits = 0;
        int _misses = 0;
        bn::fixed _marker_pos;
        int _marker_dir = 1;
        bn::fixed _marker_speed = 1;
        int _green_pos = 0;
        int _green_w = 32;
        bn::fixed _rise_speed;

        // Camera and look
        int _cam_py = 0;
        bn::fixed _cam_fixed;
        int _fade_step = -1;

        // Text
        const char* _hint_text = "";
        int _hint_timer = 0;
        bn::string<32> _shown_hint;
        int _shown_hint_y = 0;
        int _shown_score = -1;
        int _shown_depth = -1;
        int _shown_bait = -1;
        int _banner_timer = 0;
        bool _trophy_sparkle = false;
#ifdef SB_DEV
        int _sprite_peak = 0;           // the most sprites in a frame of this run (logged at the end)
#endif

        // The how-to pages' own sprites (pages_open() .. pages_close()).
        bool _hud_before_pages = false;
        // pages_close() leaves the line, the reel bar, the HUD text and the fish and obstacles for the next frame():
        // when it runs, the shared pages code still holds its page's text sprites (and may open the pages again
        // for the ornament card), and deep in the pond those plus the world went over the 128 sprites.
        bool _restore_pending = false;

        void restore_after_pages()
        {
            if(! _restore_pending)
            {
                return;
            }

            _restore_pending = false;
            create_line();
            create_bar();
            _shown_score = -1;
            _shown_hint = "-";      // (no hint is ever "-": the hint label is made again)
            update_hud_text();
            show_world();
            draw();
        }
        bn::optional<bn::sprite_ptr> _p_hook, _p_bang, _p_fish, _p_big, _p_sparkle, _p_junk, _p_marker;
        bn::vector<bn::sprite_ptr, 3> _p_obstacles;
        bn::vector<bn::sprite_ptr, 4> _p_line;
        bn::vector<bn::sprite_ptr, 4> _p_bar;
        sb::label _p_text;
        const char* _p_text_shown = nullptr;

#ifdef FISHING_AUTOPILOT
        // The autopilot's plan for this cast.
        int _bot_target_zone = 0;
        int _bot_stop_py = 0;
        int _bot_target_x = 0;
        int _bot_press_at = 0;          // the marker position it presses at
        int _bot_planned = -1;
        int _bot_lapse = 0;
        int _bot_delay = 0;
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

        // The reel bar's pieces (freed while the how-to pages are open).
        void create_bar()
        {
            for(int i = _bar.size(); i < 4; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_bar.create_sprite(
                        BAR_X + 16 + i * 32, BAR_Y, i == 0 ? 0 : i == 3 ? 2 : 1);
                setup(piece, 1, Z_TACKLE);
                _bar.push_back(piece);
            }

            for(int i = _green.size(); i < MAX_GREEN_PIECES; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_zone.create_sprite(0, BAR_Y);
                setup(piece, 1, Z_FISH - 2);
                _green.push_back(piece);
            }
        }

        // ------------------------------------------------------------------ setting up a run
        void place_fish()
        {
            _fish.clear();

            for(const fish_spot& spot : FISH_SPOTS)
            {
                BN_ASSERT(! _fish.full(), "fishing: too many fish");
                fish& f = _fish.emplace_back();
                f.kind = spot.kind;
                f.zone = spot.zone;
                f.home_py = spot.py;
                f.py = f.home_py;
                f.x = sb::rand_range(FIELD_LEFT + 10, FIELD_RIGHT - 10);
                f.dir = sb::rand_range(0, 1) ? 1 : -1;
                f.anim = sb::rand_range(0, 63);
            }

            BN_ASSERT(! _fish.full(), "fishing: too many fish");
            fish& legend = _fish.emplace_back();     // always the last one
            legend.kind = LEGEND;
            legend.zone = ZONE_COUNT - 1;
            legend.home_py = LEGEND_PY;
            legend.py = legend.home_py;
            legend.x = sb::rand_range(-60, 40);
            legend.dir = 1;
        }

        void add_hazard(int kind, int zone, int row, int x, int py, int variant)
        {
            BN_ASSERT(! _hazards.full(), "fishing: too many hazards");
            hazard& h = _hazards.emplace_back();
            h.kind = kind;
            h.zone = zone;
            h.row = row;
            h.home_x = x;
            h.x = x;
            h.py = py;
            h.variant = variant;
        }

        // One row of obstacles: pieces with random gaps. A drifting row is spread round its whole loop (so the
        // gap after the last piece is a real gap too); the others cover the pond plus their swing.
        void add_row(int row)
        {
            const row_def& r = ROWS[row];
            const hazard_type& type = HAZARD_TYPES[r.kind];
            int w = type.half_w * 2;
            int variants = r.kind == HZ_ICE || r.kind == HZ_ROCK ? 2 : 1;

            if(r.move == motion::DRIFT)
            {
                int n = bn::max(1, WRAP_SPAN / (w + (r.gap_min + r.gap_max) / 2));
                int spare = WRAP_SPAN - n * (w + r.gap_min);
                int x = WRAP_LEFT + sb::rand_range(0, WRAP_SPAN - 1);

                for(int i = 0; i < n; ++i)
                {
                    int cx = x + type.half_w;

                    while(cx >= WRAP_LEFT + WRAP_SPAN)
                    {
                        cx -= WRAP_SPAN;
                    }

                    add_hazard(r.kind, r.zone, row, cx, r.py, r.kind == HZ_ICE ? 0 : sb::rand_range(0, variants - 1));
                    int extra = i == n - 1 ? 0 : sb::rand_range(0, bn::min(spare, r.gap_max - r.gap_min));
                    spare -= extra;
                    x += w + r.gap_min + extra;
                }
            }
            else
            {
                int left = FIELD_LEFT - r.amp - w;
                int right = FIELD_RIGHT + r.amp + w;
                int x = left - sb::rand_range(0, w);

                while(x <= right)
                {
                    add_hazard(r.kind, r.zone, row, x + type.half_w, r.py, sb::rand_range(0, variants - 1));
                    x += w + sb::rand_range(r.gap_min, r.gap_max);
                }
            }
        }

        void place_hazards()
        {
            _hazards.clear();

            for(int row = 0; row < ROW_COUNT; ++row)
            {
                add_row(row);
            }

            for(const junk_spot& spot : JUNK_SPOTS)
            {
                add_hazard(spot.kind, spot.zone, -1, sb::rand_range(FIELD_LEFT + 14, FIELD_RIGHT - 12), spot.py, 0);
            }

            BN_LOG("fishing: ", _hazards.size(), " obstacles and junk");
        }

        // ------------------------------------------------------------------ input
        controls read_controls()
        {
#ifdef FISHING_AUTOPILOT
            return bot_controls();
#else
            controls c;
            c.left = bn::keypad::left_held();
            c.right = bn::keypad::right_held();
            c.down = bn::keypad::down_held();
            c.a = bn::keypad::a_pressed();
            c.b = bn::keypad::b_pressed();
            c.r = bn::keypad::r_pressed();
            return c;
#endif
        }

        // ------------------------------------------------------------------ helpers
        int hook_py() const { return _hook_py.integer(); }
        int bait_py() const { return _hook_py.integer() + 4; }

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

        int fish_left_in_zone(int zone) const
        {
            int n = 0;

            for(const fish& f : _fish)
            {
                if(f.zone == zone && f.mode != fish_mode::CAUGHT)
                {
                    ++n;
                }
            }

            return n;
        }

        // The fish that could come for a hook waiting at the bait's depth now (Old Frostjaw never leaves the
        // floor, so above it he doesn't count).
        bool can_bite(const fish& f, int zone) const
        {
            return f.zone == zone && f.mode == fish_mode::SWIM && (f.kind != LEGEND || bait_py() >= LEGEND_REACH);
        }

        int biters_here(int zone) const
        {
            int n = 0;

            for(const fish& f : _fish)
            {
                n += can_bite(f, zone);
            }

            return n;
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

            switch(p)
            {
            case phase::READY:
                _rod_frame = ROD_OUT;
                _hook_x = HOLE_X;
                _hook_py = tip_py() + HOOK_HANG;
                _hook_wet = false;
                _dive_zone = -1;
                _active = -1;
                _carried = -1;
#ifdef FISHING_AUTOPILOT
                bot_plan_cast();
#endif
                break;

            case phase::WAIT:
                _wait_timer = sb::rand_range(WAIT_MIN, WAIT_MAX);
                break;

            case phase::RETRIEVE:
            case phase::LAND:
                _rise_speed = 2;
                break;

            default:
                break;
            }
        }

        // ------------------------------------------------------------------ phases
        void update_phase()
        {
            ++_phase_t;

            if(bn::keypad::start_pressed())
            {
                return;     // the caller pauses
            }

            switch(_phase)
            {
            case phase::READY:
                if(_hint_timer == 0)
                {
                    _hint_text = _bait == 1 ? "Last bait! A: drop the line" : "A: drop the line";
                }

                if(_in.a || _in.down)
                {
                    cast();
                }
                break;

            case phase::DROP:
                _hook_py += DROP_SPEED;

                if(_hook_py >= WATER_PY)
                {
                    _hook_wet = true;
                    _splash_t = 0;
                    sb::sfx(bn::sound_items::sfx_splash);
                    enter(phase::SINK);
                }
                break;

            case phase::SINK:
                update_sink();
                break;

            case phase::WAIT:
                update_wait();
                break;

            case phase::BITE:
                if(_phase_t >= BITE_FRAMES)
                {
                    start_reel();
                }
                break;

            case phase::REEL:
                update_reel();
                break;

            case phase::LAND:
            case phase::RETRIEVE:
                update_rise();
                break;

            case phase::SHOW:
                if((_phase_t > SHOW_SKIP && _in.a) || _phase_t >= SHOW_FRAMES)
                {
                    end_show();
                }
                break;

            case phase::SNAG:
                if(_phase_t >= SNAG_FRAMES)
                {
                    enter(phase::RETRIEVE);
                }
                break;

            default:
                break;
            }
        }

        // Every cast uses a bait (Adam, stage 2: whatever comes up, a fish, junk, a snag or nothing).
        void cast()
        {
            --_bait;
            ++_casts;
            sb::sfx(bn::sound_items::sfx_cast);
            _hint_text = "";
            _hint_timer = 0;
            BN_LOG("fishing: cast ", _casts, " bait left ", _bait);
            SB_EV("fishing cast ", _casts, " bait ", _bait);
            enter(phase::DROP);
        }

        // The cast is over (the hook is back up): the next one, or the end of the run with the last bait.
        void end_cast()
        {
            enter(_bait > 0 ? phase::READY : phase::OVER);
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

        void update_sink()
        {
            steer();
            _hook_py += _in.down ? SINK_FAST : SINK_SPEED;

#ifdef SB_DEV
            // Dev ROM: R skips down to the next zone (into its first fish lane, clear of the obstacles).
            if(_in.r)
            {
                int z = zone_of(bait_py());
                int target = HOOK_FLOOR;

                for(const fish_spot& spot : FISH_SPOTS)
                {
                    if(spot.zone == z + 1)
                    {
                        target = spot.py - 9;
                        break;
                    }
                }

                _hook_py = target;
                SB_EV("fishing dev skip to py ", hook_py());
                clamp_hook_x();
            }
#endif

            if(_hook_py >= HOOK_FLOOR)
            {
                _hook_py = HOOK_FLOOR;
            }

            note_zone();

            if(check_hazards())
            {
                return;
            }

            if(_in.b)
            {
                reel_in_empty();
            }
            else if(_in.a || _hook_py >= HOOK_FLOOR)
            {
                enter(phase::WAIT);
            }
            else if(_hint_timer == 0)
            {
                _hint_text = "A: stop  < > steer  _ faster";
            }
        }

        // The zone banner the first time the hook gets into a zone on a dive, and the deepest zone of the run.
        void note_zone()
        {
            int z = zone_of(bait_py());

            if(z <= _dive_zone)
            {
                return;
            }

            _dive_zone = z;
            _deepest_zone = bn::max(_deepest_zone, z);
            bn::string<32> text(ZONE_NAMES[z]);
            int left = fish_left_in_zone(z);

            if(left == 0)
            {
                text.append(": no fish left");
            }
            else
            {
                text.append(" (");
                text.append(sb::to_text(left));
                text.append(" fish)");
            }

            _banner_label.set(0, -30, text, sb::text_color::WHITE, sb::align::CENTER);
            _banner_label.set_visible(_hud_visible);
            _banner_timer = 80;
            SB_EV("fishing zone ", z, " ", ZONE_NAMES[z], " fish ", left);
#ifdef SB_DEV
            if(z > 0)
            {
                SB_SHOT(z == 1 ? "fishing_zone1" : z == 2 ? "fishing_zone2" : z == 3 ? "fishing_zone3" :
                        "fishing_zone4");
            }
#endif
        }

        void update_wait()
        {
            steer();

            if(check_hazards())
            {
                return;
            }

            fish* f = _active >= 0 ? &_fish[_active] : nullptr;

            if(_in.b)
            {
                if(f)
                {
                    f->mode = fish_mode::SWIM;
                }

                reel_in_empty();
                return;
            }

            if((_in.a || _in.down) && _hook_py < HOOK_FLOOR)
            {
                // Sink on: a fish on its way loses interest.
                if(f)
                {
                    f->mode = fish_mode::SWIM;
                }

                _active = -1;
                enter(phase::SINK);
                return;
            }

            int zone = zone_of(bait_py());

            if(! f)
            {
                if(biters_here(zone) == 0)
                {
                    // Nothing can bite here: say why, and what to do (the checkpoint waited for ever in the Abyss).
                    // A fish that got away (fleeing) comes back, so it still counts as there.
                    if(_hint_timer == 0)
                    {
                        bool legend_below = zone == ZONE_COUNT - 1 && _fish.back().mode != fish_mode::CAUGHT &&
                                            bait_py() < LEGEND_REACH;
                        int coming_back = 0;

                        for(const fish& other : _fish)
                        {
                            coming_back += other.zone == zone && other.mode == fish_mode::FLEE &&
                                           (other.kind != LEGEND || bait_py() >= LEGEND_REACH);
                        }

                        if(coming_back)
                        {
                            _hint_text = "Waiting for a bite...";
                        }
                        else if(legend_below)
                        {
                            _hint_text = "Old Frostjaw is on the floor!";
                        }
                        else if(zone < ZONE_COUNT - 1)
                        {
                            _hint_text = "No fish left here! Go deeper";
                        }
                        else
                        {
                            _hint_text = "No fish left! B: reel in";
                        }
                    }
                }
                else
                {
                    if(_hint_timer == 0)
                    {
                        _hint_text = "Waiting for a bite...";
                    }

                    if(--_wait_timer <= 0)
                    {
                        choose_fish(zone);
                    }
                }

                return;
            }

            // The fish swims to the hook (move_fish); when its mouth is there, it bites.
            bn::fixed dx = mouth_x(*f) - f->x;
            bn::fixed dy = mouth_py() - f->py;

            if(bn::abs(dx) <= 1 && bn::abs(dy) <= 1)
            {
                f->mode = fish_mode::HOOKED;
                sb::sfx(bn::sound_items::sfx_bite);
                BN_LOG("fishing: bite ", FISH_TYPES[f->kind].name, " py ", hook_py());
                _hint_text = "Fish on!";
                _hint_timer = 0;
                enter(phase::BITE);
            }
        }

        void choose_fish(int zone)
        {
            int best = -1;
            int best_score = 0;

            for(int i = 0; i < _fish.size(); ++i)
            {
                const fish& f = _fish[i];

                if(! can_bite(f, zone))
                {
                    continue;
                }

                int d = bn::abs(f.py - bait_py()).integer() * 2 + bn::abs(f.x - _hook_x).integer() +
                        sb::rand_range(0, 20);

                if(f.kind == LEGEND)
                {
                    d -= 400;       // on the floor he comes first
                }

                if(best < 0 || d < best_score)
                {
                    best = i;
                    best_score = d;
                }
            }

            if(best < 0)
            {
                _wait_timer = 20;
                return;
            }

            _fish[best].mode = fish_mode::APPROACH;
            _active = best;
            BN_LOG("fishing: ", FISH_TYPES[_fish[best].kind].name, " comes over");
        }

        bn::fixed mouth_x(const fish& f) const
        {
            return _hook_x + 1 - f.dir * (FISH_TYPES[f.kind].mouth + 1);
        }

        bn::fixed mouth_py() const
        {
            return _hook_py + 5;
        }

        // True if the bait at (bx, by) touches hazard h.
        static bool touches(const hazard& h, bn::fixed hx, int bx, int by)
        {
            const hazard_type& type = HAZARD_TYPES[h.kind];
            int cx = hx.integer() + type.off_x;
            int cy = h.py + type.off_y;
            return bn::abs(cx - bx) <= type.half_w + 1 && bn::abs(cy - by) <= type.half_h + 1;
        }

        // Checks the hook against the obstacles and junk. Returns true if it hit one.
        bool check_hazards()
        {
            int bx = _hook_x.integer();
            int by = bait_py();

            for(int i = 0; i < _hazards.size(); ++i)
            {
                hazard& h = _hazards[i];

                if(h.gone || bn::abs(h.py - by) > 40)
                {
                    continue;
                }

                h.x = x_at(h, _run_frames);

                if(touches(h, h.x, bx, by))
                {
                    if(_active >= 0)
                    {
                        _fish[_active].mode = fish_mode::SWIM;
                        _active = -1;
                    }

                    if(HAZARD_TYPES[h.kind].junk)
                    {
                        hook_junk(i);
                    }
                    else
                    {
                        snag(h);
                    }

                    return true;
                }
            }

            return false;
        }

        void snag(const hazard& h)
        {
            const hazard_type& type = HAZARD_TYPES[h.kind];
            ++_snags;
            BN_LOG("fishing: snagged on ", type.name, " py ", hook_py(), " bait ", _bait);
            SB_EV("fishing snag ", type.name, " zone ", zone_of(bait_py()), " bait ", _bait);
            sb::sfx(bn::sound_items::sfx_crash);
            hint("Snagged! Nothing this time", 120);
            enter(phase::SNAG);
        }

        void hook_junk(int index)
        {
            hazard& h = _hazards[index];
            _carried = index;
            ++_junk;
            BN_LOG("fishing: hooked junk ", HAZARD_TYPES[h.kind].name, " py ", hook_py());
            SB_EV("fishing junk ", HAZARD_TYPES[h.kind].name);
            sb::sfx(bn::sound_items::sfx_bump);
            hint(h.kind == HZ_BOOT ? "An old boot..." : "A tin can...", 90);
            enter(phase::RETRIEVE);
        }

        void reel_in_empty()
        {
            ++_empty;
            BN_LOG("fishing: reel in empty from py ", hook_py());
            _hint_text = "";
            _hint_timer = 0;
            enter(phase::RETRIEVE);
        }

        void start_reel()
        {
            _reel_start_py = hook_py();
            _reel_target_py = _reel_start_py;
            _hits = 0;
            _misses = 0;
            _marker_pos = 0;
            _marker_dir = 1;
            _rod_frame = ROD_BENT;
            new_green();
            enter(phase::REEL);
            _hint_text = "";
        }

        int reel_hits_needed() const
        {
            return FISH_TYPES[_fish[_active].kind].reel_hits;
        }

        // The green (and the marker speed) for the next hit: smaller and faster the deeper the hook is.
        void new_green()
        {
            bn::fixed d = depth_fraction(hook_py());
            bool legend = _fish[_active].kind == LEGEND;
            _green_w = GREEN_SHALLOW - ((GREEN_SHALLOW - GREEN_DEEP) * d).round_integer() - (legend ? 2 : 0);
            _marker_speed = MARKER_SHALLOW + (MARKER_DEEP - MARKER_SHALLOW) * d + (legend ? bn::fixed(0.2) : 0);
            int marker = _marker_pos.integer();

            // A spot that isn't right under the marker, so every hit is a fresh aim.
            for(int tries = 0; tries < 8; ++tries)
            {
                _green_pos = sb::rand_range(4, TRACK_WIDTH - _green_w - 4);

                if(marker < _green_pos - 12 || marker > _green_pos + _green_w + 12)
                {
                    break;
                }
            }
        }

        void update_reel()
        {
            fish& f = _fish[_active];
            _hint_text = _misses ? "Careful! A in the green!" : "Press A in the green!";

            _marker_pos += _marker_speed * _marker_dir;

            if(_marker_pos >= TRACK_WIDTH)
            {
                _marker_pos = TRACK_WIDTH;
                _marker_dir = -1;
            }
            else if(_marker_pos <= 0)
            {
                _marker_pos = 0;
                _marker_dir = 1;
            }

            // The hook follows the reel: up a step per hit, down a little after a miss.
            if(_hook_py > _reel_target_py)
            {
                _hook_py = bn::max(_hook_py - bn::fixed(2.5), bn::fixed(_reel_target_py));
            }
            else if(_hook_py < _reel_target_py)
            {
                _hook_py = bn::min(_hook_py + bn::fixed(1.5), bn::fixed(_reel_target_py));
            }

            clamp_hook_x();

            if(! _in.a)
            {
                return;
            }

            int m = _marker_pos.round_integer();

            if(m >= _green_pos - REEL_TOLERANCE && m <= _green_pos + _green_w + REEL_TOLERANCE)
            {
                ++_hits;
                int need = reel_hits_needed();
                BN_LOG("fishing: reel hit ", _hits, "/", need, " green ", _green_w, " speed ", _marker_speed);
                sb::sfx(bn::sound_items::sfx_reel);

                if(_hits >= need)
                {
                    _hint_text = "";
                    _rod_frame = ROD_OUT;
                    enter(phase::LAND);
                    return;
                }

                _reel_target_py = _reel_start_py - (_reel_start_py - WATER_PY - 10) * _hits / need;
                new_green();
            }
            else
            {
                ++_misses;
                BN_LOG("fishing: reel miss ", _misses, " marker ", m, " green ", _green_pos, "+", _green_w);

                if(_misses >= MISSES_TO_ESCAPE)
                {
                    escape(f);
                    return;
                }

                sb::sfx(bn::sound_items::sfx_bump);
                int step = (_reel_start_py - WATER_PY) / reel_hits_needed();
                _reel_target_py = bn::min(_reel_start_py, _reel_target_py + step / 2);
            }
        }

        void escape(fish& f)
        {
            ++_escapes;
            BN_LOG("fishing: escaped ", FISH_TYPES[f.kind].name, " bait ", _bait);
            SB_EV("fishing escape ", FISH_TYPES[f.kind].name, " bait ", _bait);
            sb::sfx(bn::sound_items::sfx_miss);
            hint("It got away! Nothing this time", 120);
            f.mode = fish_mode::FLEE;
            f.timer = 70;
            f.dir = f.x < 0 ? -1 : 1;
            _active = -1;
            _rod_frame = ROD_OUT;
            enter(phase::RETRIEVE);
        }

        // LAND (a fish on the line) and RETRIEVE (empty, junk, after a snag): up to the surface, faster and faster.
        void update_rise()
        {
            _rise_speed = bn::min(_rise_speed + bn::fixed(0.15), bn::fixed(8));
            _hook_py -= _rise_speed;
            int top = tip_py() + HOOK_HANG;

            // The line straightens as it comes up.
            if(_hook_x > HOLE_X)
            {
                _hook_x = bn::max(bn::fixed(HOLE_X), _hook_x - 2);
            }
            else if(_hook_x < HOLE_X)
            {
                _hook_x = bn::min(bn::fixed(HOLE_X), _hook_x + 2);
            }

            clamp_hook_x();

            if(_hook_wet && _hook_py <= WATER_PY)
            {
                _hook_wet = false;
                _splash_t = 0;
                sb::sfx(bn::sound_items::sfx_splash);
            }

            if(_hook_py > top)
            {
                return;
            }

            _hook_py = top;

            if(_phase == phase::LAND)
            {
                land_fish();
            }
            else if(_carried >= 0)
            {
                land_junk();
            }
            else
            {
                end_cast();
            }
        }

        void land_fish()
        {
            fish& f = _fish[_active];
            const fish_type& type = FISH_TYPES[f.kind];
            _score += type.points;
            ++_catches;
            _bucket.set_tiles(bn::sprite_items::fishing_bucket.tiles_item(), bn::min(_catches, 5));

            if(_best_kind < 0 || type.points > FISH_TYPES[_best_kind].points)
            {
                _best_kind = f.kind;
            }

            if(f.kind == LEGEND)
            {
                _legend_landed = true;
            }

            f.mode = fish_mode::CAUGHT;
            f.sprite.reset();
            f.shown_frame = -1;
            _active = -1;
            BN_LOG("fishing: caught ", type.name, " score ", _score);
            SB_EV("fishing caught ", type.name, " score ", _score, " bait ", _bait);
            sb::sfx(bn::sound_items::sfx_point);

            bn::string<24> points("+");
            points.append(sb::to_text(type.points));
            show_box(*type.item, type.name, points, f.kind == LEGEND ? 1 : 2, false);
        }

        void land_junk()
        {
            hazard& h = _hazards[_carried];
            h.gone = true;
            h.sprite.reset();
            h.shown_frame = -1;
            _carried = -1;
            BN_LOG("fishing: landed junk ", HAZARD_TYPES[h.kind].name);
            show_box(*HAZARD_TYPES[h.kind].item, h.kind == HZ_BOOT ? "An old boot" : "A tin can", "0 points", 2, true);
        }

        void show_box(const bn::sprite_item& item, const char* name, const bn::string_view& points, int scale,
                      bool junk)
        {
            enter(phase::SHOW);
            _hint_text = "";
            _hint_timer = 0;
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(),
                              junk ? sb::FRAME_SIDE_SIT : sb::FRAME_CHEER);
            set_bar_visible(false);
            sb::panel(8, 2, 21, 6);
            _trophy.set_item(item, 0);
            _trophy.set_scale(scale);
            _trophy.set_position(TROPHY_X, TROPHY_Y);
            _trophy.set_visible(true);
            _trophy_sparkle = ! junk;
            bn::string<24> title(name);
            title.append(junk ? "" : "!");
            _title_label.set(TROPHY_X + 36, -48, title, sb::text_color::BLUE);
            _points_label.set(TROPHY_X + 36, -32, points, junk ? sb::text_color::DARK : sb::text_color::GREEN);
        }

        void end_show()
        {
            sb::panel_clear();
            _title_label.clear();
            _points_label.clear();
            _trophy.set_visible(false);
            _trophy.remove_affine_mat();
            _trophy_sparkle = false;
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_SIDE_SIT);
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
                const fish_type& type = FISH_TYPES[f.kind];
                ++f.anim;

                switch(f.mode)
                {
                case fish_mode::SWIM:
                    f.x += type.speed * f.dir;

                    if((f.x > FIELD_RIGHT - 8 && f.dir > 0) || (f.x < FIELD_LEFT + 8 && f.dir < 0) ||
                       sb::rand_range(0, 499) == 0)
                    {
                        f.dir = -f.dir;
                    }

                    f.py = f.home_py + (((f.anim / 32) % 4 == 1) ? 1 : ((f.anim / 32) % 4 == 3) ? -1 : 0);
                    break;

                case fish_mode::APPROACH:
                {
                    // Face the hook, then swim to it.
                    if(bn::abs(_hook_x - f.x) > 6)
                    {
                        f.dir = f.x < _hook_x ? 1 : -1;
                    }

                    bn::fixed dx = mouth_x(f) - f.x;
                    bn::fixed dy = mouth_py() - f.py;
                    f.x += bn::max(-APPROACH_SPEED, bn::min(APPROACH_SPEED, dx));
                    f.py += bn::max(-APPROACH_SPEED, bn::min(APPROACH_SPEED, dy));
                    break;
                }

                case fish_mode::HOOKED:
                    if(_phase == phase::BITE)
                    {
                        // Tugging at the bait.
                        f.py = mouth_py();
                        f.x = mouth_x(f) - ((f.anim / 5) % 2) * f.dir * 2;
                    }
                    else if(f.kind == LEGEND)
                    {
                        // Old Frostjaw is too big to hang (he'd be under the screen on the floor): he comes up
                        // level, mouth on the hook, thrashing.
                        f.py = mouth_py();
                        f.x = mouth_x(f) - ((f.anim / 6) % 2) * f.dir;
                    }
                    else
                    {
                        // Hanging from the hook, mouth up, wriggling.
                        f.x = _hook_x + 1;
                        f.py = _hook_py + 5 + type.mouth;
                    }
                    break;

                case fish_mode::FLEE:
                    f.x += 2 * f.dir;
                    f.py += f.py < f.home_py ? 1 : f.py > f.home_py ? -1 : 0;

                    if(f.x < FIELD_LEFT || f.x > FIELD_RIGHT)
                    {
                        f.dir = -f.dir;
                        f.x = bn::max(bn::fixed(FIELD_LEFT), bn::min(bn::fixed(FIELD_RIGHT), f.x));
                    }

                    if(--f.timer <= 0)
                    {
                        f.mode = fish_mode::SWIM;
                    }
                    break;

                default:
                    break;
                }
            }
        }

        // The sprites of the fish, obstacles and junk near the screen (made, moved or dropped). Moving obstacles
        // are placed from the run's frame (x_at), so this can run again at any time with the same result (the
        // how-to pages free these sprites and call it to bring them back).
        void show_world()
        {
            for(fish& f : _fish)
            {
                const fish_type& type = FISH_TYPES[f.kind];
                bool visible = f.mode != fish_mode::CAUGHT && near_screen(f.py.integer());
                int speed = f.mode == fish_mode::FLEE || f.mode == fish_mode::HOOKED ? 4 : 12;
                bool hanging = f.mode == fish_mode::HOOKED && _phase != phase::BITE && f.kind != LEGEND;
                show_sprite(f.sprite, f.shown_frame, *type.item, (f.anim / speed) % 2, f.x, f.py,
                            ! hanging && f.dir < 0, Z_FISH, visible);

                if(f.sprite)
                {
                    if(hanging)
                    {
                        int wiggle = (f.anim / 5) % 4;
                        f.sprite->set_rotation_angle(wiggle == 0 ? 80 : wiggle == 2 ? 100 : 90);
                    }
                    else if(f.sprite->affine_mat())
                    {
                        f.sprite->remove_affine_mat();
                    }
                }
            }

            for(int i = 0; i < _hazards.size(); ++i)
            {
                hazard& h = _hazards[i];
                bn::fixed x;
                bn::fixed py;
                bool visible;

                if(i == _carried)
                {
                    x = _hook_x + 1;
                    py = _hook_py + 9;
                    visible = true;
                }
                else
                {
                    visible = ! h.gone && near_screen(h.py, 24);

                    if(visible)
                    {
                        h.x = x_at(h, _run_frames);
                        visible = h.x > -136 && h.x < 136;
                    }

                    x = h.x;
                    py = h.py;
                }

                int frame = h.variant;

                if(h.kind == HZ_REED || h.kind == HZ_BOOT)
                {
                    frame = ((_run_frames + i * 7) / 40) % 2;
                }
                else if(h.kind == HZ_NET || h.kind == HZ_TANGLE)
                {
                    frame = ((_run_frames + i * 5) / 24) % 2;
                }

                show_sprite(h.sprite, h.shown_frame, *HAZARD_TYPES[h.kind].item, frame, x, py, false, Z_BACK,
                            visible);
            }
        }

        // Frees the on-demand sprites (show_world() makes them again).
        void drop_world_sprites()
        {
            for(fish& f : _fish)
            {
                f.sprite.reset();
                f.shown_frame = -1;
            }

            for(hazard& h : _hazards)
            {
                h.sprite.reset();
                h.shown_frame = -1;
            }
        }

        void update_bubbles()
        {
            for(int i = 0; i < BUBBLE_COUNT; ++i)
            {
                if(_bubble_py[i] < 0)
                {
                    // A new bubble now and then from a hook in the water.
                    if(_hook_wet && (_t + i * 25) % 75 == 0)
                    {
                        _bubble_x[i] = _hook_x.integer() + sb::rand_range(-3, 3);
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

            if(_phase != phase::READY && _phase != phase::SHOW && _phase != phase::OVER)
            {
                target = bn::max(0, bn::min(CAM_MAX, hook_py() - CAM_LEAD));
            }

            bn::fixed diff = bn::fixed(target) - _cam_fixed;

            if(snap || bn::abs(diff) < 1)
            {
                _cam_fixed = target;
            }
            else
            {
                _cam_fixed += bn::max(bn::fixed(-10), bn::min(bn::fixed(10), diff / 6));
            }

            _cam_py = _cam_fixed.integer();
            _camera.set_position(0, _cam_py);

            // Darker deeper (16 steps).
            int step = bn::max(0, bn::min(16, (_cam_py - 120) / 45));

            if(step != _fade_step)
            {
                _fade_step = step;
                _dark_palettes[0].set_fade(DEEP_COLOR, bn::fixed(step) * bn::fixed(0.5) / 16);
                _dark_palettes[1].set_fade(DEEP_COLOR, bn::fixed(step) * bn::fixed(0.5) / 16);
                _dark_palettes[2].set_fade(DEEP_COLOR, bn::fixed(step) * bn::fixed(0.3) / 16);
            }
        }

        // ------------------------------------------------------------------ drawing
        void set_bar_visible(bool visible)
        {
            for(bn::sprite_ptr& piece : _bar)
            {
                piece.set_visible(visible);
            }

            if(! visible)
            {
                for(bn::sprite_ptr& piece : _green)
                {
                    piece.set_visible(false);
                }
            }

            _marker.set_visible(visible);
        }

        // The HUD for this frame (the banner's timer runs down here too).
        void update_hud()
        {
            if(_banner_timer > 0 && --_banner_timer == 0)
            {
                _banner_label.clear();
            }

            update_hud_text();
        }

        void update_hud_text()
        {
            // "Score 120   38 m" on one line, top left (the depth only while the hook is in the water; the
            // checkpoint's "0 m" line under it touched the player's head).
            int depth = _hook_wet ? bn::max(0, (hook_py() - WATER_PY) / 24) : -1;

            if(_shown_score != _score || depth != _shown_depth)
            {
                _shown_score = _score;
                _shown_depth = depth;
                bn::string<32> text("Score ");
                text.append(sb::to_text(_score));

                if(depth >= 0)
                {
                    text.append("   ");
                    text.append(sb::to_text(depth));
                    text.append(" m");
                }

                _score_label.set(-112, -72, text, sb::text_color::WHITE);
                _score_label.set_visible(_hud_visible);
            }

            if(_bait != _shown_bait)
            {
                _shown_bait = _bait;

                for(int i = 0; i < START_BAIT; ++i)
                {
                    _bait_icons[i].set_tiles(bn::sprite_items::fishing_bait.tiles_item(), i < _bait ? 0 : 1);
                }
            }

            // The hint goes up under the score when the hook is low on the screen (on the floor the camera can't
            // follow it down any more), so it never covers the bait. The reel bar is up there while reeling.
            bn::string_view text(_hint_text);
            int bait_screen_y = bait_py() - _cam_py - 80;
            int hint_y = bait_screen_y > 44 && _phase != phase::REEL ? HINT_Y_HIGH : HINT_Y_LOW;

            if(text != _shown_hint || hint_y != _shown_hint_y)
            {
                _shown_hint = text;
                _shown_hint_y = hint_y;

                if(text.empty())
                {
                    _hint_label.clear();
                }
                else
                {
                    _hint_label.set(0, hint_y, text,
                                    _phase == phase::BITE ? sb::text_color::YELLOW : sb::text_color::WHITE,
                                    sb::align::CENTER);
                    _hint_label.set_visible(_hud_visible);
                }
            }

            // Depth gauge: where the hook is, and the fish left in each zone.
            int mark_py = _hook_wet ? bait_py() : ZONE_TOP[0];
            _mark.set_y(GAUGE_TOP + gauge_row(mark_py));

            for(int z = 0; z < ZONE_COUNT; ++z)
            {
                _dots[z].set_tiles(bn::sprite_items::fishing_dots.tiles_item(), bn::min(3, fish_left_in_zone(z)));
            }
        }

        void draw()
        {
            bool in_box = _phase == phase::SHOW;
            int lx = _hook_x.integer();
            int bottom = hook_py();
            int top_py = tip_py() + 1;

            _rod.set_tiles(bn::sprite_items::fishing_rod.tiles_item(), _rod_frame);
            _rod.set_visible(! in_box);

            // The line: straight down from the rod tip to the water (or to the hook while it's out of the water),
            // then leaning from the hole to the hook. Only the pieces near the screen are drawn.
            int piece = 0;
            int view_top = _cam_py - LINE_PIECE;
            int view_bottom = _cam_py + 160 + LINE_PIECE;

            if(! in_box)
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

            // The hook (with bait) at the end of the line; it shakes on a snag.
            int shake = _phase == phase::SNAG ? ((_phase_t / 2) % 2) * 2 - 1 : 0;
            _hook.set_visible(! in_box && ! (_phase == phase::SNAG && (_phase_t / 4) % 2));
            _hook.set_position(lx + 1 + shake, bottom + 4 - 80);

            // The bobber floats in the hole while the hook is in the water.
            _bobber.set_visible(! in_box);
            int bob_py = _hook_wet ? WATER_PY - 2 : bn::max(top_py + 3, bottom - 10);
            int bob_frame = 0;

            if(_hook_wet)
            {
                if(_phase == phase::BITE || _phase == phase::REEL)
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

            // "!" by the hook during a bite.
            bool bite = _phase == phase::BITE;
            _bang.set_visible(bite);

            if(bite)
            {
                _bang.set_position(lx + 12, bottom - 14 - 80);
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

            // The reel bar.
            bool reel = _phase == phase::REEL && _hud_visible;

            for(bn::sprite_ptr& p : _bar)
            {
                p.set_visible(reel);
            }

            _marker.set_visible(reel);

            if(reel)
            {
                int m = _marker_pos.round_integer();
                bool inside = m >= _green_pos - REEL_TOLERANCE && m <= _green_pos + _green_w + REEL_TOLERANCE;
                int pieces = (_green_w + 7) / 8;

                for(int i = 0; i < MAX_GREEN_PIECES; ++i)
                {
                    bool visible = i < pieces;
                    _green[i].set_visible(visible);

                    if(visible)
                    {
                        int x = TRACK_X0 + _green_pos + bn::min(i * 8, _green_w - 8);
                        _green[i].set_position(x + 4, BAR_Y);
                        _green[i].set_tiles(bn::sprite_items::fishing_zone.tiles_item(), inside ? 1 : 0);
                    }
                }

                _marker.set_position(TRACK_X0 + m - 3 + 4 - 1, BAR_Y);
            }
            else
            {
                for(bn::sprite_ptr& p : _green)
                {
                    p.set_visible(false);
                }
            }

            // Sparkles: around the fish in the catch box, or Old Frostjaw on the floor.
            bool sparkle = false;

            if(_trophy_sparkle)
            {
                int k = (_t / 10) % 4;

                if(_sparkle.camera())
                {
                    _sparkle.remove_camera();
                    _sparkle.set_bg_priority(0);
                }

                _sparkle.set_position(TROPHY_X + (k == 0 ? -26 : k == 1 ? 22 : k == 2 ? 10 : -12),
                                      TROPHY_Y + (k == 0 ? -10 : k == 1 ? -6 : k == 2 ? 12 : 10));
                sparkle = true;
            }
            else
            {
                const fish& legend = _fish.back();

                if(legend.mode == fish_mode::SWIM && near_screen(legend.py.integer(), 0))
                {
                    int k = (_t / 16) % 3;

                    if(! _sparkle.camera())
                    {
                        _sparkle.set_camera(_camera);
                        _sparkle.set_bg_priority(2);
                    }

                    _sparkle.set_position(legend.x + (k == 0 ? -20 : k == 1 ? 18 : 0),
                                          legend.py - 80 + (k == 0 ? -8 : k == 1 ? -4 : 8));
                    sparkle = true;
                }
            }

            _sparkle.set_visible(sparkle);
            _sparkle.set_tiles(bn::sprite_items::fishing_sparkle.tiles_item(), (_t / 5) % 2);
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

#ifdef FISHING_AUTOPILOT
        // ------------------------------------------------------------------ the autopilot
        // Each cast: a zone to fish in (between the bot's zone_min and zone_max, deeper while there's bait to
        // spare; the strong one goes for Old Frostjaw first), and a fish lane in it to stop in.
        void bot_plan_cast()
        {
            int target = sb::rand_range(BOT.zone_min, BOT.zone_max);

            if(FISHING_AUTOPILOT == 3 && _fish.back().mode != fish_mode::CAUGHT)
            {
                target = ZONE_COUNT - 1;
            }

            // A zone with fish left (deeper first, then shallower).
            int chosen = -1;

            for(int z = target; z < ZONE_COUNT && chosen < 0; ++z)
            {
                if(fish_left_in_zone(z) > 0)
                {
                    chosen = z;
                }
            }

            for(int z = target - 1; z >= 0 && chosen < 0; --z)
            {
                if(fish_left_in_zone(z) > 0)
                {
                    chosen = z;
                }
            }

            _bot_target_zone = chosen < 0 ? 0 : chosen;
            _bot_stop_py = HOOK_FLOOR;

            if(_bot_target_zone == ZONE_COUNT - 1 && _fish.back().mode != fish_mode::CAUGHT &&
               (FISHING_AUTOPILOT == 3 || sb::rand_range(0, 1)))
            {
                _bot_stop_py = HOOK_FLOOR;      // for Old Frostjaw
            }
            else
            {
                // The lane of a fish still there.
                for(const fish& f : _fish)
                {
                    if(f.zone == _bot_target_zone && f.kind != LEGEND && f.mode != fish_mode::CAUGHT)
                    {
                        _bot_stop_py = f.home_py - 4;
                        break;
                    }
                }
            }

            _bot_target_x = sb::rand_range(FIELD_LEFT + 20, FIELD_RIGHT - 20);
            _bot_delay = sb::rand_range(30, 60);
        }

        // The x nearest to `want` where the bait can pass the next row of obstacles below it (within `range` px),
        // or `want` if nothing is in the way. Sets `blocked_now` if the bait's own column is blocked, and
        // `arrive` to the frames until the bait gets to that row.
        int bot_free_x(int want, int range, bool& blocked_now, int& arrive) const
        {
            int bx = _hook_x.integer();
            int by = bait_py();
            blocked_now = false;
            arrive = 0;

            // The nearest band of obstacles below (a row, or a single piece of junk).
            int top_found = 9999;
            int row_found = -2;
            int junk_found = -1;

            for(int i = 0; i < _hazards.size(); ++i)
            {
                const hazard& h = _hazards[i];

                if(h.gone)
                {
                    continue;
                }

                const hazard_type& type = HAZARD_TYPES[h.kind];
                int top = h.py + type.off_y - type.half_h - 1;
                int bottom = h.py + type.off_y + type.half_h + 1;

                if(bottom < by || top - by > range)
                {
                    continue;
                }

                if(top < top_found)
                {
                    top_found = top;
                    row_found = h.row;
                    junk_found = h.row < 0 ? i : -1;
                }
            }

            if(row_found == -2)
            {
                return want;
            }

            bn::fixed speed = SINK_SPEED;
            arrive = bn::max(0, ((top_found - by) / speed).integer());
            int t_from = _run_frames + (BOT.predicts ? arrive : 0);
            int band = 0;

            if(row_found >= 0)
            {
                const hazard_type& type = HAZARD_TYPES[ROWS[row_found].kind];
                band = ((type.half_h * 2 + 3) / speed).integer();     // frames the bait spends in the row
            }

            // Blocked columns: each piece at the time the bait gets there (and while it passes, for moving rows),
            // worked out once as a list of intervals.
            bn::vector<bn::pair<int, int>, 40> spans;

            for(int i = 0; i < _hazards.size() && ! spans.full(); ++i)
            {
                const hazard& h = _hazards[i];

                if(h.gone || (junk_found >= 0 ? i != junk_found : h.row != row_found))
                {
                    continue;
                }

                const hazard_type& type = HAZARD_TYPES[h.kind];
                int samples = BOT.predicts && h.row >= 0 && ROWS[h.row].move != motion::STILL ? 3 : 1;
                int half = type.half_w + 1 + BOT.margin;

                for(int s = 0; s < samples && ! spans.full(); ++s)
                {
                    int t = t_from + (samples > 1 ? band * s / 2 : 0);
                    int cx = x_at(h, t).integer() + type.off_x;
                    spans.push_back({ cx - half, cx + half });
                }
            }

            auto blocked = [&spans](int x) {
                for(const bn::pair<int, int>& span : spans)
                {
                    if(x >= span.first && x <= span.second)
                    {
                        return true;
                    }
                }

                return false;
            };

            blocked_now = blocked(bx);
            int r = reach(hook_py());
            int lo = bn::max(FIELD_LEFT, HOLE_X - r);
            int hi = bn::min(FIELD_RIGHT, HOLE_X + r);

            if(! blocked(want) && want >= lo && want <= hi && (! blocked_now || bn::abs(want - bx) < 4))
            {
                return want;
            }

            // The middle of the gap nearest to the bait.
            for(int d = 0; d < 200; d += 2)
            {
                for(int x : { bx - d, bx + d })
                {
                    if(x >= lo && x <= hi && ! blocked(x))
                    {
                        int g0 = x, g1 = x;

                        while(g0 - 1 >= lo && ! blocked(g0 - 1))
                        {
                            --g0;
                        }

                        while(g1 + 1 <= hi && ! blocked(g1 + 1))
                        {
                            ++g1;
                        }

                        return (g0 + g1) / 2;
                    }
                }
            }

            return bx;
        }

        controls bot_controls()
        {
            controls c;

            if(_bot_lapse > 0)
            {
                --_bot_lapse;

                // Looking away: the hook just keeps sinking (or waiting).
                return c;
            }

            if(BOT.lapse && sb::rand_range(0, 999) < BOT.lapse)
            {
                _bot_lapse = 24;
            }

            switch(_phase)
            {
            case phase::READY:
            {
                if(_phase_t < _bot_delay)
                {
                    break;
                }

                // Wary bots wait until the drifting ice under the hole is out of the way.
                bool clear = true;

                if(BOT.predicts)
                {
                    int drop = ((WATER_PY - (tip_py() + HOOK_HANG)) / DROP_SPEED).integer();

                    for(const hazard& h : _hazards)
                    {
                        if(h.kind != HZ_ICE)
                        {
                            continue;
                        }

                        int arrive = _run_frames + drop + ((h.py - 8 - WATER_PY) / SINK_SPEED).integer();

                        for(int s = 0; s < 14 && clear; s += 2)
                        {
                            clear = bn::abs(x_at(h, arrive + s).integer() - HOLE_X) > 11 + 1 + BOT.margin;
                        }
                    }
                }
                else
                {
                    // The weak one only looks at where the ice is now (and is sometimes too late).
                    for(const hazard& h : _hazards)
                    {
                        if(h.kind == HZ_ICE && bn::abs(x_at(h, _run_frames).integer() - HOLE_X) < 22)
                        {
                            clear = false;
                        }
                    }
                }

                c.a = clear || _phase_t > 600;
                break;
            }

            case phase::SHOW:
                c.a = _phase_t >= 45;     // reads the catch box, then closes it
                break;

            case phase::SINK:
            case phase::WAIT:
            {
                int bx = _hook_x.integer();
                int zone = zone_of(bait_py());
                bool there = hook_py() >= _bot_stop_py || hook_py() >= HOOK_FLOOR;
                bool blocked_now;
                int arrive;
                int want = _active >= 0 ? bx : _bot_target_x;
                int go = bot_free_x(want, BOT.look_ahead, blocked_now, arrive);

                if(_phase == phase::WAIT && _active >= 0)
                {
                    // A fish is coming: keep still.
                    break;
                }

                if(go < bx - 1)
                {
                    c.left = true;
                }
                else if(go > bx + 1)
                {
                    c.right = true;
                }

                // Can the hook get to the free column before it gets to the row? If not, stop above the row and
                // steer there first (sinking on once it's in line).
                int frames_needed = (bn::fixed(bn::abs(go - bx)) / STEER_SPEED).integer();
                bool in_time = ! blocked_now || frames_needed + 2 < arrive;

                if(_phase == phase::SINK)
                {
                    if(there && _phase_t > 2 && ! blocked_now)
                    {
                        c.a = true;         // stop here and fish
                        c.left = c.right = false;
                    }
                    else if(! in_time && BOT.predicts && arrive < 30 && _phase_t > 2)
                    {
                        c.a = true;         // stop and steer to the gap
                    }
                    else
                    {
                        c.down = BOT.use_down && ! blocked_now && arrive > 24 && hook_py() < _bot_stop_py - 24;
                    }
                }
                else
                {
                    // Waiting.
                    if(there)
                    {
                        // Fishing here: if nothing can bite, go deeper, or reel in at the bottom.
                        if(biters_here(zone) == 0 || _phase_t > 500)
                        {
                            if(hook_py() >= HOOK_FLOOR)
                            {
                                c.b = true;
                            }
                            else
                            {
                                _bot_stop_py = bn::min(HOOK_FLOOR, ZONE_TOP[bn::min(zone + 1, ZONE_COUNT - 1)] + 40);
                                c.down = ! blocked_now;
                            }
                        }
                        else
                        {
                            c.left = c.right = false;
                        }
                    }
                    else if((! blocked_now && bn::abs(go - bx) <= 3) || _phase_t > 240)
                    {
                        c.down = true;      // in line with the gap: sink on
                        c.left = c.right = false;
                    }
                }
                break;
            }

            case phase::REEL:
            {
                // Aim for the middle of the green, off by a reaction error that grows with the marker speed.
                int plan = _green_pos + _hits * 1000 + _misses * 100;

                if(_bot_planned != plan)
                {
                    _bot_planned = plan;
                    int error = (_marker_speed * sb::rand_range(-BOT.jitter, BOT.jitter) / 10).round_integer();
                    _bot_press_at = bn::max(1, bn::min(TRACK_WIDTH - 1, _green_pos + _green_w / 2 + error));
                }

                int m = _marker_pos.round_integer();
                int half = bn::max(1, (_marker_speed / 2).ceil_integer());
                c.a = bn::abs(m - _bot_press_at) <= half && _phase_t > 1;
                break;
            }

            default:
                break;
            }

            return c;
        }
#endif
    };

    // =========================================================================== how to play (picture pages)
    // Keep these in step with the game when it changes (Adam's rule: the pages, the goal texts and the results
    // all say the same thing).
    constexpr sb::controls_label DOWN_LABELS[] = {
        { sb::KEY_A, "A", "Drop / stop" },
        { sb::KEY_DPAD, "", "< > Steer" }, { 0, "", "_ Sink faster" },
        { sb::KEY_B, "B", "Reel in" },
    };
    constexpr sb::controls_label LOOK_LABELS[] = {
        { 0, "Snag:", "rocks, ice," }, { 0, "", "nets, old line" },
        { 0, "Fish:", "reel it in!" },
        { 0, "Junk:", "0 points" },
    };
    constexpr sb::controls_label REEL_LABELS[] = {
        { sb::KEY_A, "A", "In the green" }, { 0, "", "Miss 3 times:" }, { 0, "", "it gets away" },
    };
    constexpr sb::controls_label DEEP_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Way down", DOWN_LABELS, "Every cast uses 1 bait, and you have 6. Steer through the gaps!",
          sb::KEY_A | sb::KEY_DPAD | sb::KEY_B },
        { "Look out", LOOK_LABELS, "A snag or a fish that gets away: that cast brings up nothing.", 0 },
        { "Reel in", REEL_LABELS, "Deep fish pull harder: a smaller green and a faster marker.", sb::KEY_A },
        { "Go deeper", DEEP_LABELS, "Deeper fish score more. Old Frostjaw waits on the floor: 300!",
          sb::KEY_START },
    };
    enum controls_page_index { PAGE_DOWN, PAGE_LOOK, PAGE_REEL, PAGE_DEEP };

    // The part of the pond each page shows through the Miyoo's screen (pond x and row of its top-left corner).
    constexpr int PAGE_VIEW[4][2] = { { -66, 466 }, { -66, 696 }, { -66, 288 }, { -84, 946 } };

    // Butano position (camera-free, for the HUD-like bits) of point (lx, ly) of the Miyoo's screen.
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
        // in pages_close(): the fish and obstacles, the line, the reel bar and the HUD text.
        drop_world_sprites();
        _line.clear();
        _bar.clear();
        _green.clear();
        _score_label.clear();
        _hint_label.clear();
        _banner_label.clear();
        _banner_timer = 0;

        for(bn::sprite_ptr* s : { &_player, &_rod, &_bobber, &_hook, &_bang, &_splash, &_sparkle, &_trophy,
                                  &_bucket })
        {
            s->set_visible(false);
        }

        for(smoke_puff& p : _smoke)
        {
            p.sprite.set_visible(false);
        }

        for(bn::sprite_ptr& b : _bubbles)
        {
            b.set_visible(false);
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
        _p_bang = make(bn::sprite_items::fishing_bang, Z_FRONT);
        _p_fish = make(bn::sprite_items::fishing_salmon, Z_FISH);
        _p_big = make(bn::sprite_items::fishing_legend, Z_FISH);
        _p_sparkle = make(bn::sprite_items::fishing_sparkle, Z_FRONT);
        _p_junk = make(bn::sprite_items::fishing_boot, Z_BACK);

        for(int i = 0; i < 4; ++i)
        {
            _p_line.push_back(make(bn::sprite_items::fishing_line, Z_TACKLE));
        }

        for(int i = 0; i < _p_obstacles.max_size(); ++i)
        {
            _p_obstacles.push_back(make(bn::sprite_items::fishing_rock, Z_BACK));
        }

        // The little reel bar (no camera: it's on the Miyoo's screen like the game's HUD on the real one).
        for(int i = 0; i < 2; ++i)
        {
            bn::sprite_ptr s = bn::sprite_items::fishing_bar.create_sprite(screen_bx(4 + 16 + i * 32), screen_by(8),
                                                                          i == 0 ? 0 : 2);
            s.set_bg_priority(2);
            s.set_z_order(Z_FISH);
            s.set_visible(false);
            _p_bar.push_back(s);
        }

        for(int i = 0; i < 2; ++i)
        {
            bn::sprite_ptr s = bn::sprite_items::fishing_zone.create_sprite(0, screen_by(8));
            s.set_bg_priority(2);
            s.set_z_order(Z_TACKLE);
            s.set_visible(false);
            _p_bar.push_back(s);
        }

        _p_marker = bn::sprite_items::fishing_marker.create_sprite(0, screen_by(8));
        _p_marker->set_bg_priority(2);
        _p_marker->set_z_order(Z_FRONT);
        _p_marker->set_visible(false);
        _p_text_shown = nullptr;
    }

    void fishing_game::pages_close()
    {
        _p_hook.reset();
        _p_bang.reset();
        _p_fish.reset();
        _p_big.reset();
        _p_sparkle.reset();
        _p_junk.reset();
        _p_marker.reset();
        _p_obstacles.clear();
        _p_line.clear();
        _p_bar.clear();
        _p_text.clear();
        _p_text_shown = nullptr;

        // The game as it was. Only sprites that still exist come back here: what pages_open() freed is made again
        // by the next frame() (restore_after_pages()), once the shared pages code has freed its own text.
        _camera.set_position(0, _cam_py);
        _restore_pending = true;
        _player.set_visible(true);
        _bucket.set_visible(true);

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

        for(bn::sprite_ptr* s : { &*_p_hook, &*_p_bang, &*_p_fish, &*_p_big, &*_p_sparkle, &*_p_junk, &*_p_marker })
        {
            s->set_visible(false);
            s->remove_affine_mat();
        }

        for(bn::sprite_ptr& s : _p_obstacles)
        {
            s.set_visible(false);
        }

        for(bn::sprite_ptr& s : _p_line)
        {
            s.set_visible(false);
        }

        for(bn::sprite_ptr& s : _p_bar)
        {
            s.set_visible(false);
        }

        const char* text = nullptr;
        sb::text_color text_color = sb::text_color::WHITE;
        int text_lx = sb::CONTROLS_SCREEN_W / 2;     // where the text goes in the Miyoo's screen (its centre)
        int text_ly = 8;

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

        auto obstacle = [this](int i, const bn::sprite_item& item, int frame, bn::fixed x, int py) {
            bn::sprite_ptr& s = _p_obstacles[i];
            s.set_item(item, frame);
            s.set_position(x, py - 80);
            s.set_visible(true);
        };

        auto show = [](bn::optional<bn::sprite_ptr>& s, bn::fixed x, bn::fixed py) {
            s->set_position(x, py - 80);
            s->set_visible(true);
        };

        switch(page)
        {
        case PAGE_DOWN:
        {
            // The hook sinks into the rocks, steers to the gap and passes; then it stops (A) to let a drifting
            // branch go by, and sinks on.
            int k = t % 240;
            obstacle(0, bn::sprite_items::fishing_rock, 0, -56, 492);
            obstacle(1, bn::sprite_items::fishing_rock, 1, -6, 492);
            bn::fixed log_x = bn::fixed(-120) + bn::fixed(0.9) * k;
            obstacle(2, bn::sprite_items::fishing_log, 0, log_x, 520);
            bn::fixed hx = -44;
            bn::fixed hpy;

            if(k < 12)
            {
                state.pressed = sb::KEY_A;      // drop the line
            }

            if(k >= 14 && k < 32)
            {
                hx = -44 + bn::fixed(k - 14);   // steer right, into the gap
                state.dpad = 1;
            }
            else if(k >= 32)
            {
                hx = -26;
            }

            if(k < 92)
            {
                hpy = 456 + bn::fixed(k) * bn::fixed(0.55);
            }
            else if(k < 150)
            {
                hpy = 456 + bn::fixed(92) * bn::fixed(0.55);      // stopped: the branch goes by under the hook

                if(k < 100)
                {
                    state.pressed = sb::KEY_A;
                }
            }
            else
            {
                hpy = 456 + bn::fixed(92) * bn::fixed(0.55) + bn::fixed(k - 150) * bn::fixed(0.6);

                if(k < 158)
                {
                    state.pressed = sb::KEY_A;
                }
            }

            show(_p_hook, hx + 1, hpy + 4);
            line_to(hx.integer(), hpy.integer());
            break;
        }

        case PAGE_LOOK:
        {
            // Three short scenes: an obstacle (a snag), a fish (a bite), junk (an old boot, 0 points).
            int scene = (t / 130) % 3;
            int k = t % 130;
            bn::fixed hx = -30;
            bn::fixed hpy = 690 + bn::fixed(bn::min(k, 60)) * bn::fixed(0.5);

            if(scene == 0)
            {
                // A net drifts into the hook: snag, the hook shakes.
                bn::fixed net_x = bn::fixed(-100) + bn::fixed(k) * bn::fixed(0.7);
                obstacle(0, bn::sprite_items::fishing_net, (k / 24) % 2, net_x, 724);
                bool snagged = net_x >= hx - 14;

                if(snagged)
                {
                    net_x = hx - 14;
                    obstacle(0, bn::sprite_items::fishing_net, (k / 24) % 2, net_x, 724);
                    hx += (k / 2) % 2;
                    text = "Snag!";
                    text_color = sb::text_color::RED;
                }

                obstacle(1, bn::sprite_items::fishing_rock, 1, -2, 742);
            }
            else if(scene == 1)
            {
                // Stop (A), a salmon swims over and bites.
                if(k >= 56 && k < 62)
                {
                    state.pressed = sb::KEY_A;
                }

                bn::fixed fish_x = bn::min(bn::fixed(-110) + bn::fixed(bn::max(0, k - 60)) * bn::fixed(1.5), hx - 13);
                _p_fish->set_item(bn::sprite_items::fishing_salmon, (k / 10) % 2);
                show(_p_fish, fish_x, hpy + 5);

                if(fish_x >= hx - 13)
                {
                    show(_p_bang, hx + 12, hpy - 14);
                    _p_bang->set_tiles(bn::sprite_items::fishing_bang.tiles_item(), (k / 6) % 2);
                    text = "Fish on!";
                    text_color = sb::text_color::GREEN;
                }
            }
            else
            {
                // The hook sinks onto an old boot: it comes up for 0 points.
                bn::fixed boot_py = 722;

                if(hpy + 4 >= boot_py - 5)
                {
                    hpy = bn::fixed(712) - bn::fixed(bn::max(0, k - 70)) * bn::fixed(1.2);
                    boot_py = hpy + 9;
                    text = "Junk: 0";
                    text_color = sb::text_color::YELLOW;
                    text_ly = 48;       // under the boot coming up
                }

                show(_p_junk, hx + 1, boot_py);
                _p_junk->set_tiles(bn::sprite_items::fishing_boot.tiles_item(), (k / 40) % 2);
            }

            show(_p_hook, hx + 1, hpy + 4);
            line_to(hx.integer(), hpy.integer());
            break;
        }

        case PAGE_REEL:
        {
            // The bar at the top of the screen: A in the green and the perch comes up a step; one miss and it
            // slips down a little.
            constexpr int GREEN_W = 16;
            constexpr int GREENS[] = { 6, 28, 12, 26 };
            constexpr int PRESS_AT[] = { 14, 8, 20, 34 };      // the 2nd press misses
            int k = t % 280;
            int step = bn::min(k / 70, 3);
            int kk = k % 70;
            // The marker sweeps (bouncing off the left end) to where A is pressed at kk 40, and stays there.
            int m = bn::abs(PRESS_AT[step] - bn::max(0, 40 - kk) * 6 / 5);
            int green = GREENS[step];
            bool pressed = kk >= 40 && kk < 46;

            if(pressed)
            {
                state.pressed = sb::KEY_A;
            }

            int hits = 0;
            bool missed = false;

            for(int s = 0; s <= step; ++s)
            {
                bool done = s < step || kk >= 40;
                bool hit = PRESS_AT[s] >= GREENS[s] && PRESS_AT[s] <= GREENS[s] + GREEN_W;

                if(done)
                {
                    hits += hit;
                    missed = ! hit && s == step;
                }
            }

            for(int i = 0; i < 2; ++i)
            {
                _p_bar[i].set_visible(true);
                _p_bar[2 + i].set_position(screen_bx(4 + 8 + green + i * 8 + 4), screen_by(8));
                _p_bar[2 + i].set_tiles(bn::sprite_items::fishing_zone.tiles_item(),
                                        m >= green && m <= green + GREEN_W ? 1 : 0);
                _p_bar[2 + i].set_visible(true);
            }

            _p_marker->set_position(screen_bx(4 + 8 + m), screen_by(8));
            _p_marker->set_visible(true);

            // The perch on the hook, hanging mouth up, a step higher per hit (left of the "Hit!" text).
            bn::fixed hx = -50;
            bn::fixed hpy = 312 - hits * 8 + (missed ? 4 : 0);
            _p_fish->set_item(bn::sprite_items::fishing_perch, (t / 4) % 2);
            show(_p_fish, hx + 1, hpy + 5 + FISH_TYPES[PERCH].mouth);
            _p_fish->set_rotation_angle((t / 5) % 4 == 0 ? 80 : (t / 5) % 4 == 2 ? 100 : 90);
            show(_p_hook, hx + 1, hpy + 4);
            line_to(hx.integer(), hpy.integer());

            if(kk >= 40)
            {
                text = missed ? "Miss!" : "Hit!";
                text_color = missed ? sb::text_color::RED : sb::text_color::GREEN;
                text_lx = 50;
                text_ly = 36;
            }

            break;
        }

        default:
        {
            // Old Frostjaw on the floor, sparkling; Start pauses.
            int k = t % 120;
            int swim = (t / 2) % 120;
            bn::fixed lx = -60 + (swim < 60 ? swim : 120 - swim) / 2;
            _p_big->set_tiles(bn::sprite_items::fishing_legend.tiles_item(), (t / 12) % 2);
            _p_big->set_horizontal_flip(swim >= 60);
            show(_p_big, lx, LEGEND_PY);
            int s = (t / 16) % 3;
            show(_p_sparkle, lx + (s == 0 ? -20 : s == 1 ? 18 : 0), LEGEND_PY + (s == 0 ? -8 : s == 1 ? -4 : 8));
            _p_sparkle->set_tiles(bn::sprite_items::fishing_sparkle.tiles_item(), (t / 5) % 2);
            show(_p_hook, -40 + 1, 960 + 4);
            line_to(-40, 960);

            if(k >= 50 && k < 60)
            {
                state.pressed = sb::KEY_START;
            }

            if(k >= 56)
            {
                text = "Paused";
                text_lx = 20;       // left of the line and hook (lx 44), not over them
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

        // One short line of text at the top of the Miyoo's screen (made again only when it changes).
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

    // The biggest fish record (record_slot::FISHING_BIGGEST, docs/decisions/0017-record-slots.md): points * 16 +
    // kind + 1, so a fish worth more points is bigger, and the name still reads right if the fish are reordered.
    int biggest_fish_value(int kind)
    {
        return FISH_TYPES[kind].points * 16 + kind + 1;
    }

    // "Old Frostjaw" (the fish in a biggest-fish value), or empty for no record.
    const char* biggest_fish_name(int value)
    {
        int kind = (value - 1) % 16;
        return value > 0 && kind < KIND_COUNT ? FISH_TYPES[kind].name : "";
    }

    // "Old Frostjaw by Ella" (compact: "Old Frostjaw  Ella"), or empty if nobody has landed a fish yet.
    bn::string<40> biggest_fish_text(bool compact)
    {
        bn::string<40> text;
        int value = sb::extra_score(sb::record_slot::FISHING_BIGGEST);
        const char* name = biggest_fish_name(value);

        if(name[0])
        {
            text.append(name);
            text.append(compact ? "  " : " by ");
            text.append(sb::extra_name(sb::record_slot::FISHING_BIGGEST));
        }

        return text;
    }

    // The result box. Returns true to fish again.
    [[maybe_unused]] bool show_results(const fishing_game& game)
    {
        // The records first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose them. (The banner plays the jingle: then we don't.) Two
        // records: the best score, and the biggest single fish anyone has landed.
        bool record = sb::submit_extra(sb::record_slot::FISHING_BEST, game.score(), sb::player_character());
        bool biggest = game.best_kind() >= 0 &&
                       sb::submit_extra(sb::record_slot::FISHING_BIGGEST, biggest_fish_value(game.best_kind()),
                                        sb::player_character());
        bool banner = sb::award_ornament(sb::GAME_FISHING, 0, game.score()) > 0;

        if(! banner)
        {
            sb::play_jingle(record || biggest ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13) so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, casts, deepest, best, biggest_label, record_label;
        title.set(0, -71, game.legend_landed() ? "Old Frostjaw landed!" : "Out of bait!", sb::text_color::BLUE,
                  sb::align::CENTER);

        bn::string<40> text("Score: ");
        text.append(sb::to_text(game.score()));
        result.set(0, -57, text, sb::text_color::DARK, sb::align::CENTER);
        detail.set(0, -45, game.detail(), sb::text_color::DARK, sb::align::CENTER);

        // What the 6 casts brought up.
        bn::string<40> line("Fish ");
        line.append(sb::to_text(game.catches()));
        line.append("  Junk ");
        line.append(sb::to_text(game.junk()));
        line.append("  Lost ");
        line.append(sb::to_text(game.lost()));
        line.append("  Empty ");
        line.append(sb::to_text(game.empty()));
        casts.set(0, -33, line, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> deep("Deepest: ");
        deep.append(ZONE_NAMES[game.deepest_zone()]);
        deepest.set(0, -21, deep, sb::text_color::DARK, sb::align::CENTER);

        // The two records: the best score, and the biggest fish anyone has landed.
        bn::string<48> best_text("Best score: ");
        bn::string<40> record_text = sb::fishing_best_text(false);
        best_text.append(record_text.empty() ? bn::string_view("---") : bn::string_view(record_text));
        best.set(0, -5, best_text, sb::text_color::RED, sb::align::CENTER);

        bn::string<48> biggest_text("Biggest: ");
        bn::string<40> fish_text = biggest_fish_text(true);
        biggest_text.append(fish_text.empty() ? bn::string_view("---") : bn::string_view(fish_text));
        biggest_label.set(0, 7, biggest_text, sb::text_color::RED, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if((record || biggest) && t % 20 == 0)
            {
                record_label.set(0, 22, record ? "{ NEW RECORD! {" : "{ NEW BIGGEST FISH! {", sb::text_color::YELLOW,
                                 sb::align::CENTER);
            }

            sb::update();
        }

        if(record || biggest)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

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

// Ice Fishing's other record for the High scores screen (sb_games.h: game_info::mode_record): the biggest single
// fish anyone has landed (record_slot::FISHING_BIGGEST), "Biggest fish  Old Frostjaw  Ella". It shows on the High
// scores details page under the best score, and on the "Other modes" page.
bool sb::fishing_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index != 0)
    {
        return false;
    }

    name = "Biggest fish";
    text = biggest_fish_text(true);
    return true;
}

void sb::fishing_run()
{
    {
        // On the heap (EWRAM): the pond's ~100 obstacles don't belong on the small stack.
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

                // Swallow the A press that started the run so it doesn't drop the line at once.
                update();
                sfx(bn::sound_items::sfx_go);
                bool quit = false;

                while(true)
                {
                    if(bn::keypad::start_pressed())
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
                    break;
                }

                game.log_run_end();
                SB_EV("fishing run end score ", game.score(), " frames ", game.run_frames());
                game.set_hud_visible(false);

#ifdef FISHING_AUTOPILOT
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
