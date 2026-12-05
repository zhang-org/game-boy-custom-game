// Show Jumping's how to play: the picture controls pages (see horse_howto.h).
//
// Every page is acted out in the Miyoo's screen by a little horse (the game's own sprites at 3/4 size, so a jump
// fits in the 72x56 screen) on the track of the scene that's alive (ride::howto_track()). The ride is the game's
// own physics (jump_path(), the same gravity and hold), so what the pages show is what happens in the game, and
// the Miyoo's A button stays lit for as long as the little rider holds it: a tap for a small fence, a long hold for
// a tall one.
//
// Wording: decisions 0018 and 0025 (Jingle Flap and Ping Pong are the model): 1-2 word headers, "Tap A  small
// fence" rows, one short tip, plain words (no show jumping terms). TEXT IN SYNC: these pages are the rules. When a
// rule changes (the knocks, the hold), change the page here too, and the hint line / results in horse_arena.cpp or
// horse_xc.cpp.
#include "horse_howto.h"

#include "bn_math.h"
#include "bn_string.h"

#include "bn_sprite_items_horse_fences.h"
#include "bn_sprite_items_horse_horse.h"
#include "bn_sprite_items_horse_notes.h"
#include "bn_sprite_items_horse_obstacles.h"
#include "bn_sprite_items_horse_pins.h"
#include "bn_sprite_items_horse_xc.h"

#include "sb_characters.h"
#include "sb_core.h"

namespace sb::horse
{
    namespace
    {
        // ---- The pages (sb_controls.h). Keep them in step with the rules (see the top of this file).
        constexpr sb::controls_label JUMP_LABELS[] = {
            { sb::KEY_A, "Tap A", "small fence" }, { sb::KEY_A, "Hold A", "tall fence" },
        };
        constexpr sb::controls_label KNOCK_LABELS[] = {
            { 0, "Too low", "pole down" }, { 0, "Too high", "fine!" },
        };
        constexpr sb::controls_label PAUSE_LABELS[] = {
            { sb::KEY_START, "Start", "Pause" }, { 0, "", "Change level" }, { 0, "", "How to play" },
        };
        constexpr sb::controls_label XC_JUMP_LABELS[] = {
            { sb::KEY_A, "Tap A", "log" }, { sb::KEY_A, "Hold A", "tall fence" },
        };
        constexpr sb::controls_label OUT_LABELS[] = {
            { 0, "3", "knocked: out" }, { sb::KEY_START, "Start", "Pause" },
        };

        constexpr sb::controls_page COURSE_PAGES[] = {
            { "Jump", JUMP_LABELS, "Jump higher over the tall fences!", sb::KEY_A },
            { "Knocked", KNOCK_LABELS, "Knock as few poles as you can.", sb::KEY_A },
            { "Pause", PAUSE_LABELS, "Easy: a pin shows where to jump.", sb::KEY_START },
        };

        constexpr sb::controls_page CROSS_COUNTRY_PAGES[] = {
            { "Jump", XC_JUMP_LABELS, "Rails and walls are tall fences.", sb::KEY_A },
            { "Knocks", OUT_LABELS, "Jumps in a row score more.", sb::KEY_START },
        };

        // What each page acts out.
        enum act
        {
            ACT_JUMP, ACT_JUMP_XC, ACT_KNOCKED, ACT_PAUSE, ACT_OUT
        };

        constexpr int COURSE_ACTS[] = { ACT_JUMP, ACT_KNOCKED, ACT_PAUSE };
        constexpr int CROSS_COUNTRY_ACTS[] = { ACT_JUMP_XC, ACT_OUT };

        // horse_fences elements (as horse_arena.cpp: 3 frames each, standing / falling / down).
        enum element
        {
            E_SMALL_RED = 0, E_SMALL_BLUE = 1, E_TALL_BLUE = 2, E_TALL_RED = 3, E_WALL = 4
        };

        constexpr int TALL_TOP = 25;                // a tall fence's top pole (horse_arena.cpp: TYPES)
        constexpr int LOG_TOP = 14;                 // the log's (horse_xc.cpp: KINDS)

