// Snowball Fight: a Battle Royale in one snowy arena (docs/decisions/0008-game-redesigns.md, team S).
//
//   * One screen with snow-brick walls. Walls break after a few hits; you hide by moving behind them.
//   * You and 7 of the family (CPUs) walk around pixel by pixel in 4 directions. Snowballs fly the way you face.
//   * A: tap for a short throw, hold to charge a long, fast one (you walk slowly and keep facing the same way while
//     you hold it, so you can line up). A cooldown follows every throw. The wind-up (arms up, the snowball held
//     over the head) is the only warning: there's no "!".
//   * Everyone has 3 lives. After a hit you blink for a moment and can't be hit again.
//   * You're marked with a gold ring and an arrow. Last one standing wins.
//   * CPUs play by the same rules as you: they press the same (virtual) buttons through the same code, so they
//     never throw faster than you can, and they only go for someone they can see (no wall in between).
//
// Modes (sb::mode_menu): Battle Royale (ornaments: a win on Easy / Medium / Hard = Bronze / Silver / Gold).
// Team 3v3 and Endless are listed but not built yet (after Adam's first playtest).
//
// Records: Battle Royale's best placing per level in record slots SNOWBALL_FIRST + level (decision 0009), saved as
// 9 - place (so a win = 8 and a higher number is better). Art: tools/art/make_snowball.py -> graphics/snowball/
// (the people are 16x16 placeholders squashed from the 16x32 sheets until team A's mini sprites land).
//
// Test builds: USERFLAGS="-DSB_TEST_GAME=6 -DSNOWBALL_AUTOPILOT=<1..3>" plays rounds at Easy..Hard with a bot as
// the player, forever, and logs every round ("Snowball autopilot ...") with the running win rate.
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_palette_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_snowball_arena.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_snowball_arrow.h"
#include "bn_sprite_items_snowball_ball.h"
#include "bn_sprite_items_snowball_charge.h"
#include "bn_sprite_items_snowball_icons.h"
#include "bn_sprite_items_snowball_mini_adam.h"
#include "bn_sprite_items_snowball_mini_aiden.h"
#include "bn_sprite_items_snowball_mini_alyssa.h"
#include "bn_sprite_items_snowball_mini_billy.h"
#include "bn_sprite_items_snowball_mini_bo.h"
#include "bn_sprite_items_snowball_mini_charly.h"
#include "bn_sprite_items_snowball_mini_cheng.h"
#include "bn_sprite_items_snowball_mini_cherry.h"
#include "bn_sprite_items_snowball_mini_ella.h"
#include "bn_sprite_items_snowball_mini_lillian.h"
#include "bn_sprite_items_snowball_ring.h"
#include "bn_sprite_items_snowball_splat.h"
#include "bn_sprite_items_snowball_wall.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_core.h"
#include "sb_games.h"
#include "sb_save.h"
#include "sb_text.h"
#include "sb_ui.h"

namespace
{
    // ============================================================================ tuning
    constexpr int LIVES = 3;
    constexpr int FIGHTERS = 8;                 // you + 7 CPUs
    constexpr bn::fixed WALK_SPEED = 1.25;      // px per frame
    constexpr bn::fixed CHARGE_WALK_SPEED = 0.6;    // while holding A (facing stays put)

    // Throwing. Every throw shows at least WINDUP_MIN frames of wind-up, even a tap: that's the tell.
    constexpr int WINDUP_MIN = 10;              // frames from pressing A to the snowball leaving the hand
    constexpr int TAP_MAX = 12;                 // A held up to this long = the short throw
    constexpr int CHARGE_FULL = 42;             // A held this long = the longest, fastest throw
    constexpr int COOLDOWN = 26;                // frames after a throw before the next wind-up can start
    constexpr bn::fixed SHORT_SPEED = 2.2;      // px per frame
    constexpr bn::fixed LONG_SPEED = 3.4;
    constexpr int SHORT_RANGE = 64;             // px a snowball flies before it lands
    constexpr int LONG_RANGE = 180;
    constexpr int THROW_POSE = 8;               // frames of the follow-through pose

    // Getting hit.
    constexpr int HIT_INVULN = 120;             // frames of blinking (can't be hit again)
    constexpr int HIT_STUN = 18;                // frames sitting in the snow (can't move or throw)
    constexpr int HIT_FLASH = 6;                // frames the sprite flashes white
    constexpr int KNOCKBACK = 6;                // px pushed the way the snowball flew
    constexpr int OUT_SHOW = 70;                // frames someone who's out stays (blinking) before leaving

    constexpr int WALL_HP = 4;                  // hits a wall block takes before it crumbles
    constexpr int SUDDEN_DEATH = 3 * 60 * 60;   // after 3 minutes every wall falls, so a round always ends

    constexpr int READY_FRAMES = 70;            // "Ready..." before the fight
    constexpr int OVER_FRAMES = 100;            // the last moment plays out before the result box

    // How the CPUs play, per level. No cheating: they see only who isn't behind a wall, and they throw with
    // the same buttons as you (same wind-up, charge and cooldown).
    struct cpu_def
    {
        const char* name;
        int reaction;           // frames before acting on something new (a new target, being lined up)
        int slop;               // px off the line they accept before throwing (smaller = more accurate)
        int dodge_percent;      // chance to sidestep a snowball coming at them
        int throw_gap;          // extra frames between their throws, on top of the cooldown
        int roam;               // frames they walk somewhere else after a throw (a moving target is harder to hit)
        int player_bias;        // how much they pick on you (0 = you're just anyone)
        bool lead;              // aim where a walking target will be
        bool strafe;            // keep lining up while winding up
    };

    constexpr cpu_def LEVELS[3] = {
        //  name      reaction slop dodge gap  roam  bias  lead   strafe
        { "Easy",     50,      10,  15,   200, 190,  0,    false, false },
        { "Medium",   34,      7,   30,   170, 150,  4,    false, true },
        { "Hard",     20,      4,   50,   140, 110,  6,    true,  true },
    };
    constexpr int LEVEL_COUNT = 3;

#ifdef SNOWBALL_AUTOPILOT
    // The bot that plays you in autopilot test builds: a decent player (quick, accurate, dodges about half).
    constexpr cpu_def AUTOPILOT_SKILL = { "Bot", 14, 3, 70, 40, 40, 0, true, true };
#endif

    constexpr int DODGE_SEE = 64;               // px: how near a snowball must be before a CPU reacts to it
    constexpr int DODGE_FRAMES = 14;            // frames of sidestep (1.25 px each: out of a snowball's way)
    constexpr int PREFERRED_MIN = 22;           // px: CPUs back off if closer than this along the throw line
    constexpr int PREFERRED_MAX = 112;          // ... and walk closer if farther

    // ============================================================================ arena
    // Butano coordinates: (0, 0) is the middle of the screen. People and walls are placed by their feet / base.
    constexpr int FIELD_LEFT = -112, FIELD_RIGHT = 112, FIELD_TOP = -52, FIELD_BOTTOM = 72;
    constexpr int FOOT_W = 5, FOOT_H = 3;       // half size of a person's footprint (what bumps into walls)
    constexpr int WALL_W = 8, WALL_H = 5;       // half size of a wall block's footprint (16x10)
    constexpr int BODY_W = 6, BODY_H = 5;       // a snowball this near someone's feet (on the ground plane) hits
    constexpr int BALL_HEIGHT = 10;             // px a snowball flies above its shadow
    constexpr int BALL_DROP = 30;               // px before it lands where it sinks to the snow

    struct point
    {
        int x, y;
    };

