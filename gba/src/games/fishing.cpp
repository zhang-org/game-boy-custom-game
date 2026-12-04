// Ice Fishing: depth and bait (docs/decisions/0008-game-redesigns.md, team F).
//
// One run, no timer and no levels. You start with 5 bait, which work as lives.
//   * Way down: A (or Down) drops the line through the hole in the ice. The hook sinks by itself through 5 zones,
//     each darker than the last (Shallows, Reeds, Rocks, Dark Water, Abyss). Left/Right steer, Down sinks faster,
//     A stops the hook so the fish there can bite (A or Down again sinks on), B reels the line back in.
//   * Each zone has its own obstacles and critters. Touching one snags the hook: 1 bait lost. Junk (a tin can,
//     an old boot) costs no bait but scores 0 and brings the hook back up.
//   * Way up: only the timing bar. Press A when the marker is in the green. The green shrinks and the marker
//     speeds up with depth. A miss lets the fish slip down; the third miss and it gets away (1 bait lost).
//   * Each zone holds only a few fish (no new ones come), so you're pushed deeper. Old Frostjaw, the legendary
//     fish, waits at the very bottom: landing him ends the run with a bonus for every bait left.
//   * The run ends when the bait is gone or Old Frostjaw is landed. Medals go by score at any level, like Jingle
//     Flap (sb_progress.cpp GOALS, kind SCORE, reported with level 0). Best score: record_slot::FISHING_BEST.
//
// World layout: the background (fishing_bg, a 256x1024 big map drawn by tools/art/make_fishing.py) is the whole
// pond, the surface scene on top. Positions in this file are "pond pixels": x is the screen x (Butano, -120..119),
// `py` is the background row (0 = top of the sky, 1023 = the bottom). A camera scrolls down with the hook;
// _cam_py is the background row at the top of the screen. Sprites on the pond use the camera (world y = py - 80);
// the HUD doesn't. Fish, critters, obstacles and junk only have a sprite while they're near the screen.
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
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_item.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_fishing_bg.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_fishing_angler.h"
#include "bn_sprite_items_fishing_bait.h"
#include "bn_sprite_items_fishing_bang.h"
#include "bn_sprite_items_fishing_bar.h"
#include "bn_sprite_items_fishing_bobber.h"
#include "bn_sprite_items_fishing_boot.h"
#include "bn_sprite_items_fishing_bubble.h"
#include "bn_sprite_items_fishing_bucket.h"
#include "bn_sprite_items_fishing_can.h"
#include "bn_sprite_items_fishing_carp.h"
#include "bn_sprite_items_fishing_crayfish.h"
#include "bn_sprite_items_fishing_dots.h"
#include "bn_sprite_items_fishing_eel.h"
#include "bn_sprite_items_fishing_gauge.h"
#include "bn_sprite_items_fishing_gauge_mark.h"
#include "bn_sprite_items_fishing_hook.h"
#include "bn_sprite_items_fishing_ice.h"
#include "bn_sprite_items_fishing_legend.h"
#include "bn_sprite_items_fishing_line.h"
#include "bn_sprite_items_fishing_log.h"
#include "bn_sprite_items_fishing_marker.h"
#include "bn_sprite_items_fishing_minnow.h"
#include "bn_sprite_items_fishing_perch.h"
#include "bn_sprite_items_fishing_pike.h"
#include "bn_sprite_items_fishing_reed.h"
#include "bn_sprite_items_fishing_rock.h"
#include "bn_sprite_items_fishing_rod.h"
#include "bn_sprite_items_fishing_salmon.h"
#include "bn_sprite_items_fishing_smoke.h"
#include "bn_sprite_items_fishing_sparkle.h"
#include "bn_sprite_items_fishing_splash.h"
#include "bn_sprite_items_fishing_trout.h"
#include "bn_sprite_items_fishing_zone.h"

