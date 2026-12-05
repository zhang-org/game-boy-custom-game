// Ice Fishing: a chill 3-cast game (stage 3 rebuild, docs/decisions/0019-ice-fishing-casts.md).
//
// One run is 3 casts. One mode, no levels: the ornaments go by score (sb_progress.cpp GOALS, kind SCORE, reported
// with level 0). Records (docs/decisions/0017-record-slots.md): the best score (record_slot::FISHING_BEST) and the
// biggest single fish (record_slot::FISHING_BIGGEST, fishing_mode_record).
//   * Cast: a power meter swings; A casts. The bait flies out over the hole, splashes in and sinks: the more power,
//     the deeper. The gold PERFECT zone near the top (10 % of the bar) sends it all the way to the bottom.
//   * Reel up: the line rises slowly by itself. Left/Right steer, Up rises faster, hold B to wait. Any fish the hook
//     touches is hooked. The pond has the same mix of fish at every depth: a deeper cast is just more time to fish.
//     Bigger, brighter, sparklier fish are worth more.
//   * Obstacles (sunken branches, rocks, old nets, lost line) are mild: a bump knocks off only your newest fish.
//   * Up to 3 fish dangle on a chain under the hook, then a "+N" badge. When the hook comes out of the water, the
//     fish fly into the cooler (top right), which holds the run total.
//   * King of the Pond (decision 0019): only with the King bait (progress::has_king_bait(), Billy gives it on the
//     map after the fishing Gold). Perfect cast 1 of a run: a big shadow flickers past and the pond rumbles.
//     Perfect cast 2: a bigger, closer shadow, a stronger rumble. Perfect cast 3 in the same run: a cutscene (no
//     input): the King bites, Billy (or his stand-in, npc_role::IGLOO_FISHER) runs in to help, and together they
//     land him. A celebration, KING_POINTS, and he's the biggest fish. Repeatable (the bait is kept).
//
// World layout: the background (fishing_bg, 256x512, tools/art/make_fishing.py) is the whole pond, the surface
// scene on top. Positions in this file are "pond pixels": x is the screen x (Butano, -120..119), `py` is the
// background row (0 = top of the sky, 511 = the bottom). A camera scrolls down with the hook; _cam_py is the
// background row at the top of the screen. Sprites on the pond use the camera (world y = py - 80); the HUD doesn't.
//
// How to play: picture pages (sb_controls.h) acted out in the pond itself (fishing_controls, at the bottom).
//
// Test builds (USERFLAGS):
//   -DFISHING_AUTOPILOT=<1..3>   plays by itself (1 weak, 2 average, 3 strong), run after run without the results
//                                screen, and logs "fishing: run N end ..." per run.
//   -DFISHING_METER_SWEEP=<j>    the meter test: the bot casts again and again (each cast ends at once) and logs
//                                how many casts were perfect. j = 0: presses at a random moment of the swing;
//                                j > 0: aims at the middle of the gold zone, off by up to j frames either way.
//   -DFISHING_TEST_PERFECT       every cast is perfect (add -DSB_TEST_KING_BAIT for the King's hints and scene).
//   -DFISHING_TEST_KING_SCENE    gives the King bait, and the first cast goes straight to the King's cutscene.
//   -DFISHING_TEST_PLAYER=<id>   plays as that character (sb::chr ids: 2 = Billy, whose stand-in helps the King).
// Dev ROM keys while the meter swings: L+A a perfect cast, R+A the King's cutscene (gives the bait), L+B the King
// bait on/off.
#include "bn_bg_palettes.h"
#include "bn_camera_ptr.h"
#include "bn_core.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_item.h"
#include "bn_sprite_ptr.h"
#include "bn_sprites.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_unique_ptr.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_fishing_bg.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_fishing_aurora.h"
#include "bn_sprite_items_fishing_bait.h"
#include "bn_sprite_items_fishing_bang.h"
#include "bn_sprite_items_fishing_bobber.h"
#include "bn_sprite_items_fishing_bubble.h"
#include "bn_sprite_items_fishing_carp.h"
#include "bn_sprite_items_fishing_cooler.h"
#include "bn_sprite_items_fishing_hook.h"
#include "bn_sprite_items_fishing_king.h"
#include "bn_sprite_items_fishing_line.h"
#include "bn_sprite_items_fishing_log.h"
#include "bn_sprite_items_fishing_marker.h"
#include "bn_sprite_items_fishing_meter.h"
#include "bn_sprite_items_fishing_minnow.h"
#include "bn_sprite_items_fishing_net.h"
#include "bn_sprite_items_fishing_perch.h"
#include "bn_sprite_items_fishing_rock.h"
#include "bn_sprite_items_fishing_rod.h"
#include "bn_sprite_items_fishing_salmon.h"
#include "bn_sprite_items_fishing_smoke.h"
#include "bn_sprite_items_fishing_sparkle.h"
#include "bn_sprite_items_fishing_splash.h"
#include "bn_sprite_items_fishing_tangle.h"
#include "bn_sprite_items_fishing_trout.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_progress.h"
#include "sb_save.h"
#include "sb_text.h"
#include "sb_ui.h"

#if defined(FISHING_AUTOPILOT) && (FISHING_AUTOPILOT < 1 || FISHING_AUTOPILOT > 3)
    #error "FISHING_AUTOPILOT must be 1 (weak), 2 (average) or 3 (strong)"