    // Wall blocks (16x10 footprints, centres). Blocks that touch make longer walls and corners.
    constexpr point WALLS[] = {
        // the middle: a plus
        { -16, 10 }, { 0, 10 }, { 16, 10 }, { 0, 0 }, { 0, 20 },
        // four corner L's
        { -72, -28 }, { -56, -28 }, { -72, -18 },
        { 72, -28 }, { 56, -28 }, { 72, -18 },
        { -72, 48 }, { -56, 48 }, { -72, 38 },
        { 72, 48 }, { 56, 48 }, { 72, 38 },
        // the sides, and cover in front of the top and bottom starting spots
        { -104, 10 }, { 104, 10 }, { 0, -36 }, { 0, 56 },
    };
    constexpr int WALL_COUNT = int(sizeof(WALLS) / sizeof(WALLS[0]));

    // Starting spots. You always start at the bottom middle, and nobody starts in line with you with nothing in
    // between (the bottom corners sit behind the corner walls).
    constexpr point SPAWNS[FIGHTERS] = {
        { 0, 68 }, { -104, -46 }, { 0, -46 }, { 104, -46 }, { -104, -8 }, { 104, -8 }, { -104, 50 }, { 104, 50 },
    };

    constexpr int BALLS = 12;
    constexpr int SPLATS = 6;

    // Sprites: BG priority 2 (the arena is 3, HUD sprites 1, text and boxes 0). Few z values (Butano has 16 sort
    // layers): the ground, the depth layer (people, walls and snowballs, sorted by their feet every frame with
    // put_above()), things in the air, and the arrow.
    constexpr int Z_GROUND = 3;
    constexpr int Z_DEPTH = 2;
    constexpr int Z_AIR = 1;
    constexpr int Z_MARK = 0;

    enum facing_dir { F_DOWN, F_UP, F_LEFT, F_RIGHT };
    constexpr int DIR_X[4] = { 0, 0, -1, 1 };
    constexpr int DIR_Y[4] = { 1, -1, 0, 0 };

    constexpr int SNOWBALL_RECORD_SLOT = sb::record_slot::SNOWBALL_FIRST;

    // The 16x16 people. Same frame order as the 16x32 sheets (sb::character_frame), in sb_characters.cpp's order.
    const bn::sprite_item& mini_sprite(int character)
    {
        static constexpr const bn::sprite_item* items[sb::character_count] = {
            &bn::sprite_items::snowball_mini_adam, &bn::sprite_items::snowball_mini_charly,
            &bn::sprite_items::snowball_mini_billy, &bn::sprite_items::snowball_mini_bo,
            &bn::sprite_items::snowball_mini_cherry, &bn::sprite_items::snowball_mini_lillian,
            &bn::sprite_items::snowball_mini_cheng, &bn::sprite_items::snowball_mini_ella,
            &bn::sprite_items::snowball_mini_aiden, &bn::sprite_items::snowball_mini_alyssa,
        };
        return *items[character];
    }

    int sign(int v)
    {
        return v > 0 ? 1 : v < 0 ? -1 : 0;
    }

    // ============================================================================ data
    // The buttons someone presses this frame: you (the keypad) or a CPU (its brain). Same code moves both.
    struct pad
    {
        int dx = 0, dy = 0;     // -1, 0, 1: only one of them is set (4-way movement)
        bool a = false;         // A held
    };

    // A CPU's plan.
    struct brain
    {
        int target = -1;        // who it's after (fighter index), -1 = nobody in sight
        int think = 0;          // frames until it looks around again
        int react = 0;          // frames before it may start a throw
        bool lined_up = false;
        int hold = 0;           // the current wind-up: release A after this many frames
        int gap = 0;            // frames before it may start another throw
        int roam = 0;           // frames left walking somewhere else after a throw
        int dodge_wait = 0, dodge = 0, dodge_dx = 0, dodge_dy = 0;
        int seen_ball = -1;     // the last snowball it decided about (one dodge roll per snowball)
        int detour = 0, detour_dx = 0, detour_dy = 0;
        int goal_x = 0, goal_y = 0, goal_timer = 0;
        int still = 0;          // frames it wanted to move but didn't
    };

    struct fighter
    {
        bn::sprite_ptr body;
        bn::sprite_ptr held;    // the snowball over the head while winding up
        int who = 0;
        bool cpu = true;
        bn::fixed x = 0, y = 0; // feet
        bn::fixed vx = 0, vy = 0;       // smoothed speed, for CPUs that lead their shots
        int facing = F_UP;
        int lives = LIVES;
        int invuln = 0, stun = 0, cooldown = 0, pose = 0, flash = 0;
        int charge = -1;        // frames A has been held for this wind-up, -1 = not winding up
        bool a_was = false;     // A was held last frame
        bool a_fresh = false;   // A was pressed and is still held, not used for a throw yet
        bool horizontal_last = false;   // (you) the last direction pressed was Left/Right
        bool out = false;
        int out_timer = 0;
        int place = 0;          // 1 = won, 8 = out first
        int walk = 0;
        int look = -1;          // the frame on show (set_tiles only when it changes)
        bool look_flip = false;
        int hits = 0, throws = 0;
        brain b = {};
    };

    struct ball
    {
        bn::sprite_ptr sprite;
        bn::sprite_ptr shadow;
        bool active = false;
        int owner = -1;
        bn::fixed x = 0, y = 0; // the shadow's place (the ground)
        int dir = 0;
        bn::fixed speed = 0;
        bn::fixed travelled = 0;
        int range = 0;
        int height = 0;
    };

    struct wall
    {
        bn::sprite_ptr sprite;
        int x = 0, y = 0;
        int hp = WALL_HP;
    };

    struct splat
    {
        bn::sprite_ptr sprite;
        int timer = 0;
    };

    // A thing in the depth layer, sorted by its feet every frame.
    struct depth_item
    {
        bn::sprite_ptr* sprite;
        int key;
    };

    // Throw strength 0..256 for a wind-up of `charge` frames.
    int throw_power(int charge)
    {
        return bn::clamp((charge - TAP_MAX) * 256 / (CHARGE_FULL - TAP_MAX), 0, 256);
    }

    int throw_range(int power)
    {
        return SHORT_RANGE + (LONG_RANGE - SHORT_RANGE) * power / 256;
    }

    // The wind-up a CPU needs to reach `distance` px (plus a little).
    int hold_for(int distance)
    {
        int needed = distance + 14;

        if(needed <= SHORT_RANGE)
        {
            return WINDUP_MIN;
        }

        int power = bn::min(256, (needed - SHORT_RANGE) * 256 / (LONG_RANGE - SHORT_RANGE) + 1);
        return TAP_MAX + (CHARGE_FULL - TAP_MAX) * power / 256 + 1;
    }

    // "1st", "2nd" ... "8th"
    bn::string<8> place_text(int place)
    {
        bn::string<8> text = sb::to_text(place);
        text.append(place == 1 ? "st" : place == 2 ? "nd" : place == 3 ? "rd" : "th");
        return text;
    }