#include "sb_audio.h"
#include "sb_characters.h"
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

    constexpr int START_BAIT = 5;
    constexpr int BAIT_BONUS = 50;                  // points per bait left when Old Frostjaw is landed

    // The way down
    constexpr bn::fixed SINK_SPEED = 1.2;           // the hook sinks by itself
    constexpr bn::fixed SINK_FAST = 3.2;            // ... with Down held
    constexpr bn::fixed STEER_SPEED = 1.25;         // Left/Right
    constexpr bn::fixed DROP_SPEED = 3;             // through the air, from the rod tip to the water
    constexpr int WAIT_MIN = 20;                    // frames after stopping before a fish comes over ...
    constexpr int WAIT_MAX = 60;                    // ... at most
    constexpr bn::fixed APPROACH_SPEED = 1.5;       // a fish swimming to the hook
    constexpr int BITE_FRAMES = 24;                 // the "!" shows this long, then the reel starts
    constexpr int SNAG_FRAMES = 45;                 // the hook shakes on a snag before it's reeled in

    // The way up (the timing bar: a marker sweeps over a 112 px track, press A in the green)
    constexpr int TRACK_WIDTH = 112;
    constexpr int GREEN_SHALLOW = 46;               // px of green at the surface ...
    constexpr int GREEN_DEEP = 16;                  // ... and at the bottom
    constexpr bn::fixed MARKER_SHALLOW = 1.2;       // marker speed at the surface ...
    constexpr bn::fixed MARKER_DEEP = 3.1;          // ... and at the bottom
    constexpr int REEL_TOLERANCE = 2;               // px of slack either side of the green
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

    struct zone_def
    {
        const char* name;
        int fish_kind;
        int fish_count;
    };

    enum fish_kind { MINNOW, PERCH, TROUT, SALMON, CARP, LEGEND, KIND_COUNT };

    constexpr zone_def ZONES[ZONE_COUNT] = {
        { "Shallows", MINNOW, 2 },
        { "Reeds", PERCH, 2 },
        { "Rocks", TROUT, 2 },
        { "Dark Water", SALMON, 2 },
        { "Abyss", CARP, 2 },               // + Old Frostjaw on the floor
    };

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
        { "Frost Trout",  35,  &bn::sprite_items::fishing_trout,  13, 0.6,  4 },
        { "Berry Salmon", 60,  &bn::sprite_items::fishing_salmon, 14, 0.7,  5 },
        { "Golden Carp",  100, &bn::sprite_items::fishing_carp,   13, 0.4,  6 },
        { "Old Frostjaw", 300, &bn::sprite_items::fishing_legend, 28, 0.35, 7 },
    };

    // Hazards: obstacles (still), critters (moving) and junk. Hit boxes are half sizes around the sprite centre
    // plus an offset (for a sprite facing right).
    enum hazard_kind { HZ_ICE, HZ_REED, HZ_ROCK, HZ_LOG, HZ_PIKE, HZ_CRAYFISH, HZ_EEL, HZ_ANGLER, HZ_CAN, HZ_BOOT,
                       HZ_COUNT };

    struct hazard_type
    {
        const char* name;
        const bn::sprite_item* item;
        int half_w, half_h, off_x, off_y;
        bool junk;
        bool moving;
        int z;
    };

    // Z orders: only a few values (Butano has 16 sprite sort layers in all).
    constexpr int Z_FRONT = -2;     // "!", sparkles, splash
    constexpr int Z_TACKLE = 0;     // hook, line, bobber
    constexpr int Z_FISH = 1;       // fish and critters
    constexpr int Z_BACK = 2;       // obstacles, junk, smoke

    const hazard_type HAZARD_TYPES[HZ_COUNT] = {
        { "drifting ice", &bn::sprite_items::fishing_ice,      11, 4,  0, 0, false, true,  Z_BACK },
        { "reeds",        &bn::sprite_items::fishing_reed,      6, 27, 0, 3, false, false, Z_BACK },
        { "rock",         &bn::sprite_items::fishing_rock,     11, 9,  0, 1, false, false, Z_BACK },
        { "branch",       &bn::sprite_items::fishing_log,      13, 3,  0, 0, false, false, Z_BACK },
        { "pike",         &bn::sprite_items::fishing_pike,      9, 4, 19, 0, false, true,  Z_FISH },  // the jaws
        { "crayfish",     &bn::sprite_items::fishing_crayfish,  6, 3,  0, 1, false, true,  Z_FISH },
        { "eel",          &bn::sprite_items::fishing_eel,      13, 3,  0, 0, false, true,  Z_FISH },
        { "anglerfish",   &bn::sprite_items::fishing_angler,   10, 7,  0, 2, false, true,  Z_FISH },
        { "tin can",      &bn::sprite_items::fishing_can,       5, 4,  0, 0, true,  false, Z_BACK },
        { "old boot",     &bn::sprite_items::fishing_boot,      9, 5, -1, 1, true,  false, Z_BACK },
    };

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
    constexpr int MAX_GREEN_PIECES = 6;

    constexpr int GAUGE_X = 114;        // the depth gauge (4 pieces of 8x32) on the right (screen)
    constexpr int GAUGE_TOP = -56;
    constexpr int GAUGE_H = 128;
    constexpr int MARK_X = 106;
    constexpr int DOTS_X = 100;
    constexpr int BAIT_X = 30;          // the bait icons, top right
    constexpr int BAIT_Y = -72;

    constexpr int TROPHY_X = -18;       // the catch box's fish (screen)
    constexpr int TROPHY_Y = -40;

    constexpr int MAX_LINE_PIECES = 24;
    constexpr int BUBBLE_COUNT = 3;
    constexpr int MAX_HAZARDS = 24;
    constexpr int MAX_FISH = 14;

    // Darker deeper: the fish, critters and obstacles fade towards this colour as the camera goes down.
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
        bn::fixed x;
        bn::fixed py;
        int home_py = 0;
        int dir = 1;
        bn::fixed speed;
        int timer = 0;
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