#endif

#if defined(FISHING_METER_SWEEP) && ! defined(FISHING_AUTOPILOT)
    #define FISHING_AUTOPILOT 2     // the sweep is a bot too (it only ever casts)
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
    // a perfect cast reaches HOOK_FLOOR.
    constexpr int SHALLOW_PY = 170;
    constexpr int DEEP_PY = 390;

    constexpr int FLY_FRAMES = 36;              // the bait's flight from the rod tip to the hole
    constexpr bn::fixed SINK_SPEED = 4;         // ... the sink (slower near the end)
    constexpr int SETTLE_FRAMES = 24;           // a breath at the bottom before the line starts to rise
    constexpr bn::fixed RISE_SPEED = 0.42;      // the line rises by itself ...
    constexpr bn::fixed RISE_FAST = 1.6;        // ... with Up held (B held: it stops)
    constexpr bn::fixed STEER_SPEED = 1.3;
    constexpr int BUMP_GRACE = 60;              // after a bump the hook blinks and can't be bumped again
    constexpr int LAND_FLY_FRAMES = 22;         // a fish's flight from the hole to the cooler
    constexpr int KING_POINTS = 500;

    // =========================================================================== the pond
    // Pond pixels (see the top of the file). Keep in sync with tools/art/make_fishing.py.
    constexpr int WATER_PY = 66;                // the water surface in the hole
    constexpr int HOOK_FLOOR = 476;             // the deepest the hook goes (the bait just above the sand)
    constexpr int POND_HEIGHT = 512;
    constexpr int CAM_MAX = POND_HEIGHT - 160;
    constexpr int HOLE_X = -55;                 // the hole in the ice (the rod tip is right above it)
    constexpr int FIELD_LEFT = -112;            // the hook and the fish stay between these x
    constexpr int FIELD_RIGHT = 112;

    // The fish swim in lanes, one fish per lane; a lane whose fish was caught gets a new one after a while, from
    // the side. The kind is picked at random from the same mix at every depth (FISH_TYPES' weight).
    constexpr int LANE_TOP = 104;
    constexpr int LANE_GAP = 28;
    constexpr int LANE_COUNT = 14;              // the deepest lane is at 468
    constexpr int RESPAWN_MIN = 180;
    constexpr int RESPAWN_MAX = 420;

    enum fish_kind { MINNOW, PERCH, TROUT, SALMON, CARP, KING, AURORA, KIND_COUNT };

    struct fish_type
    {
        const char* name;
        const char* short_name; // in the compact records (the High scores rows are narrow)
        int points;
        const bn::sprite_item* item;
        int mouth;              // px from the sprite centre to the mouth (fish face right)
        int tail;               // px from the sprite centre to the tail tip
        int half_h;             // half the body's height (the hook's touch box)
        bn::fixed speed;
        int weight;             // how often it turns up (out of 100)
        int sparkles;           // twinkles around it: the cool ones
    };

    // Bigger, brighter and sparklier = worth more (Adam, stage 3). Sizes from make_fishing.py (FISH_SIZE).
    // The order of the kinds is saved in the biggest fish record (biggest_fish_value), so only add at the end.
    // KING (the old Old Frostjaw's index) is only ever caught in the cutscene.
    const fish_type FISH_TYPES[KIND_COUNT] = {
        { "Snow Minnow",      "Minnow", 10,  &bn::sprite_items::fishing_minnow, 11, 7,  3, 0.55, 30, 0 },
        { "Pine Perch",       "Perch",  15,  &bn::sprite_items::fishing_perch,  12, 10, 4, 0.5,  25, 0 },
        { "Frost Trout",      "Trout",  25,  &bn::sprite_items::fishing_trout,  13, 13, 5, 0.6,  18, 0 },
        { "Berry Salmon",     "Salmon", 40,  &bn::sprite_items::fishing_salmon, 14, 15, 5, 0.7,  13, 0 },
        { "Golden Carp",      "Carp",   60,  &bn::sprite_items::fishing_carp,   15, 15, 6, 0.55, 9,  1 },
        { "King of the Pond", "King",   KING_POINTS, &bn::sprite_items::fishing_king, 29, 22, 10, 0.4, 0, 2 },
        { "Aurora Pike",      "Aurora", 100, &bn::sprite_items::fishing_aurora, 15, 16, 5, 0.9,  5,  2 },
    };

    int random_kind()
    {
        int r = sb::rand_range(0, 99);

        for(int k = 0; k < KIND_COUNT; ++k)
        {
            if(r < FISH_TYPES[k].weight)
            {
                return k;
            }

            r -= FISH_TYPES[k].weight;
        }

        return MINNOW;
    }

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

    // Z orders: only a few values (Butano has 16 sprite sort layers in all).
    constexpr int Z_FRONT = -2;     // "!", sparkles, splash, the flying fish
    constexpr int Z_TACKLE = 0;     // hook, line, bobber, HUD
    constexpr int Z_FISH = 1;       // fish, people
    constexpr int Z_BACK = 2;       // obstacles, smoke, the King's shadow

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
    constexpr int BUBBLE_COUNT = 3;
    constexpr int CHAIN_SHOWN = 3;      // fish dangling under the hook; more show as a "+N" badge
    constexpr int MAX_CHAIN = 40;
    constexpr int MAX_ESCAPEES = 3;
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
    enum class fish_mode { SWIM, EMPTY };
    enum class king_step { ARRIVE, BITE, CALL, HELP, PULL, SPLASH, CHEER };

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
        int timer = 0;          // EMPTY: frames until a new fish comes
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

    struct smoke_puff
    {
        bn::sprite_ptr sprite;
        bn::fixed x, py;
        int age = 0;
    };

    // What the player (or the autopilot) does this frame.
    struct controls
    {
        bool left = false, right = false, up = false, b_held = false;   // held
        bool a = false, b = false;                                      // pressed
        bool l_held = false, r_held = false;                            // (dev keys)
    };