    class snowball_game
    {
    public:
        snowball_game() :
            _arena(bn::regular_bg_items::snowball_arena.create_bg(0, 0)),
            _ring(bn::sprite_items::snowball_ring.create_sprite(0, 0, 0)),
            _arrow(bn::sprite_items::snowball_arrow.create_sprite(0, 0, 0)),
            _charge_bar(bn::sprite_items::snowball_charge.create_sprite(0, 0, 0)),
            _people_icon(bn::sprite_items::snowball_icons.create_sprite(96, -73, 2))
        {
            _arena.set_priority(3);
            setup_sprite(_ring, Z_GROUND);
            setup_sprite(_arrow, Z_MARK);
            setup_sprite(_charge_bar, Z_AIR);
            _charge_bar.set_visible(false);

            for(const point& p : WALLS)
            {
                wall w { bn::sprite_items::snowball_wall.create_sprite(p.x, p.y - 2, 0), p.x, p.y };
                setup_sprite(w.sprite, Z_DEPTH);
                _walls.push_back(bn::move(w));
            }

            for(int i = 0; i < BALLS; ++i)
            {
                ball b { bn::sprite_items::snowball_ball.create_sprite(0, 0, 0),
                         bn::sprite_items::snowball_ball.create_sprite(0, 0, 1) };
                setup_sprite(b.sprite, Z_DEPTH);
                setup_sprite(b.shadow, Z_GROUND);
                b.sprite.set_visible(false);
                b.shadow.set_visible(false);
                _balls.push_back(bn::move(b));
            }

            for(int i = 0; i < SPLATS; ++i)
            {
                splat s { bn::sprite_items::snowball_splat.create_sprite(0, 0, 0) };
                setup_sprite(s.sprite, Z_AIR);
                s.sprite.set_visible(false);
                _splats.push_back(bn::move(s));
            }

            for(int i = 0; i < LIVES; ++i)
            {
                _hearts.push_back(bn::sprite_items::snowball_icons.create_sprite(-110 + i * 9, -73, 0));
                _hearts.back().set_bg_priority(1);
            }

            _people_icon.set_bg_priority(1);
            setup_round(0);         // everyone in place for the picture behind the intro
            set_hud_visible(false);
            render();
        }

        // A new round at `level` (0..2): a new cast, the walls rebuilt.
        void reset(int level)
        {
            setup_round(level);
            _phase = phase::READY;
            _timer = READY_FRAMES;
            show_banner("Ready...", sb::text_color::WHITE, READY_FRAMES);
            render();
        }

        // One frame. Returns false once the round is over and its last moment has played out.
        bool step()
        {
            ++_frame;

            if(_phase == phase::READY)
            {
                if(--_timer <= 0)
                {
                    _phase = phase::PLAY;
                    show_banner("Go!", sb::text_color::YELLOW, 40);
                    sb::sfx(bn::sound_items::sfx_go);
                }
            }
            else
            {
                if(_phase == phase::PLAY)
                {
                    ++_play_frames;

                    if(_play_frames == SUDDEN_DEATH)
                    {
                        sudden_death();
                    }
                }

                for(int i = 0; i < _fighters.size(); ++i)
                {
                    fighter& f = _fighters[i];
                    pad p;

                    if(_phase == phase::PLAY)
                    {
#ifdef SNOWBALL_AUTOPILOT
                        p = cpu_pad(i);
                        (void) f;
#else
                        p = f.cpu ? cpu_pad(i) : keypad_pad(f);
#endif
                    }

                    control(i, p);
                }

                update_balls();
                check_round_end();

                if(_phase == phase::OVER && --_timer <= 0)
                {
                    return false;
                }
            }

            update_splats();
            update_banner();
            render();
            return true;
        }

        void set_hud_visible(bool visible)
        {
            _hud_visible = visible;

            for(bn::sprite_ptr& heart : _hearts)
            {
                heart.set_visible(visible);
            }

            _people_icon.set_visible(visible);
            _hud_lives = -1;
            _hud_left = -1;

            if(! visible)
            {
                _left_label.clear();
                _level_label.clear();
                _banner.clear();
            }
            else
            {
                _level_label.set(0, -73, LEVELS[_level].name, sb::text_color::WHITE, sb::align::CENTER);
                update_hud();

                if(_banner_timer > 0)
                {
                    _banner.set(0, -30, _banner_text, _banner_color, sb::align::CENTER);
                }
            }
        }

        void clear_hud()
        {
            set_hud_visible(false);
            _banner_timer = 0;
        }

        int level() const { return _level; }
        bool won() const { return _won; }
        int place() const { return _player_place; }
        int hits() const { return _fighters[0].hits; }
        int throws() const { return _fighters[0].throws; }
        int seconds() const { return _play_frames / 60; }

    private:
        enum class phase { READY, PLAY, OVER };

        bn::regular_bg_ptr _arena;
        bn::sprite_ptr _ring;
        bn::sprite_ptr _arrow;
        bn::sprite_ptr _charge_bar;
        bn::sprite_ptr _people_icon;
        bn::vector<bn::sprite_ptr, LIVES> _hearts;
        bn::vector<fighter, FIGHTERS> _fighters;
        bn::vector<wall, WALL_COUNT> _walls;
        bn::vector<ball, BALLS> _balls;
        bn::vector<splat, SPLATS> _splats;
        bn::vector<depth_item, FIGHTERS + WALL_COUNT + BALLS> _order;
        bool _order_dirty = true;

        sb::label _left_label, _level_label, _banner;
        bn::string<24> _banner_text;
        sb::text_color _banner_color = sb::text_color::WHITE;
        int _banner_timer = 0;
        bool _hud_visible = false;
        int _hud_lives = -1, _hud_left = -1;

        phase _phase = phase::READY;
        int _level = 0;
        int _timer = 0;
        int _frame = 0;
        int _play_frames = 0;
        bool _won = false;
        int _player_place = 0;

        static void setup_sprite(bn::sprite_ptr& sprite, int z)
        {
            sprite.set_bg_priority(2);
            sprite.set_z_order(z);
        }

        // ---------------------------------------------------------------- setting up
        void setup_round(int level)
        {
            _level = level;
            _won = false;
            _player_place = 0;
            _play_frames = 0;
            _fighters.clear();
            _order.clear();
            _order_dirty = true;

            for(wall& w : _walls)
            {
                w.hp = WALL_HP;
                w.sprite.set_tiles(bn::sprite_items::snowball_wall.tiles_item(), 0);
                w.sprite.set_z_order(Z_DEPTH);
                w.sprite.set_visible(true);
            }

            for(ball& b : _balls)
            {
                b.active = false;
                b.sprite.set_visible(false);
                b.shadow.set_visible(false);
            }

            for(splat& s : _splats)
            {
                s.timer = 0;
                s.sprite.set_visible(false);
            }

            // You, then 7 of the other 9 in a random order, in random starting spots (you always start at the
            // bottom middle).
            int cast[sb::character_count];
            int count = 0;

            for(int c = 0; c < sb::character_count; ++c)
            {
                if(c != sb::player_character())
                {
                    cast[count++] = c;
                }
            }

            for(int i = count - 1; i > 0; --i)
            {
                int j = sb::rand_range(0, i);
                bn::swap(cast[i], cast[j]);
            }

            int spots[FIGHTERS - 1];

            for(int i = 0; i < FIGHTERS - 1; ++i)
            {
                spots[i] = i + 1;
            }

            for(int i = FIGHTERS - 2; i > 0; --i)
            {
                int j = sb::rand_range(0, i);
                bn::swap(spots[i], spots[j]);
            }

            for(int i = 0; i < FIGHTERS; ++i)
            {
                int who = i == 0 ? sb::player_character() : cast[i - 1];
                const point& spawn = SPAWNS[i == 0 ? 0 : spots[i - 1]];
                const bn::sprite_item& item = mini_sprite(who);
                fighter f { item.create_sprite(spawn.x, spawn.y - 7, sb::FRAME_UP),
                            bn::sprite_items::snowball_ball.create_sprite(0, 0, 2) };
                setup_sprite(f.body, Z_DEPTH);
                setup_sprite(f.held, Z_AIR);
                f.held.set_visible(false);
                f.who = who;
                f.cpu = i != 0;
                f.x = spawn.x;
                f.y = spawn.y;
                f.facing = spawn.y > 30 ? F_UP : spawn.y < -30 ? F_DOWN : spawn.x < 0 ? F_RIGHT : F_LEFT;
                f.b.think = sb::rand_range(1, 20);
                _fighters.push_back(bn::move(f));
            }
        }