        // ---- The little scene
        constexpr bn::fixed SCALE = 0.75;
        constexpr int HORSE_LX = 20;                // the horse's middle in the Miyoo's screen (0..72 across)
        constexpr int GROUND_LY = 44;               // the hoof line (0..56 down), before the camera follows a jump
        constexpr int TRACK_HOOF_Y = 140;           // the hoof line on the game screen (GROUND_Y + 80)
        constexpr int RIDER_DX = -2;                // as in horse_ride.cpp
        constexpr int RIDER_DY = -21;
        constexpr int FENCE_UP = 23;                // a 32x64 show jumping fence's middle above the ground
        constexpr int XC_UP = 15;                   // a 32x32 cross-country log's, or the 16x32 post and rails'
        constexpr int NOTE_X = 70;                  // the short value (1): right-aligned here, at the top
        constexpr int NOTE_Y = 8;                   // ... clear of the rider's head (at most ~8 characters)
        constexpr int CAUSE_Y = 50;                 // what happened (Knocked!): centred under the hooves
        constexpr int Z_PROP = Z_BACK;
        constexpr int Z_RIDER = Z_FRONT;
        constexpr int Z_OVERLAY = Z_FRONT;
        constexpr bn::fixed SPEED = 2.4;            // the little horse's gallop (the game's Medium)
        constexpr int TAP = 3;                      // frames A is held for a tap
        constexpr int LONG = HOLD_MAX;              // ... and for a long hold

        enum horse_frame
        {
            HF_GALLOP = 0, HF_JUMP = 4, HF_DUCK = 5, HF_STAND = 6
        };

        constexpr int KNOCKED_POSE = 10;            // the head-down pose after a knock (as the game's)

        constexpr int FRAME_BOB[] = { -1, 0, 1, 0, -1, 2, 0 };

        int bx(bn::fixed lx)
        {
            return sb::CONTROLS_SCREEN_X + lx.round_integer() - 120;
        }

        int by(bn::fixed ly)
        {
            return sb::CONTROLS_SCREEN_Y + ly.round_integer() - 80;
        }
    }

    bn::span<const sb::controls_page> howto::pages() const
    {
        return _set == HOWTO_CROSS_COUNTRY ? bn::span<const sb::controls_page>(CROSS_COUNTRY_PAGES) :
                                             bn::span<const sb::controls_page>(COURSE_PAGES);
    }

