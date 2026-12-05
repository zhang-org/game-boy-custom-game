// Show Jumping's how to play: the picture controls pages (see horse_howto.h).
//
// Every page is acted out in the Miyoo's screen by a little horse (the game's own sprites at 3/4 size, so a jump
// fits in the 72x56 screen) on the track of the scene that's alive (ride::howto_track()). The ride is the game's
// own physics (jump_path(), the same gravity and hold), so what the pages show is what happens in the game, and
// the Miyoo's A button stays lit for as long as the little rider holds it: a tap for the vertical, a long hold for
// the oxer.
//
// Wording: decision 0018 (Jingle Flap and Ping Pong are the model): 1-2 word headers, "A  Jump" rows, one short
// tip. TEXT IN SYNC: these pages are the rules. When a rule changes (faults, strikes, the hold), change the page
// here too, and the hint line / results in horse_arena.cpp or horse_xc.cpp.
#include "horse_howto.h"

#include "bn_math.h"
#include "bn_sprite_text_generator.h"
#include "bn_string.h"

#include "bn_sprite_items_horse_ditch.h"
#include "bn_sprite_items_horse_fences.h"
#include "bn_sprite_items_horse_horse.h"
#include "bn_sprite_items_horse_notes.h"
#include "bn_sprite_items_horse_pins.h"
#include "bn_sprite_items_horse_water.h"
#include "bn_sprite_items_horse_xc.h"
#include "bn_sprite_items_horse_xc_ditch.h"
#include "bn_sprite_palette_items_font_pal_white.h"

#include "sb_characters.h"
#include "sb_core.h"

namespace sb::horse
{
    namespace
    {
        // ---- The pages (sb_controls.h). Keep them in step with the rules (see the top of this file).
        constexpr sb::controls_label JUMP_LABELS[] = {
            { sb::KEY_A, "A", "Jump" }, { sb::KEY_A, "Hold A", "higher" },
        };
        constexpr sb::controls_label FAULTS_LABELS[] = {
            { 0, "4", "Knockdown" }, { 0, "4", "Water" },
        };
        constexpr sb::controls_label DOUBLE_LABELS[] = {
            { 0, "5a 5b", "a double" },
        };
        constexpr sb::controls_label PAUSE_LABELS[] = {
            { sb::KEY_START, "Start", "Pause" }, { 0, "", "How to play" },
        };
        constexpr sb::controls_label BANKS_LABELS[] = {
            { sb::KEY_A, "A", "Up the bank" },
        };
        constexpr sb::controls_label STRIKES_LABELS[] = {
            { 0, "3", "strikes: out" }, { sb::KEY_START, "Start", "Pause" },
        };

        constexpr sb::controls_page COURSE_PAGES[] = {
            { "Jump", JUMP_LABELS, "Low fence: just tap. Too big? A stumble!", sb::KEY_A },
            { "Faults", FAULTS_LABELS, "No faults: a clear round!", 0 },
            { "Doubles", DOUBLE_LABELS, "One stride apart: don't jump too big!", sb::KEY_A },
            { "Pause", PAUSE_LABELS, "Easy: a pin shows where to jump.", sb::KEY_START },
        };

        constexpr sb::controls_page CROSS_COUNTRY_PAGES[] = {
            { "Jump", JUMP_LABELS, "Log: just tap. Too big? A stumble!", sb::KEY_A },
            { "Banks", BANKS_LABELS, "Ditch or water: land past it.", sb::KEY_A },
            { "Strikes", STRIKES_LABELS, "Clean jumps in a row score more.", sb::KEY_START },
        };

        // What each page acts out.
        enum act
        {
            ACT_JUMP, ACT_JUMP_XC, ACT_FAULTS, ACT_DOUBLE, ACT_PAUSE, ACT_BANKS, ACT_STRIKES
        };

        constexpr int COURSE_ACTS[] = { ACT_JUMP, ACT_FAULTS, ACT_DOUBLE, ACT_PAUSE };
        constexpr int CROSS_COUNTRY_ACTS[] = { ACT_JUMP_XC, ACT_BANKS, ACT_STRIKES };