        // ---------------------------------------------------------------- the field
        // Would a person with their feet at (x, y) bump into the edge or a wall?
        bool blocked(int x, int y) const
        {
            if(x - FOOT_W < FIELD_LEFT || x + FOOT_W > FIELD_RIGHT || y - FOOT_H < FIELD_TOP ||
               y + FOOT_H > FIELD_BOTTOM)
            {
                return true;
            }

            for(const wall& w : _walls)
            {
                if(w.hp > 0 && bn::abs(x - w.x) < FOOT_W + WALL_W && bn::abs(y - w.y) < FOOT_H + WALL_H)
                {
                    return true;
                }
            }

            return false;
        }

        // Is the straight line between two points free of walls? (What a CPU can see, and whether a throw would
        // get through.) The walls are boxes; a segment-box test per wall near the line.
        bool line_clear(int x0, int y0, int x1, int y1) const
        {
            int min_x = bn::min(x0, x1), max_x = bn::max(x0, x1);
            int min_y = bn::min(y0, y1), max_y = bn::max(y0, y1);

            for(const wall& w : _walls)
            {
                if(w.hp <= 0)
                {
                    continue;
                }

                int left = w.x - WALL_W, right = w.x + WALL_W, top = w.y - WALL_H, bottom = w.y + WALL_H;

                if(max_x < left || min_x > right || max_y < top || min_y > bottom)
                {
                    continue;
                }

                if(segment_hits_box(x0, y0, x1, y1, left, top, right, bottom))
                {
                    return false;
                }
            }

            return true;
        }

        static bool segment_hits_box(int x0, int y0, int x1, int y1, int left, int top, int right, int bottom)
        {
            // Liang-Barsky clipping with t in 0..4096.
            int t0 = 0, t1 = 4096;
            int dx = x1 - x0, dy = y1 - y0;
            const int p[4] = { -dx, dx, -dy, dy };
            const int q[4] = { x0 - left, right - x0, y0 - top, bottom - y0 };

            for(int i = 0; i < 4; ++i)
            {
                if(p[i] == 0)
                {
                    if(q[i] < 0)
                    {
                        return false;
                    }
                }
                else
                {
                    int t = q[i] * 4096 / p[i];

                    if(p[i] < 0)
                    {
                        if(t > t1)
                        {
                            return false;
                        }

                        t0 = bn::max(t0, t);
                    }
                    else
                    {
                        if(t < t0)
                        {
                            return false;
                        }

                        t1 = bn::min(t1, t);
                    }
                }
            }

            return t0 <= t1;
        }

        // Moves someone, sliding round corners: blocked one way, a free spot a few px to the side nudges them there.
        void move(fighter& f, bn::fixed dx, bn::fixed dy)
        {
            int y = f.y.round_integer();

            if(dx != 0)
            {
                bn::fixed nx = f.x + dx;

                if(! blocked(nx.round_integer(), y))
                {
                    f.x = nx;
                }
                else
                {
                    nudge(f, nx.round_integer(), y, false);
                }
            }

            int x = f.x.round_integer();

            if(dy != 0)
            {
                bn::fixed ny = f.y + dy;

                if(! blocked(x, ny.round_integer()))
                {
                    f.y = ny;
                }
                else
                {
                    nudge(f, x, ny.round_integer(), true);
                }
            }
        }

        // Blocked moving to (x, y): if a spot up to 5 px to the side is free, step that way.
        void nudge(fighter& f, int x, int y, bool moving_vertically)
        {
            for(int k = 1; k <= 5; ++k)
            {
                for(int s = -1; s <= 1; s += 2)
                {
                    int tx = moving_vertically ? x + s * k : x;
                    int ty = moving_vertically ? y : y + s * k;

                    if(! blocked(tx, ty))
                    {
                        if(moving_vertically)
                        {
                            bn::fixed nx = f.x + bn::fixed(0.75) * s;

                            if(! blocked(nx.round_integer(), f.y.round_integer()))
                            {
                                f.x = nx;
                            }
                        }
                        else
                        {
                            bn::fixed ny = f.y + bn::fixed(0.75) * s;

                            if(! blocked(f.x.round_integer(), ny.round_integer()))
                            {
                                f.y = ny;
                            }
                        }

                        return;
                    }
                }
            }
        }

        // ---------------------------------------------------------------- you
        static pad keypad_pad(fighter& f)
        {
            pad p;
            int h = (bn::keypad::right_held() ? 1 : 0) - (bn::keypad::left_held() ? 1 : 0);
            int v = (bn::keypad::down_held() ? 1 : 0) - (bn::keypad::up_held() ? 1 : 0);

            if(bn::keypad::left_pressed() || bn::keypad::right_pressed())
            {
                f.horizontal_last = true;
            }
            else if(bn::keypad::up_pressed() || bn::keypad::down_pressed())
            {
                f.horizontal_last = false;
            }

            // 4-way: with two directions held, the one pressed last wins.
            if(h != 0 && v != 0)
            {
                (f.horizontal_last ? v : h) = 0;
            }

            p.dx = h;
            p.dy = v;
            p.a = bn::keypad::a_held();
            return p;
        }

        // The same for everyone: moves, winds up and throws from the buttons in `p`.
        void control(int index, const pad& p)
        {
            fighter& f = _fighters[index];
            bn::fixed old_x = f.x, old_y = f.y;

            if(f.out)
            {
                if(f.out_timer > 0)
                {
                    --f.out_timer;
                }

                return;
            }

            if(f.invuln > 0) { --f.invuln; }
            if(f.cooldown > 0) { --f.cooldown; }
            if(f.pose > 0) { --f.pose; }
            if(f.flash > 0) { --f.flash; }

            if(p.a && ! f.a_was)
            {
                f.a_fresh = true;
            }
            else if(! p.a)
            {
                f.a_fresh = false;
            }

            f.a_was = p.a;

            if(f.stun > 0)
            {
                --f.stun;
                f.walk = 0;
            }
            else
            {
                // Throwing: a press starts the wind-up once the cooldown is over (a press during the cooldown,
                // still held, starts it then). Letting go throws, but never before WINDUP_MIN frames.
                if(f.charge >= 0)
                {
                    ++f.charge;

                    if(! p.a && f.charge >= WINDUP_MIN)
                    {
                        release(index);
                    }
                }
                else if(f.a_fresh && f.cooldown == 0)
                {
                    f.a_fresh = false;
                    f.charge = 0;
                }

                // Walking: slower while winding up, and the facing stays put so you can line up.
                if(p.dx != 0 || p.dy != 0)
                {
                    bool charging = f.charge >= 0;

                    if(! charging)
                    {
                        f.facing = p.dx < 0 ? F_LEFT : p.dx > 0 ? F_RIGHT : p.dy < 0 ? F_UP : F_DOWN;
                    }

                    bn::fixed speed = charging ? CHARGE_WALK_SPEED : WALK_SPEED;
                    move(f, speed * p.dx, speed * p.dy);
                    ++f.walk;
                }
                else
                {
                    f.walk = 0;
                }
            }

            f.vx = (f.vx * 3 + (f.x - old_x)) / 4;
            f.vy = (f.vy * 3 + (f.y - old_y)) / 4;
        }

