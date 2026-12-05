// Star Climb (the Toy Workshop, decision 0021): an endless jumper. Your character bounces by themselves from toy
// shelf to toy shelf, up out of Santa's workshop, past the town's rooftops, through the clouds and on into the
// stars. Left/Right steers (off one side of the playfield, back on the other), A throws a snowball straight up.
// Fall off the bottom of the screen and the climb is over: the record is the best height in metres.
//
//   * Platforms: toy shelves (snowy once you're outside), toy trains and flying sleds that move, gingerbread that
//     breaks when you land on it (no bounce!), cloud puffs that hold you once, jack-in-the-box springs (a big
//     jump) and, now and then, a reindeer that tows you a long way up.
//   * Toys: wind-up soldiers marching on a shelf, snow imps and grumpy snow clouds. Touching one from the side or
//     from below knocks you down (you drop for a moment and can't land); landing on top stomps it and bounces you
//     higher. A snowball knocks out a soldier or an imp, a cloud takes two.
//   * The playfield is the middle 144 px of the screen; the side panels show the height, the next ornament and
//     the best. Platforms thin out and toys get busier the higher you go, but there is always a platform you can
//     reach: two bounceable platforms are never more than MAX_GAP apart (one bounce is about JUMP_HEIGHT).
//
// Ornaments: by height at any time (like Jingle Flap's score), report_result(GAME_CLIMB, 0, metres). The goal
// numbers live in sb_progress.cpp (the integrator sets them). Record: the game's best score slot, in metres
// (submit_score(GAME_CLIMB, ...), decision 0021).
//
// Prototype variant climb_feel (sb_variants.h, dev ROM): A Normal, B Snappy (heavier, faster), C Floaty. All three
// bounce the same height, so the level is the same.
//
// Test switches: CLIMB_AUTOPILOT=1..3 (weak / average / strong bot, plays run after run, logs each height; use it
// with SB_TEST_GAME=3), CLIMB_TEST_START=<metres> (start that high). Dev ROM: R during a climb calls a reindeer.
// Art: tools/art/make_climb.py -> graphics/climb/. Music: catch_song.
#include <initializer_list>

#include "bn_assert.h"
#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_color.h"
#include "bn_fixed.h"
#include "bn_keypad.h"
#include "bn_log.h"
#include "bn_math.h"
#include "bn_optional.h"
#include "bn_regular_bg_item.h"
#include "bn_regular_bg_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_string_view.h"
#include "bn_vector.h"

#include "bn_music_items.h"
#include "bn_regular_bg_items_climb_bg_clouds.h"
#include "bn_regular_bg_items_climb_bg_roofs.h"
#include "bn_regular_bg_items_climb_bg_shop.h"
#include "bn_regular_bg_items_climb_bg_stars.h"
#include "bn_regular_bg_items_climb_frame.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_climb_cloud.h"
#include "bn_sprite_items_climb_imp.h"
#include "bn_sprite_items_climb_marks.h"
#include "bn_sprite_items_climb_platforms.h"
#include "bn_sprite_items_climb_reindeer.h"
#include "bn_sprite_items_climb_snowball.h"
#include "bn_sprite_items_climb_soldier.h"
#include "bn_sprite_items_climb_spring.h"
#include "bn_sprite_items_world_ornaments.h"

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
#include "sb_variants.h"

namespace
{
    using bn::fixed;

    // ------------------------------------------------------------------------------------------ the playfield
    // World coordinates: x as on screen (0 = the middle), y = height in pixels, UP is positive. The camera `cam`
    // is the height at the middle of the screen, so a thing at height y is drawn at screen y = cam - y.
    constexpr int FIELD_HALF = 72;          // the playfield is x -72..71 (144 px); the side panels cover the rest
    constexpr int FIELD_W = FIELD_HALF * 2;
    constexpr int PX_PER_METRE = 10;        // the height shown is in metres: 10 px each
    constexpr int REBASE_AT = 1024;         // every 1024 px of climb, all heights move down by it (bn::fixed stays small)

    // ------------------------------------------------------------------------------------------ feel
    // How the bounce feels (variant climb_feel). Every row bounces about JUMP_HEIGHT px (bounce^2 / 2 gravity):
    // the level generator is built on that. Speeds in px/frame, accelerations in px/frame^2.
    struct feel
    {
        fixed gravity, bounce, spring, stomp, max_fall;
        fixed max_vx, accel, friction;
    };

    constexpr feel FEELS[] = {
        { 0.22, 5.5, 9.0, 6.2, 6.0, 2.5, 0.45, 0.30 },      // A Normal: a bounce takes about 0.8 s
        { 0.28, 6.2, 10.2, 7.0, 7.0, 2.8, 0.60, 0.45 },     // B Snappy: heavier and quicker (0.73 s)
        { 0.17, 4.85, 7.9, 5.5, 5.0, 2.2, 0.35, 0.22 },     // C Floaty: lighter and slower (0.95 s)
    };
    static_assert(sizeof(FEELS) / sizeof(FEELS[0]) == sb::variant_option_count(sb::variant_id::CLIMB_FEEL));

    constexpr int JUMP_HEIGHT = 68;         // a normal bounce lifts the feet this high (all feels)
    constexpr int SPRING_HEIGHT = 180;      // a jack-in-the-box: about a screen
    constexpr int FOOT_HALF = 5;            // landing reach either side of the feet's middle
    constexpr int BODY_HALF = 5;            // the body's box for toys: x +-5 ...
    constexpr int BODY_H = 24;              // ... from the feet up to here
    constexpr int CAM_FEET = 4;             // rising, the camera keeps the feet at or below screen y +4
    constexpr int THROW_COOLDOWN = 12;      // frames between snowballs
    constexpr int SNOWBALLS = 3;            // in the air at once
    constexpr fixed SNOWBALL_SPEED = 7.5;
    constexpr int DAZE_FRAMES = 14;         // knocked by a toy: no steering and no landing for this long ...
    constexpr int SAFE_FRAMES = 90;         // ... and no more knocks for this long (you blink)
    constexpr int BOOST_FRAMES = 120;       // the reindeer tows you up for 2 s ...
    constexpr fixed BOOST_SPEED = 7;        // ... at this speed (about 84 m)

    // ------------------------------------------------------------------------------------------ the level
    // The "chain": a line of platforms you can bounce on that stay (shelves and movers), each at most MAX_GAP above
    // the one before. Gingerbread, cloud puffs (gone once used) and the spare shelves between them are never part
    // of it. A platform whose surface goes below the bottom of the screen is gone: nothing solid you can't see. The gaps grow with the
    // height (metres m) from 16-28 px at the start to 36-54 px from about 650 m on.
    constexpr int MAX_GAP = 54;
    static_assert(MAX_GAP <= JUMP_HEIGHT - 12, "the chain must stay reachable with room to spare");
    constexpr int PLATFORM_HALF = 15;       // a platform's surface is 30 px wide
    constexpr int SPRING_TOP = 9;           // a shut jack-in-the-box's lid, above its platform's surface
    constexpr int SPRING_HALF = 6;
    constexpr int SURFACE_ROW = 4;          // the platform frames' surface row (make_climb.py)

    int gap_min(int m)
    {
        return bn::min(16 + m * 3 / 100, 36);
    }

    int gap_max(int m)
    {
        return bn::min(28 + m * 4 / 100, MAX_GAP);
    }

    // The scenery zones, by height in metres: the workshop, the rooftops, the clouds, the stars.
    constexpr int ZONE_COUNT = 4;
    constexpr int ZONE_START[ZONE_COUNT] = { 0, 120, 350, 700 };
    constexpr const char* ZONE_NAMES[ZONE_COUNT] = { "Workshop", "Rooftops!", "Clouds!", "Stars!" };
    constexpr bn::color ZONE_SKY[ZONE_COUNT] = {
        bn::color(9, 5, 4), bn::color(3, 4, 9), bn::color(4, 7, 15), bn::color(2, 1, 6)
    };
    constexpr int ZONE_FADE = 24;           // frames to fade the old backdrop out (and as many for the new one in)

    const bn::regular_bg_item& zone_bg(int zone)
    {
        switch(zone)
        {
        case 0:
            return bn::regular_bg_items::climb_bg_shop;
        case 1:
            return bn::regular_bg_items::climb_bg_roofs;
        case 2:
            return bn::regular_bg_items::climb_bg_clouds;
        default:
            return bn::regular_bg_items::climb_bg_stars;
        }
    }

    int zone_of(int metres)
    {
        int zone = 0;

        while(zone + 1 < ZONE_COUNT && metres >= ZONE_START[zone + 1])
        {
            ++zone;
        }

        return zone;
    }

    // Platform frames (climb_platforms).
    enum platform_frame
    {
        F_SHELF, F_SHELF_SNOW, F_GINGER, F_GINGER_CRACK, F_GINGER_BROKEN, F_PUFF, F_PUFF_POP, F_TRAIN, F_TRAIN_2,
        F_SLED, F_SLED_2, F_FLOOR
    };

    enum platform_kind : uint8_t
    {
        SHELF,      // stays put
        MOVER,      // a toy train or a sled, sliding side to side
        GINGER,     // breaks when you land: no bounce
        PUFF,       // one bounce, then it's gone
    };

    enum foe_kind : uint8_t
    {
        SOLDIER,    // marches to and fro on a shelf
        IMP,        // hovers, swaying
        CLOUD,      // drifts side to side; two snowballs
    };

    // Sort layers: all game sprites are at BG priority 2 (in front of the backdrop, behind the side panels at 1).
    constexpr int Z_PLAYER = 0, Z_FOE = 1, Z_SPRING = 2, Z_PLATFORM = 3;
    constexpr int SPRITE_PRIORITY = 2;