#ifdef FISHING_AUTOPILOT
    struct bot_skill
    {
        int meter_jitter;       // frames off the gold zone's middle, either way (-1: a random moment)
        int look;               // px above the hook it looks for fish
        bool use_up;            // rises fast when nothing is near
        bool waits;             // holds B for a fish coming its way
        bool dodges;            // steers round obstacles
        int lapse;              // chance per 1000 frames of looking away for a moment
    };

    constexpr bot_skill BOT_SKILLS[3] = {
        { -1, 50,  false, false, false, 25 },   // 1 weak: presses A at any moment, doesn't plan
        { 5,  90,  true,  true,  true,  8 },    // 2 average: aims, a little late or early
        { 2,  120, true,  true,  true,  0 },    // 3 strong
    };

    #ifdef FISHING_METER_SWEEP
        constexpr int SWEEP_JITTER = FISHING_METER_SWEEP == 0 ? -1 : FISHING_METER_SWEEP;
    #endif

    constexpr const bot_skill& BOT = BOT_SKILLS[FISHING_AUTOPILOT - 1];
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

            create_line();
            create_meter();
            create_chain();
            reset();
        }

        // A new run (also "Fish again").
        void reset()
        {
            ++_run;
            _score = 0;
            _shown_total = 0;
            _casts = 0;
            _perfects = 0;
            _perfects_run = 0;
            _catches = 0;
            _knocked = 0;
            _best_kind = -1;
            _king_landed = false;
            _run_frames = 0;
            _cast_points = 0;
#ifdef FISHING_AUTOPILOT
            _cpu_peak = 0;
#endif
#ifdef SB_DEV
            _sprite_peak = 0;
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
            _escapees.clear();
            _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_SIDE_SIT);
            _player.set_position(CHAR_X, CHAR_PY - 80);
            _rod.set_visible(true);
            _cooler.set_tiles(bn::sprite_items::fishing_cooler.tiles_item(), 0);
            _flyer.set_visible(false);
            _king.reset();
            _helper.reset();
            _helper_label.clear();
            sb::panel_clear();
            _title_label.clear();
            _points_label.clear();
            _detail_label.clear();
            place_fish();
            place_obstacles();

            for(int i = 0; i < BUBBLE_COUNT; ++i)
            {
                _bubble_py[i] = -1;
                _bubbles[i].set_visible(false);
            }

#ifdef FISHING_TEST_KING_SCENE
            sb::progress::give_king_bait();
            _test_king_scene = true;