#ifdef FISHING_AUTOPILOT
    struct bot_skill
    {
        int look_ahead;     // px below the hook it checks for hazards
        int jitter;         // timing error on the bar, in tenths of a frame either way
        bool use_down;      // sinks fast when the way is clear
        int lapse;          // chance per 1000 frames of looking away for a moment (no steering)
        bool legend_last;   // leaves Old Frostjaw for when the other fish are caught
        bool wary;          // watches the critters: waits for drifting ice to pass the hole, doesn't stop in a
                            // critter's row and sinks on when one comes for the waiting hook
    };

    constexpr bot_skill BOT_SKILLS[3] = {
        { 10, 75, false, 25, false, false },    // 1 weak
        { 26, 40, true,  6,  true,  true  },    // 2 average
        { 46, 16, true,  0,  true,  true  },    // 3 strong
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
            // no sprite uses them. The critters don't darken: you must see them coming.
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

            for(int i = 0; i < MAX_LINE_PIECES; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_line.create_sprite(0, 0);
                piece.set_camera(_camera);
                setup(piece, 2, Z_TACKLE);
                _line.push_back(piece);
            }

            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_bar.create_sprite(
                        BAR_X + 16 + i * 32, BAR_Y, i == 0 ? 0 : i == 3 ? 2 : 1);
                setup(piece, 1, Z_TACKLE);
                _bar.push_back(piece);
            }

            for(int i = 0; i < MAX_GREEN_PIECES; ++i)
            {
                bn::sprite_ptr piece = bn::sprite_items::fishing_zone.create_sprite(0, BAR_Y);
                setup(piece, 1, Z_FISH - 2);
                _green.push_back(piece);
            }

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
            _catches = 0;
            _best_kind = -1;
            _deepest_zone = 0;
            _legend_landed = false;
            _bonus = 0;
            _snags = 0;
            _escapes = 0;
            _junk = 0;
            _run_frames = 0;
#ifdef FISHING_AUTOPILOT
            _cpu_peak = 0;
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
#ifdef FISHING_AUTOPILOT
            if(_run_frames > 2)
            {
                _cpu_peak = bn::max(_cpu_peak, bn::core::last_cpu_usage());
            }
#endif
            ++_t;
            ++_run_frames;
            _in = read_controls();
            update_phase();
            update_fish();
            update_hazards();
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
            _depth_label.set_visible(visible);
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
        int catches() const { return _catches; }
        bool legend_landed() const { return _legend_landed; }
        int bonus() const { return _bonus; }
        int deepest_zone() const { return _deepest_zone; }
        int run_frames() const { return _run_frames; }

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
                text.append("! Best: ");
                text.append(FISH_TYPES[_best_kind].name);
            }

            return text;
        }

        void log_run_end() const
        {
            BN_LOG("fishing: run ", _run, " end score ", _score, " fish ", _catches, " bait ", _bait, " legend ",
                   _legend_landed ? 1 : 0, " frames ", _run_frames, " deepest ", _deepest_zone, " snags ", _snags,
                   " escapes ", _escapes, " junk ", _junk);
#ifdef FISHING_AUTOPILOT
            BN_LOG("fishing: run ", _run, " cpu peak ", _cpu_peak);
#endif
        }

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
        sb::label _score_label, _depth_label, _hint_label, _banner_label, _title_label, _points_label;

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
        int _catches = 0;
        int _best_kind = -1;
        int _deepest_zone = 0;
        bool _legend_landed = false;
        int _bonus = 0;
        int _snags = 0, _escapes = 0, _junk = 0;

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
        int _shown_score = -1;
        int _shown_depth = -1;
        int _shown_bait = -1;
        int _banner_timer = 0;
        bool _trophy_sparkle = false;

#ifdef FISHING_AUTOPILOT
        // The autopilot's plan for this dive.
        int _bot_target_zone = 0;
        int _bot_stop_py = 0;
        int _bot_target_x = 0;
        int _bot_press_at = 0;          // the marker position it presses at
        int _bot_planned = -1;
        int _bot_lapse = 0;
        int _bot_delay = 0;
        bool _bot_holding = false;      // stopped above a critter, waiting for it to pass
        bn::fixed _cpu_peak;            // the busiest frame of the run (logged at the end)