        void release(int index)
        {
            fighter& f = _fighters[index];
            int power = throw_power(f.charge);
            f.charge = -1;
            f.cooldown = COOLDOWN;
            f.pose = THROW_POSE;
            ++f.throws;

            for(ball& b : _balls)
            {
                if(! b.active)
                {
                    b.active = true;
                    b.owner = index;
                    b.dir = f.facing;
                    b.x = f.x + DIR_X[f.facing] * 7;
                    b.y = f.y + DIR_Y[f.facing] * 4;
                    b.speed = SHORT_SPEED + (LONG_SPEED - SHORT_SPEED) * power / 256;
                    b.range = throw_range(power);
                    b.travelled = 0;
                    b.height = BALL_HEIGHT;
                    b.sprite.set_visible(true);
                    b.shadow.set_visible(true);
                    break;
                }
            }

            if(! f.cpu)
            {
                sb::sfx(power >= 256 ? bn::sound_items::sfx_pp_charged : bn::sound_items::sfx_whoosh);
            }
        }

        // ---------------------------------------------------------------- CPUs
        const cpu_def& skill_of(const fighter& f) const
        {
#ifdef SNOWBALL_AUTOPILOT
            if(! f.cpu)
            {
                return AUTOPILOT_SKILL;
            }
#else
            (void) f;
#endif
            return LEVELS[_level];
        }

        bool can_see(const fighter& a, const fighter& b) const
        {
            return line_clear(a.x.round_integer(), a.y.round_integer(), b.x.round_integer(), b.y.round_integer());
        }

        // The snowball (index) coming straight at fighter `index`, or -1.
        int incoming_ball(int index) const
        {
            const fighter& f = _fighters[index];
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int best = -1, best_distance = DODGE_SEE;

            for(int i = 0; i < _balls.size(); ++i)
            {
                const ball& b = _balls[i];

                if(! b.active || b.owner == index)
                {
                    continue;
                }

                int bx = b.x.round_integer(), by = b.y.round_integer();
                int distance;

                if(DIR_X[b.dir] != 0)
                {
                    distance = (fx - bx) * DIR_X[b.dir];

                    if(bn::abs(fy - by) > BODY_H + 3)
                    {
                        continue;
                    }
                }
                else
                {
                    distance = (fy - by) * DIR_Y[b.dir];

                    if(bn::abs(fx - bx) > BODY_W + 3)
                    {
                        continue;
                    }
                }

                if(distance > 0 && distance < best_distance && distance < b.range - b.travelled.integer() + 8)
                {
                    best = i;
                    best_distance = distance;
                }
            }

            return best;
        }

        void pick_target(int index, const cpu_def& skill)
        {
            fighter& f = _fighters[index];
            int best = -1, best_score = 1 << 20;

            for(int j = 0; j < _fighters.size(); ++j)
            {
                const fighter& o = _fighters[j];

                if(j == index || o.out || ! can_see(f, o))
                {
                    continue;
                }

                int score = (bn::abs(o.x - f.x) + bn::abs(o.y - f.y)).integer() + sb::rand_range(0, 40);

                if(! o.cpu)
                {
                    score -= skill.player_bias * 2;
                }

                if(j == f.b.target)
                {
                    score -= 30;        // sticks with whoever it was after
                }

                if(o.invuln > 0)
                {
                    score += 60;        // no point throwing at someone blinking
                }

                if(score < best_score)
                {
                    best = j;
                    best_score = score;
                }
            }

            if(best != f.b.target)
            {
                f.b.target = best;
                f.b.react = skill.reaction;
                f.b.lined_up = false;
            }
        }

        static void start_detour(brain& b, bool sideways_is_x, int frames)
        {
            int s = sb::rand_range(0, 1) ? 1 : -1;
            b.detour = frames;
            b.detour_dx = sideways_is_x ? s : 0;
            b.detour_dy = sideways_is_x ? 0 : s;
        }

        // A CPU's buttons for this frame.
        pad cpu_pad(int index)
        {
            fighter& f = _fighters[index];
            brain& b = f.b;
            const cpu_def& skill = skill_of(f);
            pad p;

            if(f.out || f.stun > 0)
            {
                return p;
            }

            if(b.gap > 0) { --b.gap; }
            if(b.react > 0) { --b.react; }
            if(b.goal_timer > 0) { --b.goal_timer; }

            int fx = f.x.round_integer(), fy = f.y.round_integer();
            bool has_target = b.target >= 0 && ! _fighters[b.target].out;

            // Winding up: hold A until the throw is strong enough; good players keep lining up meanwhile.
            if(f.charge >= 0)
            {
                p.a = f.charge < b.hold;

                if(skill.strafe && has_target)
                {
                    const fighter& t = _fighters[b.target];
                    int across = DIR_X[f.facing] != 0 ? t.y.round_integer() - fy : t.x.round_integer() - fx;

                    if(bn::abs(across) > 1)
                    {
                        (DIR_X[f.facing] != 0 ? p.dy : p.dx) = sign(across);
                    }
                }

                return p;
            }

            // Dodging: a snowball coming its way, noticed once; it may sidestep after a short reaction.
            int threat = incoming_ball(index);

            if(threat >= 0 && threat != b.seen_ball && b.dodge == 0 && b.dodge_wait == 0)
            {
                b.seen_ball = threat;

                if(sb::rand_range(0, 99) < skill.dodge_percent)
                {
                    bool ball_vertical = DIR_X[_balls[threat].dir] == 0;
                    int s = sb::rand_range(0, 1) ? 1 : -1;
                    int ax = ball_vertical ? s : 0, ay = ball_vertical ? 0 : s;

                    if(blocked(fx + ax * 14, fy + ay * 14))
                    {
                        ax = -ax;
                        ay = -ay;
                    }

                    b.dodge_dx = ax;
                    b.dodge_dy = ay;
                    b.dodge_wait = 1 + skill.reaction / 4;
                }
            }

            if(b.dodge_wait > 0 && --b.dodge_wait == 0)
            {
                b.dodge = DODGE_FRAMES;
            }

            if(b.dodge > 0)
            {
                --b.dodge;
                p.dx = b.dodge_dx;
                p.dy = b.dodge_dy;
                return p;
            }

            // Looking around now and then (each CPU on its own beat).
            if(--b.think <= 0)
            {
                b.think = skill.reaction / 2 + sb::rand_range(0, skill.reaction / 2) + 1;
                pick_target(index, skill);
                has_target = b.target >= 0;
            }

            if(b.detour > 0)
            {
                --b.detour;
                p.dx = b.detour_dx;
                p.dy = b.detour_dy;
            }
            else if(! has_target || b.roam > 0)
            {
                if(b.roam > 0)
                {
                    --b.roam;
                }

                wander(f, p);
            }
            else
            {
                attack(f, skill, p);
            }

            // Stuck against something: walk round it for a moment.
            if(p.dx != 0 || p.dy != 0)
            {
                bool moved = bn::abs(f.vx) + bn::abs(f.vy) > bn::fixed(0.2);
                b.still = moved ? 0 : b.still + 1;

                if(b.still > 12)
                {
                    b.still = 0;
                    start_detour(b, p.dy != 0, 24);
                    b.goal_timer = 0;
                }
            }

            return p;
        }

        // No one in sight: walk somewhere (mostly towards the middle, where people are).
        static void wander(fighter& f, pad& p)
        {
            brain& b = f.b;
            int fx = f.x.round_integer(), fy = f.y.round_integer();

            if(b.goal_timer == 0 || (bn::abs(b.goal_x - fx) < 6 && bn::abs(b.goal_y - fy) < 6))
            {
                b.goal_x = sb::rand_range(-80, 80);
                b.goal_y = sb::rand_range(-40, 60);
                b.goal_timer = 150;
            }

            int ex = b.goal_x - fx, ey = b.goal_y - fy;

            if(bn::abs(ex) > bn::abs(ey))
            {
                p.dx = sign(ex);
            }
            else
            {
                p.dy = sign(ey);
            }
        }

