// Winter Derby's how to play: the picture controls pages (see horse_howto.h).
//
// Every page is acted out in the Miyoo's screen by a little horse (the game's own sprites at 3/4 size, so a jump
// fits in the 72x56 screen) on the track of the scene that's alive (ride::howto_track()). The ride is the game's
// own physics (jump_path(), the same gravity and hold), so what the pages show is what happens in the game, and
// the Miyoo's A button stays lit for as long as the little rider holds it: a tap for a small fence, a long hold for
// a tall one.
//
// Wording: decisions 0018, 0025 and 0032 (Jingle Flap and Ping Pong are the model): 1-2 word headers, "Tap A  small
// fence" rows, one short tip, plain words (no show jumping terms). One page per kind of obstacle (fences, rings, the
// garland); both modes have the same obstacles, so the pages are the same but for the last one. TEXT IN SYNC: these
// pages are the rules. When a rule changes (the knocks, the hold, the duck), change the page here too, and the hint
// line / banners in horse_jumps.cpp and the results in horse_arena.cpp or horse_xc.cpp.
#include "horse_howto.h"

#include "bn_math.h"
#include "bn_string.h"

#include "bn_sprite_items_horse_fences.h"
#include "bn_sprite_items_horse_horse.h"
#include "bn_sprite_items_horse_notes.h"
#include "bn_sprite_items_horse_pins.h"
#include "bn_sprite_items_horse_rings.h"

