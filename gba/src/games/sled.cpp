// Sled Dash: a downhill time trial on the Big Hill, plus an Endless ride.
//
// Two modes (the mode picker, sb::mode_menu; docs/decisions/0008-game-redesigns.md):
// - Time Trial (the main mode, ornaments): pick a course (Easy, Medium or Hard). Every course is the same each
//   time you ride it, so you can learn it and beat your best time. Steer through the slalom gates (a missed
//   gate adds MISSED_GATE_PENALTY), hit the snow ramps to fly over logs, and dodge trees, rocks and snowmen (a
//   crash costs you speed). Hold B to brake and carve (slower, sharper turns). (There used to be a "tuck" on
//   A: too fast to dodge anything.)
// - Endless (high score only, record_slot::SLED_ENDLESS, no ghost): a random hill made of sections (open
//   snow, slalom, jump, forest, chute; see "Endless mode" below) laid out just ahead of the sled, so every
//   run is different. It speeds up every ENDLESS_PACES[].every pixels, and the 3rd crash ends the run.
//   No brake (B does nothing). Gates are optional: each one scores GATE_POINTS times the streak (gates in a
//   row), up to STREAK_CAP (x20 = 200 a gate, "x20 MAX"; stage 3, decision 0023: it used to have no limit).
//   Score = metres (PX_PER_METRE pixels) + gate bonus. Quitting from the pause menu keeps the score. Dev ROM
//   variant sled_endless_pace: Normal/Gentle/Steep. Dev test switch SLED_TEST_STREAK=<n> starts every Endless
//   ride on a streak of n (18: two gates reach the cap); every gate logs "EV sled gate streak <n> x<m> +<points>".
// Ramps: a ramp throws you forward at LAUNCH_SPEED or faster, so the log behind it is always cleared, at
//   any speed (Adam's checkpoint playtest: on Easy every jump used to land on the log).
// How to play: picture pages (CONTROLS_PAGES, sled_controls; sb_controls.h), then the shared next-ornament card.
//
// View: top-down 3/4. The sled stays in the upper part of the screen and the course scrolls UP past it.
// Everything is drawn at ZOOM (80%) so you can see further down the hill. All the game logic works in
// unzoomed "course" coordinates (as before the zoom); only draw_x() / draw_y() scale things for the screen.
// Records: the best time on each course (sb_save extra records SLED_RECORD_SLOT + course).
// Ghost: your best run on each course is saved too (SRAM from GHOST_SRAM_OFFSET, see
// docs/decisions/0003-sram-map.md) and rides along as a see-through sled.
//
// Art: tools/art/make_sled.py -> graphics/sled/. Music: sled_song.
#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_color.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sram.h"
#include "bn_unique_ptr.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_sled_hill.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_sled_banner.h"
#include "bn_sprite_items_sled_course.h"
#include "bn_sprite_items_sled_fx.h"
#include "bn_sprite_items_sled_obstacles.h"
#include "bn_sprite_items_sled_puff.h"
#include "bn_sprite_items_sled_ramp.h"
#include "bn_sprite_items_sled_sled.h"
#include "bn_sprite_items_sled_track.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_games.h"
#include "sb_save.h"
#include "sb_snow.h"
#include "sb_text.h"
#include "sb_ui.h"
#include "sb_variants.h"

namespace
{
    // ---------------------------------------------------------------------------- tuning
    // Speeds are in pixels per frame (60 frames per second). Distances along the course are in pixels.

    // The three courses. Everything about how hard a course is lives in one row.
    struct course_def
    {
        const char* name;
        int length;             // pixels from the start to the finish line
        int gate_min, gate_max; // distance between gates
        int gate_half;          // half the width of a gate (between the poles)
        int swing_min, swing_max; // how far left/right of the middle the gates sit
        int ramp_every;         // a ramp (with a log after it) every this many gates
        int obstacles;          // obstacles between two gates (plus 0..1 random)
        int clearance;          // obstacles stay at least this far from the line between two gates
        bn::fixed cruise;       // normal top speed
        unsigned seed;          // the course layout (same every time)
    };

    constexpr course_def COURSES[3] = {
        //  name      length  gates      half  swing     ramp obst clear cruise seed
        { "Easy",   4200,   280, 340,  29,   22, 44,   6,   1,   28,   2.0,  1201 },
        { "Medium", 5300,   240, 300,  24,   30, 56,   4,   2,   22,   2.35, 7703 },
        { "Hard",   6400,   200, 260,  20,   36, 66,   3,   3,   18,   2.7,  4419 },
    };
    constexpr int COURSE_COUNT = 3;

    constexpr bn::fixed BRAKE_SPEED = 0.5;      // hold B: top speed x this ...
    constexpr bn::fixed BRAKE_STEER = 1.4;      // ... and you turn sharper
    constexpr bn::fixed SPEED_EASE_UP = bn::fixed(1) / 50;   // how quickly you pick up speed
    constexpr bn::fixed SPEED_EASE_DOWN = bn::fixed(1) / 16; // ... and lose it

    constexpr int MISSED_GATE_PENALTY = 120;    // frames (2 seconds) added for every missed gate
    constexpr int AIR_FRAMES = 42;              // time in the air after a ramp
    constexpr int AIR_HEIGHT = 16;              // how high the sled flies
    constexpr bn::fixed RAMP_BONUS = 0.5;       // extra speed when you land
#ifdef SLED_TEST_NO_LAUNCH
    constexpr bn::fixed LAUNCH_SPEED = 0;       // test builds: the old jumps (no throw), to compare
#else
    constexpr bn::fixed LAUNCH_SPEED = 2.5;     // a ramp throws you forward at least this fast, so every jump clears
                                                // its log (LOG_AFTER_RAMP), whatever your speed: braking, Easy's
                                                // 2.0, Endless's start. The log has to be 8 px behind the sled when
                                                // you land: from a ramp 8 px ahead that's 92 px of flight, 2.19 px
                                                // a frame for AIR_FRAMES; 2.5 flies 105 (13 px to spare).
#endif
    constexpr int LOG_AFTER_RAMP = 76;          // the log lies this far past its ramp (courses and Endless)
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

    // Where the sled rides and how far it can go sideways (course coordinates: the y of things on the course
    // is SLED_Y + their distance below the sled).
    constexpr int SLED_Y = -36;
    constexpr int SLED_X_LIMIT = 84;
    constexpr int START_CLEAR = 220;            // pixels of open hill before the first gate
    constexpr int SPAWN_AHEAD = 200;            // things appear this far below the sled (just off screen)
    constexpr int DESPAWN_Y = -104;
    constexpr int FINISH_COAST_FRAMES = 80;     // gliding to a stop after the finish line
    constexpr int MENU_SLED_X = -16;            // the sled waits here while the mode menu covers the middle, and
                                                // slides back to x 0 during the countdown (runs start at 0)

    // Zoomed out: the course is drawn at ZOOM, with the sled at screen y SLED_DRAW_Y. At 80% with the sled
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

    // The ghost: your best run on each course, a sample every GHOST_EVERY frames (up to GHOST_MAX samples,
    // ~100 s), saved in SRAM after the main save (sb_save uses bytes 0..2047).
    constexpr int GHOST_EVERY = 4;
    constexpr int GHOST_MAX = 1536;
    constexpr int GHOST_SRAM_OFFSET = 4096;
    constexpr int GHOST_SRAM_STRIDE = 4864;     // bytes per course
    constexpr bn::fixed GHOST_ALPHA = 0.5;

    struct ghost_run
    {
        char tag[8];                // "SBGHOST1"
        int course;
        int character;
        int count;                  // samples used
        signed char x[GHOST_MAX];   // sled x
        unsigned short d[GHOST_MAX]; // distance travelled
        unsigned checksum;
    };

    static_assert(sizeof(ghost_run) <= GHOST_SRAM_STRIDE);
    static_assert(GHOST_SRAM_OFFSET + 3 * GHOST_SRAM_STRIDE <= 32 * 1024);
    static_assert(GHOST_SRAM_OFFSET == sb::sram_sled_ghosts_offset &&
                  3 * GHOST_SRAM_STRIDE <= sb::sram_sled_ghosts_size, "the ghosts must stay in their SRAM range");

    constexpr char GHOST_TAG[8] = { 'S', 'B', 'G', 'H', 'O', 'S', 'T', '1' };

    unsigned ghost_checksum(const ghost_run& g)
    {
        const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&g);
        unsigned sum = 0x5eed;

        for(int i = 0; i < int(sizeof(ghost_run) - sizeof(unsigned)); ++i)
        {
            sum = (sum << 5) + sum + bytes[i];
        }

        return sum;
    }

    // Pools.
    constexpr int OBJECT_POOL = 40;             // (Endless's dense forest rows need more than 32)
    constexpr int TRACK_POOL = 14;
    constexpr int PUFF_POOL = 8;
    constexpr int SNOWFLAKES = 12;
    constexpr int TRACK_STEP = 6;
    constexpr int MAX_ITEMS = 300;              // gates, obstacles, ramps, logs and the finish (Hard uses ~150).
                                                // The trees along the edges are not stored: see edge_trees.
                                                // (Endless keeps only the items ahead of the sled: < 100.)

    // Records: sb_save extra record slots SLED_RECORD_SLOT .. +2 (Easy, Medium, Hard).
    constexpr int SLED_RECORD_SLOT = sb::record_slot::SLED_FIRST;
    constexpr int SLED_RECORD_BASE = 1000000;   // record value = this - time in hundredths (higher = better)

    // ------------------------------------------------------------------------ Endless mode
    // Record: sb_save extra record slot SLED_ENDLESS_SLOT, the best score (higher = better, 0 = none).
    constexpr int SLED_ENDLESS_SLOT = sb::record_slot::SLED_ENDLESS;
    constexpr int ENDLESS_CRASHES = 3;          // the 3rd crash ends the run
    constexpr int PX_PER_METRE = 10;            // score: one point per metre ...
    constexpr int GATE_POINTS = 10;             // ... plus this x the streak for every gate (x12 = 120) ...
    constexpr int STREAK_CAP = 20;              // ... up to x20 (200 a gate): the streak's box says "x20 MAX"
    constexpr int STREAK_BOX_X = 25, STREAK_BOX_Y = 2, STREAK_BOX_W = 5;   // the streak's box (tiles), under the hearts
    constexpr int ENDLESS_AHEAD = 520;          // lay out sections until this far below the sled
    constexpr int ENDLESS_TIER_EVERY = 2400;    // pixels (240 m) per difficulty tier: tighter gates, more trees
    constexpr int ENDLESS_TIER_MAX = 6;