        // Someone in sight: line up with them (same column or row), get in range, face them, throw.
        void attack(fighter& f, const cpu_def& skill, pad& p)
        {
            brain& b = f.b;
            const fighter& t = _fighters[b.target];
            int fx = f.x.round_integer(), fy = f.y.round_integer();
            int tx = t.x.round_integer(), ty = t.y.round_integer();
            int ex = tx - fx, ey = ty - fy;
            bool vertical = bn::abs(ex) <= bn::abs(ey);     // throw up/down (line up x) or left/right (line up y)
            int along = vertical ? bn::abs(ey) : bn::abs(ex);

            if(skill.lead)
            {
                // Where they'll be when the snowball gets there (about 2.5 px per frame).
                int frames = along * 2 / 5;
                tx += bn::clamp((t.vx * frames).round_integer(), -24, 24);
                ty += bn::clamp((t.vy * frames).round_integer(), -24, 24);
                ex = tx - fx;
                ey = ty - fy;
            }

            int across = vertical ? ex : ey;
            int want = vertical ? (ey > 0 ? F_DOWN : F_UP) : (ex > 0 ? F_RIGHT : F_LEFT);

            if(bn::abs(across) > skill.slop)
            {
                (vertical ? p.dx : p.dy) = sign(across);
                b.lined_up = false;
                return;
            }

            if(along > PREFERRED_MAX)
            {
                (vertical ? p.dy : p.dx) = vertical ? sign(ey) : sign(ex);
                return;
            }

            if(along < PREFERRED_MIN)
            {
                int back = vertical ? -sign(ey) : -sign(ex);

                if(! blocked(fx + (vertical ? 0 : back * 8), fy + (vertical ? back * 8 : 0)))
                {
                    (vertical ? p.dy : p.dx) = back;
                    return;
                }
            }

            if(! b.lined_up)
            {
                b.lined_up = true;
                b.react = bn::max(b.react, skill.reaction / 2);
            }

            // A wall in the way: step to the side and look again.
            int end_x = vertical ? fx : tx, end_y = vertical ? ty : fy;

            if(! line_clear(fx, fy, end_x, end_y))
            {
                start_detour(b, vertical, 20);
                return;
            }

            if(f.facing != want)
            {
                p.dx = DIR_X[want];      // one step their way turns to face them
                p.dy = DIR_Y[want];
                return;
            }

            if(t.invuln > 20)
            {
                b.think = bn::min(b.think, 8);      // blinking: no point, look for someone else soon
                return;
            }

            if(b.react == 0 && b.gap == 0 && f.cooldown == 0)
            {
                p.a = true;
                b.hold = hold_for(along);
                b.gap = skill.throw_gap + sb::rand_range(0, skill.throw_gap / 2);
                b.roam = skill.roam + sb::rand_range(0, skill.roam / 2);
                b.goal_timer = 0;       // somewhere new
            }
        }

        // ---------------------------------------------------------------- snowballs
        void update_balls()
        {
            for(ball& b : _balls)
            {
                // Two half steps, so a fast snowball never skips over someone.
                for(int half = 0; half < 2 && b.active; ++half)
                {
                    bn::fixed d = b.speed / 2;
                    b.x += d * DIR_X[b.dir];
                    b.y += d * DIR_Y[b.dir];
                    b.travelled += d;
                    int left = b.range - b.travelled.integer();
                    b.height = left >= BALL_DROP ? BALL_HEIGHT : bn::max(0, BALL_HEIGHT * left / BALL_DROP);
                    int bx = b.x.round_integer(), by = b.y.round_integer();

                    if(left <= 0 || bx < FIELD_LEFT - 4 || bx > FIELD_RIGHT + 4 || by < FIELD_TOP - 4 ||
                       by > FIELD_BOTTOM + 4)
                    {
                        land(b, bx, by, false);
                    }
                    else if(! hit_wall(b, bx, by))
                    {
                        hit_fighter(b, bx, by);
                    }
                }
            }
        }

        void land(ball& b, int x, int y, bool in_air)
        {
            b.active = false;
            b.sprite.set_visible(false);
            b.shadow.set_visible(false);
            show_splat(x, in_air ? y - b.height : y - 1, in_air);
        }

        bool hit_wall(ball& b, int bx, int by)
        {
            for(wall& w : _walls)
            {
                if(w.hp > 0 && bn::abs(bx - w.x) <= WALL_W && bn::abs(by - w.y) <= WALL_H)
                {
                    land(b, bx, by, true);
                    --w.hp;
                    int look = w.hp >= 3 ? 0 : w.hp == 2 ? 1 : w.hp == 1 ? 2 : 3;
                    w.sprite.set_tiles(bn::sprite_items::snowball_wall.tiles_item(), look);

                    if(w.hp == 0)
                    {
                        w.sprite.set_z_order(Z_GROUND);     // rubble: you walk over it
                        _order_dirty = true;
                        sb::sfx(bn::sound_items::sfx_crash);
                    }

                    return true;
                }
            }

            return false;
        }

        bool hit_fighter(ball& b, int bx, int by)
        {
            for(int i = 0; i < _fighters.size(); ++i)
            {
                fighter& f = _fighters[i];

                if(i == b.owner || f.out || f.invuln > 0 || bn::abs(bx - f.x.round_integer()) > BODY_W ||
                   bn::abs(by - f.y.round_integer()) > BODY_H)
                {
                    continue;
                }

                int owner = b.owner;
                land(b, bx, by, true);
                hurt(i, b.dir);

                if(owner >= 0)
                {
                    ++_fighters[owner].hits;

                    if(! _fighters[owner].cpu)
                    {
                        sb::sfx(bn::sound_items::sfx_pp_perfect);
                    }
                }

                return true;
            }

            return false;
        }

        void hurt(int index, int dir)
        {
            fighter& f = _fighters[index];
            --f.lives;
            f.invuln = HIT_INVULN;
            f.stun = HIT_STUN;
            f.flash = HIT_FLASH;
            f.charge = -1;
            f.pose = 0;
            f.cooldown = bn::max(f.cooldown, 10);
            f.b.dodge = 0;
            f.b.dodge_wait = 0;
            f.b.detour = 0;

            for(int k = 0; k < KNOCKBACK; ++k)
            {
                move(f, DIR_X[dir], DIR_Y[dir]);
            }

            if(! f.cpu)
            {
                sb::sfx(bn::sound_items::sfx_hurt);
            }

            if(f.lives <= 0)
            {
                f.place = alive_count();
                f.out = true;
                f.out_timer = OUT_SHOW;
                f.invuln = 0;
                f.held.set_visible(false);
            }
        }

        int alive_count() const
        {
            int count = 0;

            for(const fighter& f : _fighters)
            {
                count += ! f.out;
            }

            return count;
        }

        void show_splat(int x, int y, bool in_air)
        {
            splat* pick = &_splats[0];

            for(splat& s : _splats)
            {
                if(s.timer < pick->timer)
                {
                    pick = &s;
                }
            }

            pick->timer = 18;
            pick->sprite.set_position(x, y);
            pick->sprite.set_z_order(in_air ? Z_AIR : Z_GROUND);
            pick->sprite.set_tiles(bn::sprite_items::snowball_splat.tiles_item(), 0);
            pick->sprite.set_visible(true);
        }

        void update_splats()
        {
            for(splat& s : _splats)
            {
                if(s.timer > 0)
                {
                    --s.timer;

                    if(s.timer == 0)
                    {
                        s.sprite.set_visible(false);
                    }
                    else if(s.timer == 12 || s.timer == 6)
                    {
                        s.sprite.set_tiles(bn::sprite_items::snowball_splat.tiles_item(), s.timer == 12 ? 1 : 2);
                    }
                }
            }
        }

