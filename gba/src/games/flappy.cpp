// Jingle Flap: ride a flying reindeer between snowy chimneys and icicle clouds over the rooftops, on a
// world tour: St. Louis first, then Gainesville, Seattle, the Bay Area, Moorestown and Madison in a random order,
// and West Lafayette last (a new city every 10 gaps). The reindeer pulls a sleigh full of presents, and drops one down every chimney.
//
// Controls: A flaps. Start pauses. +1 point for every gap you fly through (+2 per candy cane,
// switched off for now: CANDY_CHANCE).
// Art: tools/art/make_flappy.py, tools/art/make_flappy_cities.py (graphics/flappy/). Song: flappy_song.
#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_optional.h"
#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_math.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_palette_item.h"
#include "bn_sprite_palettes.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_text_generator.h"
#include "bn_sprite_tiles_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

// Testing aid: uncomment to let the game fly itself while R is held (used with the headless harness,
// e.g. "hold R 900", to test scoring, speed-ups and high scores). Never ship it enabled.
// #define SBT_FLAP_BOT

#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_regular_bg_items_flappy_roofs.h"
#include "bn_regular_bg_items_flappy_sky.h"
#include "bn_regular_bg_items_flappy_city_gnv.h"
#include "bn_regular_bg_items_flappy_city_msn.h"
#include "bn_regular_bg_items_flappy_city_mtn.h"
#include "bn_regular_bg_items_flappy_city_sea.h"
#include "bn_regular_bg_items_flappy_city_sf.h"
#include "bn_regular_bg_items_flappy_city_stl.h"
#include "bn_regular_bg_items_flappy_city_wlf.h"
#include "bn_sprite_items_flappy_candy.h"
#include "bn_sprite_items_flappy_chimney.h"
#include "bn_sprite_items_flappy_chimney_top.h"
#include "bn_sprite_items_flappy_cloud.h"
#include "bn_sprite_items_flappy_cloud_cap.h"
#include "bn_sprite_items_flappy_moon.h"
#include "bn_sprite_items_flappy_present.h"
#include "bn_sprite_items_flappy_reindeer.h"
#include "bn_sprite_items_flappy_rein.h"
#include "bn_sprite_items_flappy_sleigh.h"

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

namespace
{
    // ------------------------------------------------------------------ tuning

    // Flying: a little floaty, but not sluggish
    constexpr bn::fixed GRAVITY = 0.14;            // pixels/frame^2 pulling down: higher = falls faster
    constexpr bn::fixed FLAP_SPEED = -2.4;         // vertical speed right after a flap (negative = up): more negative = bigger hop
                                                   // (-2.4 = a hop of about 21 px; it was -2.7 = 26 px, too much to steer)
    constexpr bn::fixed MAX_FALL_SPEED = 3.3;      // pixels/frame: the fastest the reindeer can drop

    // Prototype variants (sb_variants.h; the dev ROM switches them, the normal build plays option A).
    // Gravity: A = the values above, B = snappy (heavier, a harder flap: about the same hop, in less time),
    // C = floaty (lighter, a softer flap). All three hop about 20 px, so every gap still fits.
    struct flight_feel
    {
        bn::fixed gravity, flap_speed, max_fall_speed;
    };

    constexpr flight_feel FLIGHT_FEELS[] = {
        { GRAVITY, FLAP_SPEED, MAX_FALL_SPEED },
        { 0.20, -2.9, 4.0 },
        { 0.10, -2.0, 2.6 },
    };
    constexpr int PLAYER_X = -56;                  // screen x of the reindeer (fixed; the world scrolls past)
    constexpr int CEILING_Y = -70;                 // reindeer can't fly higher than this (no penalty, it just stops)
    constexpr int GROUND_Y = 72;                   // screen y of the snowy rooftops: sinking into them = game over
    constexpr int ROOF_GRACE = 8;                  // ... but only this many px past the top of the snow
    constexpr int GROUND_SHIFT = 14;               // the rooftops and skyline are drawn this much lower than in the art
    constexpr int LOWEST_CHIMNEY_TOP = 60;         // a chimney's top is never lower than this (well above the roofs)
    // "Zoomed out": the reindeer and rider are drawn smaller, so there is more room to fly up and down.
    constexpr bn::fixed PLAYER_SCALE = 0.8;

    // Grace hitbox around the reindeer's centre (smaller than the art, so near misses count as misses)
    constexpr int HIT_HALF_W = 4;                  // pixels left/right of centre
    constexpr int HIT_TOP = 7;                     // pixels above centre (the rider's hat can poke into clouds)
    constexpr int HIT_BOTTOM = 2;                  // pixels below centre (hooves can dip into chimney snow)
    constexpr int OBSTACLE_HALF_W = 9;             // collision half width of the clouds (art is 12-15)
    constexpr int CHIMNEY_HALF_W = 7;              // collision half width of the chimneys (bricks 11, snowy top 15)
    constexpr int CHIMNEY_TOP_GRACE = 4;           // a chimney's top counts this much lower than it's drawn ...
    constexpr int CORNER_W = 4;                    // ... and its corners are rounded: this close to its side ...
    constexpr int CORNER_DIP = 4;                  // ... you can dip this much lower still

    // Scrolling and obstacles: it starts brisk and keeps getting faster, with tighter gaps
    constexpr bn::fixed START_SCROLL = 1.25;       // pixels/frame the world moves at the start: higher = harder
    constexpr bn::fixed SCROLL_STEP = 0.13;        // added to the scroll speed every SPEEDUP_EVERY gaps
    constexpr bn::fixed SCROLL_STEPS[] = { SCROLL_STEP, 0.09, 0.18 };     // variant flappy_speedup: A, B gentle, C steep
    constexpr bn::fixed MAX_SCROLL = 2.5;          // scroll speed never goes above this
    constexpr int SPEEDUP_EVERY = 10;              // gaps between speed-ups (also when the city changes)
    constexpr int START_GAP = 60;                  // pixels of open air between top and bottom obstacle at the start
    constexpr int GAP_STEP = 3;                    // gap gets this much smaller at every speed-up
    constexpr int MIN_GAP = 46;                    // the gap never gets smaller than this ...
    constexpr int TIGHT_EVERY = 4;                 // ... except every 4th column, which is tighter still:
    constexpr int TIGHT_SHRINK = 8;                //     this many pixels smaller
    constexpr int TIGHTEST_GAP = 40;               //     but never below this
    constexpr int COLUMN_SPACING = 112;            // pixels between obstacle columns: bigger = more time to react
    constexpr int FIRST_COLUMN_X = 190;            // where the first column starts (screen right edge is 120)
    constexpr int MAX_GAP_SHIFT = 62;              // max up/down jump of the gap between neighbouring columns ...
    constexpr int MIN_GAP_SHIFT = 22;              // ... and at least this much whenever there is room (big height changes)
    constexpr int MIN_CLOUD = 4;                   // a top cloud always reaches at least this far into the screen

    // The first few columns are a warm-up: a wider gap, no tight ones, and only small height changes.
    constexpr int EASY_COLUMNS = 5;
    constexpr int EASY_GAP_BONUS = 6;
    constexpr int EASY_MIN_SHIFT = 6;
    constexpr int EASY_MAX_SHIFT = 26;