    // Distance from a to b along x, the short way round the wrapping playfield (-72..71).
    fixed wrap_dx(fixed a, fixed b)
    {
        fixed d = b - a;

        while(d >= FIELD_HALF)
        {
            d -= FIELD_W;
        }

        while(d < -FIELD_HALF)
        {
            d += FIELD_W;
        }

        return d;
    }

    fixed wrap_x(fixed x)
    {
        while(x >= FIELD_HALF)
        {
            x -= FIELD_W;
        }

        while(x < -FIELD_HALF)
        {
            x += FIELD_W;
        }

        return x;
    }

    struct platform
    {
        bn::sprite_ptr sprite;
        bn::optional<bn::sprite_ptr> spring;
        fixed x, y;             // middle of the surface, and its height
        fixed vx = 0;           // movers
        int state = 0;          // gingerbread: frames since it broke; puff: frames since it popped (0 = whole)
        int spring_dx = 0;      // the jack-in-the-box's place on the shelf
        int spring_pop = 0;     // frames it stays open
        platform_kind kind = SHELF;
        bool has_spring = false;
        bool chain = false;     // part of the reachable line (for the bot and the checks)
        int look = 0;           // the frame (by zone)
    };

    struct foe
    {
        bn::sprite_ptr sprite;
        fixed x, y;             // soldier: feet; imp and cloud: middle
        fixed home_x, vx;
        int t = 0;
        int hp = 1;
        int knocked = 0;        // frames since it was knocked out (0 = still going)
        fixed fall_vy = 0;
        foe_kind kind = SOLDIER;
    };

    struct snowball
    {
        bn::sprite_ptr sprite;
        fixed x, y;
    };

    struct mark
    {
        bn::sprite_ptr sprite;
        fixed x, y;
        int t = 0;
    };

    struct reindeer
    {
        bn::sprite_ptr sprite;
        fixed x, y;             // middle
        int t = 0;
        bool towing = false;
        bool leaving = false;
    };

    constexpr int ORNAMENT_POPUP_FRAMES = 110;
    constexpr const char* ORNAMENT_POPUPS[3] = { "{ BRONZE! {", "{ SILVER! {", "{ GOLD! {" };

    // What the player (or the bot) presses this frame.
    struct input
    {
        bool left = false, right = false, throw_ball = false, start = false;
    };

    // ============================================================================================== the game
    class climb_game
    {
    public:
        climb_game() :
            _backdrop(zone_bg(0).create_bg(8, 48)),
            _frame(bn::regular_bg_items::climb_frame.create_bg(8, 48)),
            _mat(bn::sprite_affine_mat_ptr::create()),
            _player(sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_DOWN)),
            _player_wrap(sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_DOWN))
        {
            _backdrop.set_priority(3);
            _frame.set_priority(1);

            for(bn::sprite_ptr* s : { &_player, &_player_wrap })
            {
                s->set_bg_priority(SPRITE_PRIORITY);
                s->set_z_order(Z_PLAYER);
                s->set_affine_mat(_mat);
            }

            _player_wrap.set_visible(false);
            _feel = FEELS[sb::variant(sb::variant_id::CLIMB_FEEL)];
            reset();
        }

        // A new climb: back on the workshop floor.
        void reset()
        {
            _platforms.clear();
            _foes.clear();
            _snowballs.clear();
            _marks.clear();
            _reindeer.reset();
            _floor.clear();
            _feel = FEELS[sb::variant(sb::variant_id::CLIMB_FEEL)];
            _origin = 0;
            _x = 0;
            _y = 0;
            _vx = 0;
            _vy = 0;
            _cam = 56;
            _facing = 1;
            _squash = 0;
            _throw_t = 0;
            _throw_cooldown = 0;
            _daze = 0;
            _safe = 0;
            _boost = 0;
            _flip = 0;
            _best_px = 0;
            _shown_metres = -1;
            _phase = phase::READY;
            _fall_t = 0;
            _frames = 0;
            _stomps = 0;
            _shots_hit = 0;
            _hits = 0;
            _springs = 0;
            _since_foe = 0;
            _last_reindeer_m = 0;
            _gen_y = 0;
            _gen_x = 0;
            _zone = 0;
            _zone_fade = 0;
            _next_zone = 0;
            _notice_t = 0;
            _popup_t = 0;
            _popped_tier = sb::progress::earned_tier(sb::GAME_CLIMB);
            _mat_sx = -1;
            _mat_sy = -1;
            _mat_angle = -1;
            _mat_flip = 0;
            _notice.clear();
            _popup.clear();
            _backdrop.set_item(zone_bg(0));
            _backdrop.set_blending_enabled(false);
            bn::bg_palettes::set_transparent_color(ZONE_SKY[0]);
            _floor_alive = true;

            for(int i = 0; i < 5; ++i)
            {
                bn::sprite_ptr s = bn::sprite_items::climb_platforms.create_sprite(0, 0, F_FLOOR);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_PLATFORM);
                _floor.push_back(bn::move(s));
            }

#ifdef CLIMB_TEST_START
            // Test builds: start high up (the floor is far below), with the zone of that height.
            _origin = CLIMB_TEST_START * PX_PER_METRE;
            _floor_alive = false;
            _floor.clear();
            _zone = zone_of(CLIMB_TEST_START);
            _backdrop.set_item(zone_bg(_zone));
            bn::bg_palettes::set_transparent_color(ZONE_SKY[_zone]);
            add_platform(SHELF, 0, 0, true);
#endif

            fill_level();
            render();
            update_hud(true);
        }

        // ------------------------------------------------------------------------------ one frame
        // Returns false once the climb is over (fallen off the bottom, and the fall has played).
        bool update(const input& in)
        {
            ++_frames;

            switch(_phase)
            {
            case phase::READY:
                // (Not in the first frames: the A that closed the pages or the result box is still down.)
                if(_frames > 10 && (in.throw_ball || in.left || in.right))
                {
                    _phase = phase::PLAY;
                    bounce(_feel.bounce);
                    hide_ready();
                }

                break;

            case phase::PLAY:
                step_player(in);
                step_world();
                collide();
                follow_camera();
                fill_level();

                if(_y < _cam - 80 - 40)
                {
                    _phase = phase::FALLEN;
                    _fall_t = 0;
                    sb::sfx(bn::sound_items::sfx_miss);
                    SB_EV("climb fell ", metres(), " m ", _frames / 60, "s stomps ", _stomps, " shots ", _shots_hit,
                          " hits ", _hits, " springs ", _springs);
#ifdef SB_DEV
                    // For the fairness audit: the gap from the last surface you bounced on to the lowest chain
                    // platform above it (always <= MAX_GAP unless the generator broke its promise).
                    {
                        fixed next = 100000;

                        for(const platform& p : _platforms)
                        {
                            if(p.chain && p.y > _last_land + 1 && p.y < next)
                            {
                                next = p.y;
                            }
                        }

                        SB_EV("climb fell_detail last_land ", metres_at(_last_land), " m next_gap ",
                              (next - _last_land).integer(), " daze ", _daze, " safe ", _safe);
                    }
#endif
                }

                break;

            default:    // phase::FALLEN
                step_world();
                ++_fall_t;

                if(_fall_t > 50)
                {
                    return false;
                }

                break;
            }

            step_zone();
            step_popups();
            render();
            update_hud(false);
            return true;
        }

        bool ready() const
        {
            return _phase == phase::READY;
        }

        int metres() const
        {
            return _best_px / PX_PER_METRE;
        }

        int frames() const
        {
            return _frames;
        }

        int stomps() const
        {
            return _stomps + _shots_hit;
        }

        int hits() const
        {
            return _hits;
        }

        // "Get ready": text in the middle of the playfield. (The next ornament is in the left panel, so no goal box:
        // it would cover you on the floor.)
        void show_ready()
        {
            _ready1.set(0, -46, "Get ready!", sb::text_color::YELLOW, sb::align::CENTER);
            _ready2.set(0, -32, "Press A", sb::text_color::WHITE, sb::align::CENTER);
        }

        void hide_ready()
        {
            _ready1.clear();
            _ready2.clear();
        }

        // The HUD text and the ready box: hidden under the pause box, the pages and the results.
        void set_hud_visible(bool visible)
        {
            for(sb::label* l : { &_hud_height_title, &_hud_height, &_hud_next_title, &_hud_next_at,
                                 &_hud_best_title, &_hud_best, &_hud_best_name, &_notice, &_popup, &_ready1,
                                 &_ready2 })
            {
                l->set_visible(visible);
            }

            if(_hud_ornament)
            {
                _hud_ornament->set_visible(visible);
            }
        }

        void clear_hud()
        {
            for(sb::label* l : { &_hud_height_title, &_hud_height, &_hud_next_title, &_hud_next_at,
                                 &_hud_best_title, &_hud_best, &_hud_best_name, &_notice, &_popup, &_ready1,
                                 &_ready2 })
            {
                l->clear();
            }

            _hud_ornament.reset();
            _shown_metres = -1;
            _next_tier_shown = -1;
        }

        // Every game sprite and the side panels on or off (the controls pages draw their own in the Miyoo's screen).
        void set_scene_visible(bool visible)
        {
            _frame.set_visible(visible);
            _player.set_visible(visible);
            _player_wrap.set_visible(visible);

            for(platform& p : _platforms)
            {
                p.sprite.set_visible(visible);

                if(p.spring)
                {
                    p.spring->set_visible(visible);
                }
            }

            for(foe& f : _foes)
            {
                f.sprite.set_visible(visible);
            }

            for(snowball& s : _snowballs)
            {
                s.sprite.set_visible(visible);
            }

            for(mark& m : _marks)
            {
                m.sprite.set_visible(visible);
            }

            for(bn::sprite_ptr& s : _floor)
            {
                s.set_visible(visible);
            }

            if(_reindeer)
            {
                _reindeer->sprite.set_visible(visible);
            }

            if(visible)
            {
                render();
            }
        }

        bn::regular_bg_ptr& backdrop()
        {
            return _backdrop;
        }

        // The pages scroll the backdrop for their own picture; this puts it back.
        void place_backdrop()
        {
            int total = _origin + _cam.integer();
            _backdrop.set_position(8, 48 + (total / 6) % 256);
        }

        // Called while a dev run or the bot plays: the reindeer ride (dev ROM: R).
        void call_reindeer()
        {
            if(_phase == phase::PLAY && _boost == 0 && ! _reindeer)
            {
                start_boost(true);
            }
        }