    void howto::open()
    {
        _open = true;

        if(_scene)
        {
            _scene->set_scene_visible(false);
            _scene->riding().howto_open();
        }

        _mat = bn::sprite_affine_mat_ptr::create();
        _mat->set_scale(SCALE);
        _horse = bn::sprite_items::horse_horse.create_sprite(0, 0, HF_STAND);
        _horse->set_bg_priority(2);
        _horse->set_z_order(Z_HORSE);
        _horse->set_affine_mat(*_mat);
        _rider = sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_SIDE_SIT);
        _rider->set_bg_priority(2);
        _rider->set_z_order(Z_RIDER);
        _rider->set_affine_mat(*_mat);
        _act = -1;
        _loop = -1;
    }

    void howto::close()
    {
        _props.clear();
        _shoes.clear();
        _plans.clear();
        _extra.reset();
        _horse.reset();
        _rider.reset();
        _mat.reset();
        _note.clear();
        _note2.clear();
        _act = -1;
        _loop = -1;

        if(_open && _scene)
        {
            _scene->riding().howto_close();
            _scene->set_scene_visible(true);
        }

        _open = false;
    }

    sb::controls_state howto::frame(int page, int t)
    {
        const int* acts = _set == HOWTO_CROSS_COUNTRY ? CROSS_COUNTRY_ACTS : COURSE_ACTS;
        int a = acts[page];

        if(a != _act)
        {
            _act = a;
            _loop = -1;         // the act starts over (build() at its first frame)
        }

        sb::controls_state state;

        switch(a)
        {
        case ACT_JUMP:
            state = act_jump(t, false);
            break;
        case ACT_JUMP_XC:
            state = act_jump(t, true);
            break;
        case ACT_KNOCKED:
            state = act_knocked(t);
            break;
        case ACT_PAUSE:
            state = act_pause(t);
            break;
        default:
            state = act_out(t);
            break;
        }

        draw_all();
        return state;
    }

    // ------------------------------------------------------------------------------------- the little ride
    // A new loop of an act: everything of the last one goes.
    void howto::build(int loop)
    {
        _loop = loop;
        _props.clear();
        _shoes.clear();
        _plans.clear();
        _extra.reset();
        _note.clear();
        _note2.clear();
        _mark = 0;

        for(bool& done : _done)
        {
            done = false;
        }

        reset_ride(SPEED);
    }

    void howto::reset_ride(bn::fixed speed)
    {
        _d = 0;
        _speed = speed;
        _h = 0;
        _vy = 0;
        _anim = 0;
        _air = false;
        _holding = false;
        _hold_t = 0;
        _held = -1;
        _hold_for = 0;
        _pose = 0;
        _frame = HF_GALLOP;
    }

    void howto::plan(int fence_x, int hold)
    {
        _plans.push_back({ fence_x - jump_path(hold, _speed).to_apex, hold });
    }

    bool howto::drive(sb::controls_state& state)
    {
        bool pressed = false;
        bool held = false;

        if(_held >= 0)
        {
            held = _held < _hold_for;
            ++_held;

            if(! held)
            {
                _held = -1;
            }
        }
        else
        {
            for(const jump_plan& p : _plans)
            {
                if(_d < p.at && _d + _speed >= p.at)
                {
                    pressed = true;
                    held = true;
                    _held = 0;
                    _hold_for = p.hold;
                }
            }
        }

        if(held)
        {
            state.pressed |= sb::KEY_A;
        }

        return ride_step(pressed, held);
    }

    // The game's physics (ride::physics() in horse_ride.cpp), without the landing stride.
    bool howto::ride_step(bool pressed, bool held)
    {
        bool landed = false;

        if(_pose > 0)
        {
            --_pose;
        }

        _d += _speed;

        if(! _air)
        {
            if(pressed)
            {
                _air = true;
                _holding = held;
                _hold_t = 0;
                _vy = JUMP_VY;
            }
            else
            {
                _h = 0;
            }
        }
        else
        {
            if(! held)
            {
                _holding = false;
            }

            ++_hold_t;
            _h += _vy;
            _vy -= _holding && _hold_t <= HOLD_MAX && _vy > 0 ? HOLD_GRAVITY : GRAVITY;

            if(_h <= 0 && _vy < 0)
            {
                _h = 0;
                _vy = 0;
                _air = false;
                landed = true;
            }
        }

        if(_pose > 0)
        {
            _frame = HF_DUCK;
        }
        else if(_air)
        {
            _frame = HF_JUMP;
        }
        else if(_speed < bn::fixed(0.3))
        {
            _frame = HF_STAND;
        }
        else
        {
            _anim += _speed * bn::fixed(0.085);

            if(_anim >= 4)
            {
                _anim -= 4;
            }

            _frame = HF_GALLOP + _anim.integer();
        }

        return landed;
    }

    void howto::add_prop(const bn::sprite_item& item, int frame, int x, int up, bool scaled)
    {
        bn::sprite_ptr sprite = item.create_sprite(0, 0, frame);
        sprite.set_bg_priority(2);
        sprite.set_z_order(scaled ? Z_PROP : Z_OVERLAY);

        if(scaled)
        {
            sprite.set_affine_mat(*_mat);
        }

        _props.push_back({ bn::move(sprite), x, up, scaled });
    }

    void howto::add_fence(int element, int x)
    {
        add_prop(bn::sprite_items::horse_fences, element * 3, x, FENCE_UP);
    }

    // What happened, on the ground strip under the hooves: the whole screen's width (up to ~68 px of text), so it
    // never covers the horse or the rider.
    void howto::note(const char* text, sb::text_color color)
    {
        _note.set(bx(36), by(CAUSE_Y), text, color, sb::align::CENTER);
    }

    // The short value (+4) at the top right, beside the rider's head.
    void howto::note2(const char* text, sb::text_color color)
    {
        _note2.set(bx(NOTE_X), by(NOTE_Y), text, color, sb::align::RIGHT);
    }

    // The last frames of a loop: Start is pressed and the little game stops ("Paused"). True while paused.
    bool howto::pause_blip(int k, int period, sb::controls_state& state)
    {
        if(k >= period - 32 && k < period - 22)
        {
            state.pressed |= sb::KEY_START;
        }

        if(k == period - 27)
        {
            _note2.clear();
            note("Paused");
        }

        return k >= period - 27;
    }

    void howto::draw_all()
    {
        if(! _horse || ! _scene)
        {
            return;
        }

        // The camera follows a third of a jump up, so the rider stays in the little screen.
        bn::fixed cam = _h * SCALE / 3;
        bn::fixed ground_ly = GROUND_LY + cam;
        _scene->riding().howto_track((_d * SCALE).integer(), 0, TRACK_HOOF_Y - ground_ly.round_integer());

        bn::fixed horse_ly = ground_ly - (15 + _h) * SCALE;
        _horse->set_tiles(bn::sprite_items::horse_horse.tiles_item(), _frame);
        _horse->set_position(bx(HORSE_LX), by(horse_ly));
        _rider->set_position(bx(HORSE_LX + RIDER_DX * SCALE), by(horse_ly + (RIDER_DY + FRAME_BOB[_frame]) * SCALE));

        for(prop& p : _props)
        {
            if(! p.scaled)
            {
                continue;       // (placed by the act)
            }

            bn::fixed lx = HORSE_LX + (p.x - _d) * SCALE;
            p.sprite.set_position(bx(lx), by(ground_ly - p.up * SCALE));
            p.sprite.set_visible(lx > -40 && lx < 112);
        }

    }

    // ------------------------------------------------------------------------------------------- the acts
    // Jump: a tap over a small fence, then a long hold (A stays lit) over a tall one. The arena: a small red fence,
    // then a tall blue one. Cross-country: a log (a tap), then a post and rails.
    sb::controls_state howto::act_jump(int t, bool cross_country)
    {
        constexpr int PERIOD = 190;
        constexpr int FIRST = 110, SECOND = 330;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(t / PERIOD);

            if(cross_country)
            {
                add_prop(bn::sprite_items::horse_xc, 0, FIRST, XC_UP);
                add_prop(bn::sprite_items::horse_obstacles, 1, SECOND, XC_UP);
            }
            else
            {
                add_fence(E_SMALL_RED, FIRST);
                add_fence(E_TALL_BLUE, SECOND);
            }

            plan(FIRST, TAP);
            plan(SECOND, LONG);
        }

        drive(state);
        return state;
    }

    // Knocked: every other loop, a tap at a tall fence (too low: the pole comes down, "Too low!"), then a long hold
    // over a small fence (too high: fine, it just flies over, "Fine!"). Both captions sit at the top right, clear of
    // the rider's head: on the ground strip they ran over the hooves and the falling pole.
    sb::controls_state howto::act_knocked(int t)
    {
        constexpr int PERIOD = 150;
        constexpr int X = 130;
        int loop = t / PERIOD;
        int k = t % PERIOD;
        bool too_big = loop % 2 == 1;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(loop);
            add_fence(too_big ? E_SMALL_BLUE : E_TALL_RED, X);
            plan(X, too_big ? LONG : TAP);
        }

        bool landed = drive(state);

        if(too_big)
        {
            if(landed && ! _done[0])
            {
                _done[0] = true;
                note2("Fine!", sb::text_color::WHITE);
            }

            return state;
        }

        if(! _done[0] && bn::abs(_d.integer() - X) < HORSE_HALF + 6 && _h < TALL_TOP - HIT_TOLERANCE)
        {
            _done[0] = true;
            _mark = k;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(), E_TALL_RED * 3 + 1);
            _pose = KNOCKED_POSE;
            note2("Too low!", sb::text_color::RED);
        }
        else if(_done[0] && k == _mark + 10)
        {
            _props[0].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(), E_TALL_RED * 3 + 2);
        }

        return state;
    }

    // Pause: the takeoff pin (Easy's helper) in front of a small fence, the jump from it, then Start pauses.
    sb::controls_state howto::act_pause(int t)
    {
        constexpr int PERIOD = 160;
        constexpr int X = 120;
        int k = t % PERIOD;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(t / PERIOD);
            add_fence(E_SMALL_RED, X);
            plan(X, TAP);
            _extra = bn::sprite_items::horse_pins.create_sprite(0, 0, 0);
            _extra->set_bg_priority(2);
            _extra->set_z_order(Z_OVERLAY);
        }

        if(pause_blip(k, PERIOD, state))
        {
            return state;
        }

        drive(state);

        if(_extra)
        {
            int spot = _plans.empty() ? -1 : _plans[0].at;
            bn::fixed lx = HORSE_LX + (spot - _d) * SCALE;
            _extra->set_position(bx(lx), by(GROUND_LY + 4));
            _extra->set_visible(spot >= 0 && _d < spot && ! _air && lx < 72);
        }

        return state;
    }

    // Cross-country: a late tap clips the log (knocked); the horseshoes at the top go dim, three and you're out.
    // Then Start pauses.
    sb::controls_state howto::act_out(int t)
    {
        constexpr int PERIOD = 150;
        constexpr int LOG = 110;
        int loop = t / PERIOD;
        int k = t % PERIOD;
        int knock = loop % 3;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(loop);
            add_prop(bn::sprite_items::horse_xc, 0, LOG, XC_UP);
            plan(LOG + 22, TAP);        // too late

            for(int i = 0; i < 3; ++i)
            {
                bn::sprite_ptr shoe = bn::sprite_items::horse_notes.create_sprite(bx(34 + i * 14), by(8),
                                                                                    i < knock ? 1 : 0);
                shoe.set_bg_priority(2);
                shoe.set_z_order(Z_OVERLAY);
                _shoes.push_back(bn::move(shoe));
            }
        }

        if(pause_blip(k, PERIOD, state))
        {
            return state;
        }

        drive(state);

        if(! _done[0] && bn::abs(_d.integer() - LOG) < HORSE_HALF + 11 && _h < LOG_TOP - HIT_TOLERANCE)
        {
            _done[0] = true;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_xc.tiles_item(), 1);
            _shoes[knock].set_tiles(bn::sprite_items::horse_notes.tiles_item(), 1);
            _pose = KNOCKED_POSE;
            note(knock == 2 ? "Out!" : "Knocked!", sb::text_color::RED);
        }

        return state;
    }
}