#include "horse_jumps.h"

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
        constexpr sb::controls_label RING_LABELS[] = {
            { sb::KEY_A, "Tap A", "low ring" }, { sb::KEY_A, "Hold A", "high ring" },
        };
        constexpr sb::controls_label DUCK_LABELS[] = {
            { sb::KEY_B, "Hold B", "duck" }, { 0, "", "under garlands" }, { 0, "", "and go faster" },
        };
        constexpr sb::controls_label KNOCK_LABELS[] = {
            { 0, "Too low", "knocked" }, { 0, "Too high", "fine," }, { 0, "", "except for rings" },
        };
        constexpr sb::controls_label PAUSE_LABELS[] = {
            { sb::KEY_START, "Start", "Pause" }, { 0, "", "Change level" }, { 0, "", "How to play" },
        };
        constexpr sb::controls_label OUT_LABELS[] = {
            { 0, "3", "knocked: out" }, { sb::KEY_START, "Start", "Pause" },
        };

        constexpr sb::controls_page COURSE_PAGES[] = {
            { "Jump", JUMP_LABELS, "Jump higher over the tall fences!", sb::KEY_A },
            { "Rings", RING_LABELS, "Jump through the middle!", sb::KEY_A },
            { "Duck", DUCK_LABELS, "Hold B until you're past it.", sb::KEY_B },
            { "Knocked", KNOCK_LABELS, "Knock down as few as you can.", sb::KEY_A },
            { "Pause", PAUSE_LABELS, "Easy: a pin shows where to jump.", sb::KEY_START },
        };

        constexpr sb::controls_page CROSS_COUNTRY_PAGES[] = {
            { "Jump", JUMP_LABELS, "Jump higher over the tall fences!", sb::KEY_A },
            { "Rings", RING_LABELS, "Jump through the middle!", sb::KEY_A },
            { "Duck", DUCK_LABELS, "Hold B until you're past it.", sb::KEY_B },
            { "Knocks", OUT_LABELS, "1 point for every obstacle you clear.", sb::KEY_START },
        };

        // What each page acts out.
        enum act
        {
            ACT_JUMP, ACT_RINGS, ACT_DUCK, ACT_KNOCKED, ACT_PAUSE, ACT_OUT
        };

        constexpr int COURSE_ACTS[] = { ACT_JUMP, ACT_RINGS, ACT_DUCK, ACT_KNOCKED, ACT_PAUSE };
        constexpr int CROSS_COUNTRY_ACTS[] = { ACT_JUMP, ACT_RINGS, ACT_DUCK, ACT_OUT };

        // horse_fences elements (horse_jumps.h: 3 frames each, standing / falling / down).
        enum element
        {
            E_SMALL_RED = K_SMALL_RED, E_SMALL_BLUE = K_SMALL_BLUE, E_TALL_BLUE = K_TALL_BLUE,
            E_TALL_RED = K_TALL_RED, E_WALL = K_WALL, E_GARLAND = K_GARLAND
        };

        constexpr int SMALL_TOP = 15;               // a small fence's top pole (horse_jumps.cpp: TYPES)
        constexpr int TALL_TOP = 25;                // a tall fence's
        constexpr int RING_LOW_UP = 40;             // the rings' middles (horse_jumps.cpp)
        constexpr int RING_HIGH_UP = 58;

        // ---- The little scene
        constexpr bn::fixed SCALE = 0.75;
        constexpr int HORSE_LX = 20;                // the horse's middle in the Miyoo's screen (0..72 across)
        constexpr int GROUND_LY = 44;               // the hoof line (0..56 down), before the camera follows a jump
        constexpr int TRACK_HOOF_Y = 140;           // the hoof line on the game screen (GROUND_Y + 80)
        constexpr int RIDER_DX = -2;                // as in horse_ride.cpp
        constexpr int RIDER_DY = -21;
        constexpr int FENCE_UP = 23;                // a 32x64 show jumping fence's middle above the ground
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
        _rider.emplace(2, Z_RIDER, SCALE);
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
            state = act_jump(t);
            break;
        case ACT_RINGS:
            state = act_rings(t);
            break;
        case ACT_DUCK:
            state = act_duck(t);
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
        _duck = false;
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

        if(_air)
        {
            _duck = false;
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

    void howto::add_prop(const bn::sprite_item& item, int frame, int x, int up, bool scaled, int z)
    {
        bn::sprite_ptr sprite = item.create_sprite(0, 0, frame);
        sprite.set_bg_priority(2);
        sprite.set_z_order(z >= 0 ? z : scaled ? Z_PROP : Z_OVERLAY);

        if(scaled)
        {
            sprite.set_affine_mat(*_mat);
        }

        _props.push_back({ bn::move(sprite), x, up, scaled, false });
    }

    void howto::add_fence(int element, int x)
    {
        add_prop(bn::sprite_items::horse_fences, element * 3, x, FENCE_UP);
        // The near half in front of the rider, as in the game (horse_jumps.h: FRONT_FRAME).
        add_prop(bn::sprite_items::horse_fences, FRONT_FRAME + element * 3, x, FENCE_UP, true, 0);
    }

    void howto::set_fence_state(int index, int element, int state)
    {
        _props[index].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(), element * 3 + state);
        _props[index + 1].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(),
                                           FRONT_FRAME + element * 3 + state);
    }

    void howto::add_ring(bool high, int x)
    {
        int up = high ? RING_HIGH_UP : RING_LOW_UP;
        add_prop(bn::sprite_items::horse_rings, 0, x, up);
        add_prop(bn::sprite_items::horse_rings, 1, x, up, true, 0);    // the near half: in front of the rider
    }

    void howto::knock_ring(int index)
    {
        _props[index].sprite.set_tiles(bn::sprite_items::horse_rings.tiles_item(), 2);
        _props[index].up = FENCE_UP;
        // Its near half stays in front on the ground, so the hooves run over it (horse_rings frame 3).
        _props[index + 1].sprite.set_tiles(bn::sprite_items::horse_rings.tiles_item(), 3);
        _props[index + 1].up = FENCE_UP;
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
        _horse->set_tiles(bn::sprite_items::horse_horse.tiles_item(), dressed_frame(_frame));
        _horse->set_position(bx(HORSE_LX), by(horse_ly));
        _rider->place(bx(HORSE_LX + RIDER_DX * SCALE), by(horse_ly + (RIDER_DY + FRAME_BOB[_frame]) * SCALE), _duck);

        for(prop& p : _props)
        {
            if(! p.scaled)
            {
                continue;       // (placed by the act)
            }

            bn::fixed lx = HORSE_LX + (p.x - _d) * SCALE;
            p.sprite.set_position(bx(lx), by(ground_ly - p.up * SCALE));
            p.sprite.set_visible(lx > -40 && lx < 112 && ! p.hidden);
        }

    }

    // ------------------------------------------------------------------------------------------- the acts
    // Jump: a tap over a small red fence, then a long hold (A stays lit) over a tall blue one.
    sb::controls_state howto::act_jump(int t)
    {
        constexpr int PERIOD = 190;
        constexpr int FIRST = 110, SECOND = 330;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(t / PERIOD);
            add_fence(E_SMALL_RED, FIRST);
            add_fence(E_TALL_BLUE, SECOND);
            plan(FIRST, TAP);
            plan(SECOND, LONG);
        }

        drive(state);
        return state;
    }

    // Rings: a tap through a low ring, then a long hold through a high one.
    sb::controls_state howto::act_rings(int t)
    {
        constexpr int PERIOD = 190;
        constexpr int FIRST = 110, SECOND = 330;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(t / PERIOD);
            add_ring(false, FIRST);
            add_ring(true, SECOND);
            plan(FIRST, TAP);
            plan(SECOND, LONG);
        }

        drive(state);
        return state;
    }

    // Duck: B (lit) from just before the garland until the rider is past it.
    sb::controls_state howto::act_duck(int t)
    {
        constexpr int PERIOD = 150;
        constexpr int X = 120;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(t / PERIOD);
            add_fence(E_GARLAND, X);        // (its near post in front of the rider: decision 0060)
        }

        int d = _d.integer();
        _duck = d >= X - 24 && d <= X + 18;

        if(_duck)
        {
            state.pressed |= sb::KEY_B;
        }

        // The duck dash (decision 0043): a little faster while down, eased in and out as in the game.
        bn::fixed top = ride::top_speed(SPEED);
        bn::fixed step = (top - SPEED) / DUCK_BOOST_IN;
        _speed = _duck ? bn::min(top, _speed + step) : bn::max(SPEED, _speed - step);

        drive(state);
        return state;
    }

    // Knocked, in turn: a tap at a tall fence (too low: the pole comes down, "Too low!"), a long hold over a small
    // fence (too high: fine, it just flies over, "Fine!"), then a long hold at a low ring (too high: the ring comes
    // down, "Too high!"). The captions sit at the top right, clear of the rider's head.
    sb::controls_state howto::act_knocked(int t)
    {
        constexpr int PERIOD = 150;
        constexpr int X = 130;
        int loop = t / PERIOD;
        int k = t % PERIOD;
        int which = loop % 3;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(loop);

            if(which == 2)
            {
                add_ring(false, X);
            }
            else
            {
                add_fence(which == 1 ? E_SMALL_BLUE : E_TALL_RED, X);
            }

            plan(X, which == 0 ? TAP : LONG);
        }

        bool landed = drive(state);

        if(which == 1)
        {
            if(landed && ! _done[0])
            {
                _done[0] = true;
                note2("Fine!", sb::text_color::WHITE);
            }

            return state;
        }

        if(which == 2)
        {
            if(! _done[0] && _d.integer() >= X)
            {
                _done[0] = true;

                if(_h.integer() > obstacle_info(K_RING_LOW).top)
                {
                    knock_ring(0);
                    _pose = KNOCKED_POSE;
                    note2("Too high!", sb::text_color::RED);
                }
            }

            return state;
        }

        if(! _done[0] && bn::abs(_d.integer() - X) < HORSE_HALF + 6 && _h < TALL_TOP - HIT_TOLERANCE)
        {
            _done[0] = true;
            _mark = k;
            set_fence_state(0, E_TALL_RED, 1);
            _pose = KNOCKED_POSE;
            note2("Too low!", sb::text_color::RED);
        }
        else if(_done[0] && k == _mark + 10)
        {
            set_fence_state(0, E_TALL_RED, 2);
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

    // Cross-country: a late tap clips a small fence (knocked); the horseshoes at the top go dim, three and you're
    // out. Then Start pauses.
    sb::controls_state howto::act_out(int t)
    {
        constexpr int PERIOD = 150;
        constexpr int FENCE = 110;
        int loop = t / PERIOD;
        int k = t % PERIOD;
        int knock = loop % 3;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(loop);
            add_fence(E_SMALL_RED, FENCE);
            plan(FENCE + 22, TAP);      // too late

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

        if(! _done[0] && bn::abs(_d.integer() - FENCE) < HORSE_HALF + 6 && _h < SMALL_TOP - HIT_TOLERANCE)
        {
            _done[0] = true;
            _mark = k;
            set_fence_state(0, E_SMALL_RED, 1);
            _shoes[knock].set_tiles(bn::sprite_items::horse_notes.tiles_item(), 1);
            _pose = KNOCKED_POSE;
            note(knock == 2 ? "Out!" : "Knocked!", sb::text_color::RED);
        }
        else if(_done[0] && k == _mark + 10)
        {
            set_fence_state(0, E_SMALL_RED, 2);
        }

        return state;
    }
}