        // horse_fences elements (as horse_arena.cpp: 3 frames each, standing / falling / down).
        enum element
        {
            E_VERTICAL = 0, E_TALL = 1, E_OXER_FRONT = 3, E_OXER_BACK = 4
        };

        // ---- The little scene
        constexpr bn::fixed SCALE = 0.75;
        constexpr int HORSE_LX = 20;                // the horse's middle in the Miyoo's screen (0..72 across)
        constexpr int GROUND_LY = 44;               // the hoof line (0..56 down), before the camera follows a jump
        constexpr int TRACK_HOOF_Y = 140;           // the hoof line on the game screen (GROUND_Y + 80)
        constexpr int RIDER_DX = -2;                // as in horse_ride.cpp
        constexpr int RIDER_DY = -21;
        constexpr int FENCE_UP = 23;                // a 32x64 show jumping fence's middle above the ground
        constexpr int XC_UP = 15;                   // a 32x32 cross-country log's or bank's
        constexpr int GAP_UP = 7;                   // the water's and the ditch's
        constexpr int NOTE_X = 70;                  // the short value (+4): right-aligned here, at the top
        constexpr int NOTE_Y = 8;                   // ... clear of the rider (keep it to ~4 characters)
        constexpr int CAUSE_Y = 50;                 // what happened (Knockdown): centred under the hooves
        constexpr int Z_PROP = Z_BACK;
        constexpr int Z_RIDER = Z_FRONT;
        constexpr int Z_OVERLAY = Z_FRONT;
        constexpr bn::fixed SPEED = 2.4;            // the little horse's gallop (the game's Medium)
        constexpr int TAP = 3;                      // frames A is held for a tap
        constexpr int LONG = HOLD_MAX;              // ... and for a long hold

        enum horse_frame
        {
            HF_GALLOP = 0, HF_JUMP = 4, HF_STUMBLE = 5, HF_STAND = 6
        };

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
        _plates.clear();
        _plate_x.clear();
        _plate_dx.clear();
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
        case ACT_FAULTS:
            state = act_faults(t);
            break;
        case ACT_DOUBLE:
            state = act_double(t);
            break;
        case ACT_PAUSE:
            state = act_pause(t);
            break;
        case ACT_BANKS:
            state = act_banks(t);
            break;
        default:
            state = act_strikes(t);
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
        _plates.clear();
        _plate_x.clear();
        _plate_dx.clear();
        _shoes.clear();
        _plans.clear();
        _extra.reset();
        _note.clear();
        _note2.clear();
        _bank_x0 = 0;
        _bank_x1 = -1;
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