#endif

        static void setup(bn::sprite_ptr& sprite, int priority, int z)
        {
            sprite.set_bg_priority(priority);
            sprite.set_z_order(z);
            sprite.set_visible(false);
        }

        // ------------------------------------------------------------------ setting up a run
        void place_fish()
        {
            _fish.clear();

            for(int z = 0; z < ZONE_COUNT; ++z)
            {
                for(int i = 0; i < ZONES[z].fish_count; ++i)
                {
                    BN_ASSERT(! _fish.full(), "fishing: too many fish");
                    fish& f = _fish.emplace_back();
                    f.kind = ZONES[z].fish_kind;
                    f.zone = z;
                    // spread them over the zone's height, a band each
                    int band = (ZONE_TOP[z + 1] - ZONE_TOP[z] - 60) / ZONES[z].fish_count;
                    f.home_py = ZONE_TOP[z] + 30 + band * i + sb::rand_range(0, band - 10);
                    f.py = f.home_py;
                    f.x = sb::rand_range(FIELD_LEFT + 10, FIELD_RIGHT - 10);
                    f.dir = sb::rand_range(0, 1) ? 1 : -1;
                    f.anim = sb::rand_range(0, 63);
                }
            }

            BN_ASSERT(! _fish.full(), "fishing: too many fish");
            fish& legend = _fish.emplace_back();     // always the last one
            legend.kind = LEGEND;
            legend.zone = ZONE_COUNT - 1;
            legend.home_py = 976;
            legend.py = legend.home_py;
            legend.x = sb::rand_range(-60, 40);
            legend.dir = 1;
        }

        // True if (x, py) is far enough from the hazards placed so far.
        bool free_spot(int x, int py, int min_dx, int min_dy) const
        {
            for(const hazard& h : _hazards)
            {
                if(bn::abs(h.x.integer() - x) < min_dx && bn::abs(h.py.integer() - py) < min_dy)
                {
                    return false;
                }
            }

            return true;
        }

        void add_hazard(int kind, int zone, int x, int py, bn::fixed speed, int variant)
        {
            BN_ASSERT(! _hazards.full(), "fishing: too many hazards");
            hazard& h = _hazards.emplace_back();
            h.kind = kind;
            h.zone = zone;
            h.x = x;
            h.py = py;
            h.home_py = py;
            h.speed = speed;
            h.dir = sb::rand_range(0, 1) ? 1 : -1;
            h.variant = variant;
            h.timer = sb::rand_range(0, 90);
        }

        // Puts a hazard somewhere in rows py0..py1, away from the others.
        void scatter(int kind, int zone, int py0, int py1, bn::fixed speed, int min_dx = 44, int min_dy = 34)
        {
            int x = 0, py = py0;

            for(int tries = 0; tries < 20; ++tries)
            {
                x = sb::rand_range(FIELD_LEFT + 14, FIELD_RIGHT - 12);
                py = sb::rand_range(py0, py1);

                if(free_spot(x, py, min_dx, min_dy))
                {
                    break;
                }
            }

            add_hazard(kind, zone, x, py, speed, sb::rand_range(0, 1));
        }

        void place_hazards()
        {
            _hazards.clear();

            // Shallows: ice drifting just under the ice, a tin can.
            add_hazard(HZ_ICE, 0, sb::rand_range(-100, -20), 86, 0.55, 0);
            add_hazard(HZ_ICE, 0, sb::rand_range(20, 90), 104, 0.7, 1);
            scatter(HZ_CAN, 0, 170, 240, 0);

            // Reeds: clumps of reeds, a hungry pike, an old boot.
            int t = ZONE_TOP[1];
            scatter(HZ_REED, 1, t + 36, t + 60, 0, 40, 70);
            scatter(HZ_REED, 1, t + 96, t + 120, 0, 40, 70);
            scatter(HZ_REED, 1, t + 150, t + 166, 0, 40, 70);
            scatter(HZ_PIKE, 1, t + 70, t + 140, 0.6, 0, 0);
            scatter(HZ_BOOT, 1, t + 40, t + 170, 0);

            // Rocks: boulders, crayfish, a tin can.
            t = ZONE_TOP[2];
            scatter(HZ_ROCK, 2, t + 30, t + 50, 0);
            scatter(HZ_ROCK, 2, t + 90, t + 110, 0);
            scatter(HZ_ROCK, 2, t + 150, t + 170, 0);
            scatter(HZ_CRAYFISH, 2, t + 60, t + 80, 0.35, 0, 0);
            scatter(HZ_CRAYFISH, 2, t + 120, t + 140, 0.4, 0, 0);
            scatter(HZ_CAN, 2, t + 40, t + 170, 0);

            // Dark water: sunken branches, eels, an old boot.
            t = ZONE_TOP[3];
            scatter(HZ_LOG, 3, t + 30, t + 50, 0);
            scatter(HZ_LOG, 3, t + 90, t + 110, 0);
            scatter(HZ_LOG, 3, t + 150, t + 170, 0);
            scatter(HZ_EEL, 3, t + 60, t + 80, 0, 0, 0);
            scatter(HZ_EEL, 3, t + 120, t + 140, 0, 0, 0);
            scatter(HZ_BOOT, 3, t + 40, t + 170, 0);

            // Abyss: stone spires and an anglerfish. (Old Frostjaw is on the floor.)
            t = ZONE_TOP[4];
            scatter(HZ_ROCK, 4, t + 26, t + 44, 0);
            scatter(HZ_ROCK, 4, t + 78, t + 96, 0);
            scatter(HZ_ANGLER, 4, t + 50, t + 110, 0.4, 0, 0);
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
                bot_plan_dive();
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
                    _hint_text = "A: drop the line";
                }

                if(_in.a || _in.down)
                {
                    sb::sfx(bn::sound_items::sfx_cast);
                    _hint_text = "";
                    _hint_timer = 0;
                    enter(phase::DROP);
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
            // Dev ROM: R skips down to the next zone.
            if(_in.r)
            {
                int z = zone_of(bait_py());
                _hook_py = z + 1 < ZONE_COUNT ? ZONE_TOP[z + 1] + 8 : HOOK_FLOOR;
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
            bn::string<32> text(ZONES[z].name);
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
            SB_EV("fishing zone ", z, " ", ZONES[z].name, " fish ", left);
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

            if(_in.a || _in.down)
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
                if(fish_left_in_zone(zone) == 0)
                {
                    if(_hint_timer == 0)
                    {
                        _hint_text = "No fish left here! Go deeper";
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

            // The fish swims to the hook (update_fish); when its mouth is there, it bites.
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
            bool deep = bait_py() >= LEGEND_REACH;

            for(int i = 0; i < _fish.size(); ++i)
            {
                const fish& f = _fish[i];

                if(f.zone != zone || f.mode != fish_mode::SWIM)
                {
                    continue;
                }

                if(f.kind == LEGEND && ! deep)
                {
                    continue;       // he never leaves the floor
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

        // Checks the hook against the obstacles, critters and junk. Returns true if it hit one.
        bool check_hazards()
        {
            int bx = _hook_x.integer();
            int by = bait_py();

            for(int i = 0; i < _hazards.size(); ++i)
            {
                hazard& h = _hazards[i];

                if(h.gone || bn::abs(h.py.integer() - by) > 40)
                {
                    continue;
                }

                const hazard_type& type = HAZARD_TYPES[h.kind];
                int cx = h.x.integer() + type.off_x * h.dir;
                int cy = h.py.integer() + type.off_y;

                if(bn::abs(cx - bx) <= type.half_w + 1 && bn::abs(cy - by) <= type.half_h + 1)
                {
                    if(_active >= 0)
                    {
                        _fish[_active].mode = fish_mode::SWIM;
                        _active = -1;
                    }

                    if(type.junk)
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
            --_bait;
            ++_snags;
            BN_LOG("fishing: snagged on ", type.name, " py ", hook_py(), " bait ", _bait);
            SB_EV("fishing snag ", type.name, " zone ", zone_of(bait_py()), " bait ", _bait);
            sb::sfx(bn::sound_items::sfx_crash);
            hint(_bait > 0 ? "Snagged! -1 bait" : "Snagged! No bait left", 120);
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
            --_bait;
            ++_escapes;
            BN_LOG("fishing: escaped ", FISH_TYPES[f.kind].name, " bait ", _bait);
            SB_EV("fishing escape ", FISH_TYPES[f.kind].name, " bait ", _bait);
            sb::sfx(bn::sound_items::sfx_miss);
            hint(_bait > 0 ? "It got away! -1 bait" : "It got away! No bait left", 120);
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
            else if(_bait <= 0)
            {
                enter(phase::OVER);
            }
            else
            {
                enter(phase::READY);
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

            f.mode = fish_mode::CAUGHT;
            f.sprite.reset();
            f.shown_frame = -1;
            _active = -1;
            BN_LOG("fishing: caught ", type.name, " score ", _score);
            SB_EV("fishing caught ", type.name, " score ", _score, " bait ", _bait);
            sb::sfx(bn::sound_items::sfx_point);

            bn::string<24> points("+");
            points.append(sb::to_text(type.points));

            if(f.kind == LEGEND)
            {
                _legend_landed = true;
                _bonus = _bait * BAIT_BONUS;
                _score += _bonus;

                if(_bonus > 0)
                {
                    points.append("  bait +");
                    points.append(sb::to_text(_bonus));
                }
            }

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
            enter(_legend_landed ? phase::OVER : phase::READY);
        }

        // ------------------------------------------------------------------ fish and hazards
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

        void update_fish()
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

                bool visible = f.mode != fish_mode::CAUGHT && near_screen(f.py.integer());
                int speed = f.mode == fish_mode::FLEE || f.mode == fish_mode::HOOKED ? 4 : 12;
                bool hanging = f.mode == fish_mode::HOOKED && _phase != phase::BITE;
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
        }

        static void bounce(hazard& h, int margin)
        {
            if((h.x > FIELD_RIGHT - margin && h.dir > 0) || (h.x < FIELD_LEFT + margin && h.dir < 0))
            {
                h.dir = -h.dir;
            }
        }

        void update_hazards()
        {
            for(int i = 0; i < _hazards.size(); ++i)
            {
                hazard& h = _hazards[i];
                ++h.timer;
                int frame = 0;

                switch(h.kind)
                {
                case HZ_ICE:
                    h.x += h.speed * h.dir;

                    if(h.x > 136)
                    {
                        h.x = -136;
                    }
                    else if(h.x < -136)
                    {
                        h.x = 136;
                    }

                    frame = h.variant;
                    break;

                case HZ_REED:
                    frame = (h.timer / 40) % 2;
                    break;

                case HZ_ROCK:
                    frame = h.variant;
                    break;

                case HZ_PIKE:
                {
                    // Patrols, and lunges at a hook that comes close in front of it.
                    bool hook_near = (_phase == phase::SINK || _phase == phase::WAIT) &&
                            bn::abs(bait_py() - h.py.integer()) < 12 && bn::abs(_hook_x - h.x) < 64 &&
                            (_hook_x - h.x) * h.dir > 0;
                    h.x += (hook_near ? bn::fixed(1.4) : h.speed) * h.dir;
                    bounce(h, 24);
                    frame = (h.timer / (hook_near ? 4 : 12)) % 2;
                    break;
                }

                case HZ_CRAYFISH:
                    h.x += h.speed * h.dir;
                    bounce(h, 8);

                    if(sb::rand_range(0, 239) == 0)
                    {
                        h.dir = -h.dir;
                    }

                    frame = (h.timer / 10) % 2;
                    break;

                case HZ_EEL:
                    // Rests, then darts across to the other side.
                    if(h.speed > 0)
                    {
                        h.x += h.speed * h.dir;

                        if((h.dir > 0 && h.x > FIELD_RIGHT - 10) || (h.dir < 0 && h.x < FIELD_LEFT + 14))
                        {
                            h.dir = -h.dir;
                            h.speed = 0;
                            h.timer = -sb::rand_range(60, 150);
                        }
                    }
                    else if(h.timer >= 0)
                    {
                        h.speed = 2.2;
                    }

                    frame = (bn::abs(h.timer) / (h.speed > 0 ? 6 : 20)) % 2;
                    h.py = h.home_py + ((bn::abs(h.timer) / 16) % 2);
                    break;

                case HZ_ANGLER:
                    h.x += h.speed * h.dir;
                    bounce(h, 16);
                    h.py = h.home_py + ((h.timer / 20) % 4 == 1 ? 2 : (h.timer / 20) % 4 == 3 ? -2 : 0);
                    frame = (h.timer / 24) % 2;
                    break;

                case HZ_BOOT:
                    frame = (h.timer / 40) % 2;
                    break;

                default:
                    break;
                }

                bn::fixed x = h.x;
                bn::fixed py = h.py;

                if(i == _carried)
                {
                    x = _hook_x + 1;
                    py = _hook_py + 9;
                }

                const hazard_type& type = HAZARD_TYPES[h.kind];
                bool flip = h.dir < 0 && type.z == Z_FISH;
                show_sprite(h.sprite, h.shown_frame, *type.item, frame, x, py, flip, type.z,
                            ! h.gone && near_screen(py.integer()));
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

        void update_hud()
        {
            if(_shown_score != _score)
            {
                _shown_score = _score;
                bn::string<24> text("Score ");
                text.append(sb::to_text(_score));
                _score_label.set(-112, -72, text, sb::text_color::WHITE);
                _score_label.set_visible(_hud_visible);
            }

            int depth = _hook_wet ? bn::max(0, (hook_py() - WATER_PY) / 24) : 0;

            if(depth != _shown_depth)
            {
                _shown_depth = depth;
                bn::string<16> text(sb::to_text(depth));
                text.append(" m");
                _depth_label.set(-112, -58, text, sb::text_color::WHITE);
                _depth_label.set_visible(_hud_visible);
            }

            if(_bait != _shown_bait)
            {
                _shown_bait = _bait;

                for(int i = 0; i < START_BAIT; ++i)
                {
                    _bait_icons[i].set_tiles(bn::sprite_items::fishing_bait.tiles_item(), i < _bait ? 0 : 1);
                }
            }

            if(_banner_timer > 0 && --_banner_timer == 0)
            {
                _banner_label.clear();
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
                    _hint_label.set(0, 70, text, _phase == phase::BITE ? sb::text_color::YELLOW : sb::text_color::WHITE,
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
            int view_top = _cam_py - 8;
            int view_bottom = _cam_py + 168;

            if(! in_box)
            {
                int air_bottom = bn::min(bottom, WATER_PY);

                for(int y = top_py; y < air_bottom && piece < MAX_LINE_PIECES; y += 8)
                {
                    int yy = bn::min(y, air_bottom - 8);

                    if(yy + 8 >= view_top && yy <= view_bottom)
                    {
                        place_line(piece++, tip_x(), yy, 0);
                    }
                }

                if(bottom > WATER_PY)
                {
                    int x0 = HOLE_X, y0 = WATER_PY;
                    int dx_total = lx - x0, dy_total = bottom - y0;
                    int first = y0 + bn::max(0, (view_top - y0) / 8) * 8;

                    for(int y = first; y < bottom && y <= view_bottom && piece < MAX_LINE_PIECES; y += 8)
                    {
                        int yy = bn::max(y0, bn::min(y, bottom - 8));
                        int xa = x0 + dx_total * (yy - y0) / dy_total;
                        int xb = x0 + dx_total * bn::min(yy + 8 - y0, dy_total) / dy_total;
                        place_line(piece++, xa, yy, xb - xa);
                    }
                }
            }

            for(; piece < MAX_LINE_PIECES; ++piece)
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

        // One 8x8 piece of the line, from (x, py) leaning dx px over its 8 rows.
        void place_line(int index, int x, int py, int dx)
        {
            bn::sprite_ptr& s = _line[index];
            int k = bn::min(bn::abs(dx), 7);
            s.set_tiles(bn::sprite_items::fishing_line.tiles_item(), k);
            s.set_horizontal_flip(dx < 0);
            s.set_position(dx < 0 ? x - 3 : x + 4, py + 4 - 80);
            s.set_visible(true);
        }

#ifdef FISHING_AUTOPILOT
        // ------------------------------------------------------------------ the autopilot
        // Where to go on this dive: the shallowest zone with fish. The average and strong bots leave Old Frostjaw
        // for last (carp first in the abyss); the weak one sometimes goes a zone deeper.
        void bot_plan_dive()
        {
            int target = ZONE_COUNT - 1;

            for(int z = 0; z < ZONE_COUNT; ++z)
            {
                if(fish_left_in_zone(z) > 0)
                {
                    target = z;
                    break;
                }
            }

            if(! BOT.legend_last && target < ZONE_COUNT - 1 && sb::rand_range(0, 9) < 3)
            {
                ++target;
            }

            _bot_target_zone = target;
            int carp_left = 0;

            for(const fish& f : _fish)
            {
                carp_left += f.kind == CARP && f.mode != fish_mode::CAUGHT;
            }

            if(target == ZONE_COUNT - 1 && (carp_left == 0 || (! BOT.legend_last && sb::rand_range(0, 1))))
            {
                _bot_stop_py = HOOK_FLOOR;      // for Old Frostjaw
            }
            else
            {
                int t = ZONE_TOP[target];
                _bot_stop_py = sb::rand_range(t + 50, t + (target == ZONE_COUNT - 1 ? 100 : 150));
            }

            _bot_target_x = sb::rand_range(FIELD_LEFT + 20, FIELD_RIGHT - 20);
            _bot_delay = sb::rand_range(15, 35);
        }

        // The hazard the hook would run into soonest within `range` px below it (-1 if none).
        int bot_threat(int range) const
        {
            int bx = _hook_x.integer();
            int by = bait_py();
            int found = -1;
            int nearest = 9999;

            for(int i = 0; i < _hazards.size(); ++i)
            {
                const hazard& h = _hazards[i];

                if(h.gone)
                {
                    continue;
                }

                const hazard_type& type = HAZARD_TYPES[h.kind];
                int cx = h.x.integer() + type.off_x * h.dir;
                int cy = h.py.integer() + type.off_y;
                int dy = cy - type.half_h - by;

                if(cy + type.half_h + 2 < by || dy > range)
                {
                    continue;
                }

                int margin = type.half_w + 5 + (type.moving ? 20 : 0);

                if(bn::abs(cx - bx) <= margin && dy < nearest)
                {
                    nearest = dy;
                    found = i;
                }
            }

            return found;
        }

        // A moving critter in the bait's row (within `rows`) that's near or coming closer (wary bots).
        bool bot_critter_near(int rows) const
        {
            int bx = _hook_x.integer();
            int by = bait_py();

            for(const hazard& h : _hazards)
            {
                const hazard_type& type = HAZARD_TYPES[h.kind];

                if(! type.moving || h.kind == HZ_ICE)
                {
                    continue;
                }

                int cy = h.py.integer() + type.off_y;
                int dx = bx - h.x.integer();

                if(bn::abs(cy - by) <= type.half_h + rows && bn::abs(dx) < 90 && (dx * h.dir > 0 || bn::abs(dx) < 30))
                {
                    return true;
                }
            }

            return false;
        }

        // Drifting ice about to pass under the hole (wary bots wait before dropping the line).
        bool bot_ice_at_hole() const
        {
            for(const hazard& h : _hazards)
            {
                if(h.kind == HZ_ICE && bn::abs(h.x.integer() - HOLE_X) < 36 && (HOLE_X - h.x.integer()) * h.dir > -14)
                {
                    return true;
                }
            }

            return false;
        }

        controls bot_controls()
        {
            controls c;

            if(_bot_lapse > 0)
            {
                --_bot_lapse;
                return c;
            }

            if(BOT.lapse && sb::rand_range(0, 999) < BOT.lapse)
            {
                _bot_lapse = 20;
            }

            switch(_phase)
            {
            case phase::READY:
                c.a = _phase_t >= _bot_delay && ! (BOT.wary && bot_ice_at_hole());
                break;

            case phase::SHOW:
                c.a = _phase_t >= 30;     // reads the catch box, then closes it
                break;

            case phase::SINK:
            case phase::WAIT:
            {
                int threat = bot_threat(BOT.look_ahead);
                int zone = zone_of(bait_py());
                int bx = _hook_x.integer();

                if(threat >= 0)
                {
                    const hazard& h = _hazards[threat];
                    int cx = h.x.integer() + HAZARD_TYPES[h.kind].off_x * h.dir;
                    int r = reach(hook_py());
                    bool go_left = bx < cx;

                    if(go_left && bx - 4 < bn::max(FIELD_LEFT, HOLE_X - r))
                    {
                        go_left = false;
                    }
                    else if(! go_left && bx + 4 > bn::min(FIELD_RIGHT, HOLE_X + r))
                    {
                        go_left = true;
                    }

                    c.left = go_left;
                    c.right = ! go_left;
                }
                else if(bx < _bot_target_x - 2)
                {
                    c.right = true;
                }
                else if(bx > _bot_target_x + 2)
                {
                    c.left = true;
                }

                bool critter_below = threat >= 0 && HAZARD_TYPES[_hazards[threat].kind].moving;

                if(_phase == phase::SINK && BOT.wary && critter_below && hook_py() < HOOK_FLOOR)
                {
                    // Stop above it and let it pass.
                    _bot_holding = true;
                    c.a = _phase_t > 2;
                    c.left = c.right = false;
                }
                else if(_phase == phase::WAIT && _bot_holding)
                {
                    c.left = c.right = false;

                    if(! critter_below || _phase_t > 300)
                    {
                        _bot_holding = false;
                        c.down = _active < 0;
                    }
                }
                else if(_phase == phase::SINK)
                {
                    bool clear = bot_threat(BOT.look_ahead * 2 + 20) < 0;
                    bool there = zone >= _bot_target_zone && hook_py() >= _bot_stop_py;
                    c.down = BOT.use_down && clear && hook_py() < _bot_stop_py - 20;

                    if(there && BOT.wary && bot_critter_near(14) && _bot_stop_py < HOOK_FLOOR)
                    {
                        _bot_stop_py = bn::min(HOOK_FLOOR, hook_py() + 16);     // not in a critter's row
                    }
                    else if(there && threat < 0 && _phase_t > 2)
                    {
                        c.a = true;
                        c.down = false;
                    }
                }
                else
                {
                    // A critter coming for the waiting hook: sink on out of its way (if nothing's below).
                    if(BOT.wary && bot_critter_near(8) && hook_py() < HOOK_FLOOR - 24 && threat < 0)
                    {
                        _bot_stop_py = hook_py() + 24;
                        c.down = true;
                    }
                    // Waiting: stay still (steering would only drag the fish around).
                    else if(_active >= 0)
                    {
                        c.left = c.right = false;
                    }
                    // Nothing left to catch here (or waited too long): go on down.
                    else if((fish_left_in_zone(zone) == 0 || _phase_t > 400) && hook_py() < HOOK_FLOOR)
                    {
                        if(_bot_target_zone <= zone)
                        {
                            _bot_target_zone = bn::min(ZONE_COUNT - 1, zone + 1);
                            _bot_stop_py = _bot_target_zone == ZONE_COUNT - 1 ? HOOK_FLOOR :
                                    ZONE_TOP[_bot_target_zone] + sb::rand_range(50, 150);
                        }

                        c.down = true;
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

    // The result box. Returns true to fish again.
    bool show_results(const fishing_game& game)
    {
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose the record. (The banner plays the jingle: then we don't.)
        bool record = sb::submit_extra(sb::record_slot::FISHING_BEST, game.score(), sb::player_character());
        bool banner = sb::award_ornament(sb::GAME_FISHING, 0, game.score()) > 0;

        if(! banner)
        {
            sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13) so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, bonus, deepest, best, record_label;
        title.set(0, -71, game.legend_landed() ? "Old Frostjaw landed!" : "Out of bait!", sb::text_color::BLUE,
                  sb::align::CENTER);

        bn::string<40> text("Score: ");
        text.append(sb::to_text(game.score()));
        result.set(0, -56, text, sb::text_color::DARK, sb::align::CENTER);
        detail.set(0, -42, game.detail(), sb::text_color::DARK, sb::align::CENTER);

        if(game.bonus() > 0)
        {
            bn::string<40> line("Bait left bonus: +");
            line.append(sb::to_text(game.bonus()));
            bonus.set(0, -28, line, sb::text_color::GREEN, sb::align::CENTER);
        }

        bn::string<40> deep("Deepest: ");
        deep.append(ZONES[game.deepest_zone()].name);
        deepest.set(0, -14, deep, sb::text_color::DARK, sb::align::CENTER);

        bn::string<48> best_text("Best: ");
        bn::string<40> record_text = sb::fishing_best_text(false);
        best_text.append(record_text.empty() ? bn::string_view("---") : bn::string_view(record_text));
        best.set(0, 2, best_text, sb::text_color::RED, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 22, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        if(record)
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
// "420 by Adam" (compact: "420  Adam").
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
    // Shown on the start screen (scroll with Up/Down) and in the pause menu. '#' = heading.
    static constexpr bn::string_view howto[] = {
        "#Way down",
        "A drops the line. The hook",
        "sinks by itself: < > steer,",
        "_ sinks faster, B reels in.",
        "A stops it: wait for a bite.",
        "",
        "#Way up",
        "Press A when the marker is",
        "in the green! Deeper fish",
        "are harder to reel in.",
        "",
        "#Bait",
        "You have 5 bait. Snagging",
        "rocks, reeds or critters,",
        "or losing a fish costs 1.",
        "Junk costs none (0 points).",
        "",
        "#Go deeper",
        "Each zone has only a few",
        "fish. Deeper = bigger!",
        "Old Frostjaw waits at the",
        "very bottom: land him and",
        "every bait left is +50.",
    };

    {
        fishing_game game;
        play_music(bn::music_items::fishing_song);

        if(bn::bg_palettes::fade_intensity() > 0)
        {
            fade_in();
        }

        game.set_hud_visible(false);

        if(game_intro(GAME_FISHING, howto))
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

        game.set_hud_visible(false);
        fade_out();
    }

    panel_clear();
}