#ifdef SLED_TEST_REBASE
    constexpr int ENDLESS_REBASE = SLED_TEST_REBASE;    // test builds: move distances back often, to test it
#else
    constexpr int ENDLESS_REBASE = 16384;       // distances are moved back by this once the sled passes 2x it
                                                // (bn::fixed overflows above ~500 000: DEVELOPMENT_NOTES §10)
#endif
    constexpr int ENDLESS_WIPEOUT_FRAMES = 90;  // sliding to a stop after the last crash

    // How it speeds up. One row per option of the dev ROM variant sled_endless_pace (the gift ROM plays row 0).
    struct endless_pace
    {
        bn::fixed start;        // top speed at the start (Easy's course is 2.0, Hard's 2.7)
        bn::fixed step;         // + this at every "Faster!" ...
        int every;              // ... every this many pixels
        bn::fixed top;          // and never more than this
    };

    constexpr endless_pace ENDLESS_PACES[] = {
        { 2.1, 0.15, 1500, 4.0 },   // Normal: top speed after ~1950 m
        { 2.0, 0.1, 1800, 3.6 },    // Gentle
        { 2.3, 0.2, 1300, 4.4 },    // Steep
    };
    static_assert(sizeof(ENDLESS_PACES) / sizeof(ENDLESS_PACES[0]) ==
                  sb::variant_option_count(sb::variant_id::SLED_ENDLESS_PACE));

    // The kinds of section the Endless hill is made of (see sled_game::endless_section()).
    enum section_type { SEC_OPEN, SEC_SLALOM, SEC_JUMP, SEC_FOREST, SEC_CHUTE, SEC_COUNT };
    [[maybe_unused]] constexpr const char* SECTION_NAMES[SEC_COUNT] = { "open", "slalom", "jump", "forest", "chute" };

    // ------------------------------------------------------------------------ art layout
    constexpr int SPRITE_PRIORITY = 2;
    constexpr int TRACK_PRIORITY = 3;
    constexpr int BG_PRIORITY = 3;

    enum item_type
    {
        IT_PINE, IT_SNOWY_PINE, IT_ROCK, IT_ROCKS, IT_SNOWMAN,      // = frames in sled_obstacles
        IT_GATE, IT_RAMP, IT_LOG, IT_FINISH
    };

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
    constexpr int FOOT_OFFSET = 12;
    constexpr int SLED_FOOT_OFFSET = 12;
    constexpr int RIDER_DY = -4;

    // Depth: only a few z values (Butano has 16 sprite sort layers in total).
    constexpr int Z_FX = -3;
    constexpr int Z_FRONT = -2;
    constexpr int Z_RIDER = -1;
    constexpr int Z_SLED = 0;
    constexpr int Z_BEHIND = 1;

    int z_for(int foot_y)
    {
        return foot_y > SLED_Y + SLED_FOOT_OFFSET ? Z_FRONT : Z_BEHIND;
    }

    // One thing on the course, at distance d from the start.
    struct course_item
    {
        int d;
        short x;
        char type;
        char variant;   // gate colour, obstacle flip
    };

    // A tiny random generator just for laying out courses, so each course is the same every time.
    struct course_random
    {
        unsigned state;

        int range(int lo, int hi)
        {
            state = state * 1103515245u + 12345u;
            return lo + int((state >> 16) % unsigned(hi - lo + 1));
        }
    };

    // The trees along both edges of the course, made a pair at a time as the sled gets near them.
    struct edge_trees
    {
        static constexpr int FIRST = 60;

        course_random rnd;
        int next_d = FIRST;             // distance of the next pair
        int end_d = 0;
        course_item pending[2];
        int pending_count = 0;
        int pending_index = 0;

        void reset(const course_def& c)
        {
            rnd = { c.seed };
            next_d = FIRST;
            end_d = c.length + 120;
            pending_count = 0;
            pending_index = 0;
        }

        // Endless: trees all the way down, from a random seed.
        void reset_endless(unsigned seed)
        {
            rnd = { seed };
            next_d = FIRST;
            end_d = 0x3fffffff;
            pending_count = 0;
            pending_index = 0;
        }

        // Endless: moves every distance back by `by` (sled_game::endless_rebase()).
        void shift(int by)
        {
            next_d -= by;

            for(course_item& it : pending)
            {
                it.d -= by;
            }
        }

        // The next tree, if it is within `ahead` of distance `travel`.
        bool next(int travel, int ahead, course_item& out)
        {
            if(pending_index == pending_count)
            {
                if(next_d >= end_d)
                {
                    return false;
                }

                // 7 random numbers per pair, then 1 for the gap to the next pair (see skip()).
                // (Further out than before the zoom, so they line the screen's edges. Out of reach of the
                // sled: SLED_X_LIMIT + half a sled < 100 - half a tree. The ranges don't change how many
                // random numbers are used, so the courses keep their layout.)
                int left_x = -rnd.range(100, 138);
                int left_type = rnd.range(0, 1) ? IT_PINE : IT_SNOWY_PINE;
                int left_flip = rnd.range(0, 1);
                int right_d = next_d + rnd.range(10, 30);
                int right_x = rnd.range(100, 138);
                int right_type = rnd.range(0, 1) ? IT_PINE : IT_SNOWY_PINE;
                int right_flip = rnd.range(0, 1);
                pending[0] = { next_d, short(left_x), char(left_type), char(left_flip) };
                pending[1] = { right_d, short(right_x), char(right_type), char(right_flip) };
                pending_count = 2;
                pending_index = 0;
                next_d += rnd.range(36, 64);
            }

            if(pending[pending_index].d - travel > ahead)
            {
                return false;
            }

            out = pending[pending_index++];
            return true;
        }

        // Moves `rnd` past the random numbers the edge trees use (the course is laid out after them).
        static void skip(const course_def& c, course_random& rnd)
        {
            for(int d = FIRST; d < c.length + 120; d += rnd.range(36, 64))
            {
                for(int i = 0; i < 7; ++i)
                {
                    rnd.range(0, 1);
                }
            }
        }
    };

    void build_course(int course, bn::vector<course_item, MAX_ITEMS>& items)
    {
        const course_def& c = COURSES[course];
        course_random rnd = { c.seed };
        items.clear();

        auto add = [&](int d, int x, int type, int variant) {
            BN_ASSERT(! items.full(), "Sled course ", course, " has more than MAX_ITEMS items");
            items.push_back({ d, short(x), char(type), char(variant) });
        };

        auto pick_obstacle = [&]() {
            int roll = rnd.range(0, 99);
            return roll < 42 ? IT_PINE : roll < 62 ? IT_SNOWY_PINE : roll < 82 ? IT_ROCK : roll < 91 ? IT_ROCKS : IT_SNOWMAN;
        };

        int d = START_CLEAR;
        int x = 0;
        int gate = 0;
        int until_ramp = c.ramp_every;

        // The trees along both edges are made while you ride (edge_trees), not stored: there are ~250 of
        // them on Hard, which used to fill the list and cut the course off (no finish line). Skip the same
        // random numbers here so every course keeps the layout it had before.
        edge_trees::skip(c, rnd);

        while(d < c.length - 160)
        {
            int side = gate % 2 == 0 ? 1 : -1;
            int nx = side * rnd.range(c.swing_min, c.swing_max);
            add(d, nx, IT_GATE, gate % 2);
            ++gate;

            int nd = d + rnd.range(c.gate_min, c.gate_max);

            if(nd >= c.length - 160)
            {
                break;
            }

            int nx2 = -side * rnd.range(c.swing_min, c.swing_max);

            auto line_x = [&](int dd) {
                return nx + (nx2 - nx) * (dd - d) / (nd - d);
            };

            // Sometimes a ramp on the racing line, and a log across the line right after it.
            bool ramp_here = --until_ramp == 0;

            if(ramp_here)
            {
                until_ramp = c.ramp_every;
                int rd = d + (nd - d) * 30 / 100;
                add(rd, line_x(rd), IT_RAMP, 0);
                int ld = rd + LOG_AFTER_RAMP;
                add(ld, line_x(ld), IT_LOG, 0);
            }

            // Obstacles off the racing line.
            int count = c.obstacles + rnd.range(0, 1);

            for(int i = 0; i < count; ++i)
            {
                for(int attempt = 0; attempt < 10; ++attempt)
                {
                    int od = rnd.range(d + 50, nd - 50);
                    int ox = rnd.range(-80, 80);

                    if(bn::abs(ox - line_x(od)) < c.clearance + 14)
                    {
                        continue;
                    }

                    if(ramp_here && od > d + (nd - d) * 20 / 100 && od < d + (nd - d) * 30 / 100 + 110)
                    {
                        continue;   // keep the ramp and its landing clear
                    }

                    add(od, ox, pick_obstacle(), rnd.range(0, 1));
                    break;
                }
            }

            d = nd;
            x = nx2;
        }

        (void) x;
        add(c.length, 0, IT_FINISH, 0);
        BN_LOG("Sled course ", course, ": ", items.size(), " items, ", gate, " gates");

        // Sort by distance (insertion sort: a few hundred items, once per run).
        for(int i = 1; i < items.size(); ++i)
        {
            course_item key = items[i];
            int j = i - 1;

            while(j >= 0 && items[j].d > key.d)
            {
                items[j + 1] = items[j];
                --j;
            }

            items[j + 1] = key;
        }

        BN_ASSERT(items.back().type == IT_FINISH, "Sled course ", course, " doesn't end with the finish line");
    }

    int count_gates(const bn::vector<course_item, MAX_ITEMS>& items)
    {
        int n = 0;

        for(const course_item& it : items)
        {
            n += it.type == IT_GATE;
        }

        return n;
    }

    // "41.3" (seconds with one decimal) from hundredths of a second.
    bn::string<12> time_text(int hundredths)
    {
        bn::string<12> text(sb::to_text(hundredths / 100));
        text.append(".");
        text.append(sb::to_text((hundredths / 10) % 10));
        return text;
    }

    int frames_to_hundredths(int frames)
    {
        return frames * 100 / 60;
    }

    struct world_obj
    {
        bn::optional<bn::sprite_ptr> a, b;
        course_item it = {};    // a copy (edge trees are not in the course list)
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

    // Endless: the clear way down through a section, as points joined by straight lines. Obstacles keep away
    // from it, so there's always a way through (gates sit on it; you can also leave it, at your own risk).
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

    // Endless: a move from x towards `to` over `dd` pixels of hill, no steeper than `slope_pct` (sideways pixels
    // per 100 down). 35 is safe at the top speed: STEER_MAX 2 px/frame against 4 px/frame down, minus the slide.
    int reach(int from, int to, int dd, int slope_pct)
    {
        int most = dd * slope_pct / 100;
        return bn::clamp(to, from - most, from + most);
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
            _ghost_sled(bn::sprite_items::sled_sled.create_sprite(0, 200, 0)),
            _zoom(bn::sprite_affine_mat_ptr::create()),
            _zoom_flipped(bn::sprite_affine_mat_ptr::create()),
            _snow(SNOWFLAKES, 1),
            _ghost(bn::make_unique<ghost_run>()),
            _recording(bn::make_unique<ghost_run>())
        {
            _zoom.set_scale(ZOOM);
            _zoom_flipped.set_scale(ZOOM);
            _zoom_flipped.set_horizontal_flip(true);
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
            _ghost_sled.set_bg_priority(SPRITE_PRIORITY);
            _ghost_sled.set_affine_mat(_zoom);
            _ghost_sled.set_z_order(Z_BEHIND);
            _ghost_sled.set_blending_enabled(true);
            _ghost_sled.set_visible(false);

            for(int i = 0; i < OBJECT_POOL; ++i)
            {
                _objects.push_back(world_obj());
            }

            for(int i = 0; i < TRACK_POOL; ++i)
            {
                bn::sprite_ptr sprite = bn::sprite_items::sled_track.create_sprite(0, 0, 0);
                sprite.set_bg_priority(TRACK_PRIORITY);
                sprite.set_affine_mat(_zoom);
                sprite.set_visible(false);
                _tracks.push_back({ sprite, 0, false });
            }

            for(int i = 0; i < PUFF_POOL; ++i)
            {
                bn::sprite_ptr sprite = bn::sprite_items::sled_puff.create_sprite(0, 0, 0);
                sprite.set_bg_priority(SPRITE_PRIORITY);
                sprite.set_affine_mat(_zoom);
                sprite.set_visible(false);
                _puffs.push_back({ sprite, 0, 0, 0, 0, false });
            }
        }

        void reset(int course)
        {
            _endless = false;
            _course = course;
            build_course(course, _items);
            _total_gates = count_gates(_items);
            reset_run();
            _edges.reset(def());
            load_ghost();
            _recording->count = 1;
            _recording->x[0] = 0;
            _recording->d[0] = 0;
            spawn_items();
            place_sled();
            place_ghost();
        }

        // Endless mode: a new random hill (see "Endless mode" further down).
        void reset_endless()
        {
            _endless = true;
            _course = 0;                    // (def() stays valid; Endless doesn't use the course rows)
            _items.clear();
            _total_gates = 0;
            reset_run();
            _seed = sb::rng().get() | 1;
            _gen = { _seed };
            _edges.reset_endless(_seed * 2654435761u);
            _pace = bn::clamp(sb::variant(sb::variant_id::SLED_ENDLESS_PACE), 0, 2);
            _cruise = ENDLESS_PACES[_pace].start;
            _next_speedup = ENDLESS_PACES[_pace].every;
            _base = 0;
            _crashes = 0;
            _streak = 0;
            _best_streak = 0;
#if defined(SB_DEV) && defined(SLED_TEST_STREAK)
            _streak = SLED_TEST_STREAK;     // dev test: start on a streak, to see the cap without 20 gates
#endif
            _gate_bonus = 0;
            _gen_d = START_CLEAR;
            _gen_x = 0;
            _last_section = -1;
            _sections = 0;
            _ghost->count = 0;              // no ghost in Endless
            _ghost_rider.reset();
            _ghost_sled.set_visible(false);
            SB_EV("sled endless start seed ", _seed, " pace ", _pace);
            endless_generate();
            spawn_items();
            place_sled();
        }

        bool endless() const
        {
            return _endless;
        }

        // Moves the waiting sled aside (MENU_SLED_X) for the mode menu. The countdown slides it back to the middle.
        void wait_aside()
        {
            _x = MENU_SLED_X;
            place_sled();
        }

        int endless_metres() const
        {
            return (_base + _travel.integer()) / PX_PER_METRE;
        }

        int gate_bonus() const
        {
            return _gate_bonus;
        }

        int endless_score() const
        {
            return endless_metres() + _gate_bonus;
        }

        int gates_passed() const
        {
            return _gates_passed;
        }

        int best_streak() const
        {
            return _best_streak;
        }

        int run_frames() const
        {
            return _time_frames;
        }

        unsigned seed() const
        {
            return _seed;
        }

    private:
        // What both modes start a run with.
        void reset_run()
        {
            _next_item = 0;
            _edge_waiting = false;
            _x = 0;
            _vx = 0;
            _speed = 0;
            _travel = 0;
            _frames = 0;
            _time_frames = 0;
            _penalty_frames = 0;
            _gates_passed = 0;
            _gates_missed = 0;
            _crash = 0;
            _crash_count = 0;
            _crashed_d = -0x3fffffff;
            _crashed_x = 0;
            _jumps = 0;
            _air = 0;
            _countdown = 3 * COUNT_STEP;
            _finished = false;
            _coast = 0;
            _fx_timer = 0;
            _popup_timer = 0;
            _bg_y = 0;
            _next_track = TRACK_STEP;
            _shown_score = -1;
            _shown_lives = -1;
            _shown_streak = -1;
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

            _fx.set_visible(false);
            _shadow.set_visible(false);
            _popup.clear();
            _count_label.clear();
            _streak_label.clear();
            _bg.set_y(0);
        }

    public:

        // Saves this run as the course's ghost (call when it set a new record).
        void save_ghost()
        {
            ghost_run& g = *_recording;

            for(int i = 0; i < 8; ++i)
            {
                g.tag[i] = GHOST_TAG[i];
            }

            g.course = _course;
            g.character = sb::player_character();
            g.checksum = ghost_checksum(g);
            bn::sram::write_offset(g, GHOST_SRAM_OFFSET + _course * GHOST_SRAM_STRIDE);
        }

        // Total time in hundredths of a second (riding time + penalties).
        int result_hundredths() const
        {
            return frames_to_hundredths(_time_frames + _penalty_frames);
        }

        int gates_missed() const
        {
            return _gates_missed;
        }

        int crash_count() const
        {
            return _crash_count;
        }

        int jumps() const
        {
            return _jumps;
        }

        int total_gates() const
        {
            return _total_gates;
        }

        void hide_hud()
        {
            _time_label.clear();
            _gates_label.clear();
            _popup.clear();
            _count_label.clear();
            _streak_label.clear();

            if(_shown_streak > 1)
            {
                sb::panel_clear();      // the streak's box
            }

            _shown_streak = -1;
        }

        // Hides the HUD for the pause menu and the how-to pages (they clear the boxes), and shows it again after.
        void set_hud_visible(bool visible)
        {
            _time_label.set_visible(visible);
            _gates_label.set_visible(visible);
            _popup.set_visible(visible);
            _count_label.set_visible(visible);

            if(! visible)
            {
                if(_shown_streak > 1)
                {
                    sb::panel_clear();
                }

                _streak_label.clear();
                _shown_streak = -1;     // the next frame draws the streak's box again
            }
            else if(_endless && _countdown == 0)
            {
                endless_hud();
            }
        }

        // ---- For the how-to pages (sled_controls below): they hide the game's own sprites and act each page out
        // with sprites of their own, through the Miyoo's screen. show_scene() puts everything back as it was.
        void hide_scene()
        {
            _sled.set_visible(false);
            _rider.set_visible(false);
            _shadow.set_visible(false);
            _fx.set_visible(false);
            _ghost_sled.set_visible(false);

            if(_ghost_rider)
            {
                _ghost_rider->set_visible(false);
            }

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

            _snow.set_visible(false);
        }

        void show_scene()
        {
            _bg.set_position(0, _bg_y);
            place_sled();       // the sled, rider and shadow (blinking, flying) as they were
            place_ghost();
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

        // One frame. Returns true when the run is over (finished and stopped).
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
                _snow.update();
                return false;
            }

            if(_finished)
            {
                _speed = _speed * bn::fixed(96) / 100;
                _vx = _vx * bn::fixed(9) / 10;
                scroll_world();
                update_fx();
                _snow.update(0, -_speed / 2 * ZOOM);
                place_sled();
                place_ghost();
                return --_coast <= 0;
            }

            ++_time_frames;

            if(_endless)
            {
                endless_update();
            }

            update_speed();
            steer();
            scroll_world();

            if(! _endless)
            {
                record_ghost();
            }

            spawn_items();
            spawn_tracks();
            check_course();
            update_fx();
            _snow.update(0, -_speed * bn::fixed(7) / 10 * ZOOM);
            place_sled();
            place_ghost();
            update_hud();
            return false;
        }

    private:
        static constexpr int COUNT_STEP = 36;

        bn::regular_bg_ptr _bg;
        bn::sprite_ptr _sled;
        bn::sprite_ptr _rider;
        bn::sprite_ptr _shadow;
        bn::sprite_ptr _fx;
        bn::sprite_ptr _ghost_sled;
        bn::sprite_affine_mat_ptr _zoom;
        bn::sprite_affine_mat_ptr _zoom_flipped;
        sb::snowfall _snow;
        bn::unique_ptr<ghost_run> _ghost;       // the best run on this course (count 0 = none yet)
        bn::unique_ptr<ghost_run> _recording;   // this run
        bn::optional<bn::sprite_ptr> _ghost_rider;
        bn::fixed _fx_x, _fx_y;
        bn::vector<course_item, MAX_ITEMS> _items;
        edge_trees _edges;
        course_item _edge_item = {};
        bool _edge_waiting = false;
        bn::vector<world_obj, OBJECT_POOL> _objects;
        bn::vector<track, TRACK_POOL> _tracks;
        bn::vector<puff, PUFF_POOL> _puffs;
        sb::label _time_label, _gates_label, _popup, _count_label;
        sb::label _streak_label;                // Endless: "x3" while you're on a streak

        int _course = 0;
        int _next_item = 0;
        int _total_gates = 0;
        bn::fixed _x, _vx, _speed, _travel, _bg_y, _next_track;
        int _frames = 0;
        int _time_frames = 0;
        int _penalty_frames = 0;
        int _gates_passed = 0;
        int _gates_missed = 0;
        int _crash = 0;
        int _crash_count = 0;                   // crashes this run (Endless: _crashes counts towards the wipeout)
        int _crashed_d = 0, _crashed_x = 0;     // the last thing you hit (it can't hit you again)
        int _jumps = 0;
        int _air = 0;
        int _countdown = 0;
        bool _finished = false;
        int _coast = 0;
        int _fx_timer = 0;
        int _fx_frame = 0;
        int _popup_timer = 0;
        int _shown_tenths = -1;
        int _shown_gates = -1;

        // Endless mode
        bool _endless = false;
        unsigned _seed = 0;
        course_random _gen = { 1 };             // lays out the sections
        int _pace = 0;                          // ENDLESS_PACES row
        bn::fixed _cruise;                      // the top speed now
        int _next_speedup = 0;                  // distance (from the very start) of the next "Faster!"
        int _base = 0;                          // how far every distance has been moved back (endless_rebase())
        int _crashes = 0;
        int _streak = 0;                        // gates in a row
        int _best_streak = 0;
        int _gate_bonus = 0;
        int _gen_d = 0, _gen_x = 0;             // where the next section starts, and the safe line's x there
        int _last_section = -1;
        int _sections = 0;
        int _shown_score = -1;
        int _shown_lives = -1;
        int _shown_streak = -1;
#ifdef SB_DEV
        bool _pool_warned = false;
#endif

        const course_def& def() const
        {
            return COURSES[_course];
        }

        // The top speed: the course's, or Endless's (it goes up as you go).
        bn::fixed cruise() const
        {
            return _endless ? _cruise : def().cruise;
        }

        // Half the width of a gate. Endless keeps it in the item (it narrows as you go): variant = colour + 2 x half.
        int gate_half(const course_item& it) const
        {
            return _endless ? it.variant >> 1 : def().gate_half;
        }

        // ------------------------------------------------------------------- per frame
        void update_countdown()
        {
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
                _speed = cruise() / 2;
                _shown_tenths = -1;
                _shown_gates = -1;
                update_hud();
            }
        }

        // Hold B to brake (Time Trial only: Endless has no brake, Adam's playtest: holding it the whole way made
        // Endless slow and safe).
        bool braking() const
        {
            return ! _endless && bn::keypad::b_held();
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

            if(braking())
            {
                target *= BRAKE_SPEED;
            }

            if(_speed < target)
            {
                _speed = bn::min(target, _speed + SPEED_EASE_UP);
            }
            else if(_air == 0)
            {
                _speed = bn::max(target, _speed - SPEED_EASE_DOWN);
            }

            // Spray when braking.
            if(braking() && _speed > 1 && _frames % 5 == 0 && _air == 0)
            {
                spawn_puff(_x - 11, -1);
                spawn_puff(_x + 11, 1);
            }
        }

        void steer()
        {
            bool left = bn::keypad::left_held();
            bool right = bn::keypad::right_held();

#ifdef SLED_AUTOPILOT
            // Test builds only (make USERFLAGS=-DSLED_AUTOPILOT): steers for the middle of the next gate or
            // ramp, so the harness can ride a whole course. It does not dodge obstacles. (Endless: it does, see
            // endless_autopilot_target().)
            if(_endless)
            {
                bn::fixed ahead = _x + _vx * 8;
                int target = endless_autopilot_target();
                left = ahead > target + 2;
                right = ahead < target - 2;
            }
            else for(int i = 0; i < _items.size(); ++i)
            {
                const course_item& it = _items[i];

                if((it.type == IT_GATE || it.type == IT_RAMP || it.type == IT_FINISH) && it.d > _travel + 4)
                {
                    bn::fixed ahead = _x + _vx * 8;     // where the slide takes us
                    left = ahead > it.x + 2;
                    right = ahead < it.x - 2;
                    break;
                }
            }
#endif
            bn::fixed grip = braking() ? BRAKE_STEER : bn::fixed(1);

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

            bn::fixed max = STEER_MAX * (braking() ? BRAKE_STEER : bn::fixed(1));
            _vx = bn::clamp(_vx, -max, max);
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
            int z = z_for(o.y.integer() + FOOT_OFFSET);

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

        // Puts a course item on screen. Returns false if all the object slots are in use.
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

        // The sprites of a course item (when it comes on screen, and again after the how-to pages).
        void make_sprites(world_obj& o)
        {
            const course_item& it = o.it;
            world_obj* slot = &o;

            switch(it.type)
            {
            case IT_GATE:
            {
                int frame = (it.variant & 1) ? CF_GATE_BLUE : CF_GATE_RED;
                slot->a = make_sprite(bn::sprite_items::sled_course, frame);
                slot->b = make_sprite(bn::sprite_items::sled_course, frame);
                break;
            }
            case IT_RAMP:
                slot->a = make_sprite(bn::sprite_items::sled_ramp, 0);
                break;
            case IT_LOG:
                slot->a = make_sprite(bn::sprite_items::sled_course, CF_LOG_L);
                slot->b = make_sprite(bn::sprite_items::sled_course, CF_LOG_R);
                break;
            case IT_FINISH:
                slot->a = make_sprite(bn::sprite_items::sled_banner, 0);
                slot->b = make_sprite(bn::sprite_items::sled_banner, 1);
                break;
            default:
                slot->a = make_sprite(bn::sprite_items::sled_obstacles, it.type);
                // (Affine sprites flip with their matrix, not set_horizontal_flip().)
                if(it.type != IT_SNOWMAN && it.variant)
                {
                    slot->a->set_affine_mat(_zoom_flipped);
                }
                break;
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

        // ----------------------------------------------------------------- the course
        void check_course()
        {
            if(_air > 0 && --_air == 0)
            {
                // Landed: a burst of speed.
                _speed += RAMP_BONUS;
                sb::sfx(bn::sound_items::sfx_land);
                spawn_puff(_x - 10, -1);
                spawn_puff(_x + 10, 1);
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

                        if(_endless)
                        {
                            endless_gate(bn::abs(_x - it.x) < gate_half(it) - GATE_MARGIN);
                        }
                        else if(bn::abs(_x - it.x) < def().gate_half - GATE_MARGIN)
                        {
                            ++_gates_passed;
                            sb::sfx(bn::sound_items::sfx_select);
                        }
                        else
                        {
                            ++_gates_missed;
                            _penalty_frames += MISSED_GATE_PENALTY;
                            sb::sfx(bn::sound_items::sfx_miss);
                            popup("Missed gate! +2s", sb::text_color::RED);
                        }
                    }
                    break;

                case IT_RAMP:
                    if(! o.checked && oy <= SLED_Y + 8)
                    {
                        o.checked = true;

                        if(_air == 0 && _crash == 0 && bn::abs(_x - it.x) < RAMP_HALF)
                        {
                            _air = AIR_FRAMES;
                            _speed = bn::max(_speed, LAUNCH_SPEED);    // (it doesn't slow down in the air)
                            ++_jumps;
                            SB_EV("sled jump ", _jumps, " speed ", _speed, " at ", _travel.integer());
                            sb::sfx(bn::sound_items::sfx_jump);
                            popup("Big air!", sb::text_color::YELLOW);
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
                        crash(ox, oy + box.top, it.type);
                        return;
                    }
                    break;
                }
                }
            }
        }

        void crash(int ox, int oy, [[maybe_unused]] int type)
        {
            ++_crash_count;
            SB_EV("sled hit ", ITEM_NAMES[type], " speed ", _speed, " at ", _travel.integer());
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

            if(_endless)
            {
                endless_crash();
            }
        }

        void finish()
        {
            _finished = true;
            _coast = FINISH_COAST_FRAMES;
            _air = 0;
            sb::sfx(bn::sound_items::sfx_record);
            show_fx(_x.integer(), SLED_Y - 4, 0);
            update_hud();
            _count_label.set(0, 8, "Finish!", sb::text_color::YELLOW, sb::align::CENTER);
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

        // ---------------------------------------------------------------- the ghost
        void load_ghost()
        {
            ghost_run& g = *_ghost;
            bn::sram::read_offset(g, GHOST_SRAM_OFFSET + _course * GHOST_SRAM_STRIDE);
            bool ok = g.course == _course && g.count > 1 && g.count <= GHOST_MAX && g.checksum == ghost_checksum(g);

            for(int i = 0; i < 8 && ok; ++i)
            {
                ok = g.tag[i] == GHOST_TAG[i];
            }

            if(! ok || g.character < 0 || g.character >= sb::character_count)
            {
                g.count = 0;
            }

            _ghost_rider.reset();
            _ghost_sled.set_visible(false);

            if(g.count > 0)
            {
                _ghost_rider = sb::character_sprite(g.character).create_sprite(0, 200, sb::FRAME_SIT);
                _ghost_rider->set_bg_priority(SPRITE_PRIORITY);
                _ghost_rider->set_affine_mat(_zoom);
                _ghost_rider->set_z_order(Z_BEHIND);
                _ghost_rider->set_blending_enabled(true);
                _ghost_rider->set_visible(false);
                bn::blending::set_transparency_alpha(GHOST_ALPHA);
            }
        }

        void record_ghost()
        {
            ghost_run& g = *_recording;

            if(_time_frames % GHOST_EVERY != 0 || g.count >= GHOST_MAX)
            {
                return;
            }

            g.x[g.count] = static_cast<signed char>(_x.round_integer());
            g.d[g.count] = static_cast<unsigned short>(bn::min(_travel.integer(), 65535));
            ++g.count;
        }

        // The ghost sled where your best run was at this moment of the race (between two samples).
        void place_ghost()
        {
            const ghost_run& g = *_ghost;

            if(g.count == 0 || ! _ghost_rider)
            {
                return;
            }

            int k = _time_frames / GHOST_EVERY;
            int frac = _time_frames % GHOST_EVERY;
            bn::fixed gx, gd;
            int lean = 0;

            if(k + 1 < g.count)
            {
                gx = bn::fixed(g.x[k]) + bn::fixed(g.x[k + 1] - g.x[k]) * frac / GHOST_EVERY;
                gd = bn::fixed(g.d[k]) + bn::fixed(g.d[k + 1] - g.d[k]) * frac / GHOST_EVERY;
                lean = g.x[k + 1] - g.x[k];
            }
            else
            {
                gx = g.x[g.count - 1];      // the ghost has finished: it waits at the finish line
                gd = g.d[g.count - 1];
            }

            bn::fixed gy = bn::fixed(SLED_Y) + (gd - _travel);
            bool visible = gy > DESPAWN_Y && gy < SLED_Y + SPAWN_AHEAD;
            _ghost_sled.set_visible(visible);
            _ghost_rider->set_visible(visible);

            if(visible)
            {
                int frame = lean < -2 ? 1 : lean > 2 ? 2 : 0;   // samples are 4 frames apart: > 0.6 px/frame
                _ghost_sled.set_tiles(bn::sprite_items::sled_sled.tiles_item(), frame);
                _ghost_sled.set_position(draw_x(gx), draw_y(gy));
                _ghost_rider->set_position(draw_x(gx + (frame == 1 ? -1 : frame == 2 ? 1 : 0)),
                                           draw_y(gy + RIDER_DY));
            }
        }

        // ------------------------------------------------------------- Endless mode
        // The hill is laid out a section at a time, ENDLESS_AHEAD pixels ahead of the sled, from the run's own
        // random numbers (_gen). Each section has a safe line from where the last one ended (_gen_x) and keeps
        // its obstacles off it. Sections get tighter with the tier (every ENDLESS_TIER_EVERY pixels).

        const endless_pace& pace() const
        {
            return ENDLESS_PACES[_pace];
        }

        int tier() const
        {
            return bn::min((_base + _gen_d) / ENDLESS_TIER_EVERY, ENDLESS_TIER_MAX);
        }

        // Once a frame while riding: speed-ups, new sections, moving distances back.
        void endless_update()
        {
            if(_base + _travel.integer() >= _next_speedup)
            {
                _next_speedup += pace().every;

                if(_cruise < pace().top)
                {
                    _cruise = bn::min(pace().top, _cruise + pace().step);
                    popup("Faster!", sb::text_color::YELLOW);
                    sb::sfx(bn::sound_items::sfx_go);
                    SB_EV("sled faster ", _cruise, " at ", endless_metres(), " m");
                }
            }

            endless_generate();

            if(_travel.integer() > 2 * ENDLESS_REBASE)
            {
                endless_rebase(ENDLESS_REBASE);
            }
        }

        void endless_rebase(int by)
        {
            _travel -= by;
            _base += by;
            _gen_d -= by;
            _crashed_d -= by;
            _edges.shift(by);
            _edge_item.d -= by;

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

        void endless_generate()
        {
            while(_gen_d - _travel.integer() < ENDLESS_AHEAD)
            {
                // The items already on screen are copies (world_obj::it): drop them from the list.
                if(_next_item > 0)
                {
                    _items.erase(_items.begin(), _items.begin() + _next_item);
                    _next_item = 0;
                }

                int first = _items.size();
                endless_section();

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
            }
        }

        void endless_add(int d, int x, int type, int variant)
        {
            BN_ASSERT(! _items.full(), "Sled Endless has more than MAX_ITEMS items ahead");
            _items.push_back({ d, short(x), char(type), char(variant) });
        }

        void endless_gate_item(int d, int x, int half)
        {
            endless_add(d, x, IT_GATE, (_total_gates % 2) | (half << 1));
            ++_total_gates;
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

        // One obstacle between d0 and d1, at least `clear` (plus its own half width) from the safe line, away
        // from the gates' rows (no gate pole hidden in a tree). False if there was no room in 10 tries.
        bool endless_scatter(const safe_line& line, int d0, int d1, int clear, bool forest)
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

                endless_add(od, ox, type, _gen.range(0, 1));
                return true;
            }

            return false;
        }

        // Lays out the next section from (_gen_d, _gen_x) and moves them to its end.
        void endless_section()
        {
            int t = tier();
            int clear = 30 - t;                 // snow kept free either side of the safe line (to the obstacle)
            int half = 30 - t;                  // gate half width: 30 .. 24 (the courses: Easy 29, Hard 20)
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
                line.add(end, x1);
                int gates = _gen.range(1, 2);

                for(int g = 1; g <= gates; ++g)
                {
                    int gd = d0 + len * g / (gates + 1);
                    endless_gate_item(gd, line.at(gd), half + 4);
                }

                for(int i = 1 + t / 2; i > 0; --i)
                {
                    endless_scatter(line, d0 + 50, end - 30, clear + 8, false);
                }
                break;
            }

            case SEC_SLALOM:
            {
                // Gates swinging left and right, like the courses, obstacles in between off the line.
                int gates = bn::min(6, _gen.range(3, 4 + t / 3));
                int side = x0 > 0 ? -1 : 1;
                int gx = side * _gen.range(22 + 2 * t, 44 + 3 * t);
                int d = d0 + bn::max(110, bn::abs(gx - x0) * 2);

                for(int g = 0; g < gates; ++g)
                {
                    line.add(d, gx);
                    endless_gate_item(d, gx, half);

                    if(g + 1 < gates)
                    {
                        int nd = d + _gen.range(250 - 10 * t, 300 - 10 * t);
                        side = -side;
                        int nx = side * _gen.range(22 + 2 * t, 44 + 3 * t);
                        int count = t / 3 + _gen.range(1, 2);

                        // (Built first so the obstacles see the next stretch of line.)
                        safe_line stretch;
                        stretch.add(d, gx);
                        stretch.add(nd, nx);

                        for(int i = 0; i < count; ++i)
                        {
                            endless_scatter(stretch, d + 50, nd - 50, clear, false);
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
                int rd = d0 + bn::max(140, bn::abs(rx - x0) * 3);
                int ld = rd + LOG_AFTER_RAMP;
                line.add(rd, rx);
                endless_add(rd, rx, IT_RAMP, 0);

                if(t >= 2)
                {
                    endless_add(ld, rx - 29, IT_LOG, 0);
                    endless_add(ld, rx + 29, IT_LOG, 0);
                }
                else
                {
                    endless_add(ld, rx, IT_LOG, 0);
                }

                // Flying at the top speed covers AIR_FRAMES x 4.4 = 185 px: the gate is past that.
                int gd = rd + _gen.range(200, 230);
                int gx = bn::clamp(rx + _gen.range(-24, 24), -60, 60);
                line.add(gd, gx);
                endless_gate_item(gd, gx, half);
                end = gd + 60;
                line.add(end, gx);

                // Something off to the side on the way in.
                if(t >= 1)
                {
                    endless_scatter(line, d0 + 30, rd - 40, clear + 8, false);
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
                    endless_gate_item(gate_d, line.at(gate_d), half);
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
                        endless_scatter(line, row, row + 8, clear, true);
                    }
                }
                break;
            }

            case SEC_CHUTE:
            default:
            {
                // A corridor between two lines of trees, with gates inside it: stay in for a streak.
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
                    endless_add(rd, lx - wall - 7, row % 3 == 0 ? IT_SNOWY_PINE : IT_PINE, 0);
                    endless_add(rd, lx + wall + 7, row % 3 == 1 ? IT_SNOWY_PINE : IT_PINE, 1);

                    // Now and then a tree outside, so the outside isn't a free run.
                    if(row % 2 == 1)
                    {
                        int side = _gen.range(0, 1) ? 1 : -1;
                        int ox = lx + side * (wall + 7 + _gen.range(26, 44));

                        if(ox > -84 && ox < 84)
                        {
                            endless_add(rd + 23, ox, pick_obstacle(true), _gen.range(0, 1));
                        }
                    }

                    // A gate between this row and the next.
                    if(row % 3 == 1)
                    {
                        int gd = rd + 23;
                        endless_gate_item(gd, line.at(gd), wall - 8);
                    }
                }
                break;
            }
            }

            _gen_d = end;
            _gen_x = line.at(end);
            _last_section = type;
            ++_sections;
            SB_EV("sled section ", SECTION_NAMES[type], " at ", (_base + d0) / PX_PER_METRE, " m tier ", t);
        }

        // What a gate is worth at this streak: x1, x2, ... x20 at most (Adam, stage 3: 200 a gate is the top).
        static int streak_multiplier(int streak)
        {
            return bn::min(streak, STREAK_CAP);
        }

        void endless_gate(bool passed)
        {
            if(passed)
            {
                ++_gates_passed;
                ++_streak;
                _best_streak = bn::max(_best_streak, _streak);
                int multiplier = streak_multiplier(_streak);    // x2, x3 ... up to x20
                int points = GATE_POINTS * multiplier;
                SB_EV("sled gate streak ", _streak, " x", multiplier, " +", points);
                _gate_bonus += points;
                sb::sfx(multiplier > 1 ? bn::sound_items::sfx_point : bn::sound_items::sfx_select);
                bn::string<16> text("+");
                text.append(sb::to_text(points));
                popup(text, sb::text_color::YELLOW);
            }
            else
            {
                ++_gates_missed;
                sb::sfx(bn::sound_items::sfx_miss);

                if(_streak > 1)
                {
                    popup("Streak lost", sb::text_color::RED);
                }

                _streak = 0;
            }
        }

        void endless_crash()
        {
            ++_crashes;
            _streak = 0;
            SB_EV("sled crash ", _crashes, " at ", endless_metres(), " m");

            if(_crashes >= ENDLESS_CRASHES)
            {
                _finished = true;
                _coast = ENDLESS_WIPEOUT_FRAMES;
                _air = 0;
                _popup.clear();
                _popup_timer = 0;
                endless_hud();
                _count_label.set(0, 8, "Wipeout!", sb::text_color::RED, sb::align::CENTER);
            }
        }

        // Score (top left), crashes left as hearts (top right), the streak (top middle).
        void endless_hud()
        {
            int score = endless_score();

            if(score != _shown_score)
            {
                _shown_score = score;
                bn::string<24> text("Score ");
                text.append(sb::to_text(score));
                _time_label.set(-114, -71, text, sb::text_color::WHITE);
            }

            int lives = ENDLESS_CRASHES - _crashes;

            if(lives != _shown_lives)
            {
                _shown_lives = lives;
                bn::string<8> hearts;

                for(int i = 0; i < lives; ++i)
                {
                    hearts.append("@");
                }

                if(hearts.empty())
                {
                    _gates_label.clear();
                }
                else
                {
                    _gates_label.set(114, -71, hearts, sb::text_color::RED, sb::align::RIGHT);
                }
            }

            int streak = streak_multiplier(_streak);     // (stays at the cap while the streak goes on)

            if(streak != _shown_streak)
            {
                bool was_shown = _shown_streak > 1;
                _shown_streak = streak;

                if(streak > 1)
                {
                    // In its own box at the right edge, under the hearts: over the edge trees, where gates and the
                    // sled never go (the sled reaches screen x 200 at most), so nothing scrolls across it.
                    if(! was_shown)
                    {
                        sb::panel(STREAK_BOX_X, STREAK_BOX_Y, STREAK_BOX_W, 3);
                    }

                    // At the cap: "x20 MAX" in yellow (it stays there while the streak goes on).
                    bool capped = streak >= STREAK_CAP;
                    bn::string<12> text("x");
                    text.append(sb::to_text(streak_multiplier(streak)));

                    if(capped)
                    {
                        text.append(" MAX");
                    }

                    _streak_label.set(STREAK_BOX_X * 8 + STREAK_BOX_W * 4 - 120, STREAK_BOX_Y * 8 + 12 - 80, text,
                                      capped ? sb::text_color::YELLOW : sb::text_color::RED, sb::align::CENTER);
                }
                else
                {
                    _streak_label.clear();

                    if(was_shown)
                    {
                        sb::panel_clear();      // (the only box while riding)
                    }
                }
            }
        }

#ifdef SLED_AUTOPILOT
        // Test builds only: where the Endless autopilot wants to be. It tries x positions across the hill and
        // picks the one with the fewest obstacles in the next `look` pixels, near the next gate or ramp.
        // SLED_AUTOPILOT=1 (weak: looks 80 px ahead, ignores gates), 2 (average), 3 (strong: looks further,
        // chases gates).
        int endless_autopilot_target() const
        {
            constexpr int skill = SLED_AUTOPILOT + 0 < 1 ? 2 : SLED_AUTOPILOT + 0 > 3 ? 3 : SLED_AUTOPILOT + 0;
            constexpr int look = skill == 1 ? 80 : skill == 2 ? 120 : 160;
            constexpr int gate_weight = skill == 1 ? 0 : skill == 2 ? 1 : 3;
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
            int frame = 0;
            int rider_dx = 0;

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

            // Flying: up in an arc, with the shadow staying on the snow.
            int lift = 0;

            if(_air > 0)
            {
                int t = AIR_FRAMES - _air;
                lift = AIR_HEIGHT * 4 * t * _air / (AIR_FRAMES * AIR_FRAMES);
            }

            _shadow.set_visible(_air > 0);
            _shadow.set_position(draw_x(_x), draw_y(SLED_Y + 8));

            int rattle = (_speed > 2 && _air == 0 && (_frames / 3) % 2 == 0) ? 1 : 0;
            _sled.set_tiles(bn::sprite_items::sled_sled.tiles_item(), frame);
            _sled.set_position(draw_x(_x), draw_y(SLED_Y + rattle - lift));
            _rider.set_position(draw_x(_x + rider_dx), draw_y(SLED_Y + RIDER_DY + rattle - lift));
            _sled.set_z_order(Z_SLED);
            _rider.set_z_order(Z_RIDER);

            bool visible = _crash == 0 || (_crash / 4) % 2 == 0;
            _sled.set_visible(visible);
            _rider.set_visible(visible);
        }

        void update_hud()
        {
            if(_endless)
            {
                endless_hud();
                return;
            }

            int tenths = frames_to_hundredths(_time_frames + _penalty_frames) / 10;

            if(tenths != _shown_tenths)
            {
                _shown_tenths = tenths;
                bn::string<24> text("Time ");
                text.append(time_text(tenths * 10));
                _time_label.set(-114, -71, text, sb::text_color::WHITE);
            }

            int done = _gates_passed + _gates_missed;

            if(done != _shown_gates)
            {
                _shown_gates = done;
                bn::string<24> text("Gates ");
                text.append(sb::to_text(_gates_passed));
                text.append("/");
                text.append(sb::to_text(_total_gates));
                _gates_label.set(114, -71, text, sb::text_color::WHITE, sb::align::RIGHT);
            }
        }
    };

    // =============================================================================================
    // How to play: the controls pages (sb_controls.h), the first time and under "How to play" in the pause
    // menu, followed by the shared next-ornament card. The Miyoo's screen shows a piece of the hill with your
    // sled acting out each page. Keep these in step with the game (TEXT IN SYNC): the brake is Time Trial only,
    // Endless has no brake and a streak up to x20 (STREAK_CAP), a ramp always clears its log.
    // =============================================================================================
    // Wording: decision 0018 (Jingle Flap and Ping Pong are the model: few words, every control clear).
    constexpr sb::controls_label STEER_LABELS[] = {
        { sb::KEY_DPAD, "", "Steer" }, { 0, "", "steer early" },
    };
    constexpr sb::controls_label BRAKE_LABELS[] = {
        { sb::KEY_B, "Hold B", "Brake" }, { 0, "", "turn sharper" },
    };
    constexpr sb::controls_label JUMP_LABELS[] = {
        { sb::KEY_DPAD, "", "Ramp" }, { 0, "", "jump the log" },
    };
    constexpr sb::controls_label ENDLESS_LABELS[] = {
        { sb::KEY_DPAD, "", "Steer" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Steer", STEER_LABELS, "Ride through every gate. A miss: +2 s.", sb::KEY_DPAD },
        { "Brake", BRAKE_LABELS, "Time Trial only.", sb::KEY_B },
        { "Jump", JUMP_LABELS, "Trees, rocks, snowmen: crash!", sb::KEY_DPAD },
        { "Endless", ENDLESS_LABELS, "3 crashes: out. Gates in a row: up to x20!", sb::KEY_DPAD },
        { "Pause", PAUSE_LABELS, "Time Trial: race your ghost!", sb::KEY_START },
    };
    enum controls_page_index { PAGE_STEER, PAGE_BRAKE, PAGE_JUMP, PAGE_ENDLESS, PAGE_PAUSE };

    // The pages' animation. It hides the game's sprites (sled_game::hide_scene()) and rides a little demo of its
    // own through the Miyoo's screen: the hill background scrolled into it, and its own sled, gates, ramp, log
    // and tree at the game's zoom, using the game's (BG priority, z) pairs (Butano has 16 sort layers in all).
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
            const bn::sprite_affine_mat_ptr& zoom = _game.zoom();
            _sled = make(bn::sprite_items::sled_sled, 0, zoom);
            _rider = sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_SIT);
            _rider->set_bg_priority(SPRITE_PRIORITY);
            _rider->set_affine_mat(zoom);
            _shadow = make(bn::sprite_items::sled_course, CF_SHADOW, zoom);

            for(int i = 0; i < GATES; ++i)
            {
                int frame = i % 2 ? CF_GATE_BLUE : CF_GATE_RED;
                _flags.push_back(make(bn::sprite_items::sled_course, frame, zoom));
                _flags.push_back(make(bn::sprite_items::sled_course, frame, zoom));
            }

            _ramp = make(bn::sprite_items::sled_ramp, 0, zoom);
            _log_l = make(bn::sprite_items::sled_course, CF_LOG_L, zoom);
            _log_r = make(bn::sprite_items::sled_course, CF_LOG_R, zoom);
            _tree = make(bn::sprite_items::sled_obstacles, IT_SNOWY_PINE, zoom);

            for(int i = 0; i < 2; ++i)
            {
                _puffs.push_back(make(bn::sprite_items::sled_puff, 0, zoom));
            }

            _page = -1;
        }

        sb::controls_state frame(int page, int t) override
        {
            if(page != _page || t == 0)
            {
                _page = page;
                _note.clear();
                _note_timer = 0;
                restart();
            }

            for(bn::sprite_ptr* s : all())
            {
                s->set_visible(false);
            }

            sb::controls_state state;

            switch(page)
            {
            case PAGE_STEER:
                state = steer_page(t);
                break;
            case PAGE_BRAKE:
                state = brake_page(t);
                break;
            case PAGE_JUMP:
                state = jump_page(t);
                break;
            case PAGE_ENDLESS:
                state = endless_page(t);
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
            _sled.reset();
            _rider.reset();
            _shadow.reset();
            _flags.clear();
            _ramp.reset();
            _log_l.reset();
            _log_r.reset();
            _tree.reset();
            _puffs.clear();
            _note.clear();
            _note_timer = 0;
            _game.show_scene();
        }

    private:
        static constexpr int GATES = 2;
        static constexpr int SLED_LY = 13;      // the sled's height in the Miyoo's screen (0..56 down)
        static constexpr int MID_LX = sb::CONTROLS_SCREEN_W / 2;

        sled_game& _game;
        bn::optional<bn::sprite_ptr> _sled, _rider, _shadow, _ramp, _log_l, _log_r, _tree;
        bn::vector<bn::sprite_ptr, GATES * 2> _flags;
        bn::vector<bn::sprite_ptr, 2> _puffs;
        sb::label _note;            // "+20", "Paused"
        int _note_timer = 0;
        int _page = -1;

        // The demo ride: course coordinates, like the game.
        bn::fixed _x, _vx, _travel, _speed;
        int _air = 0;
        int _gate_index = 0;
        int _streak = 0;

        static bn::sprite_ptr make(const bn::sprite_item& item, int frame, const bn::sprite_affine_mat_ptr& zoom)
        {
            bn::sprite_ptr sprite = item.create_sprite(0, 0, frame);
            sprite.set_bg_priority(SPRITE_PRIORITY);
            sprite.set_affine_mat(zoom);
            sprite.set_visible(false);
            return sprite;
        }

        bn::vector<bn::sprite_ptr*, 16> all()
        {
            bn::vector<bn::sprite_ptr*, 16> list;
            bn::optional<bn::sprite_ptr>* singles[] = { &_sled, &_rider, &_shadow, &_ramp, &_log_l, &_log_r, &_tree };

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
            _speed = 2;
            _air = 0;
            _gate_index = 0;
            _streak = 0;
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

        void put_gate(int index, int x, int d, int half)
        {
            put(_flags[index * 2], x - half, d, z_at(d));
            put(_flags[index * 2 + 1], x + half, d, z_at(d));
        }

        // The hill background, scrolled with the ride (its middle in the Miyoo's screen).
        void place_hill()
        {
            bn::fixed y = -(_travel * ZOOM);
            y -= (y / 256).floor_integer() * 256;
            _game.hill().set_position(bx(MID_LX), y);
        }

        // Steers like the game (the same slide), towards x `target`. Returns the d-pad pressed.
        int steer_to(bn::fixed target, bn::fixed grip = 1, bn::fixed max = STEER_MAX)
        {
            bn::fixed ahead = _x + _vx * 8;
            int dpad = ahead > target + 2 ? -1 : ahead < target - 2 ? 1 : 0;

            if(_air > 0)
            {
                grip /= 3;
            }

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

            _vx = bn::clamp(_vx, -max, max);
            _x += _vx;
            return dpad;
        }

        // The sled and rider (leaning with the slide, up in an arc when flying, the shadow on the snow).
        void place_sled()
        {
            int frame = _vx < -LEAN_THRESHOLD ? 1 : _vx > LEAN_THRESHOLD ? 2 : 0;
            int lift = 0;

            if(_air > 0)
            {
                int t = AIR_FRAMES - _air;
                lift = AIR_HEIGHT * 4 * t * _air / (AIR_FRAMES * AIR_FRAMES);
                put(*_shadow, _x, _travel + 8, Z_BEHIND);
            }

            _sled->set_tiles(bn::sprite_items::sled_sled.tiles_item(), frame);
            put(*_sled, _x, _travel - lift, Z_SLED);
            put(*_rider, _x + (frame == 1 ? -1 : frame == 2 ? 1 : 0), _travel + RIDER_DY - lift, Z_RIDER);
        }

        void note(const bn::string_view& text, sb::text_color color, int frames)
        {
            _note.set(bx(MID_LX).round_integer(), by(SLED_LY + 22).round_integer(), text, color, sb::align::CENTER);
            _note_timer = frames;
        }

        void spray(int t)
        {
            for(int i = 0; i < _puffs.size(); ++i)
            {
                int age = (t + i * 9) % 18;
                int side = i == 0 ? -1 : 1;
                _puffs[i].set_tiles(bn::sprite_items::sled_puff.tiles_item(), age / 6);
                put(_puffs[i], _x + side * (11 + age / 2), _travel + 10 - age / 2, Z_BEHIND);
            }
        }

        // ---- Steer: two gates, left then right; the sled slides through both.
        sb::controls_state steer_page(int t)
        {
            constexpr int PERIOD = 170;
            constexpr int GATE_X[GATES] = { 10, -10 };   // (both flags inside the Miyoo's screen)
            constexpr int GATE_D[GATES] = { 110, 230 };

            if(t % PERIOD == 0)
            {
                restart();
            }

            _travel += _speed;
            int next = _travel < GATE_D[0] ? 0 : 1;
            sb::controls_state state;
            state.dpad = steer_to(GATE_X[next]);
            place_hill();

            for(int g = 0; g < GATES; ++g)
            {
                put_gate(g, GATE_X[g], GATE_D[g], COURSES[0].gate_half);
            }

            place_sled();
            return state;
        }

        // ---- Brake: a tree straight ahead; hold B, the sled slows down, sprays snow and carves round it.
        sb::controls_state brake_page(int t)
        {
            constexpr int PERIOD = 150;
            constexpr int TREE_D = 120;
            int lt = t % PERIOD;

            if(lt == 0)
            {
                restart();
            }

            bool brake = lt >= 20 && lt < 110;
            bn::fixed target_speed = brake ? COURSES[0].cruise * BRAKE_SPEED : COURSES[0].cruise;
            _speed = _speed < target_speed ? bn::min(target_speed, _speed + SPEED_EASE_UP) :
                                             bn::max(target_speed, _speed - SPEED_EASE_DOWN);
            _travel += _speed;
            sb::controls_state state;
            bn::fixed grip = brake ? BRAKE_STEER : bn::fixed(1);
            state.dpad = steer_to(_travel > TREE_D + 10 ? 0 : brake ? 30 : 0, grip, STEER_MAX * grip);
            state.pressed = brake ? unsigned(sb::KEY_B) : 0u;
            place_hill();
            put(*_tree, 0, TREE_D, z_at(TREE_D));

            if(brake && _speed > 1)
            {
                spray(lt);
            }

            place_sled();
            return state;
        }

        // ---- Jump: a ramp with a log behind it; the sled goes up the ramp and flies over the log.
        sb::controls_state jump_page(int t)
        {
            constexpr int PERIOD = 130;
            constexpr int RAMP_D = 60;
            int lt = t % PERIOD;

            if(lt == 0)
            {
                restart();
            }

            if(_air > 0 && --_air == 0)
            {
                _speed += RAMP_BONUS;
            }
            else if(_air == 0)
            {
                _speed = bn::max(COURSES[0].cruise, _speed - SPEED_EASE_DOWN);
            }

            _travel += _speed;

            if(_air == 0 && _travel >= RAMP_D - 8 && _travel < RAMP_D)
            {
                _air = AIR_FRAMES;
                _speed = bn::max(_speed, LAUNCH_SPEED);
                note("Big air!", sb::text_color::YELLOW, 50);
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

        // ---- Endless: gate after gate in a row, the streak multiplies the points: +10, +20, +30...
        sb::controls_state endless_page(int t)
        {
            constexpr int SPACING = 90;
            constexpr int FIRST = 70;
            constexpr int ROUNDS = 4;       // gates, then it starts again

            if(t % (ROUNDS * SPACING / 2 + 50) == 0)
            {
                restart();
                _speed = ENDLESS_PACES[0].start;
            }

            _travel += _speed;
            auto gate_d = [&](int i) { return FIRST + i * SPACING; };
            auto gate_x = [&](int i) { return i % 2 ? -8 : 8; };

            if(_gate_index < ROUNDS && _travel >= gate_d(_gate_index) - 6)
            {
                ++_gate_index;
                ++_streak;
                bn::string<8> text("+");
                text.append(sb::to_text(GATE_POINTS * _streak));
                note(text, sb::text_color::YELLOW, 40);
            }

            sb::controls_state state;
            int next = bn::min(_gate_index, ROUNDS - 1);
            state.dpad = steer_to(gate_x(next));
            place_hill();

            for(int i = 0; i < GATES; ++i)
            {
                int g = bn::max(0, _gate_index - 1) + i;

                if(g < ROUNDS)
                {
                    put_gate(i, gate_x(g), gate_d(g), 26);
                }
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

    // The modes (sb::mode_menu): the Time Trial courses (ornaments) and Endless (high score only).
    enum sled_mode { MODE_TIME_TRIAL, MODE_ENDLESS };
    constexpr sb::game_mode MODES[] = {
        { "Time Trial", sb::mode_levels::LOCKED },
        { "Endless", sb::mode_levels::NONE, "Streak up to x20" },
    };

    int g_mode_choice = MODE_TIME_TRIAL;
    int g_course_choice = 0;

    bool choose_course(sled_game& game)
    {
        game.wait_aside();

        // The mode row on top, then Easy / Medium / Hard with the ornament locks (Time Trial) or Start (Endless),
        // and the next ornament goal below (sb_ui.h). On the right, clear of your sled (it waits at the top
        // middle), just above the goal box.
        bool chosen = sb::mode_menu(sb::GAME_SLED, MODES, g_mode_choice, g_course_choice, 17, 4);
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

    // Endless, quit from the pause menu: the score so far is saved as if the run had ended (Adam's checkpoint
    // review: quitting used to throw it away). A new record gets a short message; otherwise it goes quietly.
    void save_endless_on_quit(sled_game& game)
    {
        int score = game.endless_score();

        if(game.run_frames() == 0 || score <= 0)
        {
            return;     // quit during the countdown
        }

        bool record = sb::submit_extra(SLED_ENDLESS_SLOT, score, sb::player_character());
        SB_EV("sled endless quit score ", score, " m ", game.endless_metres(), " bonus ", game.gate_bonus(),
              record ? " record" : "");

        if(record)
        {
            game.hide_hud();
            sb::sfx(bn::sound_items::sfx_record);
            bn::string<32> line("Score ");
            line.append(sb::to_text(score));
            sb::message("New Endless record!", line, "(saved when you quit)");
        }
    }

    // Endless: the result box (score, distance, gates, best score). Returns true to ride again.
    bool show_endless_results(sled_game& game)
    {
        int score = game.endless_score();
        // High score only: no ornament (docs/decisions/0008-game-redesigns.md).
        bool record = sb::submit_extra(SLED_ENDLESS_SLOT, score, sb::player_character());
        SB_EV("sled endless over score ", score, " m ", game.endless_metres(), " bonus ", game.gate_bonus(),
              " gates ", game.gates_passed(), "/", game.gates_passed() + game.gates_missed(), " streak ",
              game.best_streak(), " jumps ", game.jumps(), " frames ", game.run_frames(), " seed ", game.seed());
        sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);

        sb::panel(3, 0, 24, 14);
        sb::label title, result, distance, gates, heading, best, record_label;
        title.set(0, -70, "Wipeout!", sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> text("Score ");
        text.append(sb::to_text(score));
        result.set(0, -56, text, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> line(sb::to_text(game.endless_metres()));
        line.append(" m + ");
        line.append(sb::to_text(game.gate_bonus()));
        line.append(" gate bonus");
        distance.set(0, -42, line, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> gate_line(sb::to_text(game.gates_passed()));
        gate_line.append("/");
        gate_line.append(sb::to_text(game.gates_passed() + game.gates_missed()));
        gate_line.append(" gates, best streak ");
        gate_line.append(sb::to_text(game.best_streak()));
        gates.set(0, -28, gate_line, sb::text_color::DARK, sb::align::CENTER);

        heading.set(0, -10, "{ Best {", sb::text_color::RED, sb::align::CENTER);
        best.set(0, 4, endless_record_text(false), sb::text_color::BLUE, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 26, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Ride again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }

    // The result box: your time, and the best time on every course. Returns true to ride again.
    bool show_results(sled_game& game)
    {
        int hundredths = game.result_hundredths();
        SB_EV("sled trial over course ", g_course_choice, " time ", hundredths, " missed ", game.gates_missed(), "/",
              game.total_gates(), " crashes ", game.crash_count(), " jumps ", game.jumps(), " frames ", game.run_frames());
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner,
        // so a power-off during the banner must not lose the record. (The banner plays the jingle: the
        // result box then doesn't.)
        bool record = sb::submit_extra(SLED_RECORD_SLOT + g_course_choice, SLED_RECORD_BASE - hundredths,
                                       sb::player_character());

        if(record)
        {
            game.save_ghost();      // the new best run becomes the course's ghost
        }

        bool banner = sb::award_ornament(sb::GAME_SLED, g_course_choice, hundredths) > 0;

        if(! banner)
        {
            sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, heading, lines[COURSE_COUNT], record_label;
        title.set(0, -70, "Finished!", sb::text_color::BLUE, sb::align::CENTER);

        bn::string<40> text(COURSES[g_course_choice].name);
        text.append(": ");
        text.append(time_text(hundredths));
        text.append(" seconds");
        result.set(0, -56, text, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> gates(sb::to_text(game.total_gates() - game.gates_missed()));
        gates.append("/");
        gates.append(sb::to_text(game.total_gates()));
        gates.append(" gates");

        if(game.gates_missed() > 0)
        {
            gates.append(" (+");
            gates.append(sb::to_text(game.gates_missed() * 2));
            gates.append("s)");
        }

        detail.set(0, -44, gates, sb::text_color::DARK, sb::align::CENTER);
        heading.set(0, -30, "{ Best times {", sb::text_color::RED, sb::align::CENTER);

        for(int c = 0; c < COURSE_COUNT; ++c)
        {
            bn::string<40> line(COURSES[c].name);
            line.append(":  ");
            int value = sb::extra_score(SLED_RECORD_SLOT + c);

            if(value > 0)
            {
                line.append(time_text(SLED_RECORD_BASE - value));
                line.append("s  ");
                line.append(sb::extra_name(SLED_RECORD_SLOT + c));
            }
            else
            {
                line.append("---");
            }

            lines[c].set(-72, -16 + c * 14, line, c == g_course_choice ? sb::text_color::BLUE : sb::text_color::DARK);
        }

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, 26, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Ride again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }
}

namespace
{
    // A saved best time as text, "41.3s".
    bn::string<16> record_value_text(int value)
    {
        bn::string<16> text(time_text(SLED_RECORD_BASE - value));
        text.append("s");
        return text;
    }
}

// The best record shown on the map, the intro and the high score list (sb_games.h: game_info::best_text):
// the hardest course with a time, e.g. "Hard 41.3s by Adam".
bn::string<40> sb::sled_best_text(bool compact)
{
    static constexpr const char* names[] = { "Easy", "Medium", "Hard" };
    static_assert(sizeof(names) / sizeof(names[0]) == COURSE_COUNT);
    return level_record_text(SLED_RECORD_SLOT, COURSE_COUNT, names, record_value_text, compact);
}

// Records of the other modes for the High scores screen (sb_games.h: game_info::mode_record): Endless.
bool sb::sled_mode_record(int index, const char*& name, bn::string<40>& text)
{
    if(index != 0)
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

    {
        sled_game game;
        game.reset(g_course_choice);
        play_music(bn::music_items::sled_song);
        fade_in();

        // How to play: the picture pages (sb_controls.h), the first time and under "How to play" in the pause menu.
        sled_controls controls(game);

        if(game_intro_pages(GAME_SLED, CONTROLS_PAGES, controls))
        {
            while(choose_course(game))
            {
                bool endless = g_mode_choice == MODE_ENDLESS;

                if(endless)
                {
                    game.reset_endless();
                }
                else
                {
                    game.reset(g_course_choice);
                }

                game.wait_aside();      // (where it waited during the menu: the countdown slides it back)

                bool quit = false;

                while(true)
                {
                    if(game.step())
                    {
                        break;
                    }

                    update();

                    if(bn::keypad::start_pressed())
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

                if(quit)
                {
                    if(endless)
                    {
                        save_endless_on_quit(game);     // the score so far still counts
                    }

                    break;
                }

                game.hide_hud();

                if(! (endless ? show_endless_results(game) : show_results(game)))
                {
                    break;
                }

                // Ride again: back to the top of the hill before the course menu (not over the finish line).
                game.reset(g_course_choice);
                play_music(bn::music_items::sled_song);
            }
        }

        fade_out();
        game.hide_hud();
        set_controls_pages({}, nullptr);    // the pause menu forgets the pages (and the card's mode)
    }

    panel_clear();
}