    // Candy canes: bonus points in risky spots (right next to a cloud or a chimney)
    constexpr int CANDY_CHANCE = 0;                // % of columns that have one (0 = switched off for now)
    constexpr int CANDY_POINTS = 2;
    constexpr int CANDY_EDGE = 9;                  // how far from the edge of the gap it floats
    constexpr int CANDY_REACH = 11;                // how close the reindeer must get to grab it

    // World tour: a new city every SPEEDUP_EVERY gaps. St. Louis always comes first and West Lafayette
    // last, the five between in a random order (shuffled again every lap).
    constexpr int CITY_FADE_FRAMES = 24;           // the old skyline fades out, the new one fades in
    constexpr int CITY_ENTER_X = -266;             // skyline position when a city starts: its landmark is on the right
    constexpr int CITY_START_X = -296;             // ... and at the very start of a round (the Arch is on screen)

    // Parallax (fraction of the obstacle scroll speed)
    constexpr bn::fixed SKY_PARALLAX = 0.08;       // stars
    constexpr bn::fixed TOWN_PARALLAX = 0.35;      // far houses
    constexpr bn::fixed SNOW_PARALLAX = 0.5;       // falling snow drifts left with the wind

    // The sleigh pulled behind the reindeer, and the presents it drops down the chimneys (just for show:
    // only the reindeer can crash).
    constexpr int SLEIGH_X = PLAYER_X - 29;        // screen x of the sleigh's centre
    constexpr int SLEIGH_DY = 3;                   // it hangs a little lower than the reindeer ...
    constexpr int SLEIGH_LAG = 7;                  // ... and follows its height this many frames later
    constexpr bn::fixed SLEIGH_SCALE = 0.8;        // same size as the reindeer
    constexpr int REIN_BEADS = 3;                  // beads drawn along the reins
    constexpr bn::fixed PRESENT_TOSS = -0.9;       // a present is tossed up a little ...
    constexpr bn::fixed PRESENT_GRAVITY = 0.2;     // ... then falls into the chimney
    constexpr int PRESENT_INSIDE = 3;              // px below the chimney's top where it disappears inside

    // Look and feel
    constexpr int RIDER_DX = -5;                   // rider position relative to the reindeer sprite centre
    constexpr int RIDER_DY = -11;
    constexpr bn::fixed TILT_PER_SPEED = 9;        // degrees of nose tilt per pixel/frame of vertical speed
    constexpr bn::fixed MAX_TILT_UP = 20;          // degrees
    constexpr bn::fixed MAX_TILT_DOWN = 35;        // degrees
    constexpr int FLAP_ANIM_FRAMES = 16;           // length of the leg-flap animation after each flap
    constexpr int FASTER_NOTICE_FRAMES = 70;       // how long "Faster!" stays on screen
    constexpr int SNOWFLAKES = 14;                 // falling snow sprites

    // Art layout (from tools/art/make_flappy.py)
    constexpr int REINDEER_GLIDE = 0, REINDEER_DOWN = 1, REINDEER_TUCK = 2, REINDEER_CRASH = 3;
    constexpr int CHIMNEY_TOP_SNOW = 2;            // first solid row of snow in flappy_chimney_top (16 px tall)
    constexpr int CLOUD_CAP_EDGE = 24;             // row of flappy_cloud_cap treated as the cloud's bottom edge

    constexpr int COLUMN_COUNT = 3;

    struct column
    {
        bn::fixed x;
        int gap_top = 0;     // screen y of the bottom edge of the top cloud
        int gap_bottom = 0;  // screen y of the top of the chimney
        bool scored = false;
        bool present_dropped = false;
        bn::vector<bn::sprite_ptr, 6> sprites;
        bn::optional<bn::sprite_ptr> candy;
        int candy_y = 0;
    };

    void build_column(column& c, bn::fixed x, int gap_centre, int gap)
    {
        c.x = x;
        c.gap_top = gap_centre - gap / 2;
        c.gap_bottom = c.gap_top + gap;
        c.scored = false;
        c.present_dropped = false;
        c.sprites.clear();
        c.candy.reset();

        // Sometimes a candy cane, close to the top or the bottom of the gap.
        if(sb::rand_range(0, 99) < CANDY_CHANCE)
        {
            c.candy_y = sb::rand_range(0, 1) ? c.gap_top + CANDY_EDGE : c.gap_bottom - CANDY_EDGE;
            c.candy = bn::sprite_items::flappy_candy.create_sprite(x, c.candy_y);
            c.candy->set_bg_priority(2);
        }

        int ix = x.round_integer();

        // Chimney: snowy top, then 64 px brick pieces down behind the rooftops.
        int top_y = c.gap_bottom - CHIMNEY_TOP_SNOW + 8;
        bn::sprite_ptr top = bn::sprite_items::flappy_chimney_top.create_sprite(ix, top_y);
        top.set_bg_priority(2);
        c.sprites.push_back(top);

        for(int y = top_y + 8 + 32; y - 32 < 80 && ! c.sprites.full(); y += 64)
        {
            bn::sprite_ptr body = bn::sprite_items::flappy_chimney.create_sprite(ix, y);
            body.set_bg_priority(2);
            c.sprites.push_back(body);
        }

        // Cloud: icicle cap at the bottom, 64 px puffy pieces up to the top of the screen.
        int cap_y = c.gap_top - CLOUD_CAP_EDGE + 16;
        bn::sprite_ptr cap = bn::sprite_items::flappy_cloud_cap.create_sprite(ix, cap_y);
        cap.set_bg_priority(2);
        c.sprites.push_back(cap);

        for(int y = cap_y - 16 - 32; y + 32 > -80 && ! c.sprites.full(); y -= 64)
        {
            bn::sprite_ptr body = bn::sprite_items::flappy_cloud.create_sprite(ix, y);
            body.set_bg_priority(2);
            c.sprites.push_back(body);
        }
    }

    void place_column(column& c)
    {
        for(bn::sprite_ptr& sprite : c.sprites)
        {
            sprite.set_x(c.x);
        }

        if(c.candy)
        {
            c.candy->set_x(c.x);
        }
    }