#ifdef CLIMB_AUTOPILOT
        input autopilot();
#endif

    private:
        enum class phase
        {
            READY,      // standing on the floor until A (or Left/Right)
            PLAY,
            FALLEN,     // off the bottom: a moment before the results
        };

        bn::regular_bg_ptr _backdrop;
        bn::regular_bg_ptr _frame;
        bn::sprite_affine_mat_ptr _mat;
        bn::sprite_ptr _player;
        bn::sprite_ptr _player_wrap;        // the copy on the other side while you go through the edge
        bn::vector<platform, 28> _platforms;
        bn::vector<foe, 8> _foes;
        bn::vector<snowball, SNOWBALLS> _snowballs;
        bn::vector<mark, 6> _marks;
        bn::vector<bn::sprite_ptr, 5> _floor;
        bn::optional<reindeer> _reindeer;
        feel _feel = FEELS[0];

        int _origin = 0;            // the heights below are relative to this (REBASE_AT steps)
        fixed _x, _y, _vx, _vy;     // the player's feet
        fixed _cam;
        int _facing = 1;
        int _squash = 0;            // frames left of the landing squash
        int _throw_t = 0;           // frames left of the throwing pose
        int _throw_cooldown = 0;
        int _daze = 0;
        int _safe = 0;
        int _boost = 0;
        int _flip = 0;              // the spring somersault: frames left
        int _best_px = 0;           // the highest the feet have been, in px from the floor
        int _shown_metres = -1;
        phase _phase = phase::READY;
        int _fall_t = 0;
        int _frames = 0;
        int _stomps = 0, _shots_hit = 0, _hits = 0, _springs = 0;
        int _since_foe = 0;         // chain platforms since the last toy
        int _last_reindeer_m = 0;
        fixed _gen_y, _gen_x;       // the last chain platform
        fixed _last_land;           // where the feet last bounced (dev audit)
        bool _floor_alive = true;
        int _zone = 0, _next_zone = 0, _zone_fade = 0;
        int _notice_t = 0;
        int _popup_t = 0, _popup_tier = 0, _popped_tier = 0;
        int _next_tier_shown = -1;
        fixed _mat_sx, _mat_sy, _mat_angle;
        int _mat_flip = 0;

        sb::label _hud_height_title, _hud_height, _hud_next_title, _hud_next_at;
        bn::optional<bn::sprite_ptr> _hud_ornament;     // the next ornament, in the left panel
        sb::label _hud_best_title, _hud_best, _hud_best_name;
        sb::label _notice, _popup, _ready1, _ready2;

        int metres_at(fixed y) const
        {
            return (_origin + y.integer()) / PX_PER_METRE;
        }

        // -------------------------------------------------------------------------- the player
        void bounce(fixed speed)
        {
            _last_land = _y;
            _vy = speed;
            _squash = 6;
        }

        void start_boost([[maybe_unused]] bool from_dev)
        {
            _boost = BOOST_FRAMES;
            _daze = 0;
            _flip = 0;
            sb::sfx(bn::sound_items::sfx_whoosh);

            if(! _reindeer)
            {
                bn::sprite_ptr s = bn::sprite_items::climb_reindeer.create_sprite(0, 0);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_FOE);
                _reindeer.emplace(reindeer{ bn::move(s), _x, _y + 40 });
            }

            _reindeer->towing = true;
            SB_EV("climb reindeer ", metres(), from_dev ? " dev" : "");
            SB_SHOT("climb_reindeer");
        }

        void step_player(const input& in)
        {
            // Steering: quick to start and quicker still to turn round; it eases off when you let go.
            int dir = in.left == in.right ? 0 : (in.left ? -1 : 1);

            if(_daze > 0)
            {
                // Knocked: you fly off sideways, away from the toy (no steering, no friction), so you don't land
                // back on it.
            }
            else if(dir != 0)
            {
                bool turning = (_vx > 0 && dir < 0) || (_vx < 0 && dir > 0);
                fixed accel = turning ? _feel.accel * 2 : _feel.accel;
                _vx = bn::clamp(_vx + accel * dir, -_feel.max_vx, _feel.max_vx);
                _facing = dir;
            }
            else if(_vx > 0)
            {
                _vx = bn::max(fixed(0), _vx - _feel.friction);
            }
            else if(_vx < 0)
            {
                _vx = bn::min(fixed(0), _vx + _feel.friction);
            }

            _x = wrap_x(_x + _vx);

            // Up and down.
            if(_boost > 0)
            {
                --_boost;
                _vy = BOOST_SPEED;

                if(_boost == 0 && _reindeer)
                {
                    _reindeer->towing = false;
                    _reindeer->leaving = true;
                    _squash = 6;
                }
            }
            else
            {
                _vy = bn::max(_vy - _feel.gravity, -_feel.max_fall);
            }

            _y += _vy;

            // A snowball, straight up from your hands.
            if(_throw_cooldown > 0)
            {
                --_throw_cooldown;
            }

            if(in.throw_ball && _throw_cooldown == 0 && _daze == 0 && ! _snowballs.full())
            {
                bn::sprite_ptr s = bn::sprite_items::climb_snowball.create_sprite(0, 0);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_FOE);
                _snowballs.push_back(snowball{ bn::move(s), _x, _y + BODY_H });
                _throw_cooldown = THROW_COOLDOWN;
                _throw_t = 10;
                sb::sfx(bn::sound_items::sfx_flap);
            }

            if(_throw_t > 0)
            {
                --_throw_t;
            }

            if(_squash > 0)
            {
                --_squash;
            }

            if(_flip > 0)
            {
                --_flip;
            }

            if(_daze > 0)
            {
                --_daze;
            }

            if(_safe > 0)
            {
                --_safe;
            }

            int px = _origin + _y.integer();

            if(px > _best_px)
            {
                _best_px = px;
            }
        }

        // -------------------------------------------------------------------------- the world
        void step_world()
        {
            for(int i = 0; i < _platforms.size(); )
            {
                platform& p = _platforms[i];

                if(p.kind == MOVER)
                {
                    p.x += p.vx;

                    if(p.x > FIELD_HALF - PLATFORM_HALF - 1 || p.x < -FIELD_HALF + PLATFORM_HALF + 1)
                    {
                        p.vx = -p.vx;
                        p.x += p.vx;
                    }
                }

                if(p.state > 0)
                {
                    ++p.state;

                    if(p.kind == GINGER && p.state > 6)
                    {
                        p.y -= bn::min(p.state - 6, 40) * fixed(0.25);
                    }
                }

                if(p.spring_pop > 0)
                {
                    --p.spring_pop;
                }

                bool gone = p.y < _cam - 82 || (p.kind == PUFF && p.state > 14) ||
                            (p.kind == GINGER && p.state > 70);

                if(gone)
                {
                    _platforms.erase(_platforms.begin() + i);
                    continue;
                }

                ++i;
            }

            for(int i = 0; i < _foes.size(); )
            {
                foe& f = _foes[i];
                ++f.t;

                if(f.knocked > 0)
                {
                    ++f.knocked;
                    f.fall_vy -= fixed(0.25);
                    f.y += f.fall_vy;
                }
                else
                {
                    switch(f.kind)
                    {
                    case SOLDIER:
                        f.x += f.vx;

                        if(bn::abs(f.x - f.home_x) > 10)
                        {
                            f.vx = -f.vx;
                            f.x += f.vx;
                        }

                        break;

                    case IMP:
                        f.x = f.home_x + bn::degrees_lut_sin((f.t * 3) % 360) * 16;
                        break;

                    default:    // CLOUD
                        f.x += f.vx;

                        if(f.x > FIELD_HALF - 15 || f.x < -FIELD_HALF + 15)
                        {
                            f.vx = -f.vx;
                            f.x += f.vx;
                        }

                        break;
                    }
                }

                // (A soldier goes with his shelf, when its surface leaves the bottom of the screen.)
                if(f.y < _cam - 80 - 40 || (f.kind == SOLDIER && ! f.knocked && f.y < _cam - 82))
                {
                    _foes.erase(_foes.begin() + i);
                    continue;
                }

                ++i;
            }

            for(int i = 0; i < _snowballs.size(); )
            {
                snowball& s = _snowballs[i];
                s.y += SNOWBALL_SPEED;

                if(s.y > _cam + 90)
                {
                    _snowballs.erase(_snowballs.begin() + i);
                    continue;
                }

                ++i;
            }

            for(int i = 0; i < _marks.size(); )
            {
                mark& m = _marks[i];

                if(++m.t > 24)
                {
                    _marks.erase(_marks.begin() + i);
                    continue;
                }

                ++i;
            }

            if(_reindeer)
            {
                reindeer& r = *_reindeer;
                ++r.t;

                if(r.towing)
                {
                    r.x = _x;
                    r.y = _y + 36;      // the harness strap in your raised hands
                }
                else if(r.leaving)
                {
                    r.y += 9;           // off up and away, faster than you're still rising
                    r.x += 2;

                    if(r.y > _cam + 110)
                    {
                        _reindeer.reset();
                    }
                }
                else if(r.y < _cam - 80 - 30)
                {
                    _reindeer.reset();
                }
            }

            if(_floor_alive && _cam > 82)
            {
                _floor_alive = false;
                _floor.clear();
            }
        }

        void add_mark(int frame, fixed x, fixed y)
        {
            if(_marks.full())
            {
                _marks.erase(_marks.begin());
            }

            bn::sprite_ptr s = bn::sprite_items::climb_marks.create_sprite(0, 0, frame);
            s.set_bg_priority(SPRITE_PRIORITY);
            s.set_z_order(Z_PLAYER);
            _marks.push_back(mark{ bn::move(s), x, y });
        }

        void knock_out(foe& f, bool by_snowball)
        {
            f.knocked = 1;
            f.fall_vy = by_snowball ? fixed(1.5) : fixed(0);
            sb::sfx(bn::sound_items::sfx_bump);
            add_mark(0, f.x, f.y + (f.kind == SOLDIER ? 10 : 0));

            if(by_snowball)
            {
                ++_shots_hit;
            }
            else
            {
                ++_stomps;
            }
        }

        // A foe's box: x half-width, bottom and top (heights).
        static void foe_box(const foe& f, int& half, fixed& bottom, fixed& top)
        {
            switch(f.kind)
            {
            case SOLDIER:
                half = 4;
                bottom = f.y;
                top = f.y + 19;
                break;

            case IMP:
                half = 6;
                bottom = f.y - 5;
                top = f.y + 5;
                break;

            default:
                half = 11;
                bottom = f.y - 5;
                top = f.y + 5;
                break;
            }
        }

        void collide()
        {
            fixed prev_y = _y - _vy;

            // Landing: only while falling, crossing a surface from above, and not dazed or towed.
            if(_vy < 0 && _daze == 0 && _boost == 0)
            {
                bool on_floor = _floor_alive && prev_y >= 0 && _y <= 0;

                if(on_floor)
                {
                    _y = 0;
                    bounce(_feel.bounce);
                    sb::sfx(bn::sound_items::sfx_bounce);
                }

                for(platform& p : _platforms)
                {
                    if(on_floor)
                    {
                        break;
                    }

                    if(p.state > 0)
                    {
                        continue;
                    }

                    fixed dx = bn::abs(wrap_dx(p.x, _x));

                    // The jack-in-the-box first: its lid is above the shelf.
                    if(p.has_spring)
                    {
                        fixed top = p.y + SPRING_TOP;
                        fixed sdx = bn::abs(wrap_dx(p.x + p.spring_dx, _x));

                        if(prev_y >= top && _y <= top && sdx <= SPRING_HALF + FOOT_HALF)
                        {
                            _y = top;
                            bounce(_feel.spring);
                            _flip = 40;
                            p.spring_pop = 40;
                            ++_springs;
                            sb::sfx(bn::sound_items::sfx_jump);
                            SB_SHOT("climb_spring");
                            break;
                        }
                    }

                    if(prev_y >= p.y && _y <= p.y && dx <= PLATFORM_HALF + FOOT_HALF)
                    {
                        if(p.kind == GINGER)
                        {
                            p.state = 1;        // it breaks under you: no bounce
                            sb::sfx(bn::sound_items::sfx_land);
                            continue;
                        }

                        _y = p.y;
                        bounce(_feel.bounce);
                        sb::sfx(bn::sound_items::sfx_bounce);

                        if(p.kind == PUFF)
                        {
                            p.state = 1;
                            sb::sfx(bn::sound_items::sfx_whoosh);
                        }

                        break;
                    }
                }
            }

            // Snowballs and toys.
            for(foe& f : _foes)
            {
                if(f.knocked)
                {
                    continue;
                }

                int half;
                fixed bottom, top;
                foe_box(f, half, bottom, top);

                for(int i = 0; i < _snowballs.size(); ++i)
                {
                    snowball& s = _snowballs[i];

                    if(bn::abs(wrap_dx(f.x, s.x)) <= half + 3 && s.y + 3 >= bottom && s.y - 3 <= top)
                    {
                        add_mark(1, s.x, s.y);
                        _snowballs.erase(_snowballs.begin() + i);

                        if(--f.hp <= 0)
                        {
                            knock_out(f, true);
                        }
                        else
                        {
                            sb::sfx(bn::sound_items::sfx_catch);
                            f.t = -20;          // the cloud flinches (hit frame for a moment)
                        }

                        break;
                    }
                }

                if(f.knocked || _phase != phase::PLAY)
                {
                    continue;
                }

                bool overlap = bn::abs(wrap_dx(f.x, _x)) <= half + BODY_HALF && _y <= top && _y + BODY_H >= bottom;

                if(! overlap)
                {
                    continue;
                }

                if(_boost > 0)
                {
                    knock_out(f, false);
                }
                else if(_vy < 0 && _daze == 0 && (prev_y >= top - 6 || _y >= bottom + (top - bottom) / 2))
                {
                    // Stomped from above: it's out, and you bounce higher.
                    knock_out(f, false);
                    _y = top;
                    bounce(_feel.stomp);
                    SB_SHOT("climb_stomp");
                }
                else if(_safe == 0 && _daze == 0)
                {
                    // Knocked: you drop for a moment and can't land.
                    _daze = DAZE_FRAMES;
                    _safe = SAFE_FRAMES;
                    _vy = bn::min(_vy, fixed(0));
                    _vx = wrap_dx(f.x, _x) >= 0 ? _feel.max_vx : -_feel.max_vx;
                    _flip = 0;
                    ++_hits;
                    sb::sfx(bn::sound_items::sfx_hurt);
                    SB_EV("climb knocked ", int(f.kind), " at ", metres_at(_y), " m");
                    SB_SHOT("climb_knocked");
                }
            }

            // The reindeer: touch it to be towed.
            if(_reindeer && ! _reindeer->towing && ! _reindeer->leaving && _phase == phase::PLAY)
            {
                reindeer& r = *_reindeer;

                if(bn::abs(wrap_dx(r.x, _x)) <= 14 && _y <= r.y + 8 && _y + BODY_H >= r.y - 10)
                {
                    start_boost(false);
                }
            }
        }

        void follow_camera()
        {
            if(_cam - _y < CAM_FEET)
            {
                _cam = _y + CAM_FEET;
            }

            if(_cam > REBASE_AT * 2)
            {
                rebase(REBASE_AT);
            }

            // Ornaments by height, announced as you pass them (saved when the climb ends).
            int tier = sb::progress::tier_for_result(sb::GAME_CLIMB, 0, metres());

            if(tier > _popped_tier)
            {
                _popped_tier = tier;
                _popup_tier = tier;
                _popup_t = ORNAMENT_POPUP_FRAMES;
                sb::sfx(bn::sound_items::sfx_record);
                SB_EV("climb ornament ", tier, " at ", metres(), " m");
            }

            int zone = zone_of(metres_at(_cam));

            if(zone > _zone && _zone_fade == 0)
            {
                _next_zone = zone;
                _zone_fade = ZONE_FADE * 2;
                _backdrop.set_blending_enabled(true);
                _notice.set(0, -60, ZONE_NAMES[zone], sb::text_color::YELLOW, sb::align::CENTER);
                _notice_t = 90;
                SB_EV("climb zone ", zone, " at ", metres(), " m");
            }
        }

        // Moves every height down by `by` px (so bn::fixed never gets near its limit) and remembers it in _origin.
        void rebase(int by)
        {
            _origin += by;
            _y -= by;
            _cam -= by;
            _gen_y -= by;
            _last_land -= by;

            for(platform& p : _platforms)
            {
                p.y -= by;
            }

            for(foe& f : _foes)
            {
                f.y -= by;
            }

            for(snowball& s : _snowballs)
            {
                s.y -= by;
            }

            for(mark& m : _marks)
            {
                m.y -= by;
            }

            if(_reindeer)
            {
                _reindeer->y -= by;
            }
        }

        // -------------------------------------------------------------------------- the level generator
        platform& add_platform(platform_kind kind, fixed x, fixed y, bool chain)
        {
            BN_ASSERT(! _platforms.full(), "Star Climb: too many platforms");
            int zone = zone_of(metres_at(y));
            int look = F_SHELF;

            switch(kind)
            {
            case SHELF:
                look = zone == 0 ? F_SHELF : F_SHELF_SNOW;
                break;

            case MOVER:
                look = zone < 2 ? F_TRAIN : F_SLED;
                break;

            case GINGER:
                look = F_GINGER;
                break;

            default:    // PUFF
                look = F_PUFF;
                break;
            }

            bn::sprite_ptr s = bn::sprite_items::climb_platforms.create_sprite(0, 0, look);
            s.set_bg_priority(SPRITE_PRIORITY);
            s.set_z_order(Z_PLATFORM);
            _platforms.push_back(platform{ bn::move(s), bn::optional<bn::sprite_ptr>(), x, y });
            platform& p = _platforms.back();
            p.kind = kind;
            p.look = look;
            p.chain = chain;
            return p;
        }

        // A random x for a platform: anywhere (inside the playfield), but after a big gap not too far round from
        // the last chain platform, so you have time to steer there.
        fixed pick_x(fixed from_x, int gap)
        {
            constexpr int EDGE = FIELD_HALF - PLATFORM_HALF - 1;

            if(gap <= 40)
            {
                return sb::rand_range(-EDGE, EDGE);
            }

            int reach = 72 - (gap - 40) * 2;      // 72 px round at a 40 px gap, 44 at the biggest (54)

            for(int tries = 0; tries < 8; ++tries)
            {
                int x = sb::rand_range(-EDGE, EDGE);

                if(bn::abs(wrap_dx(from_x, x)) <= reach)
                {
                    return x;
                }
            }

            return bn::clamp(from_x, fixed(-EDGE), fixed(EDGE));
        }

        // An x at least `away` px round from both a and b (for the extras and the toys), or a or b's far side.
        fixed pick_x_away(fixed a, fixed b, int away)
        {
            constexpr int EDGE = FIELD_HALF - PLATFORM_HALF - 1;

            for(int tries = 0; tries < 10; ++tries)
            {
                int x = sb::rand_range(-EDGE, EDGE);

                if(bn::abs(wrap_dx(a, x)) >= away && bn::abs(wrap_dx(b, x)) >= away)
                {
                    return x;
                }
            }

            return wrap_x(a + FIELD_HALF);
        }

        // Keeps the level built up to just above the top of the screen.
        void fill_level()
        {
            while(_gen_y < _cam + 100 && _platforms.size() < _platforms.max_size() - 3)
            {
                add_chain_step();
            }
        }

        void add_chain_step()
        {
            int m = metres_at(_gen_y);
            int gap = sb::rand_range(gap_min(m), gap_max(m));
            fixed y = _gen_y + gap;
            fixed prev_x = _gen_x;

            // What the next chain platform is: a shelf or a mover (both stay; a cloud puff is never part of the
            // chain, since it's gone once used and you could miss the next one and fall back below it).
            int mover_pct = m < 40 ? 0 : bn::min(10 + (m - 40) / 30, 35);
            platform_kind kind = gap <= 48 && sb::rand_range(0, 99) < mover_pct ? MOVER : SHELF;

            fixed x = pick_x(prev_x, gap);
            platform& p = add_platform(kind, x, y, true);

            if(kind == MOVER)
            {
                fixed speed = fixed(0.5) + fixed(bn::min(m, 900)) / 1000;     // 0.5 px/frame, up to 1.4 at 900 m
                p.vx = sb::rand_range(0, 1) ? speed : -speed;
            }

            // A jack-in-the-box on a plain shelf now and then.
            bool spring = kind == SHELF && m >= 10 && sb::rand_range(0, 99) < (m < 300 ? 6 : 8);

            if(spring)
            {
                p.has_spring = true;
                p.spring_dx = sb::rand_range(-8, 8);
                bn::sprite_ptr s = bn::sprite_items::climb_spring.create_sprite(0, 0);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_SPRING);
                p.spring = bn::move(s);
            }

            SB_CHECK(gap <= MAX_GAP && gap > 0, "climb gap ", gap, " at ", m);

            // Extras between the last chain platform and this one: a spare shelf low down, gingerbread and cloud
            // puffs higher up.
            fixed mid = _gen_y + gap / 2;
            bool room = gap >= 26 && _platforms.size() < _platforms.max_size() - 4;
            int spare_pct = m < 100 ? 45 : bn::max(10, 45 - (m - 100) / 10);
            int ginger_pct = m < 60 ? 0 : bn::min(15 + (m - 60) / 15, 40);
            int puff_pct = m < 120 ? 0 : bn::min(15 + (m - 120) / 40, 30);
            int extra_roll = sb::rand_range(0, 99);

            if(room && extra_roll < ginger_pct)
            {
                add_platform(GINGER, pick_x_away(prev_x, x, 34), mid + sb::rand_range(-4, 4), false);
            }
            else if(room && extra_roll < ginger_pct + puff_pct)
            {
                add_platform(PUFF, pick_x_away(prev_x, x, 34), mid + sb::rand_range(-4, 4), false);
            }
            else if(room && sb::rand_range(0, 99) < spare_pct)
            {
                add_platform(SHELF, pick_x_away(prev_x, x, 34), mid + sb::rand_range(-4, 4), false);
            }

            // Toys: not in the first 100 m, then more and more, never two close together.
            ++_since_foe;
            int foe_pct = m < 100 ? 0 : bn::min(5 + (m - 100) / 50, 22);

            if(_since_foe >= 4 && ! _foes.full() && sb::rand_range(0, 99) < foe_pct)
            {
                add_foe(p, prev_x, mid, m);
            }
            // A reindeer, rarely, over a plain shelf.
            else if(! _reindeer && kind == SHELF && ! spring && m >= 120 && m - _last_reindeer_m >= 250 &&
                    sb::rand_range(0, 99) < 4)
            {
                bn::sprite_ptr s = bn::sprite_items::climb_reindeer.create_sprite(0, 0);
                s.set_bg_priority(SPRITE_PRIORITY);
                s.set_z_order(Z_FOE);
                _reindeer.emplace(reindeer{ bn::move(s), x, y + 22 });
                _last_reindeer_m = m;
            }

            _gen_y = y;
            _gen_x = x;
        }

        void add_foe(platform& p, fixed prev_x, fixed mid, int m)
        {
            // Which toys can come: soldiers from 100 m (on a plain shelf), imps from 180 m, clouds from 350 m.
            foe_kind choices[3];
            int count = 0;

            if(p.kind == SHELF && ! p.has_spring)
            {
                choices[count++] = SOLDIER;
            }

            if(m >= 180)
            {
                choices[count++] = IMP;
            }

            if(m >= 350)
            {
                choices[count++] = CLOUD;
            }

            if(count == 0)
            {
                return;
            }

            foe_kind kind = choices[sb::rand_range(0, count - 1)];
            fixed x, y;
            const bn::sprite_item* item = &bn::sprite_items::climb_soldier;

            switch(kind)
            {
            case SOLDIER:
                x = p.x;
                y = p.y;
                break;

            case IMP:
                x = pick_x_away(prev_x, p.x, 40);
                y = mid;
                item = &bn::sprite_items::climb_imp;
                break;

            default:
                x = pick_x_away(prev_x, p.x, 30);
                y = mid;
                item = &bn::sprite_items::climb_cloud;
                break;
            }

            bn::sprite_ptr s = item->create_sprite(0, 0);
            s.set_bg_priority(SPRITE_PRIORITY);
            s.set_z_order(Z_FOE);
            _foes.push_back(foe{ bn::move(s), x, y, x, 0 });
            foe& f = _foes.back();
            f.kind = kind;
            f.vx = kind == SOLDIER ? fixed(0.35) : (kind == CLOUD ? fixed(0.45) : fixed(0));

            if(sb::rand_range(0, 1))
            {
                f.vx = -f.vx;
            }

            f.hp = kind == CLOUD ? 2 : 1;
            f.t = sb::rand_range(0, 119);
            _since_foe = 0;
        }

        // -------------------------------------------------------------------------- zones, notices
        void step_zone()
        {
            if(_zone_fade > 0)
            {
                --_zone_fade;

                if(_zone_fade == ZONE_FADE)
                {
                    _zone = _next_zone;
                    _backdrop.set_item(zone_bg(_zone));
                    bn::bg_palettes::set_transparent_color(ZONE_SKY[_zone]);
                    SB_SHOT("climb_zone");
                }

                fixed alpha = _zone_fade > ZONE_FADE ? fixed(_zone_fade - ZONE_FADE) / ZONE_FADE :
                                                       fixed(ZONE_FADE - _zone_fade) / ZONE_FADE;
                bn::blending::set_transparency_alpha(alpha);

                if(_zone_fade == 0)
                {
                    _backdrop.set_blending_enabled(false);
                    bn::blending::set_transparency_alpha(1);
                }
            }
        }

        void step_popups()
        {
            if(_notice_t > 0 && --_notice_t == 0)
            {
                _notice.clear();
            }

            if(_popup_t <= 0)
            {
                return;
            }

            constexpr int POPUP_Y = -40;
            constexpr int drop[] = { 30, 20, 11, 4, -2, -1, 0 };
            int f = ORNAMENT_POPUP_FRAMES - _popup_t;
            --_popup_t;

            if(_popup_t == 0)
            {
                _popup.clear();
            }
            else if(f < 14)
            {
                if(f % 2 == 0)
                {
                    _popup.set(0, POPUP_Y + drop[f / 2], ORNAMENT_POPUPS[_popup_tier - 1], sb::text_color::YELLOW,
                               sb::align::CENTER);
                }
            }
            else if(_popup_t < 30)
            {
                _popup.set_visible((_popup_t / 4) % 2 == 0);
            }
        }

        // -------------------------------------------------------------------------- the HUD
        // The smallest height (metres) that earns `tier`, from the goal table, or -1 if none does.
        static int target_for(int tier)
        {
            constexpr int TOP = 100000;

            if(sb::progress::tier_for_result(sb::GAME_CLIMB, 0, TOP) < tier)
            {
                return -1;
            }

            int lo = 0, hi = TOP;

            while(lo < hi)
            {
                int mid = (lo + hi) / 2;

                if(sb::progress::tier_for_result(sb::GAME_CLIMB, 0, mid) >= tier)
                {
                    hi = mid;
                }
                else
                {
                    lo = mid + 1;
                }
            }

            return lo;
        }

        void update_hud(bool force)
        {
            constexpr int LEFT_X = -99, RIGHT_X = 98;

            if(force)
            {
                _hud_height_title.set(LEFT_X, -71, "Height", sb::text_color::WHITE, sb::align::CENTER);
                _hud_next_title.set(LEFT_X, -22, "Next", sb::text_color::WHITE, sb::align::CENTER);
                _hud_best_title.set(RIGHT_X, -71, "Best", sb::text_color::WHITE, sb::align::CENTER);
                int best = sb::best_score(sb::GAME_CLIMB);

                if(best > 0)
                {
                    bn::string<16> text(sb::to_text(best));
                    text.append("m");
                    _hud_best.set(RIGHT_X, -50, text, sb::text_color::YELLOW, sb::align::CENTER);
                    const char* name = sb::best_name(sb::GAME_CLIMB);

                    if(sb::text_width(name) <= 40)
                    {
                        _hud_best_name.set(RIGHT_X, -36, name, sb::text_color::WHITE, sb::align::CENTER);
                    }
                    else
                    {
                        _hud_best_name.clear();
                    }
                }
                else
                {
                    _hud_best.set(RIGHT_X, -50, "---", sb::text_color::WHITE, sb::align::CENTER);
                    _hud_best_name.clear();
                }

                _next_tier_shown = -1;
            }

            int m = metres();

            if(m != _shown_metres)
            {
                _shown_metres = m;
                bn::string<16> text(sb::to_text(m));

                if(m < 10000)
                {
                    text.append("m");
                }

                _hud_height.set(LEFT_X, -50, text, sb::text_color::YELLOW, sb::align::CENTER);
            }

            int next = bn::max(sb::progress::earned_tier(sb::GAME_CLIMB), _popped_tier) + 1;

            if(next != _next_tier_shown)
            {
                _next_tier_shown = next;

                // The ornament itself (the one on the tree) and the height that earns it.
                int tier = bn::min(next, int(sb::progress::TIER_GOLD));
                int frame = sb::GAME_CLIMB * 3 + tier - 1;      // world_ornaments: game g's tier t is g * 3 + t - 1

                if(! _hud_ornament)
                {
                    _hud_ornament = bn::sprite_items::world_ornaments.create_sprite(LEFT_X, 0, frame);
                    _hud_ornament->set_bg_priority(0);
                }
                else
                {
                    _hud_ornament->set_tiles(bn::sprite_items::world_ornaments.tiles_item(), frame);
                }

                if(next > sb::progress::TIER_GOLD)
                {
                    _hud_next_at.set(LEFT_X, 16, "done!", sb::text_color::WHITE, sb::align::CENTER);
                }
                else
                {
                    int target = target_for(next);

                    if(target > 0)
                    {
                        bn::string<16> text(sb::to_text(target));
                        text.append("m");
                        _hud_next_at.set(LEFT_X, 16, text, sb::text_color::WHITE, sb::align::CENTER);
                    }
                    else
                    {
                        _hud_next_at.set(LEFT_X, 16, "---", sb::text_color::WHITE, sb::align::CENTER);
                    }
                }
            }
        }

        // -------------------------------------------------------------------------- drawing
        static void place(bn::sprite_ptr& s, fixed x, fixed screen_y)
        {
            bool on = screen_y > -110 && screen_y < 110;
            s.set_visible(on);

            if(on)
            {
                s.set_position(x, screen_y);
            }
        }

        void render()
        {
            // The backdrop drifts down slowly as you climb.
            place_backdrop();

            for(platform& p : _platforms)
            {
                fixed sy = _cam - p.y + 8 - SURFACE_ROW;
                int frame = p.look;

                if(p.kind == GINGER && p.state > 0)
                {
                    frame = p.state < 6 ? F_GINGER_CRACK : F_GINGER_BROKEN;
                }
                else if(p.kind == PUFF && p.state > 0)
                {
                    frame = F_PUFF_POP;
                }
                else if(p.kind == MOVER)
                {
                    frame = p.look + (_frames / 8) % 2;
                }

                p.sprite.set_tiles(bn::sprite_items::climb_platforms.tiles_item(), frame);

                if(p.kind == MOVER)
                {
                    p.sprite.set_horizontal_flip(p.vx < 0);
                }

                place(p.sprite, p.x, sy);

                if(p.spring)
                {
                    // The box stands on the shelf: its bottom row on the surface.
                    p.spring->set_tiles(bn::sprite_items::climb_spring.tiles_item(), p.spring_pop > 0 ? 1 : 0);
                    place(*p.spring, p.x + p.spring_dx, _cam - p.y - 16);
                }
            }

            for(int i = 0; i < _floor.size(); ++i)
            {
                place(_floor[i], -64 + i * 32, _cam + 8 - SURFACE_ROW);
            }

            for(foe& f : _foes)
            {
                int frame = 0;
                fixed sy = _cam - f.y;

                switch(f.kind)
                {
                case SOLDIER:
                    frame = f.knocked ? 2 : (f.t / 12) % 2;
                    sy -= 16;
                    f.sprite.set_horizontal_flip(f.vx < 0);
                    break;

                case IMP:
                    frame = f.knocked ? 2 : (f.t / 8) % 2;
                    sy += bn::degrees_lut_sin((f.t * 6) % 360) * 3;
                    break;

                default:
                    frame = f.knocked || f.t < 0 ? 2 : (f.t / 20) % 2;
                    break;
                }

                f.sprite.set_tiles(f.kind == SOLDIER ? bn::sprite_items::climb_soldier.tiles_item() :
                                   f.kind == IMP ? bn::sprite_items::climb_imp.tiles_item() :
                                   bn::sprite_items::climb_cloud.tiles_item(), frame);
                place(f.sprite, f.x, sy);
            }

            for(snowball& s : _snowballs)
            {
                place(s.sprite, s.x, _cam - s.y);
            }

            for(mark& m : _marks)
            {
                place(m.sprite, m.x, _cam - m.y - m.t / 3);
                m.sprite.set_visible(m.sprite.visible() && (m.t < 16 || m.t % 4 < 2));
            }

            if(_reindeer)
            {
                reindeer& r = *_reindeer;
                r.sprite.set_tiles(bn::sprite_items::climb_reindeer.tiles_item(), (r.t / 6) % 2);
                fixed bob = r.towing || r.leaving ? fixed(0) : bn::degrees_lut_sin((r.t * 4) % 360) * 3;
                r.sprite.set_horizontal_flip(_facing < 0 && r.towing);
                place(r.sprite, r.x, _cam - r.y + bob);
            }

            render_player();
        }

        void render_player()
        {
            int frame = sb::FRAME_SIDE;
            fixed sx = 1, sy = 1, angle = 0;

            if(_phase == phase::READY)
            {
                frame = sb::FRAME_DOWN;
            }
            else if(_daze > 0 || _phase == phase::FALLEN)
            {
                frame = sb::FRAME_SIT;
                angle = (_frames * 24) % 360;
            }
            else if(_boost > 0 || _throw_t > 0)
            {
                frame = sb::FRAME_CHEER;
            }
            else if(_vy > _feel.bounce / 2)
            {
                frame = sb::FRAME_SIDE_WALK_A;
            }
            else if(_vy < 0)
            {
                frame = sb::FRAME_SIDE_WALK_B;
            }

            if(_flip > 0 && _daze == 0)
            {
                angle = (40 - _flip) * 9 * -_facing;

                if(angle < 0)
                {
                    angle += 360;
                }
            }

            if(_squash > 0)
            {
                // Landing: squashed flat, springing back over 6 frames.
                sy = fixed(1) - fixed(_squash) / 24;
                sx = fixed(1) + fixed(_squash) / 30;
            }
            else if(_vy > _feel.bounce * 3 / 4 && _phase == phase::PLAY)
            {
                sy = fixed(1.08);
                sx = fixed(0.94);
            }

            bool flip_x = _facing < 0 && frame != sb::FRAME_DOWN;

            if(sx != _mat_sx || sy != _mat_sy)
            {
                _mat.set_scale(sx, sy);
                _mat_sx = sx;
                _mat_sy = sy;
            }

            if(angle != _mat_angle)
            {
                _mat.set_rotation_angle(angle);
                _mat_angle = angle;
            }

            if(int(flip_x) + 1 != _mat_flip)
            {
                _mat.set_horizontal_flip(flip_x);
                _mat_flip = int(flip_x) + 1;
            }

            const bn::sprite_item& item = sb::character_sprite(sb::player_character());
            _player.set_tiles(item.tiles_item(), frame);
            _player_wrap.set_tiles(item.tiles_item(), frame);

            // The feet stay on the ground while squashed: the sprite scales round its middle, 16 px above them.
            fixed screen_y = _cam - _y - 16 + (fixed(1) - sy) * 16;
            bool blink = _safe > 0 && _daze == 0 && (_safe / 3) % 2 == 0;
            place(_player, _x, screen_y);
            _player.set_visible(_player.visible() && ! blink);

            if(_x > FIELD_HALF - 9 || _x < -FIELD_HALF + 9)
            {
                place(_player_wrap, _x > 0 ? _x - FIELD_W : _x + FIELD_W, screen_y);
                _player_wrap.set_visible(_player_wrap.visible() && ! blink);
            }
            else
            {
                _player_wrap.set_visible(false);
            }
        }

        friend class climb_controls;
    };