#endif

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
            move_escapees();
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
            _hint_label.set_visible(visible);
            _perfect_label.set_visible(visible);
            _pop_label.set_visible(visible);
            _badge_label.set_visible(visible);
            _cooler.set_visible(visible);

            for(bn::sprite_ptr& s : _bait_icons)
            {
                s.set_visible(visible);
            }

            if(! visible)
            {
                set_meter_visible(false);
                _flyer.set_visible(false);
            }
        }

        int score() const { return _score; }
        int best_kind() const { return _best_kind; }        // the biggest fish this run (-1: none)
        int catches() const { return _catches; }
        bool king_landed() const { return _king_landed; }
        int perfects() const { return _perfects_run; }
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
                text.append(sb::to_text(_catches));
                text.append(" fish! Top: ");
                text.append(FISH_TYPES[_best_kind].name);
            }

            return text;
        }

        void log_run_end() const
        {
            BN_LOG("fishing: run ", _run, " end score ", _score, " fish ", _catches, " perfect ", _perfects_run,
                   " knocked ", _knocked, " king ", _king_landed ? 1 : 0, " frames ", _run_frames);
#ifdef FISHING_AUTOPILOT
            BN_LOG("fishing: run ", _run, " cpu peak ", _cpu_peak);
#endif
#ifdef SB_DEV
            BN_LOG("fishing: run ", _run, " sprites peak ", _sprite_peak, "/128");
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
        int _bubble_x[BUBBLE_COUNT] = {};
        bn::fixed _bubble_py[BUBBLE_COUNT];
        bn::vector<fish, LANE_COUNT> _fish;
        bn::vector<escapee, MAX_ESCAPEES> _escapees;
        bn::vector<obstacle, OBSTACLE_COUNT> _obstacles;
        bn::optional<bn::sprite_ptr> _king;     // the King: his shadow in the hints, then himself in the cutscene
        bn::optional<bn::sprite_ptr> _helper;   // Billy (or his stand-in) in the cutscene
        sb::label _total_label, _hint_label, _perfect_label, _pop_label, _badge_label, _helper_label;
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
        int _perfects = 0;          // perfect casts towards the King this run (1st, 2nd: a hint; 3rd: the King)
        int _perfects_run = 0;      // perfect casts this run (for the log)
        int _catches = 0;
        int _knocked = 0;
        int _best_kind = -1;
        bool _king_landed = false;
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
        bn::fixed _king_x, _king_py;
        int _helper_x = 0;
        int _helper_character = -1;
#ifdef FISHING_TEST_KING_SCENE
        bool _test_king_scene = false;
#endif
        bool _dev_king = false;     // dev ROM: R+A asked for the cutscene on this cast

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
        int _shown_badge = -1, _shown_badge_x = 0, _shown_badge_y = 0;
#ifdef SB_DEV
        int _sprite_peak = 0;           // the most sprites in a frame of this run (logged at the end)
#endif

        // The how-to pages' own sprites (pages_open() .. pages_close()).
        bool _hud_before_pages = false;
        // pages_close() leaves the line, the meter and the HUD text for the next frame(): when it runs, the shared
        // pages code still holds its page's text sprites (and may open the pages again for the ornament card).
        bool _restore_pending = false;
        bn::optional<bn::sprite_ptr> _p_hook, _p_fish_a, _p_fish_b, _p_fish_c, _p_obstacle, _p_sparkle, _p_marker;
        bn::vector<bn::sprite_ptr, 4> _p_line;
        bn::vector<bn::sprite_ptr, 2> _p_meter;
        sb::label _p_text;
        const char* _p_text_shown = nullptr;

#ifdef FISHING_AUTOPILOT
        int _bot_press_at = 0;          // READY: the frame it presses A
        int _bot_lapse = 0;
#ifdef FISHING_METER_SWEEP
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
            _shown_badge = -1;
            _shown_hint = "-";      // (no hint is ever "-": the hint label is made again)
            update_hud();
            show_world();
            draw();
        }

        // ------------------------------------------------------------------ setting up a run
        static void new_fish(fish& f, bool from_side)
        {
            f.kind = random_kind();
            f.mode = fish_mode::SWIM;
            f.dir = sb::rand_range(0, 1) ? 1 : -1;
            f.x = from_side ? bn::fixed(f.dir > 0 ? FIELD_LEFT - 24 : FIELD_RIGHT + 24) :
                              bn::fixed(sb::rand_range(FIELD_LEFT + 16, FIELD_RIGHT - 16));
            f.anim = sb::rand_range(0, 63);
            f.py = f.lane_py;
        }

        void place_fish()
        {
            _fish.clear();

            for(int lane = 0; lane < LANE_COUNT; ++lane)
            {
                fish& f = _fish.emplace_back();
                f.lane_py = LANE_TOP + lane * LANE_GAP;
                new_fish(f, false);
            }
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
#ifdef FISHING_AUTOPILOT
            return bot_controls();
#else
            controls c;
            c.left = bn::keypad::left_held();
            c.right = bn::keypad::right_held();
            c.up = bn::keypad::up_held();
            c.b_held = bn::keypad::b_held();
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
#ifdef FISHING_AUTOPILOT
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
#ifdef FISHING_TEST_PERFECT
            forced = true;
#endif
#ifdef SB_DEV
            if(_in.l_held || _in.r_held)
            {
                forced = true;      // dev ROM: L+A a perfect cast, R+A the King's cutscene
                _dev_king = _in.r_held;
            }
#endif
#ifdef FISHING_TEST_KING_SCENE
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
                if(! sb::progress::has_king_bait())
                {
                    sb::progress::give_king_bait();
                }

                _perfects = bn::max(_perfects, 3);
                SB_EV("fishing dev king scene");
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

#ifdef FISHING_METER_SWEEP
            ++_sweep_casts;
            _sweep_perfect += _perfect;

            if(_sweep_casts % 100 == 0)
            {
                BN_LOG("fishing: sweep jitter ", FISHING_METER_SWEEP, " casts ", _sweep_casts, " perfect ",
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

                if(_perfect && sb::progress::has_king_bait())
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
            _king = bn::sprite_items::fishing_king.create_sprite(0, 0, 2);
            _king->set_camera(_camera);
            _king->set_bg_priority(3);
            _king->set_z_order(Z_BACK);
            _king->set_visible(false);

            if(_hint_level == 2)
            {
                _king->set_scale(bn::fixed(1.5));
            }

            hint(_hint_level == 1 ? "Something big swam by..." : "Was that... the King?!", 150);
            SB_EV("fishing king hint ", _hint_level);
        }

        int settle_frames() const
        {
            return _hint_level == 1 ? 130 : _hint_level == 2 ? 190 : SETTLE_FRAMES;
        }

        void update_settle()
        {
            if(_hint_level && _king)
            {
                // Hint 1: small, quick and far away (left to right). Hint 2: big and slow, closer (right to left).
                bool second = _hint_level == 2;
                _shadow_x += second ? bn::fixed(-1.9) : bn::fixed(3);
                int py = second ? HOOK_FLOOR - 26 : HOOK_FLOOR - 44;
                _king->set_position(_shadow_x, py - 80);
                _king->set_horizontal_flip(second);
                _king->set_visible(second ? (_phase_t / 3) % 4 != 0 : (_phase_t / 2) % 3 != 0);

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
                _king.reset();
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

        void update_rise()
        {
            steer();

            if(! _in.b_held)
            {
                _hook_py -= _in.up ? RISE_FAST : RISE_SPEED;
            }

            // The first cast of a run says the controls once at the bottom of the screen.
            if(_casts == 1 && _run == 1 && _phase_t == 1)
            {
                hint("^ faster   Hold B: wait", 240);
            }

            check_fish();
            check_obstacles();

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
                if(f.mode != fish_mode::SWIM || bn::abs(f.py - by) > 12)
                {
                    continue;
                }

                const fish_type& type = FISH_TYPES[f.kind];
                int cx = f.x.integer();
                int front = f.dir > 0 ? cx + type.mouth : cx + type.tail;
                int back = f.dir > 0 ? cx - type.tail : cx - type.mouth;

                if(bx >= back - 2 && bx <= front + 2 && bn::abs(f.py - by) <= type.half_h + 2)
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
            }

            BN_LOG("fishing: hooked ", type.name, " py ", f.py, " chain ", _chain.size());
            SB_EV("fishing hook ", type.name, " chain ", _chain.size(), " cast ", _casts);
            sb::sfx(bn::sound_items::sfx_bite);
            f.mode = fish_mode::EMPTY;
            f.timer = sb::rand_range(RESPAWN_MIN, RESPAWN_MAX);
            f.sprite.reset();
            f.shown_frame = -1;

            if(_chain.size() == CHAIN_SHOWN + 1)
            {
                SB_SHOT("fishing_chain_badge");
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
            hint("Bump! It got away", 90);
            BN_LOG("fishing: bumped ", type.name, ", lost ", FISH_TYPES[kind].name);
            SB_EV("fishing knock ", FISH_TYPES[kind].name, " on ", type.name, " chain ", _chain.size());
            sb::sfx(bn::sound_items::sfx_miss);

            if(_escapees.full())
            {
                _escapees.erase(_escapees.begin());
            }

            escapee& e = _escapees.emplace_back();
            e.kind = kind;
            e.x = _hook_x;
            e.py = _hook_py + 12;
            e.dir = _hook_x < 0 ? 1 : -1;
        }

        // ------------------------------------------------------------------ landing the cast
        void start_land()
        {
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

            if(_best_kind < 0 || type.points > FISH_TYPES[_best_kind].points)
            {
                _best_kind = kind;
            }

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
        void start_king()
        {
            _helper_character = sb::npc_role_filler(sb::npc_role::IGLOO_FISHER, sb::player_character());

            if(_helper_character < 0)
            {
                _helper_character = sb::player_character() == sb::chr::BILLY ? sb::chr::LILLIAN : sb::chr::BILLY;
            }

            BN_LOG("fishing: the King bites! helper ", sb::character_name(_helper_character));
            SB_EV("fishing king scene helper ", sb::character_name(_helper_character), " stood_in ",
                  sb::npc_role_stood_in(sb::npc_role::IGLOO_FISHER, sb::player_character()) ? 1 : 0);
            _king = bn::sprite_items::fishing_king.create_sprite(0, 0, 0);
            _king->set_camera(_camera);
            _king->set_bg_priority(2);
            _king->set_z_order(Z_FISH);
            _king->set_horizontal_flip(true);      // swims in from the right, facing left
            _king_x = _hook_x + 200;
            _king_py = bait_py() + 1;
            _king->set_position(_king_x, _king_py - 80);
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

        // The King's mouth on the hook (he faces left, so his mouth is on his left).
        bn::fixed king_x_on_hook() const
        {
            return _hook_x + 1 + FISH_TYPES[KING].mouth;
        }

        void update_king()
        {
            ++_king_t;
            int t = _king_t;

            switch(_king_step)
            {
            case king_step::ARRIVE:
                // The pond rumbles, then the King himself swims up to the bait.
                if(t == 1 || t == 70)
                {
                    sb::sfx(bn::sound_items::sfx_rumble);
                    _shake = 40;
                }

                if(t >= 30)
                {
                    _king_x = bn::max(king_x_on_hook(), _king_x - bn::fixed(1.9));
                }

                if(t >= 140)
                {
                    _king_x = king_x_on_hook();
                    sb::sfx(bn::sound_items::sfx_bite);
                    hint("The King bites!", 80);
                    next_king_step(king_step::BITE);
                }
                break;

            case king_step::BITE:
                _rod_frame = ROD_BENT;
                _king_x = king_x_on_hook() + ((t / 4) % 2) * 2;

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
                _king_x = king_x_on_hook() + ((t / 4) % 2) * 2;

                if(t == 30)
                {
                    _helper_label.set(CHAR_X, -72, "Help!", sb::text_color::YELLOW, sb::align::CENTER);
                }

                if(t >= 80)
                {
                    _helper_x = 136;
                    _helper = sb::character_sprite(_helper_character).create_sprite(_helper_x, CHAR_PY - 80,
                                                                                     sb::FRAME_SIDE_WALK_A);
                    _helper->set_camera(_camera);
                    _helper->set_bg_priority(2);
                    _helper->set_z_order(Z_FISH);
                    _helper->set_horizontal_flip(true);
                    next_king_step(king_step::HELP);
                }
                break;

            case king_step::HELP:
            {
                // Billy (or his stand-in) runs in from the right.
                _king_x = king_x_on_hook() + ((t / 4) % 2) * 2;
                _helper_x = bn::max(HELPER_STOP_X, _helper_x - 2);
                bool arrived = _helper_x == HELPER_STOP_X;
                _helper->set_x(_helper_x);
                _helper->set_tiles(sb::character_sprite(_helper_character).tiles_item(),
                                   arrived ? sb::FRAME_SIDE : (t / 6) % 2 ? sb::FRAME_SIDE_WALK_A :
                                                                             sb::FRAME_SIDE_WALK_B);

                if(t == 30)
                {
                    _helper_label.clear();
                }

                if(arrived && t > 30 && _helper_label.empty())
                {
                    _helper_label.set(HELPER_STOP_X, -72, "Pull!", sb::text_color::YELLOW, sb::align::CENTER);
                }

                if(t == 110)
                {
                    SB_SHOT("fishing_king_help");
                }

                if(t >= 130)
                {
                    _helper_label.clear();
                    next_king_step(king_step::PULL);
                }
                break;
            }

            case king_step::PULL:
            {
                // Together they pull him up, heave by heave.
                constexpr int PULL_FRAMES = 240;
                bn::fixed f = bn::fixed(bn::min(t, PULL_FRAMES)) / PULL_FRAMES;
                int heave = ((t / 20) % 2) ? 3 : 0;
                _hook_py = bn::fixed(HOOK_FLOOR) - bn::fixed(HOOK_FLOOR - WATER_PY - 4) * f - heave;
                _hook_x += (bn::fixed(HOLE_X) - _hook_x) / 40;
                _king_x = king_x_on_hook() + ((t / 5) % 2);
                int pose = (t / 20) % 2 ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE;
                _helper->set_tiles(sb::character_sprite(_helper_character).tiles_item(), pose);

                if(t % 40 == 0)
                {
                    sb::sfx(bn::sound_items::sfx_reel);
                }

                if(t >= PULL_FRAMES)
                {
                    _hook_wet = false;
                    _splash_t = 0;
                    sb::sfx(bn::sound_items::sfx_splash);
                    _hook_x = HOLE_X;
                    next_king_step(king_step::SPLASH);
                }
                break;
            }

            case king_step::SPLASH:
            {
                // He leaps out of the hole and lands on the ice; everyone cheers.
                constexpr int LEAP = 60;
                bn::fixed f = bn::fixed(bn::min(t, LEAP)) / LEAP;
                bn::fixed x0 = HOLE_X + 30, x1 = 46;
                bn::fixed py0 = WATER_PY + 8, py1 = 48;
                _king_x = x0 + (x1 - x0) * f;
                _king_py = py0 + (py1 - py0) * f - bn::fixed(46) * 4 * f * (1 - f);
                _hook_x = _king_x - FISH_TYPES[KING].mouth - 1;
                _hook_py = _king_py - 6;

                if(t == LEAP)
                {
                    sb::sfx(bn::sound_items::sfx_land);
                    _player.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_CHEER);
                    _helper->set_tiles(sb::character_sprite(_helper_character).tiles_item(), sb::FRAME_CHEER);
                    _rod_frame = ROD_OUT;
                    sb::progress::add_king_caught();
                    _king_landed = true;
                    _best_kind = KING;
                    ++_catches;
                    sb::play_jingle(bn::music_items::jingle_record);
                }

                if(t == LEAP + 14)
                {
                    SB_SHOT("fishing_king_splash");
                }

                if(t >= LEAP + 60)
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

            if(_king_step == king_step::ARRIVE || _king_step == king_step::BITE || _king_step == king_step::PULL)
            {
                _king_py = bait_py() + 1;
            }

            if(_king)
            {
                int frame = (_king_t / (_king_step == king_step::ARRIVE ? 14 : 5)) % 2;
                _king->set_tiles(bn::sprite_items::fishing_king.tiles_item(), frame);

                if(_king_step != king_step::CHEER)
                {
                    _king->set_position(_king_x, _king_py - 80);
                }
            }

            // The player hangs on (shaking a little) from the bite until he's landed.
            bool hanging_on = _king_step >= king_step::BITE && _king_step <= king_step::PULL;
            _player.set_x(CHAR_X + (hanging_on ? (_king_t / 3) % 2 : 0));
        }

        // The celebration: a box with the King, big and sparkling, and his points.
        void start_celebration()
        {
            _score += KING_POINTS;
            _cast_points += KING_POINTS;
            _cooler.set_tiles(bn::sprite_items::fishing_cooler.tiles_item(), 3);
            sb::panel(5, 1, 20, 13);
            _total_label.set_visible(false);
            _cooler.set_visible(false);
            _king->remove_camera();
            _king->set_bg_priority(0);
            _king->set_z_order(Z_FRONT);
            _king->set_horizontal_flip(false);
            _king->set_scale(2);
            _king->set_position(0, -28);
            _title_label.set(0, -58, "King of the Pond!", sb::text_color::BLUE, sb::align::CENTER);
            bn::string<24> points("+");
            points.append(sb::to_text(KING_POINTS));
            _points_label.set(0, 4, points, sb::text_color::GREEN, sb::align::CENTER);
            bn::string<40> with("Landed with ");
            with.append(sb::character_name(_helper_character));
            with.append("!");
            _detail_label.set(0, 20, with, sb::text_color::DARK, sb::align::CENTER);
            sb::sfx(bn::sound_items::sfx_record);
            BN_LOG("fishing: King landed, caught ", sb::progress::king_caught_count(), " times, score ", _score);
            SB_EV("fishing king landed count ", sb::progress::king_caught_count(), " score ", _score);
        }

        void end_celebration()
        {
            sb::panel_clear();
            _total_label.set_visible(_hud_visible);
            _cooler.set_visible(_hud_visible);
            _title_label.clear();
            _points_label.clear();
            _detail_label.clear();
            _king.reset();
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

                if(f.mode == fish_mode::EMPTY)
                {
                    if(--f.timer <= 0)
                    {
                        new_fish(f, true);
                    }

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
                // (hidden under the King's celebration box)
                _total_label.set_visible(_hud_visible && ! (_phase == phase::KING && _king_step == king_step::CHEER));
            }

            int bait_left = CASTS - _casts;

            if(bait_left != _shown_bait)
            {
                _shown_bait = bait_left;

                for(int i = 0; i < CASTS; ++i)
                {
                    _bait_icons[i].set_tiles(bn::sprite_items::fishing_bait.tiles_item(), i < bait_left ? 0 : 1);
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

        // The fish on the line: the first CHAIN_SHOWN dangle mouth up, one under the other; the rest are a badge.
        // In LAND they leave from the top, one by one, into the cooler.
        void draw_chain(bool shown)
        {
            int attach = hook_py() + 7;
            int x = _hook_x.integer() + 1;
            int first = _phase == phase::LAND && _land_t >= 0 ? _land_index + 1 : 0;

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

            // "+N" for the fish past the first three.
            int extra = shown ? _chain.size() - first - CHAIN_SHOWN : 0;
            int bx = x + 12;
            int by = bn::min(attach - _cam_py - 80 - 6, 70);

            if(extra != _shown_badge || (extra > 0 && (bx != _shown_badge_x || by != _shown_badge_y)))
            {
                _shown_badge = extra;
                _shown_badge_x = bx;
                _shown_badge_y = by;

                if(extra > 0)
                {
                    bn::string<8> text("+");
                    text.append(sb::to_text(extra));
                    _badge_label.set(bx, by, text, sb::text_color::YELLOW);
                    _badge_label.set_visible(_hud_visible);
                }
                else
                {
                    _badge_label.clear();
                }
            }
        }

        void draw()
        {
            int lx = _hook_x.integer();
            int bottom = hook_py();
            int top_py = tip_py() + 1;
            bool flying = _phase == phase::FLY;
            bool celebrating = _phase == phase::KING && _king_step >= king_step::SPLASH;   // he's out: no line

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

            // "!" by the hook when the King bites.
            bool bite = _phase == phase::KING && _king_step == king_step::BITE;
            _bang.set_visible(bite);

            if(bite)
            {
                _bang.set_position(lx + 4, bottom - 18 - 80);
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

#ifdef FISHING_AUTOPILOT
        // ------------------------------------------------------------------ the autopilot
        void bot_plan_cast()
        {
            // The marker starts at 0 going up: it reaches value v after v / METER_SPEED frames.
            int sweep = (bn::fixed(100) / METER_SPEED).integer();
#ifdef FISHING_METER_SWEEP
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

            // The fish worth going for: above the hook, within reach before the line passes its lane.
            int best = -1;
            int best_score = 0;
            int best_x = hx;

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

                // Where the fish will be when the line gets to its lane (at the slow rise).
                int frames = (bn::fixed(dy) / RISE_SPEED).integer();
                int fx = (f.x + FISH_TYPES[f.kind].speed * f.dir * frames).integer();
                fx = bn::max(FIELD_LEFT + 8, bn::min(FIELD_RIGHT - 8, fx));
                int reach_x = (STEER_SPEED * frames).integer() + 6;

                if(bn::abs(fx - hx) > reach_x)
                {
                    continue;
                }

                int value = FISH_TYPES[f.kind].points * 4 - dy - bn::abs(fx - hx) / 2;

                if(best < 0 || value > best_score)
                {
                    best = i;
                    best_score = value;
                    best_x = fx;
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

            if(goal_x < hx - 1)
            {
                c.left = true;
            }
            else if(goal_x > hx + 1)
            {
                c.right = true;
            }

            if(best >= 0)
            {
                // Hold B for a fish in its lane right above that's still on its way over.
                int dy = by - _fish[best].py;
                c.b_held = BOT.waits && dy <= 3 && bn::abs(best_x - hx) > 4;
            }
            else
            {
                c.up = BOT.use_up;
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
        { sb::KEY_DPAD, "", "Steer" },
        { sb::KEY_DPAD, "^", "Faster" },
        { sb::KEY_B, "Hold B", "Wait" },
    };
    constexpr sb::controls_label BUMP_LABELS[] = {
        { sb::KEY_DPAD, "", "Steer clear" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Cast", CAST_LABELS, "More power: deeper. 3 casts.", sb::KEY_A },
        { "Reel", REEL_LABELS, "Just touch a fish to hook it.", sb::KEY_DPAD | sb::KEY_B },
        { "Bumps", BUMP_LABELS, "A bump knocks off your newest fish.", sb::KEY_DPAD },
        { "Pause", PAUSE_LABELS, "Bigger, shinier fish score more!", sb::KEY_START },
    };
    enum controls_page_index { PAGE_CAST, PAGE_REEL, PAGE_BUMP, PAGE_PAUSE };

    // The part of the pond each page shows through the Miyoo's screen (pond x and row of its top-left corner).
    constexpr int PAGE_VIEW[4][2] = { { -104, 14 }, { -36, 220 }, { -60, 300 }, { -60, 380 } };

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
        _hint_label.clear();
        _badge_label.clear();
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
                                  &*_p_marker })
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
            // The line rises; steer to a fish: hooked. Hold B: wait for the next one. Up: faster.
            int k = t % 200;
            int hx = 0;
            bn::fixed hpy = view_py + 44;

            if(k < 50)
            {
                hpy -= bn::fixed(k) * bn::fixed(0.3);
                hx = -30 + k * 3 / 5;
                state.pressed = sb::KEY_DPAD;
                state.dpad = 1;
            }
            else if(k < 120)
            {
                hpy -= 15;

                if(k >= 70)
                {
                    state.pressed = sb::KEY_B;
                }
            }
            else
            {
                hpy -= 15 + bn::fixed(k - 120) * bn::fixed(0.6);
                state.pressed = sb::KEY_DPAD;
            }

            int hook = hpy.integer();
            put(_p_hook, hx + 1, hook + 4);
            line_to(hx, hook);
            int attach = hook + 7;

            // Fish 1 swims into the hook at k 50, fish 2 comes over while B waits (k 70..105).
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
                text = "^ faster";
                text_ly = 8;
            }
            else if(k >= 70)
            {
                text = "Hold B: wait";
                text_ly = 8;
            }
            break;
        }

        case PAGE_BUMP:
        {
            // Two fish on the line; the hook bumps a branch: the newest one swims away.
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
                text = "Bump!";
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

    // The biggest fish record (record_slot::FISHING_BIGGEST, docs/decisions/0017-record-slots.md): points * 16 +
    // kind + 1, so a fish worth more points is bigger, and the name still reads right if the points change.
    int biggest_fish_value(int kind)
    {
        return FISH_TYPES[kind].points * 16 + kind + 1;
    }

    // "Golden Carp" (compact: "Carp"), the fish in a biggest-fish value, or empty for no record.
    const char* biggest_fish_name(int value, bool compact)
    {
        int kind = (value - 1) % 16;

        if(value <= 0 || kind >= KIND_COUNT)
        {
            return "";
        }

        return compact ? FISH_TYPES[kind].short_name : FISH_TYPES[kind].name;
    }

    // "Golden Carp by Ella" (compact: "Carp  Ella", which fits the High scores rows), or empty if nobody has
    // landed a fish yet.
    bn::string<40> biggest_fish_text(bool compact)
    {
        bn::string<40> text;
        int value = sb::extra_score(sb::record_slot::FISHING_BIGGEST);
        const char* name = biggest_fish_name(value, compact);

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
        // power-off during the banner must not lose them. (The banner plays the jingle: then we don't.)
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
        sb::label title, result, detail, best, biggest_label, record_label;
        title.set(0, -71, game.king_landed() ? "King of the Pond!" : "3 casts done!", sb::text_color::BLUE,
                  sb::align::CENTER);

        bn::string<40> text("Score: ");
        text.append(sb::to_text(game.score()));
        result.set(0, -55, text, sb::text_color::DARK, sb::align::CENTER);
        detail.set(0, -39, game.detail(), sb::text_color::DARK, sb::align::CENTER);

        // The two records: the best score, and the biggest fish anyone has landed.
        bn::string<48> best_text("Best score: ");
        bn::string<40> record_text = sb::fishing_best_text(false);
        best_text.append(record_text.empty() ? bn::string_view("---") : bn::string_view(record_text));
        best.set(0, -15, best_text, sb::text_color::RED, sb::align::CENTER);

        bn::string<48> biggest_text("Biggest: ");
        bn::string<40> fish_text = biggest_fish_text(true);
        biggest_text.append(fish_text.empty() ? bn::string_view("---") : bn::string_view(fish_text));
        biggest_label.set(0, -1, biggest_text, sb::text_color::RED, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if((record || biggest) && t % 20 == 0)
            {
                record_label.set(0, 18, record ? "{ NEW RECORD! {" : "{ NEW BIGGEST FISH! {", sb::text_color::YELLOW,
                                 sb::align::CENTER);
            }

            sb::update();
        }

        if(record || biggest)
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

// Ice Fishing's other record for the High scores screen (sb_games.h: game_info::mode_record): the biggest single
// fish anyone has landed (record_slot::FISHING_BIGGEST), "Biggest  Carp  Ella" (short: the "Other modes" row is
// "Ice Fishing Biggest  King  Alyssa" at its widest). It shows on the High scores details page under the best
// score, and on the "Other modes" page.
bool sb::fishing_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index != 0)
    {
        return false;
    }

    name = "Biggest";
    text = biggest_fish_text(true);
    return true;
}

void sb::fishing_run()
{
#ifdef FISHING_TEST_PLAYER
    set_player_character(FISHING_TEST_PLAYER);      // test builds: play as this character id (2 = Billy)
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
                    break;
                }

                game.log_run_end();
                SB_EV("fishing run end score ", game.score(), " fish ", game.catches(), " perfect ", game.perfects(),
                      " king ", game.king_landed() ? 1 : 0, " frames ", game.run_frames());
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