    int howto::ground(int x) const
    {
        return x >= _bank_x0 && x <= _bank_x1 ? 14 : 0;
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
        int g = ground(_d.integer());

        if(! _air)
        {
            if(pressed)
            {
                _air = true;
                _holding = held;
                _hold_t = 0;
                _vy = JUMP_VY;
            }
            else if(_h > g)
            {
                _air = true;    // rode off the end of a bank: drop down
                _holding = false;
                _vy = 0;
            }
            else
            {
                _h = g;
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

            if(_h <= g && _vy < 0)
            {
                _h = g;
                _vy = 0;
                _air = false;
                landed = true;
            }
        }

        if(_pose > 0)
        {
            _frame = HF_STUMBLE;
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

    // After a fault the little horse slows down, like the game's stumble.
    void howto::slow_after_fault()
    {
        if(_speed > 1 && _pose == 0)
        {
            _speed -= bn::fixed(0.04);
        }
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

    // A number board ("5a") over the fence at world x (unscaled text, like the game's).
    void howto::add_plate(const char* text, int x)
    {
        bn::sprite_text_generator& generator = sb::text_generator();
        generator.set_palette_item(bn::sprite_palette_items::font_pal_white);
        generator.set_bg_priority(2);
        generator.set_center_alignment();
        bn::vector<bn::sprite_ptr, 2> sprites;
        generator.generate(0, 0, text, sprites);
        generator.set_left_alignment();
        generator.set_bg_priority(0);

        for(bn::sprite_ptr& sprite : sprites)
        {
            if(_plates.full())
            {
                break;
            }

            sprite.set_z_order(Z_PROP);
            _plate_x.push_back(x);
            _plate_dx.push_back(short(sprite.x().integer()));
            _plates.push_back(bn::move(sprite));
        }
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

        for(int i = 0; i < _plates.size(); ++i)
        {
            bn::fixed lx = HORSE_LX + (_plate_x[i] - _d) * SCALE;
            _plates[i].set_position(bx(lx) + _plate_dx[i], by(ground_ly - 40 * SCALE));
            _plates[i].set_visible(lx > -24 && lx < 96);
        }
    }

    // ------------------------------------------------------------------------------------------- the acts
    // Jump: a tap over the low fence, then a long hold (A stays lit) over the wide one. The arena: a vertical, then
    // an oxer. Cross-country: a log (a tap), then an open ditch.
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
                add_prop(bn::sprite_items::horse_xc_ditch, 0, SECOND, GAP_UP);
                plan(FIRST, TAP);
                plan(SECOND, 9);
            }
            else
            {
                add_fence(E_VERTICAL, FIRST);
                add_fence(E_OXER_FRONT, SECOND - 16);
                add_fence(E_OXER_BACK, SECOND + 16);
                plan(FIRST, TAP);
                plan(SECOND + 2, LONG);
            }
        }

        drive(state);
        return state;
    }

    // Faults, one after another: a knockdown (a tap at the tall vertical: too low, the pole falls), then a foot in
    // the water (a tap at the water jump: too short).
    sb::controls_state howto::act_faults(int t)
    {
        constexpr int PERIOD = 150;
        constexpr int X = 130;
        int loop = t / PERIOD;
        int k = t % PERIOD;
        bool water = loop % 2 == 1;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(loop);

            if(water)
            {
                add_prop(bn::sprite_items::horse_water, 0, X, GAP_UP);
            }
            else
            {
                add_fence(E_TALL, X);
            }

            plan(water ? X - 30 : X, water ? 0 : TAP);      // the water: a tap that's too early, it comes down short
        }

        bool landed = drive(state);

        if(! water && ! _done[0] && bn::abs(_d.integer() - X) < HORSE_HALF + 6 && _h < 25 - HIT_TOLERANCE)
        {
            _done[0] = true;
            _mark = k;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(), E_TALL * 3 + 1);
            _pose = 10;
            note("Knockdown", sb::text_color::WHITE);
            note2("+4", sb::text_color::RED);
        }
        else if(! water && _done[0] && k == _mark + 10)
        {
            _props[0].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(), E_TALL * 3 + 2);
        }
        else if(water && ! _done[0] && ((landed && bn::abs(_d.integer() - X) < 32) ||
                                         (! _air && _d > X - 26 && _d < X + 30)))
        {
            _done[0] = true;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_water.tiles_item(), 1);
            _pose = 18;
            note("Water", sb::text_color::WHITE);
            note2("+4", sb::text_color::RED);
        }

        if(_done[0])
        {
            slow_after_fault();
        }

        return state;
    }

    // A double: 5a, one stride, 5b (Easy's distance). Every other loop: two taps, clear. In between: a long hold
    // over 5a, too big for it (TOO_BIG): a heavy landing, the stumble (A at 5b does nothing), and through 5b.
    sb::controls_state howto::act_double(int t)
    {
        constexpr int PERIOD = 175;
        constexpr int A = 110, B = A + 135;
        int loop = t / PERIOD;
        int k = t % PERIOD;
        bool big = loop % 2 == 1;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(loop);
            add_fence(E_VERTICAL, A);
            add_fence(E_VERTICAL, B);
            add_plate("5a", A);
            add_plate("5b", B);
            plan(A, big ? LONG : TAP);

            if(! big)
            {
                plan(B, TAP);
            }
        }

        bool landed = drive(state);

        if(! big)
        {
            return state;
        }

        int tap_at = B - jump_path(TAP, _speed).to_apex;

        if(_pose > 0 && ! _air && _d.integer() >= tap_at && _d.integer() < tap_at + 3 * SPEED.integer())
        {
            state.pressed |= sb::KEY_A;     // too late: still stumbling
        }

        if(landed && ! _done[0])
        {
            _done[0] = true;
            _pose = HEAVY_FRAMES;
            note("Too big!", sb::text_color::WHITE);
        }
        else if(! _done[1] && bn::abs(_d.integer() - B) < HORSE_HALF + 6 && _h < 15 - HIT_TOLERANCE)
        {
            _done[1] = true;
            _mark = k;
            _props[1].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(), E_VERTICAL * 3 + 1);
            _pose = 10;
            note("Knockdown", sb::text_color::WHITE);
            note2("+4", sb::text_color::RED);
        }
        else if(_done[1] && k == _mark + 10)
        {
            _props[1].sprite.set_tiles(bn::sprite_items::horse_fences.tiles_item(), E_VERTICAL * 3 + 2);
        }

        if(_done[1])
        {
            slow_after_fault();
        }

        return state;
    }

    // Pause: the takeoff pin (Easy's helper) in front of a vertical, the jump from it, then Start pauses.
    sb::controls_state howto::act_pause(int t)
    {
        constexpr int PERIOD = 160;
        constexpr int X = 120;
        int k = t % PERIOD;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(t / PERIOD);
            add_fence(E_VERTICAL, X);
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

    // Cross-country: a tap up onto a bank, along the top, off the end, then a hold over an open ditch.
    sb::controls_state howto::act_banks(int t)
    {
        constexpr int PERIOD = 230;
        constexpr int BANK = 100, BANK_LENGTH = 128, DITCH = 370;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(t / PERIOD);

            for(int i = 0; i < 4; ++i)
            {
                add_prop(bn::sprite_items::horse_xc, i == 0 ? 2 : i == 3 ? 4 : 3, BANK + 16 + i * 32, XC_UP);
            }

            add_prop(bn::sprite_items::horse_xc_ditch, 0, DITCH, GAP_UP);
            _bank_x0 = BANK + 2 - HORSE_HALF;   // as horse_xc.cpp's spawn()
            _bank_x1 = BANK + BANK_LENGTH - 3;
            plan(BANK + 2, TAP);
            plan(DITCH, 9);
        }

        drive(state);
        return state;
    }

    // Cross-country strikes: a late tap clips the log (a strike); the horseshoes at the top go dim, three and you're
    // out. Then Start pauses.
    sb::controls_state howto::act_strikes(int t)
    {
        constexpr int PERIOD = 150;
        constexpr int LOG = 110;
        int loop = t / PERIOD;
        int k = t % PERIOD;
        int strike = loop % 3;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(loop);
            add_prop(bn::sprite_items::horse_xc, 0, LOG, XC_UP);
            plan(LOG + 22, TAP);        // too late

            for(int i = 0; i < 3; ++i)
            {
                bn::sprite_ptr shoe = bn::sprite_items::horse_notes.create_sprite(bx(34 + i * 14), by(8),
                                                                                    i < strike ? 1 : 0);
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

        if(! _done[0] && bn::abs(_d.integer() - LOG) < HORSE_HALF + 11 && _h < 14 - HIT_TOLERANCE)
        {
            _done[0] = true;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_xc.tiles_item(), 1);
            _shoes[strike].set_tiles(bn::sprite_items::horse_notes.tiles_item(), 1);
            _pose = 10;
            note(strike == 2 ? "Out!" : "Strike!", sb::text_color::RED);
        }

        if(_done[0])
        {
            slow_after_fault();
        }

        return state;
    }
}