#ifdef CLIMB_AUTOPILOT
    // Test builds only (make USERFLAGS=-DCLIMB_AUTOPILOT=N): 1 weak, 2 average, 3 strong. It aims for the highest
    // platform it can still land on, steers there, throws at toys above it (2 and 3) and shies away from toys.
    // The weaker bots look again less often and aim less well, like a person.
    input climb_game::autopilot()
    {
        static int s_lag = 0;
        static fixed s_target_x;
        static bool s_has_target = false;
        static int s_error = 0;
        constexpr int LOOK_EVERY = CLIMB_AUTOPILOT == 1 ? 9 : (CLIMB_AUTOPILOT == 2 ? 4 : 1);
        constexpr int AIM_ERROR = CLIMB_AUTOPILOT == 1 ? 9 : (CLIMB_AUTOPILOT == 2 ? 5 : 1);
        input in;

        if(_phase == phase::READY)
        {
            in.throw_ball = _frames > 30;
            return in;
        }

        if(++s_lag >= LOOK_EVERY)
        {
            s_lag = 0;
            // Where the feet will top out.
            fixed apex = _y;

            if(_vy > 0)
            {
                apex = _y + _vy * _vy / (_feel.gravity * 2);
            }

            // The highest surface it can land on: below the apex, and below the feet if already falling.
            fixed limit = _vy > 0 ? apex - 6 : _y;
            fixed best_y = -100000;
            s_has_target = false;

            for(const platform& p : _platforms)
            {
                if(p.kind == GINGER || p.state > 0)
                {
                    continue;
                }

                fixed top = p.has_spring ? p.y + SPRING_TOP : p.y;
                fixed px = p.has_spring ? p.x + p.spring_dx : p.x;

                if(p.kind == MOVER)
                {
                    px += p.vx * 12;
                }

                if(top <= limit && top > best_y && top > _cam - 70)
                {
                    best_y = top;
                    s_target_x = px;
                    s_has_target = true;
                }
            }

            // The better bots stomp a soldier marching on the shelf they're heading for.
            if(CLIMB_AUTOPILOT >= 2 && s_has_target)
            {
                for(const foe& f : _foes)
                {
                    if(f.kind == SOLDIER && ! f.knocked && f.y == best_y)
                    {
                        s_target_x = f.x + f.vx * 8;
                    }
                }
            }

            s_error = sb::rand_range(-AIM_ERROR, AIM_ERROR);
        }

        if(s_has_target)
        {
            fixed d = wrap_dx(_x, s_target_x + s_error);

            // Brake early enough to stop over it.
            fixed stop = _vx * _vx / (_feel.friction * 2);

            if(d > 2 + (_vx > 0 ? stop : fixed(0)))
            {
                in.right = true;
            }
            else if(d < -2 - (_vx < 0 ? stop : fixed(0)))
            {
                in.left = true;
            }
        }

        if(CLIMB_AUTOPILOT >= 2)
        {
            for(const foe& f : _foes)
            {
                if(! f.knocked && f.y > _y && f.y < _y + 120 && bn::abs(wrap_dx(f.x, _x)) < (f.kind == CLOUD ? 14 : 9) &&
                   (CLIMB_AUTOPILOT == 3 || _frames % 3 == 0))
                {
                    in.throw_ball = true;
                }
            }
        }

        return in;
    }
