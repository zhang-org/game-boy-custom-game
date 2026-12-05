// Show Jumping's how to play: the picture controls pages (see horse_howto.h).
//
// Every page is acted out in the Miyoo's screen by a little horse (the game's own sprites at 3/4 size, so a jump
// fits in the 72x56 screen) on the track of the scene that's alive (ride::howto_track()). The ride is the game's
// own physics (jump_vy(), jump_length(), GRAVITY), so what the pages show is what happens in the game.
//
// TEXT IN SYNC: these pages are the rules. When a rule changes (faults, points, the joker, strikes, the time
// allowed), change the page here too, and the hint line / results in horse_arena.cpp or horse_xc.cpp.
#include "horse_howto.h"

#include "bn_math.h"
#include "bn_sprite_text_generator.h"
#include "bn_string.h"

#include "bn_sprite_items_horse_course.h"
#include "bn_sprite_items_horse_ditch.h"
#include "bn_sprite_items_horse_finish.h"
#include "bn_sprite_items_horse_horse.h"
#include "bn_sprite_items_horse_notes.h"
#include "bn_sprite_items_horse_obstacles.h"
#include "bn_sprite_items_horse_pins.h"
#include "bn_sprite_items_horse_stamina.h"
#include "bn_sprite_items_horse_strip.h"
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
        constexpr sb::controls_label RIDE_LABELS[] = {
            { sb::KEY_DPAD, "", "Speed: hold" }, { 0, "", "> faster" }, { 0, "", "< slower" },
        };
        constexpr sb::controls_label JUMP_LABELS[] = {
            { sb::KEY_A, "A", "Take off" },
        };
        constexpr sb::controls_label DOUBLE_LABELS[] = {
            { 0, "5a 5b", "a double" }, { 0, "5a 5b 5c", "a treble" }, { 0, "", "1-2 strides apart" },
        };
        constexpr sb::controls_label FAULTS_LABELS[] = {
            { 0, "4", "Knockdown" }, { 0, "4", "Refusal, run-out" }, { 0, "4", "Foot in water" },
            { 0, "1", "Each second over" }, { 0, "", "the time allowed" },
        };
        constexpr sb::controls_label CLOCK_LABELS[] = {
            { 0, "", "Clock: 44.0/45" }, { 0, "45", "= time allowed" }, { sb::KEY_START, "Start", "Pause" },
        };
        constexpr sb::controls_label POINTS_LABELS[] = {
            { 0, "1-8", "points: fence 5" }, { 0, "", "is worth 5" }, { 0, "0", "knocked down" },
        };
        constexpr sb::controls_label JOKER_LABELS[] = {
            { 0, "+16", "jump it clear" }, { 0, "-16", "knock it down" }, { 0, "0", "ride around it" },
        };
        constexpr sb::controls_label BANKS_LABELS[] = {
            { 0, "", "Jump up onto a" }, { 0, "", "bank, then ride" }, { 0, "", "off the end." },
        };
        constexpr sb::controls_label STRIKES_LABELS[] = {
            { 0, "", "Knockdown," }, { 0, "", "refusal, fall or" }, { 0, "", "splash: a strike" },
            { sb::KEY_START, "Start", "Pause" },
        };

        constexpr sb::controls_page RIDE_PAGE =
            { "Ride", RIDE_LABELS, "Slow: a high, short jump. Fast: a long, low one.", sb::KEY_DPAD };
        constexpr sb::controls_page JUMP_PAGE =
            { "Jump", JUMP_LABELS, "Tall fences, walls: slow. Oxers, water: fast. Easy only: a pin marks the takeoff.",
              sb::KEY_A };

        constexpr sb::controls_page COURSE_PAGES[] = {
            RIDE_PAGE, JUMP_PAGE,
            { "Combinations", DOUBLE_LABELS, "Set your speed before 5a. A refusal: jump it all again from 5a.", 0 },
            { "Faults", FAULTS_LABELS, "Fewest faults wins. No faults: a clear round!", 0 },
            { "Clock", CLOCK_LABELS, "Finish inside it: each second over is 1 fault.", sb::KEY_START },
        };

        constexpr sb::controls_page ACCUMULATOR_PAGES[] = {
            RIDE_PAGE, JUMP_PAGE,
            { "Points", POINTS_LABELS, "Clear all 8 fences: 36 points. Then the joker!", 0 },
            { "Joker", JOKER_LABELS, "Tall and last: slow right down. No A: you ride around it.", sb::KEY_A },
            { "Clock", CLOCK_LABELS, "Finish inside it: each second over costs 1 point.", sb::KEY_START },
        };

        constexpr sb::controls_page CROSS_COUNTRY_PAGES[] = {
            RIDE_PAGE,
            { "Jump", JUMP_LABELS, "No hints out here: read every log, ditch and wall yourself.", sb::KEY_A },
            { "Banks", BANKS_LABELS, "Ditches and water: land past them, or it's a fall or a splash.", 0 },
            { "Strikes", STRIKES_LABELS, "3 strikes and you're out! Clean jumps in a row score more.",
              sb::KEY_START },
        };

        // What each page acts out.
        enum act
        {
            ACT_RIDE, ACT_JUMP, ACT_JUMP_XC, ACT_DOUBLE, ACT_FAULTS, ACT_CLOCK, ACT_CLOCK_POINTS, ACT_POINTS,
            ACT_JOKER, ACT_BANKS, ACT_STRIKES
        };

        constexpr int COURSE_ACTS[] = { ACT_RIDE, ACT_JUMP, ACT_DOUBLE, ACT_FAULTS, ACT_CLOCK };
        constexpr int ACCUMULATOR_ACTS[] = { ACT_RIDE, ACT_JUMP, ACT_POINTS, ACT_JOKER, ACT_CLOCK_POINTS };
        constexpr int CROSS_COUNTRY_ACTS[] = { ACT_RIDE, ACT_JUMP_XC, ACT_BANKS, ACT_STRIKES };

        // ---- The little scene
        constexpr bn::fixed SCALE = 0.75;
        constexpr int HORSE_LX = 20;                // the horse's middle in the Miyoo's screen (0..72 across)
        constexpr int GROUND_LY = 44;               // the hoof line (0..56 down), before the camera follows a jump
        constexpr int TRACK_HOOF_Y = 140;           // the hoof line on the game screen (GROUND_Y + 80)
        constexpr int RIDER_DX = -2;                // as in horse_ride.cpp
        constexpr int RIDER_DY = -21;
        constexpr int FENCE_UP = 15;                // a 32 px tall fence sprite's middle above the ground
        constexpr int GAP_UP = 7;                   // the water's and the ditch's
        constexpr int NOTE_X = 70;                  // the short value (+4, +16): right-aligned here, at the top
        constexpr int NOTE_Y = 8;                   // ... clear of the rider (keep it to ~4 characters)
        constexpr int CAUSE_Y = 50;                 // what happened (Knockdown, the clock): centred under the hooves
        constexpr int Z_PROP = Z_BACK;
        constexpr int Z_RIDER = Z_FRONT;
        constexpr int Z_OVERLAY = Z_FRONT;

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

        // A takeoff spot for a jump over world x at this speed (the middle of the jump over it).
        int takeoff(int x, bn::fixed speed)
        {
            return x - (jump_length(speed) / 2).integer();
        }

        // Crossing `spot` this frame (from the ride's distance before and after).
        bool crossing(bn::fixed d, bn::fixed speed, int spot)
        {
            return d >= spot && d - speed < spot;
        }
    }

    bn::span<const sb::controls_page> howto::pages() const
    {
        switch(_set)
        {
        case HOWTO_ACCUMULATOR:
            return ACCUMULATOR_PAGES;
        case HOWTO_CROSS_COUNTRY:
            return CROSS_COUNTRY_PAGES;
        default:
            return COURSE_PAGES;
        }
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
        _mat_flip = bn::sprite_affine_mat_ptr::create();
        _mat_flip->set_scale(SCALE);
        _mat_flip->set_horizontal_flip(true);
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
        _extra.reset();
        _horse.reset();
        _rider.reset();
        _mat.reset();
        _mat_flip.reset();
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
        const int* acts = _set == HOWTO_ACCUMULATOR ? ACCUMULATOR_ACTS :
                          _set == HOWTO_CROSS_COUNTRY ? CROSS_COUNTRY_ACTS : COURSE_ACTS;
        int a = acts[page];

        if(a != _act)
        {
            _act = a;
            _loop = -1;         // the act starts over (build() at its first frame)
        }

        sb::controls_state state;

        switch(a)
        {
        case ACT_RIDE:
            state = act_ride(t);
            break;
        case ACT_JUMP:
            state = act_jump(t, false);
            break;
        case ACT_JUMP_XC:
            state = act_jump(t, true);
            break;
        case ACT_DOUBLE:
            state = act_double(t);
            break;
        case ACT_FAULTS:
            state = act_faults(t);
            break;
        case ACT_CLOCK:
            state = act_clock(t, false);
            break;
        case ACT_CLOCK_POINTS:
            state = act_clock(t, true);
            break;
        case ACT_POINTS:
            state = act_points(t);
            break;
        case ACT_JOKER:
            state = act_joker(t);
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
    void howto::build(int, int loop)
    {
        _loop = loop;
        _props.clear();
        _plates.clear();
        _plate_x.clear();
        _plate_dx.clear();
        _shoes.clear();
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
    }

    void howto::reset_ride(bn::fixed speed)
    {
        _d = 0;
        _speed = speed;
        _target = speed;
        _h = 0;
        _vy = 0;
        _anim = 0;
        _air = false;
        _flip = false;
        _refuse = 0;
        _pose = 0;
        _frame = HF_GALLOP;
    }

    int howto::ground(int x) const
    {
        return x >= _bank_x0 && x <= _bank_x1 ? 14 : 0;
    }

    void howto::refuse(int back)
    {
        _refuse = 70;
        _refuse_from = _d;
        _back = back;
        _speed = 0;
        _pose = 24;
    }

    bool howto::ride_step(bool jump, int dpad)
    {
        bool landed = false;

        if(_pose > 0)
        {
            --_pose;
        }

        if(_refuse > 0)
        {
            // Stop, turn away, come back (as ride::update_refusal()).
            --_refuse;
            int t = 70 - _refuse;

            if(t > 20)
            {
                bn::fixed k = bn::fixed(t - 20) / 50;
                _d = _refuse_from - k * (2 - k) * _back;
            }

            _flip = _refuse > 20 && _refuse < 66;
            _frame = _pose > 0 ? HF_STUMBLE : HF_GALLOP + (t / 6) % 4;
            return false;
        }

        _flip = false;

        if(! _air)
        {
            if(dpad > 0)
            {
                _target = bn::min(MAX_SPEED, _target + SPEED_UP);
            }
            else if(dpad < 0)
            {
                _target = bn::max(MIN_SPEED, _target - SLOW_DOWN);
            }

            _speed = _speed < _target ? bn::min(_target, _speed + bn::fixed(0.06)) :
                                        bn::max(_target, _speed - bn::fixed(0.08));
        }

        _d += _speed;
        int g = ground(_d.integer());
        bool took_off = false;

        if(! _air)
        {
            if(jump)
            {
                _air = true;
                _vy = jump_vy(_speed);
                took_off = true;
            }
            else if(_h > g)
            {
                _air = true;    // rode off the end of a bank: drop down
                _vy = 0;
            }
            else
            {
                _h = g;
            }
        }

        if(_air && ! took_off)
        {
            _h += _vy;
            _vy -= GRAVITY;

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

    // The short value (+4, +16, -1) at the top right, beside the rider's head.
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

        bn::fixed horse_ly = ground_ly - (FENCE_UP + _h) * SCALE;
        _horse->set_tiles(bn::sprite_items::horse_horse.tiles_item(), _frame);
        _horse->set_position(bx(HORSE_LX), by(horse_ly));
        _horse->set_affine_mat(_flip ? *_mat_flip : *_mat);
        _rider->set_position(bx(HORSE_LX + (_flip ? -RIDER_DX : RIDER_DX) * SCALE),
                             by(horse_ly + (RIDER_DY + FRAME_BOB[_frame]) * SCALE));
        _rider->set_affine_mat(_flip ? *_mat_flip : *_mat);

        for(prop& p : _props)
        {
            if(! p.scaled)
            {
                continue;       // (placed by the act: the pin)
            }

            bn::fixed lx = HORSE_LX + (p.x - _d) * SCALE;
            p.sprite.set_position(bx(lx), by(ground_ly - p.up * SCALE));
            p.sprite.set_visible(lx > -40 && lx < 112);
        }

        for(int i = 0; i < _plates.size(); ++i)
        {
            bn::fixed lx = HORSE_LX + (_plate_x[i] - _d) * SCALE;
            _plates[i].set_position(bx(lx) + _plate_dx[i], by(ground_ly - 30 * SCALE));
            _plates[i].set_visible(lx > -24 && lx < 96);
        }
    }

    // ------------------------------------------------------------------------------------------- the acts
    // Ride: hold > and the speed bar fills, hold < and it drops.
    sb::controls_state howto::act_ride(int t)
    {
        constexpr int PERIOD = 260;
        int k = t % PERIOD;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(ACT_RIDE, t / PERIOD);
            reset_ride(MIN_SPEED);
            _extra = bn::sprite_items::horse_stamina.create_sprite(bx(52), by(6), 0);
            _extra->set_bg_priority(2);
            _extra->set_z_order(Z_OVERLAY);
        }

        state.dpad = k < 100 ? 1 : k >= 130 && k < 210 ? -1 : 0;
        ride_step(false, state.dpad);
        int level = ((_target - MIN_SPEED) * 8 / (MAX_SPEED - MIN_SPEED)).round_integer();
        _extra->set_tiles(bn::sprite_items::horse_stamina.tiles_item(), bn::clamp(level, 0, 8));
        return state;
    }

    // Jump: A takes off. The arena: a vertical, then an oxer, with the takeoff pin (Easy's helper). Cross-country:
    // a log, then an open ditch, and no pin.
    sb::controls_state howto::act_jump(int t, bool cross_country)
    {
        constexpr int PERIOD = 180;
        constexpr int FIRST = 110, SECOND = 330;
        constexpr bn::fixed SPEED = 2.4;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(ACT_JUMP, t / PERIOD);
            reset_ride(SPEED);

            if(cross_country)
            {
                add_prop(bn::sprite_items::horse_xc, 0, FIRST, FENCE_UP);
                add_prop(bn::sprite_items::horse_xc_ditch, 0, SECOND, GAP_UP);
            }
            else
            {
                add_prop(bn::sprite_items::horse_obstacles, 7, FIRST, FENCE_UP);
                add_prop(bn::sprite_items::horse_obstacles, 7, SECOND - 16, FENCE_UP);
                add_prop(bn::sprite_items::horse_obstacles, 7, SECOND + 16, FENCE_UP);
                _extra = bn::sprite_items::horse_pins.create_sprite(0, 0, 0);
                _extra->set_bg_priority(2);
                _extra->set_z_order(Z_OVERLAY);
            }
        }

        int spots[2] = { takeoff(FIRST, SPEED), takeoff(SECOND, SPEED) };
        bool jump = crossing(_d + SPEED, SPEED, spots[0]) || crossing(_d + SPEED, SPEED, spots[1]);

        for(int spot : spots)
        {
            if(_d >= spot && _d < spot + SPEED * 6)
            {
                state.pressed = sb::KEY_A;
            }
        }

        ride_step(jump, 0);

        if(_extra)
        {
            // The pin on the ground at the next takeoff spot (only before it, on the ground).
            int next = _d < spots[0] ? spots[0] : _d < spots[1] ? spots[1] : -1;
            bn::fixed lx = HORSE_LX + (next - _d) * SCALE;
            _extra->set_position(bx(lx), by(GROUND_LY + 4));
            _extra->set_visible(next >= 0 && ! _air && lx < 72);
        }

        return state;
    }

    // A double: 5a, one stride, 5b.
    sb::controls_state howto::act_double(int t)
    {
        constexpr int PERIOD = 175;
        constexpr int A = 110, B = 240;
        constexpr bn::fixed SPEED = 2.4;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(ACT_DOUBLE, t / PERIOD);
            reset_ride(SPEED);
            add_prop(bn::sprite_items::horse_obstacles, 7, A, FENCE_UP);
            add_prop(bn::sprite_items::horse_obstacles, 7, B - 16, FENCE_UP);
            add_prop(bn::sprite_items::horse_obstacles, 7, B + 16, FENCE_UP);
            add_plate("5a", A);
            add_plate("5b", B);
        }

        int spots[2] = { takeoff(A, SPEED), takeoff(B, SPEED) };
        bool jump = crossing(_d + SPEED, SPEED, spots[0]) || crossing(_d + SPEED, SPEED, spots[1]);

        for(int spot : spots)
        {
            if(_d >= spot && _d < spot + SPEED * 6)
            {
                state.pressed = sb::KEY_A;
            }
        }

        ride_step(jump, 0);
        return state;
    }

    // Faults, one after another: a knockdown (a tall vertical, too fast and low), a refusal (no A), a foot in the
    // water (a short jump).
    sb::controls_state howto::act_faults(int t)
    {
        constexpr int PERIOD = 150;
        int loop = t / PERIOD;
        int which = loop % 3;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(ACT_FAULTS, loop);

            switch(which)
            {
            case 0:
                reset_ride(MAX_SPEED);
                add_prop(bn::sprite_items::horse_obstacles, 9, 130, FENCE_UP);     // tall vertical
                break;
            case 1:
                reset_ride(1.8);
                add_prop(bn::sprite_items::horse_obstacles, 7, 110, FENCE_UP);     // vertical
                break;
            default:
                reset_ride(1.6);
                add_prop(bn::sprite_items::horse_ditch, 0, 130, GAP_UP);           // water
                break;
            }
        }

        bool jump = false;

        if(which == 0)
        {
            jump = crossing(_d + _speed, _speed, takeoff(130, _speed));
        }
        else if(which == 2)
        {
            jump = crossing(_d + _speed, _speed, 86);      // a little late: it comes down in the water
        }

        if(jump)
        {
            state.pressed = sb::KEY_A;
        }

        bool landed = ride_step(jump, 0);

        if(which == 0 && ! _done[0] && bn::abs(_d.integer() - 130) < HORSE_HALF + 6 && _h < 20)
        {
            _done[0] = true;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_obstacles.tiles_item(), 10);
            _pose = 10;
            note("Knockdown", sb::text_color::WHITE);
            note2("+4", sb::text_color::RED);
        }
        else if(which == 1 && ! _done[0] && _refuse == 0 && _d + HORSE_HALF >= 110 - 6 - REFUSE_GAP)
        {
            _done[0] = true;
            refuse(60);
            note("Refusal", sb::text_color::WHITE);
            note2("+4", sb::text_color::RED);
        }
        else if(which == 2 && landed && ! _done[0] && bn::abs(_d.integer() - 130) < 34)
        {
            _done[0] = true;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_ditch.tiles_item(), 1);
            _pose = 18;
            note("In the water", sb::text_color::WHITE);
            note2("+4", sb::text_color::RED);
        }

        if(_done[0] && _speed > 1 && _refuse == 0 && _pose == 0)
        {
            _speed -= bn::fixed(0.04);          // (slows down after the fault, like the game's stumble)
            _target = _speed;
        }

        return state;
    }

    // The clock: through the finish with the time allowed (45 s) on the clock. Once in time, once over (a time
    // fault, or a point off in the Accumulator). Then Start pauses.
    sb::controls_state howto::act_clock(int t, bool accumulator)
    {
        constexpr int PERIOD = 200;
        constexpr int FINISH = 200;
        constexpr int ALLOWED = 4500;           // hundredths
        int loop = t / PERIOD;
        int k = t % PERIOD;
        bool over = loop % 2 == 1;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(ACT_CLOCK, loop);
            reset_ride(2.2);
            add_prop(bn::sprite_items::horse_strip, 0, FINISH, 6);
            add_prop(bn::sprite_items::horse_finish, 0, FINISH + 13, 60);
            _done[0] = false;
            _done[1] = false;
        }

        if(pause_blip(k, PERIOD, state))
        {
            return state;
        }

        if(_done[0])
        {
            _speed = bn::max(bn::fixed(0), _speed - bn::fixed(0.04));
            _target = _speed;
        }

        ride_step(false, 0);

        if(! _done[0] && _d >= FINISH)
        {
            _done[0] = true;
            _mark = k;          // the frame it finished
        }

        int frames = _done[0] ? _mark : k;
        int hundredths = (over ? 4420 : 4250) + frames * 100 / 60;

        if(k % 6 == 0 || _done[0])
        {
            bn::string<16> text(sb::to_text(hundredths / 100));
            text.append(".");
            text.append(sb::to_text((hundredths / 10) % 10));
            text.append("/45");

            if(! _done[1])
            {
                note(text.c_str(), hundredths > ALLOWED ? sb::text_color::RED : sb::text_color::WHITE);
            }
        }

        if(_done[0] && ! _done[1] && k >= _mark + 20)
        {
            _done[1] = true;
            note2(! over ? "OK!" : accumulator ? "-1" : "+1", over ? sb::text_color::RED : sb::text_color::WHITE);
        }

        return state;
    }

    // The Accumulator's points: fences 1, 2 and 3 are worth 1, 2 and 3.
    sb::controls_state howto::act_points(int t)
    {
        constexpr int PERIOD = 220;
        constexpr int X[3] = { 100, 250, 400 };
        constexpr int RIGHT[3] = { 106, 257, 422 };
        constexpr bn::fixed SPEED = 2.4;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(ACT_POINTS, t / PERIOD);
            reset_ride(SPEED);
            add_prop(bn::sprite_items::horse_obstacles, 7, X[0], FENCE_UP);
            add_prop(bn::sprite_items::horse_obstacles, 11, X[1], FENCE_UP);
            add_prop(bn::sprite_items::horse_obstacles, 7, X[2] - 16, FENCE_UP);
            add_prop(bn::sprite_items::horse_obstacles, 7, X[2] + 16, FENCE_UP);
            add_plate("1", X[0]);
            add_plate("2", X[1]);
            add_plate("3", X[2]);
            note("Points 0");
        }

        bool jump = false;

        for(int x : X)
        {
            if(crossing(_d + SPEED, SPEED, takeoff(x, SPEED)))
            {
                jump = true;
            }

            if(_d >= takeoff(x, SPEED) && _d < takeoff(x, SPEED) + SPEED * 6)
            {
                state.pressed = sb::KEY_A;
            }
        }

        ride_step(jump, 0);
        int total = 0;

        for(int i = 0; i < 3; ++i)
        {
            if(! _done[i] && _d - HORSE_HALF > RIGHT[i])
            {
                _done[i] = true;
                constexpr const char* PLUS[3] = { "+1", "+2", "+3" };
                note2(PLUS[i], sb::text_color::WHITE);
                total = -1;
            }
        }

        if(total < 0)
        {
            int points = (_done[0] ? 1 : 0) + (_done[1] ? 2 : 0) + (_done[2] ? 3 : 0);
            bn::string<16> text("Points ");
            text.append(sb::to_text(points));
            note(text.c_str());
        }

        return state;
    }

    // The joker: jumped clear (slow, high: +16), then ridden around (no A: 0).
    sb::controls_state howto::act_joker(int t)
    {
        constexpr int PERIOD = 200;
        constexpr int X = 150;
        int loop = t / PERIOD;
        bool jump_it = loop % 2 == 0;
        sb::controls_state state;

        if(_loop != loop)
        {
            build(ACT_JOKER, loop);
            reset_ride(jump_it ? bn::fixed(1.6) : bn::fixed(2.0));
            add_prop(bn::sprite_items::horse_obstacles, 17, X, FENCE_UP);
            add_plate("J", X);
        }

        int spot = takeoff(X, _speed);
        bool jump = jump_it && crossing(_d + _speed, _speed, spot);

        if(jump_it && _d >= spot && _d < spot + _speed * 6)
        {
            state.pressed = sb::KEY_A;
        }

        ride_step(jump, 0);

        if(! _done[0] && _d - HORSE_HALF > X + 7)
        {
            _done[0] = true;
            note(jump_it ? "Joker clear" : "Ride around", sb::text_color::WHITE);
            note2(jump_it ? "+16" : "0", sb::text_color::WHITE);
        }

        return state;
    }

    // Cross-country: up onto a bank, along the top, off the end, then over an open ditch.
    sb::controls_state howto::act_banks(int t)
    {
        constexpr int PERIOD = 230;
        constexpr int BANK = 100, BANK_LENGTH = 128, DITCH = 360;
        constexpr bn::fixed SPEED = 2.2;
        sb::controls_state state;

        if(_loop != t / PERIOD)
        {
            build(ACT_BANKS, t / PERIOD);
            reset_ride(SPEED);

            for(int i = 0; i < 4; ++i)
            {
                add_prop(bn::sprite_items::horse_xc, i == 0 ? 2 : i == 3 ? 4 : 3, BANK + 16 + i * 32, FENCE_UP);
            }

            add_prop(bn::sprite_items::horse_xc_ditch, 0, DITCH, GAP_UP);
            _bank_x0 = BANK + 2 - HORSE_HALF;   // as horse_xc.cpp's spawn()
            _bank_x1 = BANK + BANK_LENGTH - 3;
        }

        int spots[2] = { takeoff(BANK + 2, SPEED), takeoff(DITCH, SPEED) };
        bool jump = crossing(_d + SPEED, SPEED, spots[0]) || crossing(_d + SPEED, SPEED, spots[1]);

        for(int spot : spots)
        {
            if(_d >= spot && _d < spot + SPEED * 6)
            {
                state.pressed = sb::KEY_A;
            }
        }

        ride_step(jump, 0);
        return state;
    }

    // Cross-country strikes: a late takeoff knocks the log (a strike); the horseshoes at the top go dim, three
    // and you're out. Then Start pauses.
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
            build(ACT_STRIKES, loop);
            reset_ride(2.6);
            add_prop(bn::sprite_items::horse_xc, 0, LOG, FENCE_UP);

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

        bool jump = crossing(_d + _speed, _speed, LOG - 14);      // too late

        if(jump)
        {
            state.pressed = sb::KEY_A;
        }

        ride_step(jump, 0);

        if(! _done[0] && bn::abs(_d.integer() - LOG) < HORSE_HALF + 11 && _h < 11)
        {
            _done[0] = true;
            _props[0].sprite.set_tiles(bn::sprite_items::horse_xc.tiles_item(), 1);
            _shoes[strike].set_tiles(bn::sprite_items::horse_notes.tiles_item(), 1);
            _pose = 10;
            note(strike == 2 ? "Out!" : "Strike!", sb::text_color::RED);
        }

        if(_done[0] && _speed > 1 && _pose == 0)
        {
            _speed -= bn::fixed(0.04);
            _target = _speed;
        }

        return state;
    }
}