        void sudden_death()
        {
            for(wall& w : _walls)
            {
                if(w.hp > 0)
                {
                    w.hp = 0;
                    w.sprite.set_tiles(bn::sprite_items::snowball_wall.tiles_item(), 3);
                    w.sprite.set_z_order(Z_GROUND);
                }
            }

            _order_dirty = true;
            sb::sfx(bn::sound_items::sfx_crash);
            show_banner("The walls fall!", sb::text_color::YELLOW, 90);
        }

        // ---------------------------------------------------------------- the round
        void check_round_end()
        {
            if(_phase != phase::PLAY)
            {
                return;
            }

            const fighter& you = _fighters[0];

            if(you.out)
            {
                _won = false;
                _player_place = you.place;
                bn::string<24> text("Out! ");
                text.append(place_text(you.place));
                text.append(" place");
                show_banner(text, sb::text_color::RED, OVER_FRAMES);
            }
            else if(alive_count() == 1)
            {
                _won = true;
                _player_place = 1;
                show_banner("You win!", sb::text_color::YELLOW, OVER_FRAMES);
            }
            else
            {
                return;
            }

            _phase = phase::OVER;
            _timer = OVER_FRAMES;
        }

        // ---------------------------------------------------------------- drawing
        void render()
        {
            for(fighter& f : _fighters)
            {
                render_fighter(f);
            }

            for(ball& b : _balls)
            {
                if(b.active)
                {
                    int x = b.x.round_integer(), y = b.y.round_integer();
                    b.shadow.set_position(x, y);
                    b.sprite.set_position(x, y - b.height - 1);
                }
            }

            sort_depth();
            render_marker();
            update_hud();
        }

        static void render_fighter(fighter& f)
        {
            if(f.out && f.out_timer == 0)
            {
                f.body.set_visible(false);
                return;
            }

            int x = f.x.round_integer(), y = f.y.round_integer();
            f.body.set_position(x, y - 7);

            int base = f.facing == F_DOWN ? sb::FRAME_DOWN : f.facing == F_UP ? sb::FRAME_UP : sb::FRAME_SIDE;
            int frame = base;

            if(f.out)
            {
                frame = sb::FRAME_SIDE_SIT;
            }
            else if(f.stun > 0)
            {
                frame = sb::FRAME_SIT;
            }
            else if(f.charge >= 0)
            {
                frame = f.facing == F_DOWN ? sb::FRAME_CHEER : base + 1;     // arms up / pulled back
            }
            else if(f.pose > 0)
            {
                frame = base + 2;
            }
            else if(f.walk > 0)
            {
                int s = (f.walk / 8) % 4;
                frame = base + (s == 1 ? 1 : s == 3 ? 2 : 0);
            }

            bool flip = f.facing == F_LEFT;

            if(frame != f.look || flip != f.look_flip)
            {
                f.body.set_tiles(mini_sprite(f.who).tiles_item(), frame);
                f.body.set_horizontal_flip(flip);
                f.look = frame;
                f.look_flip = flip;
            }

            bool visible = f.out ? (f.out_timer / 4) % 2 == 0 : f.invuln == 0 || (f.invuln / 3) % 2 == 0 || f.stun > 0;
            f.body.set_visible(visible);

            // The wind-up: the snowball held over the head (behind it, the way they'll throw), rising as it charges.
            if(f.charge >= 0 && ! f.out)
            {
                int lift = bn::min(3, f.charge / 10);
                f.held.set_position(x - DIR_X[f.facing] * 5, y - 16 - lift);
                f.held.set_visible(true);
            }
            else
            {
                f.held.set_visible(false);
            }

            // The white flash of a hit (the person's own palette: nobody else uses it here).
            if(f.flash == HIT_FLASH || f.flash == 1)
            {
                bn::sprite_palette_ptr palette = f.body.palette();
                palette.set_fade(bn::color(31, 31, 31), f.flash == HIT_FLASH ? bn::fixed(0.75) : bn::fixed(0));
            }
        }

        // Depth: everyone and everything standing on the field is drawn in order of their feet (nearer = on top).
        void sort_depth()
        {
            bn::vector<depth_item, FIGHTERS + WALL_COUNT + BALLS> items;

            for(wall& w : _walls)
            {
                if(w.hp > 0)
                {
                    items.push_back({ &w.sprite, w.y * 4 });
                }
            }

            for(fighter& f : _fighters)
            {
                if(! f.out || f.out_timer > 0)
                {
                    items.push_back({ &f.body, f.y.round_integer() * 4 + 1 });
                }
            }

            for(ball& b : _balls)
            {
                if(b.active)
                {
                    items.push_back({ &b.sprite, b.y.round_integer() * 4 + 2 });
                }
            }

            for(int i = 1; i < items.size(); ++i)
            {
                depth_item item = items[i];
                int j = i - 1;

                while(j >= 0 && items[j].key > item.key)
                {
                    items[j + 1] = items[j];
                    --j;
                }

                items[j + 1] = item;
            }

            bool same = ! _order_dirty && items.size() == _order.size();

            for(int i = 0; same && i < items.size(); ++i)
            {
                same = items[i].sprite == _order[i].sprite;
            }

            if(! same)
            {
                for(depth_item& item : items)
                {
                    item.sprite->put_above();
                }

                _order = items;
                _order_dirty = false;
            }
        }

        void render_marker()
        {
            const fighter& you = _fighters[0];
            bool show = ! you.out;
            _ring.set_visible(show);
            _arrow.set_visible(show && you.charge < 0);
            _charge_bar.set_visible(show && you.charge >= 0);

            if(! show)
            {
                return;
            }

            int x = you.x.round_integer(), y = you.y.round_integer();
            int bob = (_frame / 16) % 2;
            _ring.set_position(x, y);
            _arrow.set_position(x, y - 24 + bob);

            if(you.charge >= 0)
            {
                int level = throw_power(you.charge) * 4 / 256;
                _charge_bar.set_position(x, y - 24);
                _charge_bar.set_tiles(bn::sprite_items::snowball_charge.tiles_item(), level);
            }
        }

        void update_hud()
        {
            if(! _hud_visible)
            {
                return;
            }

            int lives = _fighters[0].lives;

            if(lives != _hud_lives)
            {
                _hud_lives = lives;

                for(int i = 0; i < _hearts.size(); ++i)
                {
                    _hearts[i].set_tiles(bn::sprite_items::snowball_icons.tiles_item(), i < lives ? 0 : 1);
                }
            }

            int left = alive_count();

            if(left != _hud_left)
            {
                _hud_left = left;
                _left_label.set(104, -73, sb::to_text(left), sb::text_color::WHITE, sb::align::LEFT);
            }
        }

        void show_banner(const bn::string_view& text, sb::text_color color, int frames)
        {
            _banner_text = text;
            _banner_color = color;
            _banner_timer = frames;

            if(_hud_visible)
            {
                _banner.set(0, -30, text, color, sb::align::CENTER);
            }
        }

        void update_banner()
        {
            if(_banner_timer > 0 && --_banner_timer == 0)
            {
                _banner.clear();
            }
        }
    };

    // The modes (sb::mode_menu). Only Battle Royale is built so far.
    constexpr sb::game_mode MODES[] = {
        { "Battle Royale", sb::mode_levels::LOCKED },
        { "Team 3v3", sb::mode_levels::OPEN, "Coming soon!" },
        { "Endless", sb::mode_levels::NONE, "Coming soon: high score" },
    };
    constexpr int MODE_BATTLE_ROYALE = 0;