#endif

    // ============================================================================================== how to play
    // The controls pages (sb_controls.h), worded per decision 0018: Jingle Flap and Ping Pong are the model.
    constexpr sb::controls_label BOUNCE_LABELS[] = {
        { sb::KEY_DPAD, "", "Move" }, { 0, "", "edges wrap round" },
    };
    constexpr sb::controls_label THROW_LABELS[] = {
        { sb::KEY_A, "A", "Snowball" }, { 0, "", "straight up" },
    };
    constexpr sb::controls_label PLATFORM_LABELS[] = {
        { 0, "Box", "big jump" }, { 0, "Cookie", "breaks" }, { 0, "Cloud", "once only" },
    };
    constexpr sb::controls_label PAUSE_LABELS[] = {
        { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
    };
    constexpr sb::controls_page CONTROLS_PAGES[] = {
        { "Bounce", BOUNCE_LABELS, "You bounce by yourself. Don't fall!", sb::KEY_DPAD },
        { "Throw", THROW_LABELS, "Hit toys, or land on top of them!", sb::KEY_A },
        { "Platforms", PLATFORM_LABELS, "A reindeer gives you a free ride up!", 0 },
        { "Pause", PAUSE_LABELS, "The higher you climb, the harder it gets.", sb::KEY_START },
    };
    enum controls_page_index { PAGE_BOUNCE, PAGE_THROW, PAGE_PLATFORMS, PAGE_PAUSE };

    // The Miyoo's screen shows a corner of the workshop: shelves, toys and your character acting each page out.
    class climb_controls : public sb::controls_animation
    {
    public:
        explicit climb_controls(climb_game& game) :
            _game(game)
        {
        }

        void open() override
        {
            _game.set_hud_visible(false);
            _game.set_scene_visible(false);
            _game.backdrop().set_item(zone_bg(0));
            _game.backdrop().set_blending_enabled(false);
            bn::blending::set_transparency_alpha(1);
            _mat = bn::sprite_affine_mat_ptr::create();
            const bn::sprite_item& item = sb::character_sprite(sb::player_character());
            _player = make(item, sb::FRAME_SIDE, Z_PLAYER);
            _player_wrap = make(item, sb::FRAME_SIDE, Z_PLAYER);
            _player->set_affine_mat(*_mat);
            _player_wrap->set_affine_mat(*_mat);

            for(int i = 0; i < 2; ++i)
            {
                _shelves.push_back(make(bn::sprite_items::climb_platforms, F_SHELF, Z_PLATFORM));
            }

            _box = make(bn::sprite_items::climb_spring, 0, Z_SPRING);
            _foe = make(bn::sprite_items::climb_imp, 0, Z_FOE);
            _ball = make(bn::sprite_items::climb_snowball, 0, Z_FOE);
            _star = make(bn::sprite_items::climb_marks, 0, Z_PLAYER);
        }

        sb::controls_state frame(int page, int t) override
        {
            // The workshop wall behind: planks and a lantern, below the first shelf of toys.
            _game.backdrop().set_position(8 + sb::CONTROLS_SCREEN_X - 110, 48 + sb::CONTROLS_SCREEN_Y - 70);
            hide_all();

            if(page != PAGE_PAUSE)
            {
                _paused.clear();
            }

            switch(page)
            {
            case PAGE_BOUNCE:
                return act_bounce(t);

            case PAGE_THROW:
                return act_throw(t);

            case PAGE_PLATFORMS:
                return act_platforms(t);

            default:
                return act_pause(t);
            }
        }

        void close() override
        {
            _paused.clear();
            _player.reset();
            _player_wrap.reset();
            _mat.reset();
            _shelves.clear();
            _box.reset();
            _foe.reset();
            _ball.reset();
            _star.reset();
            // The backdrop back as the climb had it.
            _game.backdrop().set_item(zone_bg(_game._zone));
            _game.backdrop().set_blending_enabled(false);
            bn::blending::set_transparency_alpha(1);
            _game._zone_fade = 0;
            _game.set_scene_visible(true);
            _game.set_hud_visible(true);
        }

    private:
        climb_game& _game;
        bn::optional<bn::sprite_affine_mat_ptr> _mat;
        bn::optional<bn::sprite_ptr> _player, _player_wrap, _box, _foe, _ball, _star;
        bn::vector<bn::sprite_ptr, 2> _shelves;
        sb::label _paused;

        static bn::sprite_ptr make(const bn::sprite_item& item, int frame, int z)
        {
            bn::sprite_ptr s = item.create_sprite(0, 0, frame);
            s.set_bg_priority(SPRITE_PRIORITY);
            s.set_z_order(z);
            s.set_visible(false);
            return s;
        }

        // A point in the Miyoo's screen (lx 0..71, ly 0..55) to Butano coordinates.
        static fixed bx(fixed lx)
        {
            return sb::CONTROLS_SCREEN_X + lx - 120;
        }

        static fixed by(fixed ly)
        {
            return sb::CONTROLS_SCREEN_Y + ly - 80;
        }

        void hide_all()
        {
            for(bn::optional<bn::sprite_ptr>* s : { &_player, &_player_wrap, &_box, &_foe, &_ball, &_star })
            {
                if(*s)
                {
                    (*s)->set_visible(false);
                }
            }

            for(bn::sprite_ptr& s : _shelves)
            {
                s.set_visible(false);
            }
        }

        static void show(bn::optional<bn::sprite_ptr>& s, fixed lx, fixed ly)
        {
            s->set_position(bx(lx), by(ly));
            s->set_visible(true);
        }

        // A shelf whose surface is at (lx, ly).
        void shelf(int i, int frame, fixed lx, fixed ly)
        {
            bn::sprite_ptr& s = _shelves[i];
            s.set_tiles(bn::sprite_items::climb_platforms.tiles_item(), frame);
            s.set_position(bx(lx), by(ly) + 8 - SURFACE_ROW);
            s.set_visible(true);
        }

        // The player with the feet at (lx, ly); wraps at the Miyoo's screen edges like the playfield.
        void player(int frame, fixed lx, fixed ly, bool left, fixed angle = 0)
        {
            const bn::sprite_item& item = sb::character_sprite(sb::player_character());
            _player->set_tiles(item.tiles_item(), frame);
            _player_wrap->set_tiles(item.tiles_item(), frame);
            _mat->set_horizontal_flip(left);
            _mat->set_rotation_angle(angle);
            show(_player, lx, ly - 16);

            if(lx > sb::CONTROLS_SCREEN_W - 8)
            {
                show(_player_wrap, lx - sb::CONTROLS_SCREEN_W, ly - 16);
            }
            else if(lx < 8)
            {
                show(_player_wrap, lx + sb::CONTROLS_SCREEN_W, ly - 16);
            }
        }

        // A bounce of `height` px every `period` frames: the feet's height above the surface at frame t.
        static fixed hop(int t, int period, int height)
        {
            int k = t % period;
            int half = period / 2;
            int d = k - half;
            return fixed(height) - fixed(height) * d * d / (half * half);
        }

        // ---- Bounce: two shelves side by side; you bounce along to the right, out of one side and back in.
        sb::controls_state act_bounce(int t)
        {
            sb::controls_state state;
            constexpr int SURF = 50;
            shelf(0, F_SHELF, 18, SURF);
            shelf(1, F_SHELF, 54, SURF);
            int k = t % 288;
            fixed lx = fixed(k) / 4;            // 72 px in 288 frames: right round once
            fixed h = hop(t, 36, 26);
            int frame = h > 18 ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE;
            player(frame, lx, SURF - h, false);
            state.dpad = 1;
            return state;
        }

        // ---- Throw: a snowball knocks the imp out; then you land on a soldier's head.
        sb::controls_state act_throw(int t)
        {
            sb::controls_state state;
            constexpr int SURF = 52;
            int k = t % 220;
            shelf(0, F_SHELF, 36, SURF);

            if(k < 110)
            {
                fixed h = hop(k, 36, 18);
                bool throwing = k >= 30 && k < 42;
                player(throwing ? sb::FRAME_CHEER : sb::FRAME_SIDE, 36, SURF - h, false);

                if(k >= 30 && k < 34)
                {
                    state.pressed = sb::KEY_A;
                }

                // The imp hovers at the top until the snowball reaches it.
                constexpr int IMP_Y = 8;
                fixed ball_y = fixed(SURF - 26) - (k - 32) * 4;

                if(k >= 32 && ball_y > IMP_Y)
                {
                    _ball->set_tiles(bn::sprite_items::climb_snowball.tiles_item(), 0);
                    show(_ball, 36, ball_y);
                }

                if(ball_y > IMP_Y || k < 32)
                {
                    _foe->set_item(bn::sprite_items::climb_imp, (k / 8) % 2);
                    show(_foe, 36 + bn::degrees_lut_sin((k * 3) % 360) * 3, IMP_Y);
                }
                else
                {
                    int f = (32 + (SURF - 26 - IMP_Y) / 4);
                    int since = k - f;
                    _foe->set_item(bn::sprite_items::climb_imp, 2);
                    show(_foe, 36, IMP_Y + since * since / 12);

                    if(since < 14)
                    {
                        show(_star, 36, IMP_Y);
                    }
                }
            }
            else
            {
                // The stomp: you drop in from the top onto a soldier marching on the shelf.
                int s = k - 110;
                fixed feet;
                bool stomped = s >= 26;
                fixed soldier_x = 30 + (s < 26 ? fixed(s) / 4 : fixed(26) / 4);

                if(! stomped)
                {
                    feet = fixed(-8) + s * s * fixed(0.07);
                }
                else
                {
                    int u = s - 26;
                    feet = (SURF - 20) - fixed(u) * 4 + u * u * fixed(0.12);
                }

                _foe->set_item(bn::sprite_items::climb_soldier, stomped ? 2 : (s / 12) % 2);
                show(_foe, soldier_x, SURF - 16);
                player(stomped && s < 40 ? sb::FRAME_CHEER : sb::FRAME_SIDE_WALK_B, soldier_x + 2, feet, false);

                if(stomped && s < 40)
                {
                    show(_star, soldier_x, SURF - 20);
                }
            }

            return state;
        }

        // ---- Platforms: a jack-in-the-box throws you up, gingerbread breaks, a cloud puff pops.
        sb::controls_state act_platforms(int t)
        {
            sb::controls_state state;
            constexpr int SURF = 50;
            int k = t % 240;
            int part = k / 80;
            int s = k % 80;

            if(part == 0)
            {
                // Fall onto the box, it pops, and up you go out of the top.
                shelf(0, F_SHELF, 36, SURF);
                bool popped = s >= 22;
                _box->set_tiles(bn::sprite_items::climb_spring.tiles_item(), popped ? 1 : 0);
                show(_box, 36, SURF - 16);
                fixed feet = popped ? fixed(SURF - SPRING_TOP) - (s - 22) * 3 : fixed(-10) + s * s * fixed(0.1);
                fixed angle = popped ? fixed(((s - 22) * 12) % 360) : fixed(0);
                player(popped ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE_WALK_B, 38, feet, false, angle);
            }
            else if(part == 1)
            {
                // Land on gingerbread: it cracks and falls, and so do you.
                bool broke = s >= 22;
                int frame = ! broke ? F_GINGER : (s < 28 ? F_GINGER_CRACK : F_GINGER_BROKEN);
                fixed drop = broke && s > 28 ? fixed(s - 28) * (s - 28) / 16 : fixed(0);
                shelf(0, frame, 36, SURF + drop);
                fixed feet = fixed(-10) + s * s * fixed(0.1);
                player(sb::FRAME_SIDE_WALK_B, 36, feet, false);
            }
            else
            {
                // A cloud puff: one bounce, and it's gone.
                bool popped = s >= 22;

                if(! popped || s < 36)
                {
                    shelf(0, popped ? F_PUFF_POP : F_PUFF, 36, SURF);
                }

                fixed feet = ! popped ? fixed(-10) + s * s * fixed(0.1) : fixed(SURF) - (s - 22) * 3 +
                             (s - 22) * (s - 22) * fixed(0.1);
                player(popped ? sb::FRAME_SIDE_WALK_A : sb::FRAME_SIDE_WALK_B, 36, feet, false);
            }

            return state;
        }

        // ---- Pause: Start, and the climb stops.
        sb::controls_state act_pause(int t)
        {
            sb::controls_state state;
            constexpr int SURF = 50;
            int lt = t % 90;
            shelf(0, F_SHELF, 36, SURF);
            fixed h = lt < 36 ? hop(lt, 36, 22) : fixed(14);
            player(sb::FRAME_SIDE, 36, SURF - h, false);

            if(lt >= 30 && lt < 40)
            {
                state.pressed = sb::KEY_START;
            }

            if(lt >= 36)
            {
                if(_paused.empty())
                {
                    _paused.set(sb::CONTROLS_SCREEN_X + sb::CONTROLS_SCREEN_W / 2 - 120, sb::CONTROLS_SCREEN_Y + 8 - 80,
                                "Paused", sb::text_color::WHITE, sb::align::CENTER);
                }
            }
            else
            {
                _paused.clear();
            }

            return state;
        }
    };

    // ============================================================================================== results
    // The result box: the height, the best and NEW RECORD!, then Play again / Back to map. Returns true to play again.
    bool show_results(const climb_game& game)
    {
        int m = game.metres();
        // The record first, then the ornament: award_ornament() saves the tier and then waits on its banner, so a
        // power-off during the banner must not lose the record. (The banner plays its jingle: the box then doesn't.)
        bool record = m > 0 && sb::submit_score(sb::GAME_CLIMB, m, sb::player_character());
        bool banner = sb::award_ornament(sb::GAME_CLIMB, 0, m) > 0;

        if(! banner)
        {
            sb::play_jingle(record ? bn::music_items::jingle_record : bn::music_items::jingle_over);
        }

        constexpr int x = 3, y = 1, w = 24, h = 12;
        sb::panel(x, y, w, h);
        sb::label title, result, detail, best, record_label;
        title.set(0, -64, "You fell!", sb::text_color::BLUE, sb::align::CENTER);

        bn::string<32> text("Height: ");
        text.append(sb::to_text(m));
        text.append(" m");
        result.set(0, -48, text, sb::text_color::DARK, sb::align::CENTER);

        bn::string<40> toys("Toys knocked out: ");
        toys.append(sb::to_text(game.stomps()));
        detail.set(0, -34, toys, sb::text_color::DARK, sb::align::CENTER);

        bn::string<48> best_text("{ Best: ");
        best_text.append(sb::climb_best_text(false));

        if(sb::text_width(best_text) > (w - 2) * 8)
        {
            best_text = "{ Best: ";
            best_text.append(sb::to_text(sb::best_score(sb::GAME_CLIMB)));
            best_text.append(" m");
        }

        best.set(0, -18, best_text, sb::text_color::RED, sb::align::CENTER);

        for(int t = 0; t < 50; ++t)
        {
            if(record && t % 20 == 0)
            {
                record_label.set(0, -2, "{ NEW RECORD! {", sb::text_color::YELLOW, sb::align::CENTER);
            }

            sb::update();
        }

        SB_SHOT("climb_results");

        if(record)
        {
            sb::sfx(bn::sound_items::sfx_record);
        }

        constexpr bn::string_view items[] = { "Play again", "Back to map" };
        int choice = sb::menu(8, 13, items, 0, true);
        sb::panel_clear();
        return choice == 0;
    }
}