    bn::fixed clamp(bn::fixed v, bn::fixed lo, bn::fixed hi)
    {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    bn::fixed wrap(bn::fixed v, int period)
    {
        while(v <= -period)
        {
            v += period;
        }

        return v;
    }

    // Everything that changes during one round.
    struct round_state
    {
        bn::fixed y = -8;
        bn::fixed vy = 0;
        bn::fixed scroll = START_SCROLL;
        int gap = START_GAP;
        int score = 0;       // gaps + candy canes
        int gaps = 0;        // gaps flown through (speed-ups and cities go by this)
        int level = 0;
        int last_gap_centre = -12;
        int flap_timer = 0;
        int columns_built = 0;
    };

    // The gap for the next column (every TIGHT_EVERY-th one is tighter).
    int next_gap(round_state& s)
    {
        ++s.columns_built;

        if(s.columns_built <= EASY_COLUMNS)
        {
            return s.gap + EASY_GAP_BONUS;
        }

        return s.columns_built % TIGHT_EVERY == 0 ? bn::max(s.gap - TIGHT_SHRINK, TIGHTEST_GAP) : s.gap;
    }

    constexpr int CITY_COUNT = 7;
    constexpr const char* CITY_NAMES[CITY_COUNT] = { "St. Louis", "Gainesville", "Seattle", "Bay Area", "Moorestown",
                                                       "Madison", "West Lafayette" };

    const bn::regular_bg_item& city_item(int city)
    {
        switch(city)
        {
        case 1:
            return bn::regular_bg_items::flappy_city_gnv;
        case 2:
            return bn::regular_bg_items::flappy_city_sea;
        case 3:
            return bn::regular_bg_items::flappy_city_sf;
        case 4:
            return bn::regular_bg_items::flappy_city_mtn;
        case 5:
            return bn::regular_bg_items::flappy_city_msn;
        case 6:
            return bn::regular_bg_items::flappy_city_wlf;
        default:
            return bn::regular_bg_items::flappy_city_stl;
        }
    }

    // The city that came right after St. Louis last time (so the next game starts differently).
    int g_last_second_city = -1;

#ifdef SBT_FLAP_CITY
    constexpr int start_city()
    {
        static_assert(SBT_FLAP_CITY >= 0 && SBT_FLAP_CITY < CITY_COUNT);
        return SBT_FLAP_CITY;
    }
#endif

    // The order of the tour: St. Louis, the middle five shuffled, West Lafayette.
    struct tour_order
    {
        int cities[CITY_COUNT];
        int pos = 0;

        void shuffle([[maybe_unused]] bool from_start = false)
        {
            // Stir the random numbers with the frame count (your timing), then shuffle. Never start two
            // tours in a row with the same second city, so it feels random.
            for(int k = sb::frame_count() % 13; k > 0; --k)
            {
                sb::rng().update();
            }

            for(int attempt = 0; attempt < 8; ++attempt)
            {
                for(int i = 0; i < CITY_COUNT; ++i)
                {
                    cities[i] = i;
                }

                for(int i = CITY_COUNT - 2; i > 1; --i)      // (the last one stays last)
                {
                    int j = sb::rand_range(1, i);
                    int t = cities[i];
                    cities[i] = cities[j];
                    cities[j] = t;
                }

                if(cities[1] != g_last_second_city)
                {
                    break;
                }
            }

            g_last_second_city = cities[1];
            pos = 0;

#ifdef SBT_FLAP_CITY
            // Test switch: a round starts in that city, then the tour carries on from there.
            if(from_start)
            {
                while(cities[pos] != start_city())
                {
                    ++pos;
                }
            }
#endif
        }

        int current() const
        {
            return cities[pos];
        }

        int peek_next() const
        {
            return pos + 1 < CITY_COUNT ? cities[pos + 1] : 0;
        }

        void advance()
        {
            if(++pos >= CITY_COUNT)
            {
                shuffle();      // back to St. Louis, then a new order
            }
        }
    };

    int gap_centre_range_lo(int gap)
    {
        return -80 + MIN_CLOUD + gap / 2;
    }

    int gap_centre_range_hi(int gap)
    {
        return LOWEST_CHIMNEY_TOP - gap / 2;
    }

    int next_gap_centre(round_state& s, int gap)
    {
        int lo = gap_centre_range_lo(gap);
        int hi = gap_centre_range_hi(gap);
        int last = bn::max(lo, bn::min(hi, s.last_gap_centre));
        bool easy = s.columns_built <= EASY_COLUMNS;           // (next_gap already counted this column)
        int max_shift = easy ? EASY_MAX_SHIFT : MAX_GAP_SHIFT;
        int min_shift = easy ? EASY_MIN_SHIFT : MIN_GAP_SHIFT;
        int up_room = bn::min(last - lo, max_shift);           // how far the gap can move up ...
        int down_room = bn::min(hi - last, max_shift);         // ... and down
        bool go_up = sb::rand_range(0, 1) == 0;

        if(go_up && up_room < min_shift)
        {
            go_up = false;
        }
        else if(! go_up && down_room < min_shift)
        {
            go_up = true;
        }

        int centre;

        if(go_up && up_room >= min_shift)
        {
            centre = last - sb::rand_range(min_shift, up_room);
        }
        else if(! go_up && down_room >= min_shift)
        {
            centre = last + sb::rand_range(min_shift, down_room);
        }
        else
        {
            centre = sb::rand_range(lo, hi);
        }

        s.last_gap_centre = centre;
        return centre;
    }

    int reindeer_frame(int flap_timer)
    {
        // Flap: legs push down, tuck up, push down again, then glide.
        if(flap_timer > 12)
        {
            return REINDEER_DOWN;
        }

        if(flap_timer > 7)
        {
            return REINDEER_TUCK;
        }

        if(flap_timer > 2)
        {
            return REINDEER_DOWN;
        }

        return REINDEER_GLIDE;
    }

    // The score: white text with a dark outline. It flies over the dark sky and the white icy clouds alike
    // (plain white text over a cloud showed only its drop shadow). The outline is the text drawn 4 times in
    // navy (the white font's shadow colour), 1 px left / right / up / down, behind the white text.
    constexpr bn::color OUTLINE_COLORS[16] = { bn::color(31, 0, 31), bn::color(5, 5, 7), bn::color(5, 5, 7) };
    constexpr bn::sprite_palette_item OUTLINE_PALETTE(OUTLINE_COLORS, bn::bpp_mode::BPP_4);

    class outlined_label
    {
    public:
        void set(int x, int y, const bn::string_view& text, sb::text_color color)
        {
            _outline.clear();
            bn::sprite_text_generator& generator = sb::text_generator();
            generator.set_palette_item(OUTLINE_PALETTE);
            generator.set_bg_priority(0);
            generator.set_left_alignment();
            generator.generate(x - 1, y, text, _outline);

            // The other 3 copies share the first one's tiles: writing the text's tiles is the slow part (it
            // happens at every point), so this costs about as much as one more label, not three.
            constexpr int offsets[3][2] = { { 2, 0 }, { 1, -1 }, { 1, 1 } };
            int generated = _outline.size();

            for(const auto& offset : offsets)
            {
                for(int i = 0; i < generated; ++i)
                {
                    const bn::sprite_ptr& first = _outline[i];
                    bn::sprite_ptr copy = bn::sprite_ptr::create(first.x() + offset[0], first.y() + offset[1],
                                                                 first.shape_size(), first.tiles(), first.palette());
                    copy.set_bg_priority(0);
                    _outline.push_back(bn::move(copy));
                }
            }

            for(bn::sprite_ptr& sprite : _outline)
            {
                sprite.set_z_order(1);      // behind the white text (same bg priority)
            }

            _text.set(x, y, text, color);
        }

        void clear()
        {
            _outline.clear();
            _text.clear();
        }

        void set_visible(bool visible)
        {
            for(bn::sprite_ptr& sprite : _outline)
            {
                sprite.set_visible(visible);
            }

            _text.set_visible(visible);
        }

    private:
        bn::vector<bn::sprite_ptr, 24> _outline;
        sb::label _text;
    };

    // Presents falling from the sleigh into a chimney (`col` = which column, they move with it).
    struct present
    {
        bn::sprite_ptr sprite;
        int col;
        bn::fixed y, vy;
    };

    // =============================================================================================
    // How to play: the controls pages (sb_controls.h). The Miyoo's screen shows a close-up of the rooftops
    // with your reindeer acting out each page. Keep these in step with the controls when they change.
    // =============================================================================================
    constexpr sb::controls_label FLY_LABELS[] = {
        { sb::KEY_A, "A", "Flap" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Fly", FLY_LABELS, "Don't touch the chimneys, the icy clouds or the rooftops!", sb::KEY_A },
        { "Pause", PAUSE_LABELS, "Every 10 gaps you fly to a new city, and it gets faster.",
          sb::KEY_START },
    };
    enum controls_page_index { PAGE_FLY, PAGE_PAUSE };

    // The part of the game screen the Miyoo's screen shows (screen pixel at its top-left corner): the lowest
    // rooftops at the bottom, where the chimneys stand.
    constexpr int CROP_X = 24, CROP_Y = 100;

    // The game's scene, hidden while the pages are open: the pages draw their own reindeer, sleigh and chimney
    // in the Miyoo's screen, and scroll the game's own backgrounds behind it.
    struct flappy_scene
    {
        bn::optional<bn::regular_bg_ptr>& sky;
        bn::regular_bg_ptr& town;
        bn::regular_bg_ptr& roofs;
        bn::fixed& sky_x;
        bn::fixed& town_x;
        bn::fixed& roofs_x;
        bn::sprite_ptr& moon;
        bn::sprite_ptr& reindeer;
        bn::sprite_ptr& rider;
        bn::sprite_ptr& sleigh;
        bn::vector<bn::sprite_ptr, REIN_BEADS>& reins;
        bn::vector<column, COLUMN_COUNT>& columns;
        bn::vector<present, COLUMN_COUNT>& presents;
        sb::snowfall& snow;
    };

    class flappy_controls : public sb::controls_animation
    {

    public:
        explicit flappy_controls(const flappy_scene& scene) :
            _scene(scene)
        {
        }

        void open() override
        {
            set_scene_visible(false);

            // The stars go: the page needs their background (the GBA has 4: the text, the town, the rooftops and
            // the page). The town at priority 3 with the sprites in front of it, under the near rooftops (2), and
            // all of it under the page (1). Sprites only use (priority, z) pairs the game already has or a few
            // new ones: Butano has 16 sort layers in all.
            _scene.sky.reset();
            _scene.town.set_priority(3);
            _scene.roofs.set_priority(2);

            _tilt = bn::sprite_affine_mat_ptr::create();
            _tilt->set_scale(PLAYER_SCALE);
            _sleigh_scale = bn::sprite_affine_mat_ptr::create();
            _sleigh_scale->set_scale(SLEIGH_SCALE);
            _reindeer = bn::sprite_items::flappy_reindeer.create_sprite(0, 0, REINDEER_GLIDE);
            _rider = sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_SIDE_SIT);
            _sleigh = bn::sprite_items::flappy_sleigh.create_sprite(0, 0);
            _reindeer->set_affine_mat(*_tilt);
            _rider->set_affine_mat(*_tilt);
            _sleigh->set_affine_mat(*_sleigh_scale);
            _cloud_cap = bn::sprite_items::flappy_cloud_cap.create_sprite(0, 0);
            _cloud = bn::sprite_items::flappy_cloud.create_sprite(0, 0);
            _chimney_top = bn::sprite_items::flappy_chimney_top.create_sprite(0, 0);
            _chimney = bn::sprite_items::flappy_chimney.create_sprite(0, 0);
            _present = bn::sprite_items::flappy_present.create_sprite(0, 0, 0);

            for(int i = 0; i < REIN_BEADS; ++i)
            {
                _reins.push_back(bn::sprite_items::flappy_rein.create_sprite(0, 0));
            }

            for(bn::sprite_ptr* s : all())
            {
                s->set_bg_priority(3);
                s->set_z_order(0);
            }

            _rider->set_z_order(-1);        // in front of the reindeer
            _present->set_z_order(1);       // behind the chimney's snowy top: it vanishes inside
            _sleigh->set_z_order(1);        // the sleigh flies behind the chimneys and clouds, as in the game

            for(bn::sprite_ptr& s : _reins)
            {
                s.set_z_order(1);
            }
        }

        sb::controls_state frame(int page, int t) override
        {
            for(bn::sprite_ptr* s : all())
            {
                s->set_visible(false);
            }

            if(page != PAGE_PAUSE)
            {
                _paused.clear();
            }

            if(page != PAGE_FLY)
            {
                _point.clear();
            }

            switch(page)
            {
            case PAGE_FLY:
                return fly(t);
            default:
                return pause(t);
            }
        }

        void close() override
        {
            _reindeer.reset();
            _rider.reset();
            _sleigh.reset();
            _cloud_cap.reset();
            _cloud.reset();
            _chimney_top.reset();
            _chimney.reset();
            _present.reset();
            _reins.clear();
            _tilt.reset();
            _sleigh_scale.reset();
            _paused.clear();
            _point.clear();

            _scene.sky = bn::regular_bg_items::flappy_sky.create_bg(_scene.sky_x, 0);
            _scene.sky->set_priority(3);
            _scene.town.set_priority(2);
            _scene.roofs.set_priority(1);
            _scene.town.set_position(_scene.town_x, GROUND_SHIFT);
            _scene.roofs.set_position(_scene.roofs_x, GROUND_SHIFT);
            set_scene_visible(true);
        }

    private:
        static constexpr int DX = sb::CONTROLS_SCREEN_X - CROP_X;
        static constexpr int DY = sb::CONTROLS_SCREEN_Y - CROP_Y;
        static constexpr int REINDEER_LX = 46;      // the reindeer, in the Miyoo's screen (0..72 across)
        static constexpr int SLEIGH_LX = REINDEER_LX + SLEIGH_X - PLAYER_X;

        flappy_scene _scene;
        bn::optional<bn::sprite_affine_mat_ptr> _tilt, _sleigh_scale;
        bn::optional<bn::sprite_ptr> _reindeer, _rider, _sleigh, _cloud_cap, _cloud, _chimney_top, _chimney, _present;
        bn::vector<bn::sprite_ptr, REIN_BEADS> _reins;
        sb::label _paused, _point;

        bn::vector<bn::sprite_ptr*, 16> all()
        {
            bn::vector<bn::sprite_ptr*, 16> list;
            bn::optional<bn::sprite_ptr>* singles[] = { &_reindeer, &_rider, &_sleigh, &_cloud_cap, &_cloud,
                                                        &_chimney_top, &_chimney, &_present };

            for(bn::optional<bn::sprite_ptr>* s : singles)
            {
                if(*s)
                {
                    list.push_back(&**s);
                }
            }

            for(bn::sprite_ptr& s : _reins)
            {
                list.push_back(&s);
            }

            return list;
        }

        void set_scene_visible(bool visible)
        {
            _scene.moon.set_visible(visible);
            _scene.reindeer.set_visible(visible);
            _scene.rider.set_visible(visible);
            _scene.sleigh.set_visible(visible);
            _scene.snow.set_visible(visible);

            for(bn::sprite_ptr& s : _scene.reins)
            {
                s.set_visible(visible);
            }

            for(column& c : _scene.columns)
            {
                for(bn::sprite_ptr& s : c.sprites)
                {
                    s.set_visible(visible);
                }

                if(c.candy)
                {
                    c.candy->set_visible(visible);
                }
            }

            for(present& p : _scene.presents)
            {
                p.sprite.set_visible(visible);
            }
        }

        // Butano position of point (lx, ly) of the Miyoo's screen.
        static bn::fixed bx(bn::fixed lx)
        {
            return sb::CONTROLS_SCREEN_X + lx - 120;
        }

        static bn::fixed by(bn::fixed ly)
        {
            return sb::CONTROLS_SCREEN_Y + ly - 80;
        }

        // The backgrounds, scrolled as if the world had moved `travel` pixels to the left.
        void place_world(bn::fixed travel)
        {

            _scene.town.set_position(wrap(_scene.town_x - travel * TOWN_PARALLAX, 512) + DX, GROUND_SHIFT + DY);
            _scene.roofs.set_position(wrap(-travel, 512) + DX, GROUND_SHIFT + DY);
        }

        void show(bn::optional<bn::sprite_ptr>& s, bn::fixed lx, bn::fixed ly)
        {
            s->set_position(bx(lx), by(ly));
            s->set_visible(true);
        }

        // The reindeer, rider, sleigh and reins, the reindeer at height ly with a nose tilt (as in the game).
        void place_team(bn::fixed ly, bn::fixed vy, int flap_timer)
        {
            bn::fixed angle = clamp(-vy * TILT_PER_SPEED, -MAX_TILT_DOWN, MAX_TILT_UP);
            bn::fixed a = angle < 0 ? angle + 360 : angle;
            _tilt->set_rotation_angle(a);
            _reindeer->set_tiles(bn::sprite_items::flappy_reindeer.tiles_item(), reindeer_frame(flap_timer));
            show(_reindeer, REINDEER_LX, ly);
            bn::fixed s = bn::degrees_lut_sin(a);
            bn::fixed c = bn::degrees_lut_cos(a);
            show(_rider, REINDEER_LX + (c * RIDER_DX + s * RIDER_DY) * PLAYER_SCALE,
                 ly + (c * RIDER_DY - s * RIDER_DX) * PLAYER_SCALE);

            // The sleigh hangs a little lower, and lags behind the reindeer's height (here: just eased).
            bn::fixed sleigh_y = ly + SLEIGH_DY + vy * 3;
            show(_sleigh, SLEIGH_LX, sleigh_y);
            bn::fixed x0 = SLEIGH_LX + 10, y0 = sleigh_y - 2;
            bn::fixed x1 = REINDEER_LX - 6, y1 = ly + 1;

            for(int i = 0; i < _reins.size(); ++i)
            {
                bn::fixed k = bn::fixed(i + 1) / (REIN_BEADS + 1);
                _reins[i].set_position(bx(x0 + (x1 - x0) * k), by(y0 + (y1 - y0) * k + (i == REIN_BEADS / 2 ? 2 : 1)));
                _reins[i].set_visible(true);
            }
        }

        // A small hop every `period` frames, from `bottom` (the reindeer's centre). Returns the frame within
        // the hop, and sets the height and speed.
        static int hop(int t, int period, bn::fixed bottom, bn::fixed v0, bn::fixed g, bn::fixed& ly, bn::fixed& vy)
        {
            int k = t % period;
            vy = v0 + g * k;
            ly = bottom + v0 * k + g * k * k / 2;
            return k;
        }

        // ---- Fly: a chimney and an icy cloud come by; small flaps keep the reindeer in the gap, the sleigh
        // drops a present down the chimney, +1.
        sb::controls_state fly(int t)
        {
            constexpr int PERIOD = 100;
            constexpr int GAP_TOP = 2, GAP_BOTTOM = 34;
            sb::controls_state state;
            t %= PERIOD;
            place_world(START_SCROLL * t);
            bn::fixed ly, vy;
            int k = hop(t, 32, 26, bn::fixed(-1.6), bn::fixed(0.1), ly, vy);

            if(k < 6)
            {
                state.pressed = sb::KEY_A;
            }

            place_team(ly, vy, bn::max(0, FLAP_ANIM_FRAMES - k));

            // the column, coming in from the right
            bn::fixed cx = 92 - START_SCROLL * t;
            show(_cloud_cap, cx, GAP_TOP - CLOUD_CAP_EDGE + 16);
            show(_cloud, cx, GAP_TOP - CLOUD_CAP_EDGE + 16 - 48);
            int top_y = GAP_BOTTOM - CHIMNEY_TOP_SNOW + 8;
            show(_chimney_top, cx, top_y);
            show(_chimney, cx, top_y + 40);

            // the present: tossed from the sleigh as it passes over the chimney, then down inside
            bn::fixed drop_t = (92 - SLEIGH_LX) / START_SCROLL;
            bn::fixed since = t - drop_t;

            if(since >= 0)
            {
                bn::fixed py = ly + SLEIGH_DY - 2 + PRESENT_TOSS * since + PRESENT_GRAVITY * since * since / 2;

                if(py < GAP_BOTTOM + PRESENT_INSIDE)
                {
                    show(_present, cx, py);
                }
            }

            // +1 once the reindeer is through
            bn::fixed through_t = (92 - REINDEER_LX + CHIMNEY_HALF_W) / START_SCROLL;

            if(t >= through_t && t < through_t + 30)
            {
                if(_point.empty())
                {
                    _point.set(bx(REINDEER_LX + 16).round_integer(), by(GAP_TOP + 14).round_integer(), "+1",
                               sb::text_color::YELLOW, sb::align::CENTER);
                }
            }
            else
            {
                _point.clear();
            }

            return state;
        }

        // ---- Pause and tour: Start, and the game stops.
        sb::controls_state pause(int t)
        {
            sb::controls_state state;
            int lt = t % 90;
            place_world(START_SCROLL / 2 * (lt < 36 ? lt : 36));
            bn::fixed bob = bn::degrees_lut_sin(((lt < 36 ? lt : 36) * 4) % 360) * 3;
            place_team(26 + bob, 0, 0);

            if(lt >= 30 && lt < 40)
            {
                state.pressed = sb::KEY_START;
            }

            if(lt >= 36)
            {
                if(_paused.empty())
                {
                    _paused.set(sb::CONTROLS_SCREEN_X + sb::CONTROLS_SCREEN_W / 2 - 120,
                                sb::CONTROLS_SCREEN_Y + 7 - 80, "Paused",   // (at the top: the team is in the middle)
                                sb::text_color::WHITE, sb::align::CENTER);
                }
            }
            else
            {
                _paused.clear();
            }

            return state;
        }
    };
}

void sb::flappy_run()
{
    // ---- Scene
    bn::bg_palettes::set_transparent_color(bn::color(2, 3, 8));
    // (optional: the stars are put away while the controls pages are open, to free a background for the page)
    bn::optional<bn::regular_bg_ptr> sky = bn::regular_bg_items::flappy_sky.create_bg(0, 0);
    sky->set_priority(3);
    bn::regular_bg_ptr town = bn::regular_bg_items::flappy_city_stl.create_bg(0, GROUND_SHIFT);
    town.set_priority(2);
    tour_order tour;
    int city_fade = 0;       // counts down while the skyline changes (fade out, swap, fade in)
    bn::regular_bg_ptr roofs = bn::regular_bg_items::flappy_roofs.create_bg(0, GROUND_SHIFT);
    roofs.set_priority(1);

    bn::sprite_ptr moon = bn::sprite_items::flappy_moon.create_sprite(78, -52);
    moon.set_bg_priority(3);

    int character = player_character();
    const bn::sprite_item& rider_item = character_sprite(character);
    bn::sprite_ptr reindeer = bn::sprite_items::flappy_reindeer.create_sprite(PLAYER_X, -8, REINDEER_GLIDE);
    reindeer.set_bg_priority(1);
    bn::sprite_ptr rider = rider_item.create_sprite(PLAYER_X + RIDER_DX, -8 + RIDER_DY, FRAME_SIDE_SIT);
    rider.set_bg_priority(1);
    rider.set_z_order(-1);  // in front of the reindeer
    bn::sprite_affine_mat_ptr tilt = bn::sprite_affine_mat_ptr::create();
    tilt.set_scale(PLAYER_SCALE);
    reindeer.set_affine_mat(tilt);
    rider.set_affine_mat(tilt);

    // The sleigh and reins: behind the chimneys and clouds (z 1), so it looks like it flies past them.
    bn::sprite_ptr sleigh = bn::sprite_items::flappy_sleigh.create_sprite(SLEIGH_X, -8 + SLEIGH_DY);
    sleigh.set_bg_priority(2);
    sleigh.set_z_order(1);
    bn::sprite_affine_mat_ptr sleigh_scale = bn::sprite_affine_mat_ptr::create();
    sleigh_scale.set_scale(SLEIGH_SCALE);
    sleigh.set_affine_mat(sleigh_scale);
    bn::vector<bn::sprite_ptr, REIN_BEADS> reins;

    for(int i = 0; i < REIN_BEADS; ++i)
    {
        bn::sprite_ptr bead = bn::sprite_items::flappy_rein.create_sprite(SLEIGH_X, -8);
        bead.set_bg_priority(2);
        bead.set_z_order(1);
        reins.push_back(bead);
    }

    // The reindeer's recent heights: the sleigh follows them SLEIGH_LAG frames later.
    constexpr int HISTORY = SLEIGH_LAG + 1;
    bn::fixed history[HISTORY];
    int history_pos = 0;

    for(bn::fixed& h : history)
    {
        h = -8;
    }

    bn::vector<present, COLUMN_COUNT> presents;
    int present_count = 0;   // picks the next present's colours

    snowfall snow(SNOWFLAKES, 2);
    bn::vector<column, COLUMN_COUNT> columns;
    outlined_label score_label;
    label notice_label, hint_label;
    goal_box goal_panel;    // "Get ready": the next ornament goal, in a box at the bottom (white text across
                            // the sky ran over the white Gateway Arch)
    new_best_banner best_banner;        // "New high score!" (decision 0090)
    label ornament_label;   // the pop-up when the score passes an ornament goal during the run

    // Passing an ornament goal (sb_progress.cpp) that isn't earned yet pops up "BRONZE ORNAMENT!" during play;
    // it's saved at the end of the run.
    constexpr int ORNAMENT_POPUP_FRAMES = 110;
    static constexpr const char* ORNAMENT_POPUPS[3] = {
        "{ BRONZE ORNAMENT! {", "{ SILVER ORNAMENT! {", "{ GOLD ORNAMENT! {"
    };
    int popped_tier = 0;        // the best tier this run has already announced (or earned before)
    int popup_timer = 0;        // counts down while the pop-up shows
    int popup_tier = 0;

    bn::fixed sky_x = 0, town_x = 0, roofs_x = 0;
    bn::fixed sleigh_y = 0;
    round_state state;

    // The sleigh hangs from the reindeer's height a few frames ago; the reins bead along between them.
    auto place_sleigh = [&](bn::fixed reindeer_y) {
        history_pos = (history_pos + 1) % HISTORY;
        history[history_pos] = reindeer_y;
        sleigh_y = history[(history_pos + 1) % HISTORY] + SLEIGH_DY;
        sleigh.set_position(SLEIGH_X, sleigh_y);

        // From the sleigh's front (x + 10) to the reindeer's chest strap (x - 6), sagging a little in the middle.
        bn::fixed x0 = SLEIGH_X + 10, y0 = sleigh_y - 2;
        bn::fixed x1 = PLAYER_X - 6, y1 = reindeer_y + 1;

        for(int i = 0; i < REIN_BEADS; ++i)
        {
            bn::fixed t = bn::fixed(i + 1) / (REIN_BEADS + 1);
            bn::fixed sag = (i == REIN_BEADS / 2) ? 2 : 1;
            reins[i].set_position(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t + sag);
        }
    };

    // Drops a present when the sleigh passes over a chimney, and lets the falling ones land inside.
    auto update_presents = [&]() {
        for(int i = 0; i < columns.size(); ++i)
        {
            column& c = columns[i];

            if(! c.present_dropped && c.x <= SLEIGH_X && ! presents.full())
            {
                c.present_dropped = true;
                bn::sprite_ptr sprite = bn::sprite_items::flappy_present.create_sprite(
                            c.x, sleigh_y - 2, present_count % 3);
                sprite.set_bg_priority(2);
                sprite.set_z_order(1);  // behind the chimney's snowy top: it vanishes inside
                presents.push_back({ sprite, i, sleigh_y - 2, PRESENT_TOSS });
                ++present_count;
            }
        }

        for(int i = 0; i < presents.size(); )
        {
            present& p = presents[i];
            const column& c = columns[p.col];
            p.vy += PRESENT_GRAVITY;
            p.y += p.vy;

            // (A column that left the screen is reused on the right: then the present is just dropped.)
            bool gone = c.x < -130 || c.x > SLEIGH_X + 4;

            if(p.y >= c.gap_bottom + PRESENT_INSIDE || gone)
            {
                if(! gone)
                {
                    sfx(bn::sound_items::sfx_point);   // down the chimney!
                }

                presents.erase(presents.begin() + i);
                continue;
            }

            p.sprite.set_position(c.x, p.y);
            ++i;
        }
    };

    // Draws the reindeer and rider at height y with a nose tilt in degrees (positive = nose up).
    auto place_player = [&](bn::fixed y, bn::fixed angle) {
        reindeer.set_position(PLAYER_X, y);
        tilt.set_rotation_angle(angle < 0 ? angle + 360 : angle);
        // Rotate the rider's seat offset with the reindeer (screen y points down, angle turns counterclockwise).
        bn::fixed s = bn::degrees_lut_sin(angle < 0 ? angle + 360 : angle);
        bn::fixed c = bn::degrees_lut_cos(angle < 0 ? angle + 360 : angle);
        bn::fixed ox = (c * RIDER_DX + s * RIDER_DY) * PLAYER_SCALE;
        bn::fixed oy = (c * RIDER_DY - s * RIDER_DX) * PLAYER_SCALE;
        rider.set_position(PLAYER_X + ox, y + oy);
        place_sleigh(y);
    };

    auto set_reindeer_frame = [&](int frame) {
        reindeer.set_tiles(bn::sprite_items::flappy_reindeer.tiles_item(), frame);
    };

    auto scroll_world = [&](bn::fixed speed) {
        sky_x = wrap(sky_x - speed * SKY_PARALLAX, 256);
        town_x = wrap(town_x - speed * TOWN_PARALLAX, 512);
        roofs_x = wrap(roofs_x - speed, 512);
        sky->set_x(sky_x);
        town.set_x(town_x);
        roofs.set_x(roofs_x);
        snow.update(-speed * SNOW_PARALLAX);
    };

    auto show_score = [&]() {
        bn::string<24> text("Score: ");
        text.append(to_text(state.score));
        score_label.set(-114, -70, text, text_color::WHITE);
    };

    // Pause box; hides our text so it doesn't show through the box.
    auto pause = [&]() {
        score_label.set_visible(false);
        notice_label.set_visible(false);
        hint_label.set_visible(false);
        ornament_label.set_visible(false);
        best_banner.set_visible(false);
        bool leave = game_pause();
        score_label.set_visible(true);
        notice_label.set_visible(true);
        hint_label.set_visible(true);
        ornament_label.set_visible(true);
        best_banner.set_visible(true);
        return leave;
    };

    auto reset_round = [&]() {
        state = round_state();
        columns.clear();

        for(int i = 0; i < COLUMN_COUNT; ++i)
        {
            columns.emplace_back();
            int gap = next_gap(state);
            build_column(columns.back(), FIRST_COLUMN_X + i * COLUMN_SPACING, next_gap_centre(state, gap), gap);
            place_column(columns.back());
        }

        // Every round starts in St. Louis, with the Arch in view.
        tour.pos = 0;           // St. Louis now; the rest of the order is picked at the first flap
        tour.cities[0] = 0;
        city_fade = 0;
#ifdef SBT_FLAP_CITY
        tour.cities[0] = start_city();
#endif
        town.set_item(city_item(tour.current()));
        town.set_blending_enabled(false);
        town_x = CITY_START_X;
        town.set_x(town_x);

        presents.clear();

        for(bn::fixed& h : history)
        {
            h = state.y;
        }

        set_reindeer_frame(REINDEER_GLIDE);
        place_player(state.y, 0);
        notice_label.clear();
        hint_label.clear();
        score_label.clear();
        goal_panel.hide();
        ornament_label.clear();
        popped_tier = progress::earned_tier(GAME_FLAPPY);
        popup_timer = 0;
        best_banner.start(best_score(GAME_FLAPPY));
    };

    // The score went up: pop up an ornament it just reached (not earned before, not announced this run).
    auto check_ornament = [&]() {
        int tier = progress::tier_for_result(GAME_FLAPPY, 0, state.score);

        if(tier > popped_tier)
        {
            popped_tier = tier;
            popup_tier = tier;
            popup_timer = ORNAMENT_POPUP_FRAMES;
            sfx(bn::sound_items::sfx_record);
        }
    };

    // One frame of the pop-up: it rises in from below with a bounce, stays, blinks and goes. (From below, not
    // from above: "Next stop" and "Faster!" sit above it and often appear on the same frame, at 50 and 100.)
    // The text is only redrawn while it moves (every other frame for the first 14 frames), so it costs next
    // to nothing after that.
    auto update_ornament_popup = [&]() {
        if(popup_timer <= 0)
        {
            return;
        }

        constexpr int POPUP_Y = -24;
        constexpr int drop[] = { 36, 24, 13, 4, -3, -1, 0 };      // never above y -27 ("Faster!" is at -40)
        int f = ORNAMENT_POPUP_FRAMES - popup_timer;
        --popup_timer;

        if(popup_timer == 0)
        {
            ornament_label.clear();
        }
        else if(f < 14)
        {
            if(f % 2 == 0)
            {
                ornament_label.set(24, POPUP_Y + drop[f / 2], ORNAMENT_POPUPS[popup_tier - 1], text_color::YELLOW,
                                   align::CENTER);
            }
        }
        else if(popup_timer < 30)
        {
            ornament_label.set_visible((popup_timer / 4) % 2 == 0);
        }
    };

    // How to play: the controls pages, the first time and under "How to play" in the pause menu.
    flappy_controls controls({ sky, town, roofs, sky_x, town_x, roofs_x, moon, reindeer, rider, sleigh, reins, columns,
                               presents, snow });

    reset_round();
    play_music(bn::music_items::flappy_song);
    fade_in();

    bool show_intro = true;
    bool quit = false;

    while(! quit)
    {
        if(show_intro && ! game_intro_pages(GAME_FLAPPY, CONTROLS_PAGES, controls))
        {
            break;
        }

        show_intro = false;
        show_score();

        // The prototype variants are read once per run (in the normal build they fold to option A's values).
        const int feel_option = sb::variant(sb::variant_id::FLAPPY_GRAVITY);
        const bn::fixed gravity = FLIGHT_FEELS[feel_option].gravity;
        const bn::fixed flap_speed = FLIGHT_FEELS[feel_option].flap_speed;
        const bn::fixed max_fall_speed = FLIGHT_FEELS[feel_option].max_fall_speed;
        const bn::fixed scroll_step = SCROLL_STEPS[sb::variant(sb::variant_id::FLAPPY_SPEEDUP)];

        // ---- Get ready: hover in place until the first flap.
        // (In the sky above the Gateway Arch, whose top is at y -25: white text over it was hard to read.)
        notice_label.set(24, -48, "Get ready!", text_color::YELLOW, align::CENTER);
        hint_label.set(24, -34, "Press A to flap", text_color::WHITE, align::CENTER);
        goal_panel.show(GAME_FLAPPY);

        for(int t = 0; ; ++t)
        {
            bn::fixed bob = bn::degrees_lut_sin((t * 4) % 360) * 3;
            state.flap_timer = (t % 40 == 0) ? FLAP_ANIM_FRAMES : bn::max(0, state.flap_timer - 1);
            set_reindeer_frame(reindeer_frame(state.flap_timer));
            place_player(state.y + bob, 0);
            scroll_world(START_SCROLL / 2);
            update();

            if(bn::keypad::start_pressed())
            {
                goal_panel.hide();    // (a box: it would show beside the pause box)

                if(pause())
                {
                    quit = true;
                    break;
                }

                goal_panel.show(GAME_FLAPPY);
                continue;
            }

            if(bn::keypad::a_pressed())
            {
                state.y += bob;
                tour.shuffle(true);         // decided now, at the moment of your first flap
                break;
            }
        }

        notice_label.clear();
        hint_label.clear();
        goal_panel.hide();

        if(quit)
        {
            break;
        }

        // ---- Play. The first flap happens right away (the A press that ended "Get ready").
        bool flap = true;
        bool crashed = false;
        int notice_timer = 0;

        while(! crashed)
        {
            if(flap)
            {
                state.vy = flap_speed;
                state.flap_timer = FLAP_ANIM_FRAMES;
                sfx(bn::sound_items::sfx_flap);
            }

            state.vy = bn::min(state.vy + gravity, max_fall_speed);
            state.y += state.vy;

            if(state.y < CEILING_Y)
            {
                state.y = CEILING_Y;
                state.vy = 0;
            }

            if(state.flap_timer > 0)
            {
                --state.flap_timer;
            }

            set_reindeer_frame(reindeer_frame(state.flap_timer));
            place_player(state.y, clamp(-state.vy * TILT_PER_SPEED, -MAX_TILT_DOWN, MAX_TILT_UP));

            // Move the obstacles; recycle columns that left the screen on the right.
            bn::fixed rightmost = -1000;

            for(column& c : columns)
            {
                c.x -= state.scroll;
                rightmost = bn::max(rightmost, c.x);
            }

            for(column& c : columns)
            {
                if(c.x < -120 - 20)
                {
                    int gap = next_gap(state);
                    build_column(c, rightmost + COLUMN_SPACING, next_gap_centre(state, gap), gap);
                    rightmost = c.x;
                }

                place_column(c);
            }

            update_presents();
            scroll_world(state.scroll);

            // Score and collisions.
            int py = state.y.round_integer();

            for(column& c : columns)
            {
                bn::fixed dx = c.x - PLAYER_X;

                // Candy cane?
                if(c.candy && bn::abs(dx) < CANDY_REACH && bn::abs(py - c.candy_y) < CANDY_REACH)
                {
                    c.candy.reset();
                    state.score += CANDY_POINTS;
                    sfx(bn::sound_items::sfx_catch);
                    show_score();
                    check_ornament();
                    notice_label.set(PLAYER_X + 10, py - 22, "+2", text_color::YELLOW, align::CENTER);
                    notice_timer = 30;
                }

                if(! c.scored && dx < 0)
                {
                    c.scored = true;
                    ++state.score;
                    ++state.gaps;
                    show_score();   // (the "point" sound plays when the sleigh's present lands in the chimney)
                    check_ornament();

                    if(state.gaps % SPEEDUP_EVERY == 0)
                    {
                        // Next stop on the world tour.
                        city_fade = CITY_FADE_FRAMES * 2;
                        town.set_blending_enabled(true);
                        bn::string<32> stop("Next stop: ");
                        stop.append(CITY_NAMES[tour.peek_next()]);
                        notice_label.set(24, -56, stop, text_color::YELLOW, align::CENTER);
                        notice_timer = FASTER_NOTICE_FRAMES + 30;
                        bn::fixed faster = START_SCROLL + scroll_step * (state.level + 1);

                        if(faster <= MAX_SCROLL || state.gap > MIN_GAP)
                        {
                            ++state.level;
                            state.scroll = bn::min(faster, MAX_SCROLL);
                            state.gap = bn::max(START_GAP - GAP_STEP * state.level, MIN_GAP);
                            hint_label.set(24, -40, "Faster!", text_color::WHITE, align::CENTER);
                            sfx(bn::sound_items::sfx_whoosh);
                        }
                    }
                }

                int adx = bn::abs(dx).round_integer();
                int chimney_reach = CHIMNEY_HALF_W + HIT_HALF_W;
                int chimney_top = c.gap_bottom + CHIMNEY_TOP_GRACE +
                                  (adx > chimney_reach - CORNER_W ? CORNER_DIP : 0);
                bool hit_cloud = adx < OBSTACLE_HALF_W + HIT_HALF_W && py - HIT_TOP < c.gap_top;
                bool hit_chimney = adx < chimney_reach && py + HIT_BOTTOM > chimney_top;

                if(hit_cloud || hit_chimney)
                {
                    crashed = true;
                }
            }

            if(py + HIT_BOTTOM >= GROUND_Y + ROOF_GRACE)
            {
                crashed = true;
            }

            if(notice_timer > 0 && --notice_timer == 0)
            {
                notice_label.clear();
                hint_label.clear();
            }

            update_ornament_popup();
            best_banner.update(state.score, 24, -8);

            // The skyline changes: fade the old city out, swap, fade the new one in.
            if(city_fade > 0)
            {
                --city_fade;

                if(city_fade == CITY_FADE_FRAMES + 1)
                {
                    // Faded out: let go of the old city's tiles a frame early (the rooftops are loaded anyway),
                    // so two cities are never in video memory together.
                    town.set_item(bn::regular_bg_items::flappy_roofs);
                }

                if(city_fade == CITY_FADE_FRAMES)
                {
                    tour.advance();
                    town.set_item(city_item(tour.current()));
                    town_x = CITY_ENTER_X;
                    SB_EV("flap city ", CITY_NAMES[tour.current()]);
                    town.set_x(town_x);
                }

                bn::fixed alpha = city_fade > CITY_FADE_FRAMES ?
                                  bn::fixed(city_fade - CITY_FADE_FRAMES) / CITY_FADE_FRAMES :
                                  bn::fixed(CITY_FADE_FRAMES - city_fade) / CITY_FADE_FRAMES;
                bn::blending::set_transparency_alpha(city_fade == CITY_FADE_FRAMES + 1 ? bn::fixed(0) : alpha);

                if(city_fade == 0)
                {
                    town.set_blending_enabled(false);
                }
            }

            update();

            if(crashed)
            {
                break;
            }

            if(bn::keypad::start_pressed())
            {
                if(pause())
                {
                    quit = true;
                    break;
                }
            }

            flap = bn::keypad::a_pressed();

#ifdef SBT_FLAP_BOT
            if(bn::keypad::r_held())
            {
                int target = 0;
                bn::fixed best = 1000;

                for(const column& c : columns)
                {
                    if(c.x + OBSTACLE_HALF_W + HIT_HALF_W > PLAYER_X && c.x < best)
                    {
                        best = c.x;
                        target = (c.gap_top + c.gap_bottom) / 2;
                    }
                }

                flap = state.y > target + 6 && state.vy >= 0;
            }
#endif
        }

        if(quit)
        {
            // Quit to map mid-run: the score so far still counts as a record (saved first, as after a crash),
            // and an ornament this run already reached (its pop-up showed) is kept, with the banner, so it's
            // saved and the map hands it over.
            submit_score(GAME_FLAPPY, state.score, player_character());
            best_banner.clear();

            if(progress::tier_for_result(GAME_FLAPPY, 0, state.score) > progress::earned_tier(GAME_FLAPPY))
            {
                score_label.clear();
                notice_label.clear();
                hint_label.clear();
                ornament_label.clear();
                popup_timer = 0;
                award_ornament(GAME_FLAPPY, 0, state.score);
            }

            score_label.clear();
            notice_label.clear();
            hint_label.clear();
            ornament_label.clear();
            show_top5_place();
            break;
        }

        // ---- Crash: flash, then tumble down onto the rooftops.
        sfx(bn::sound_items::sfx_crash);
        notice_label.clear();
        hint_label.clear();     // e.g. "Faster!" (its timer stops counting once you crash)
        ornament_label.clear();
        best_banner.clear();
        popup_timer = 0;
        set_reindeer_frame(REINDEER_CRASH);
        bn::bg_palettes::set_fade(bn::color(31, 31, 31), bn::fixed(0.5));
        bn::sprite_palettes::set_fade(bn::color(31, 31, 31), bn::fixed(0.5));
        update();
        update();
        bn::bg_palettes::set_fade(bn::color(31, 31, 31), 0);
        bn::sprite_palettes::set_fade(bn::color(31, 31, 31), 0);
        state.vy = bn::min(state.vy, bn::fixed(-1));

        for(int t = 0; t < 90 && state.y + HIT_BOTTOM < GROUND_Y + 4; ++t)
        {
            state.vy = bn::min(state.vy + gravity * 2, max_fall_speed * 2);
            state.y += state.vy;
            place_player(state.y, -MAX_TILT_DOWN);
            snow.update();
            update();
        }

        wait_frames(30);

        score_label.clear();  // the result box shows the score (and would sit on top of this label)
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner,
        // so a power-off during the banner must not lose the record. (The banner plays its jingle, then
        // game_over() skips its own.)
        bool record = submit_score(GAME_FLAPPY, state.score, player_character());
        award_ornament(GAME_FLAPPY, 0, state.score);
        show_top5_place();

        if(! game_over(GAME_FLAPPY, state.score, record))
        {
            break;
        }

        // Play again: new round, no intro.
        reset_round();
        play_music(bn::music_items::flappy_song);
    }

    set_controls_pages({}, nullptr);
    fade_out();
    score_label.clear();
    notice_label.clear();
    hint_label.clear();
    goal_panel.hide();
    ornament_label.clear();
    panel_clear();
}