    int g_mode_choice = 0;
    int g_level_choice = 0;

    // The mode and level menu. Returns false on B (back to the map).
    [[maybe_unused]] bool choose_round()
    {
        while(true)
        {
            bool chosen = sb::mode_menu(sb::GAME_SNOWBALL, MODES, g_mode_choice, g_level_choice);
            sb::panel_clear();

            if(! chosen)
            {
                return false;
            }

            if(g_mode_choice == MODE_BATTLE_ROYALE)
            {
                return true;
            }

            sb::message(g_mode_choice == 1 ? "Team 3v3 is coming soon!" : "Endless is coming soon!",
                        "Try Battle Royale for now.");
            sb::panel_clear();
        }
    }

    bn::string<16> record_value_text(int value)
    {
        int place = 9 - value;
        return place == 1 ? bn::string<16>("Won") : bn::string<16>(place_text(place));
    }

    // The result box. Returns true to play again.
    [[maybe_unused]] bool show_results(const snowball_game& game)
    {
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner,
        // so a power-off during the banner must not lose the record. (The banner plays the jingle: the
        // result box then doesn't.)
        int value = 9 - game.place();
        bool record = sb::submit_extra(SNOWBALL_RECORD_SLOT + game.level(), value, sb::player_character());
        bool banner = sb::award_ornament(sb::GAME_SNOWBALL, game.level(), game.won() ? 1 : 0) > 0;

        if(! banner)
        {
            sb::play_jingle(record || game.won() ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        // Everything fits in the box (rows 0..13) so the menu below (rows 14..19) doesn't cover it.
        sb::panel(3, 0, 24, 14);
        sb::label title, result, detail, heading, lines[LEVEL_COUNT], record_label;
        title.set(0, -71, game.won() ? "You win the fight!" : "Snowed under!",
                  game.won() ? sb::text_color::BLUE : sb::text_color::RED, sb::align::CENTER);

        bn::string<40> text(LEVELS[game.level()].name);
        text.append(": ");
        text.append(game.won() ? bn::string<8>("Winner") : place_text(game.place()));
        text.append(" of 8");
        result.set(0, -59, text, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> d("Hits ");
        d.append(sb::to_text(game.hits()));
        d.append("/");
        d.append(sb::to_text(game.throws()));
        d.append("  Time ");
        d.append(sb::to_text(game.seconds()));
        d.append("s");
        detail.set(0, -48, d, sb::text_color::DARK, sb::align::CENTER);
        heading.set(0, -32, "{ Best results {", sb::text_color::RED, sb::align::CENTER);

        for(int l = 0; l < LEVEL_COUNT; ++l)
        {
            bn::string<40> best(LEVELS[l].name);
            best.append(":  ");
            int saved = sb::extra_score(SNOWBALL_RECORD_SLOT + l);

            if(saved > 0)
            {
                best.append(record_value_text(saved));
                best.append("  ");
                best.append(sb::extra_name(SNOWBALL_RECORD_SLOT + l));
            }
            else
            {
                best.append("---");
            }

            lines[l].set(-72, -20 + l * 11, best, l == game.level() ? sb::text_color::BLUE : sb::text_color::DARK);
        }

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

        constexpr bn::string_view items[] = { "Play again", "Back to map" };
        int choice = sb::menu(8, 14, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }

#ifdef SNOWBALL_AUTOPILOT
    // Test builds: a bot plays you at one level, round after round, and every round is logged with the running
    // win rate (for tuning the CPUs: decision 0008 aims at about 60% / 40% / 25% for a decent player).
    [[noreturn]] void autopilot_rounds(snowball_game& game)
    {
        // SNOWBALL_AUTOPILOT=1..3: that level; 4: Easy, Medium, Hard in turn.
        int rounds[LEVEL_COUNT] = {}, wins[LEVEL_COUNT] = {}, place_sum[LEVEL_COUNT] = {}, time_sum[LEVEL_COUNT] = {};

        for(int n = 0; ; ++n)
        {
            int level = SNOWBALL_AUTOPILOT >= 4 ? n % LEVEL_COUNT : bn::clamp(SNOWBALL_AUTOPILOT - 1, 0, 2);
            game.reset(level);
            game.set_hud_visible(true);

            while(game.step())
            {
                sb::update();
            }

            int r = ++rounds[level];
            wins[level] += game.won();
            place_sum[level] += game.place();
            time_sum[level] += game.seconds();
            BN_LOG("Snowball autopilot ", LEVELS[level].name, " round ", r, ": place ", game.place(),
                   " hits ", game.hits(), "/", game.throws(), " time ", game.seconds(), "s | wins ", wins[level], "/",
                   r, " (", wins[level] * 100 / r, "%) avg place x10 ", place_sum[level] * 10 / r,
                   " avg time ", time_sum[level] / r, "s");
            game.clear_hud();
        }
    }
#endif
}

// The best record shown on the map, the intro and the high score list (sb_games.h: game_info::best_text):
// the hardest level with a Battle Royale result, e.g. "Hard Won by Adam" or "Medium 3rd by Bo".
bn::string<40> sb::snowball_best_text(bool compact)
{
    static constexpr const char* names[] = { "Easy", "Medium", "Hard" };
    return level_record_text(SNOWBALL_RECORD_SLOT, LEVEL_COUNT, names, record_value_text, compact);
}

// Records of the other modes for the High scores screen (sb_games.h: game_info::mode_record). None yet: Team 3v3
// (record_slot::SNOWBALL_TEAM_WINS) and Endless (SNOWBALL_ENDLESS) come after the first playtest.
bool sb::snowball_mode_record(int, const char*&, bn::string<40>&)
{
    return false;
}

void sb::snowball_run()
{
    // Shown on the start screen (scroll with Up/Down) and in the pause menu. '#' = heading.
    static constexpr bn::string_view howto[] = {
        "#Last one standing!",
        "You and 7 of the family",
        "in one snowy yard. Hit",
        "everyone 3 times before",
        "they get you!",
        "",
        "#Move and throw",
        "D-pad: walk. Snowballs",
        "fly the way you face.",
        "Tap A: a short throw.",
        "Hold A: a long, fast one.",
        "While you hold A you keep",
        "facing the same way:",
        "line up, then let go!",
        "",
        "#Take cover",
        "Hide behind the snow",
        "walls. They break after",
        "a few hits!",
        "",
        "#Watch for",
        "Arms up with a snowball:",
        "they're about to throw.",
        "After a hit you blink:",
        "you can't be hit then.",
        "You have the gold ring.",
    };

    bn::bg_palettes::set_transparent_color(bn::color(4, 6, 12));

    {
        snowball_game game;
        play_music(bn::music_items::catch_song);
        fade_in();

        if(game_intro(GAME_SNOWBALL, howto))
        {
#ifdef SNOWBALL_AUTOPILOT
            autopilot_rounds(game);
#else
            while(choose_round())
            {
                game.reset(g_level_choice);
                game.set_hud_visible(true);
                bool quit = false;

                while(true)
                {
                    bool playing = game.step();
                    update();

                    if(bn::keypad::start_pressed() && playing)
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

                    if(! playing)
                    {
                        break;
                    }
                }

                if(quit)
                {
                    break;
                }

#ifdef SB_DEV
                BN_LOG("Snowball Battle Royale ", LEVELS[game.level()].name, ": place ", game.place(), " hits ",
                       game.hits(), "/", game.throws(), " time ", game.seconds(), "s");
#endif
                game.clear_hud();

                if(! show_results(game))
                {
                    break;
                }

                play_music(bn::music_items::catch_song);
            }
#endif
        }

        game.clear_hud();
        fade_out();
    }

    panel_clear();
}