// The best record on the map, the intro, the High scores screen and the ornament card: "523 m by Adam".
bn::string<40> sb::climb_best_text(bool compact)
{
    bn::string<40> text;
    int best = best_score(GAME_CLIMB);

    if(best > 0)
    {
        text.append(to_text(best));
        text.append(" m");
        text.append(compact ? "  " : " by ");
        text.append(best_name(GAME_CLIMB));
    }

    return text;
}

void sb::climb_run()
{
    bn::bg_palettes::set_transparent_color(ZONE_SKY[0]);

    {
        climb_game game;
        play_music(bn::music_items::catch_song);
        fade_in();

        // How to play: the picture pages (and the next-ornament card) the first time, and in the pause menu.
        climb_controls controls(game);
        bool quit = ! game_intro_pages(GAME_CLIMB, CONTROLS_PAGES, controls);
#ifdef CLIMB_AUTOPILOT
        int run = 0;
#endif

        while(! quit)
        {
            game.show_ready();
            SB_SHOT("climb_ready");

            while(true)
            {
                input in;
                in.left = bn::keypad::left_held();
                in.right = bn::keypad::right_held();
                in.throw_ball = bn::keypad::a_pressed();
                in.start = bn::keypad::start_pressed();
#ifdef CLIMB_AUTOPILOT
                in = game.autopilot();
#endif
#ifdef SB_DEV
                if(bn::keypad::r_pressed())
                {
                    game.call_reindeer();
                }
#endif

                if(in.start || bn::keypad::start_pressed())
                {
                    game.set_hud_visible(false);
                    bool leave = game_pause();
                    game.set_hud_visible(true);

                    if(leave)
                    {
                        quit = true;
                        break;
                    }

                    continue;
                }

                bool playing = game.update(in);
                sb::update();

                if(! playing)
                {
                    break;
                }
            }

            if(quit)
            {
                // Quit mid-climb: the height so far still counts as a record, and an ornament it already reached
                // (its pop-up showed) is kept, with the banner, so it's saved and the map hands it over.
                int m = game.metres();

                if(m > 0)
                {
                    submit_score(GAME_CLIMB, m, player_character());
                }

                if(progress::tier_for_result(GAME_CLIMB, 0, m) > progress::earned_tier(GAME_CLIMB))
                {
                    game.clear_hud();
                    award_ornament(GAME_CLIMB, 0, m);
                }

                break;
            }

#ifdef CLIMB_AUTOPILOT
            ++run;
            BN_LOG("climb: run ", run, " end height ", game.metres(), " frames ", game.frames(), " toys ",
                   game.stomps(), " hits ", game.hits());
            submit_score(GAME_CLIMB, game.metres(), player_character());
            progress::report_result(GAME_CLIMB, 0, game.metres());
            game.reset();
            continue;
#endif

            game.clear_hud();
            bool again = show_results(game);

            if(! again)
            {
                break;
            }

            game.reset();
            play_music(bn::music_items::catch_song);
        }

        fade_out();
        game.clear_hud();
        set_controls_pages({}, nullptr);    // the pause menu forgets the pages (they point at `controls`)
        bn::blending::set_transparency_alpha(1);
    }

    panel_clear();
}
