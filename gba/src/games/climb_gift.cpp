// Gingerbread Jump's gingerbread man and the 1000 m moment (decision 0082): see climb_gift.h.
#include "climb_gift.h"

#include "bn_bg_palettes.h"
#include "bn_blending.h"
#include "bn_color.h"
#include "bn_math.h"
#include "bn_music_items.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_climb_1000.h"
#include "bn_sprite_items_climb_baby.h"
#include "bn_sprite_items_climb_baby_big.h"
#include "bn_sprite_items_climb_bits.h"
#include "bn_sprite_items_climb_wish.h"
#include "bn_sprite_items_fishing_rays.h"
#include "bn_sprite_palettes.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_core.h"
#include "sb_devlog.h"
#include "sb_ui.h"

namespace sb::climb
{
    namespace
    {
        using bn::fixed;

        // The climb's sprites are at BG priority 2 with z orders 0 (you) to 3 (platforms).
        constexpr int PRIORITY = 2;
        constexpr int Z_FRONT = 1;          // carrying you: in front of the platforms, behind you
        constexpr int Z_BESIDE = 5;         // flying beside you: behind every platform
        // Crumb beside you (decision 0088):
        constexpr int FOLLOW_BESIDE = 18;   // close enough: this far to the side of you
        constexpr int FOLLOW_BELOW = 22;    // this far under your feet (on average: he doesn't bounce) ...
        constexpr int FOLLOW_LOWEST = 66;   // ... but always on the screen
        constexpr fixed FOLLOW_SPEED = 0.8; // px a frame, at most
        constexpr int Z_SKY = 8;            // the rays and the shooting stars

        // climb_baby's and climb_baby_big's frames, and climb_bits'.
        enum { BABY_FLY = 0, BABY_CARRY = 2, BABY_TIRED = 4, BABY_WAVE = 6 };
        enum { BIG_FLY = 0, BIG_BLINK = 2, BIG_TALK = 3, BIG_JOY = 5, BIG_DIZZY = 7 };
        enum { BIT_HEART = 0, BIT_HEART_SMALL = 1, BIT_SPARKLE = 2, BIT_CRUMBS = 4, BIT_OFFER = 5 };

        constexpr int REST_PANT = 34, REST_WAVE = 92, REST_GONE = 260;     // after a catch, in frames

        // What the baby says: three lines a box (sb::message()'s size, about 208 px a line).
        struct speech
        {
            const char* lines[3];
            int frame;              // BIG_TALK or BIG_JOY
        };

        constexpr speech LINES[] = {
            { { "Ow. Hi! I'm Crumb! My best", "landing ever: nothing broke off!", "" }, BIG_TALK },
            { { "I watched you climb! And fall.", "And climb. And fall. And climb!", "You're one tough cookie." }, BIG_TALK },
            { { "I'm fresh out of the oven, so", "I'm new at flying. Up is easy.", "Stopping is next week." }, BIG_TALK },
            { { "Can I come with you? Please?", "I'm tiny, and I smell amazing!", "" }, BIG_JOY },
            { { "If you fall, I'll catch you!", "Once each climb. After that", "my arms go all crumbly." }, BIG_TALK },
        };
        constexpr int LINE_COUNT = sizeof(LINES) / sizeof(LINES[0]);

        constexpr int FLOAT_FRAMES = 96;
        constexpr int TITLE_FRAMES = 190, TITLE_AT = 30, TITLE_OUT = 160;
        constexpr int ARRIVE_FRAMES = 170;
        constexpr int MEET_FRAMES = 64;
        constexpr int REST_SLIDE = 14;
        constexpr int JOY_FRAMES = 210;
        constexpr int DOWN_FRAMES = 70;
        constexpr int OLD_LEVEL_FRAMES = 36;
        constexpr int TITLE_Y = -44;
        constexpr int FLOAT_FEET = 14;              // where you float: above the text box (screen y 24 and down)
        constexpr int MEET_X = 17, MEET_Y = -1;     // the baby, next to you (you're at -MEET_X)
        constexpr fixed CLIMB_ZOOM = 0.75;

        fixed ease(int t, int frames)
        {
            fixed u = fixed(bn::clamp(t, 0, frames)) / frames;
            return u * u * (3 - u * 2);
        }

        bn::sprite_ptr make(const bn::sprite_item& item, int frame, int z)
        {
            bn::sprite_ptr s = item.create_sprite(0, 0, frame);
            s.set_bg_priority(PRIORITY);
            s.set_z_order(z);
            return s;
        }
    }

    // ============================================================================================== the baby beside you
    void gingerbread_man::clear()
    {
        _sprite.reset();
        _wrap.reset();
        _crumbs.reset();
        _state = state::NONE;
    }

    void gingerbread_man::join(fixed x, fixed feet_y, int facing)
    {
        clear();
        _state = state::FOLLOW;
        _t = 0;
        _x = x - facing * 20;
        _x = _x >= FIELD_HALF ? _x - FIELD_HALF * 2 : _x < -FIELD_HALF ? _x + FIELD_HALF * 2 : _x;
        _y = feet_y - 12;
        _floor = feet_y - 9;
        _waiting = true;
        _right = facing > 0;
        _sprite = make(bn::sprite_items::climb_baby, BABY_FLY, Z_BESIDE);
        _wrap = make(bn::sprite_items::climb_baby, BABY_FLY, Z_BESIDE);
        _sprite->set_z_order(Z_FRONT);
        draw(BABY_FLY, _y);
    }

    void gingerbread_man::draw(int frame, fixed y)
    {
        if(! _sprite)
        {
            return;
        }

        bool on = y > -100 && y < 110;

        for(bn::sprite_ptr* s : { &*_sprite, &*_wrap })
        {
            s->set_tiles(bn::sprite_items::climb_baby.tiles_item(), frame);
            s->set_horizontal_flip(! _right);
            s->set_visible(on);
        }

        if(on)
        {
            _sprite->set_position(_x, y);
            bool edge = bn::abs(_x) > FIELD_HALF - 8 && _state == state::FOLLOW;
            _wrap->set_visible(edge);
            _wrap->set_position(_x > 0 ? _x - FIELD_HALF * 2 : _x + FIELD_HALF * 2, y);
        }
    }

    void gingerbread_man::update(fixed player_x, fixed feet_y, fixed cam_rise)
    {
        ++_t;

        if(_state == state::FOLLOW)
        {
            // Below you and out of the way (decision 0088): he drifts after you on whichever side he's already on (he
            // never swaps sides because you turned round), the short way round the edges, at most FOLLOW_SPEED a frame,
            // and he doesn't bounce with you.
            fixed dx = player_x - _x;

            while(dx >= FIELD_HALF)
            {
                dx -= FIELD_HALF * 2;
            }

            while(dx < -FIELD_HALF)
            {
                dx += FIELD_HALF * 2;
            }

            fixed off = bn::abs(dx) - FOLLOW_BESIDE;        // how much too far away he is
            fixed vx = off > 0 ? bn::min(off / 24, FOLLOW_SPEED) : fixed(0);
            _x += dx > 0 ? vx : -vx;
            _x = _x >= FIELD_HALF ? _x - FIELD_HALF * 2 : _x < -FIELD_HALF ? _x + FIELD_HALF * 2 : _x;
            _floor = bn::min(_floor + cam_rise, fixed(200));

            if(_waiting && feet_y < _floor)
            {
                _waiting = false;
                _sprite->set_z_order(Z_BESIDE);
            }

            fixed goal = bn::min(bn::clamp(feet_y + FOLLOW_BELOW, fixed(-40), fixed(FOLLOW_LOWEST)), _floor);
            _y += bn::clamp((goal - _y) / 40, -FOLLOW_SPEED, FOLLOW_SPEED);

            if(off > 4)
            {
                _right = dx > 0;
            }

            draw(BABY_FLY + (_t / 8) % 2, _y + bn::degrees_lut_sin((_t * 5) % 360) * 3);
        }
        else if(_state == state::REST)
        {
            _y += cam_rise;
            _rest_y += cam_rise;

            if(_t <= REST_SLIDE)
            {
                // Out from under you, to your side.
                _x += (_rest_x - _x) / (REST_SLIDE + 1 - _t);
                _y += (_rest_y - _y) / (REST_SLIDE + 1 - _t);
            }

            if(_t < REST_WAVE)
            {
                _y = bn::min(_y, fixed(60));        // (it keeps up as you bounce on, so you see it wave)
            }

            if(_t < REST_PANT)
            {
                draw(BABY_TIRED + (_t / 10) % 2, _y + bn::degrees_lut_sin((_t * 6) % 360) * 2);     // (it hovers)

                if(! _crumbs)
                {
                    _crumbs = make(bn::sprite_items::climb_bits, BIT_CRUMBS, Z_FRONT);
                }

                _crumbs->set_position(_x + (_right ? -6 : 6), _y + 2 + (_t / 5) % 4);     // crumbs fall off him
            }
            else if(_t < REST_WAVE)
            {
                _crumbs.reset();
                draw(BABY_WAVE + (_t / 8) % 2, _y + bn::degrees_lut_sin((_t * 6) % 360) * 2);
            }
            else
            {
                // Home it wobbles, up and out to the side it's nearest.
                int u = _t - REST_WAVE;
                _right = _x > 0 || (_x == 0 && _right);
                _x += _right ? fixed(0.9) : fixed(-0.9);
                _y -= bn::min(fixed(u) / 24, fixed(1.6));
                draw(BABY_FLY + (_t / 5) % 2, _y + bn::degrees_lut_sin((_t * 11) % 360) * 4);

                if(bn::abs(_x) > FIELD_HALF + 14 || _y < -100 || _t > REST_GONE)
                {
                    clear();
                    return;
                }
            }

            if(_y > 110)        // (the camera left it behind)
            {
                clear();
            }
        }
    }

    void gingerbread_man::start_catch()
    {
        _state = state::CATCH;
        _t = 0;
        _crumbs.reset();

        if(_sprite)
        {
            _sprite->set_z_order(Z_FRONT);
        }
    }

    void gingerbread_man::carry(fixed x, fixed y, bool right, bool loaded)
    {
        ++_t;
        _x = x;
        _y = y;
        _right = right;
        draw((loaded ? BABY_CARRY : BABY_FLY) + (_t / 4) % 2, y);
    }

    void gingerbread_man::rest(fixed x, fixed y)
    {
        _state = state::REST;
        _t = 0;
        _rest_x = x;
        _rest_y = y;
    }

    void gingerbread_man::set_visible(bool visible)
    {
        if(_sprite)
        {
            _sprite->set_visible(visible);
            _wrap->set_visible(false);
        }

        if(_crumbs)
        {
            _crumbs->set_visible(visible);
        }
    }

    // ============================================================================================== the 1000 m moment
    gift_scene::gift_scene(fixed player_x, fixed feet_y) :
        _px(player_x), _feet(feet_y), _x0(player_x), _y0(feet_y), _zoom(CLIMB_ZOOM), _frame(sb::FRAME_CHEER)
    {
        sb::stop_music();
        sb::sfx(bn::sound_items::sfx_hb_perfect);
        SB_EV("climb moment start");
    }

    gift_scene::~gift_scene()
    {
        // (Only if it's cut short: the last step puts all of this back itself.)
        if(! _done)
        {
            sb::panel_clear();
            bn::bg_palettes::set_fade(bn::color(31, 31, 31), 0);
            bn::sprite_palettes::set_fade(bn::color(31, 31, 31), 0);

            if(! _rays.empty())
            {
                bn::blending::set_transparency_alpha(1);
            }
        }
    }

    bool gift_scene::old_level_shown() const
    {
        return _step == step::FLOAT && _t < OLD_LEVEL_FRAMES && (_t < 8 || (_t / 3) % 2 == 0);
    }

    bool gift_scene::old_level_gone() const
    {
        return _step != step::FLOAT || _t >= OLD_LEVEL_FRAMES;
    }

    int gift_scene::new_level_from() const
    {
        return _t >= DOWN_FRAMES - 12 ? -200 : 90 - _t * 180 / (DOWN_FRAMES - 12);
    }

    void gift_scene::next(step s)
    {
        _step = s;
        _t = 0;
    }

    // Keeps `wanted` shooting stars falling, to the lower left; fewer wanted: they're gone once they're out.
    void gift_scene::step_wishes(int wanted)
    {
        if(_wishes.size() < wanted && _all % 3 == 0)
        {
            int kind = sb::rand_range(0, 2) == 0 ? 0 : 1;
            bn::sprite_ptr s = make(bn::sprite_items::climb_wish, kind, Z_SKY - kind);
            s.set_visible(false);
            _wishes.push_back(wish{ bn::move(s), 200, 200, kind ? fixed(2.2) : fixed(3.4), 0 });
        }

        for(int i = 0; i < _wishes.size(); )
        {
            wish& w = _wishes[i];

            if(w.x < -100 || w.y > 96)
            {
                if(_wishes.size() > wanted)
                {
                    _wishes.erase(_wishes.begin() + i);
                    continue;
                }

                // In again, from above or from the right.
                if(sb::rand_range(0, 1))
                {
                    w.x = sb::rand_range(-60, 130);
                    w.y = -96;
                }
                else
                {
                    w.x = 96;
                    w.y = sb::rand_range(-90, 30);
                }

                w.wait = sb::rand_range(0, 12);
                w.sprite.set_visible(false);
            }
            else if(w.wait > 0)
            {
                --w.wait;
            }
            else
            {
                w.x -= w.speed;
                w.y += w.speed;
                w.sprite.set_position(w.x, w.y);
                w.sprite.set_visible(w.x < 100);
            }

            ++i;
        }
    }

    void gift_scene::add_bit(int frame, fixed x, fixed y, fixed vx, fixed vy, int life)
    {
        if(! _bits.full())
        {
            bn::sprite_ptr s = make(bn::sprite_items::climb_bits, frame, -1);
            s.set_position(x, y);
            _bits.push_back(bit{ bn::move(s), x, y, vx, vy, life });
        }
    }

    void gift_scene::step_bits()
    {
        for(int i = 0; i < _bits.size(); )
        {
            bit& b = _bits[i];
            b.x += b.vx;
            b.y += b.vy;

            if(--b.life <= 0)
            {
                _bits.erase(_bits.begin() + i);
                continue;
            }

            b.sprite.set_position(b.x, b.y);
            b.sprite.set_visible(b.life > 14 || b.life % 4 < 2);
            ++i;
        }
    }

    void gift_scene::place_title(fixed scale)
    {
        if(_title_mat)
        {
            _title_mat->set_scale(scale);

            for(int i = 0; i < _title.size(); ++i)
            {
                _title[i].set_position((i ? 32 : -32) * scale, TITLE_Y);
            }
        }
    }

    // The sunburst behind the baby (Ice Fishing's, from the King's reveal).
    void gift_scene::step_rays(fixed target)
    {
        if(_rays.empty())
        {
            if(target == 0)
            {
                return;
            }

            for(int i = 0; i < 4; ++i)
            {
                bn::sprite_ptr r = make(bn::sprite_items::fishing_rays, 0, Z_SKY + 1);
                r.set_horizontal_flip(i % 2 == 1);
                r.set_vertical_flip(i >= 2);
                r.set_blending_enabled(true);
                _rays.push_back(bn::move(r));
            }

            _rays_alpha = 0;
        }

        _rays_alpha = target > _rays_alpha ? bn::min(target, _rays_alpha + fixed(0.02)) :
                                             bn::max(target, _rays_alpha - fixed(0.03));

        if(target == 0 && _rays_alpha == 0)
        {
            _rays.clear();
            bn::blending::set_transparency_alpha(1);
            return;
        }

        bn::blending::set_transparency_alpha(bn::max(fixed(0.01), _rays_alpha));

        for(int i = 0; i < _rays.size(); ++i)
        {
            _rays[i].set_tiles(bn::sprite_items::fishing_rays.tiles_item(), (_all / 16) % 2);
            _rays[i].set_position(_bx + (i % 2 ? 32 : -32), _by + (i >= 2 ? 32 : -32));
        }
    }

    void gift_scene::baby_frame(int frame, bool right)
    {
        _baby->set_tiles(bn::sprite_items::climb_baby_big.tiles_item(), frame);
        _baby_mat->set_horizontal_flip(! right);
        _baby->set_position(_bx, _by);
    }

    void gift_scene::show_line()
    {
        constexpr int x = 1, y = 13, w = 28, h = 7;     // as sb::message()
        sb::panel(x, y, w, h);

        for(int i = 0; i < 3; ++i)
        {
            _text[i].set(x * 8 + 8 + 4 - 120, (y + 1) * 8 + 8 - 80 - 2 + i * 14, LINES[_line].lines[i]);
        }
    }

    void gift_scene::step_flash()
    {
        if(_flash > 0)
        {
            --_flash;
            fixed intensity = fixed(_flash) / 16;
            bn::bg_palettes::set_fade(bn::color(31, 31, 31), intensity);
            bn::sprite_palettes::set_fade(bn::color(31, 31, 31), intensity);
        }
    }

    bool gift_scene::update(bool go, bool sky_ready)
    {
        if(_done)
        {
            return false;
        }

        ++_t;
        ++_all;
        step_flash();
        step_bits();
        fixed drift = bn::degrees_lut_sin((_all * 3) % 360) * 2;      // you float

        switch(_step)
        {
        case step::FLOAT:
        {
            // A hush. Something lifts you to the middle of the sky, and the first stars fall.
            fixed u = ease(_t, FLOAT_FRAMES - 16);
            _px = _x0 * (1 - u);
            _feet = _y0 + (FLOAT_FEET + drift - _y0) * u;
            _zoom = CLIMB_ZOOM + (1 - CLIMB_ZOOM) * u;
            _frame = sb::FRAME_CHEER;

            if(_t % 8 == 0)
            {
                int angle = (_t * 13) % 360;
                add_bit(BIT_SPARKLE + (_t / 8) % 2, _px + bn::degrees_lut_cos(angle) * 18,
                        _feet - 12 + bn::degrees_lut_sin(angle) * 18, 0, fixed(-0.3), 36);
            }

            step_wishes(_t > 50 ? 2 : 0);

            if(_t >= FLOAT_FRAMES && sky_ready)
            {
                next(step::TITLE);
                sb::play_music(bn::music_items::climb_gift_song);
            }
            break;
        }

        case step::TITLE:
            // The sky fills with shooting stars, and "1000 m!" stamps down.
            step_wishes(bn::min(24, 2 + _t / 3));
            _feet = FLOAT_FEET + drift;

            if(_t == TITLE_AT)
            {
                _title_mat = bn::sprite_affine_mat_ptr::create();

                for(int i = 0; i < 2; ++i)
                {
                    bn::sprite_ptr s = make(bn::sprite_items::climb_1000, i, -2);
                    s.set_bg_priority(0);
                    s.set_affine_mat(*_title_mat);
                    _title.push_back(bn::move(s));
                }

                _flash = 16;
                sb::sfx(bn::sound_items::sfx_record);

                for(int i = 0; i < 12; ++i)
                {
                    add_bit(BIT_SPARKLE + i % 2, 0, TITLE_Y, bn::degrees_lut_cos(i * 30) * 2,
                            bn::degrees_lut_sin(i * 30) * fixed(1.2), 44);
                }
            }

            if(_t >= TITLE_AT && _t < TITLE_OUT)
            {
                // It stamps down from twice its size (both halves fit: their tiles are double-sized then).
                int u = _t - TITLE_AT;
                fixed beat = u < 10 ? fixed(2) - fixed(u) / 10 : 1 + bn::degrees_lut_sin((u * 6) % 360) / 24;
                place_title(beat);
            }
            else if(_t >= TITLE_OUT)
            {
                int u = _t - TITLE_OUT;

                if(u < 16)
                {
                    place_title(fixed(1) - fixed(u) / 18);
                }
                else if(_title_mat)
                {
                    _title.clear();
                    _title_mat.reset();
                }
            }

            if(_t == TITLE_AT + 30)
            {
                SB_SHOT("climb_1000_title");
            }

            if(_t >= TITLE_FRAMES)
            {
                next(step::ARRIVE);
                _baby_mat = bn::sprite_affine_mat_ptr::create();
                _baby = make(bn::sprite_items::climb_baby_big, BIG_FLY, 1);
                _baby->set_affine_mat(*_baby_mat);
                _baby->set_visible(false);
                sb::sfx(bn::sound_items::sfx_whoosh);
            }
            break;

        case step::ARRIVE:
        {
            // One of the stars isn't a star: the baby comes wobbling down, sweeps past you, loops and comes back.
            step_wishes(12);
            _feet = FLOAT_FEET + drift;
            fixed old_x = _bx;
            int angle = 0;

            if(_t < 70)                     // down from the top right to the left side ...
            {
                fixed u = fixed(_t) / 70;
                _bx = 84 - u * 132;
                _by = -92 + u * 84;
            }
            else if(_t < 130)               // ... a round loop there, not quite on purpose ...
            {
                int a = (_t - 70) * 6;
                _bx = fixed(-48) + bn::degrees_lut_sin(a) * 16 + fixed(_t - 70) / 4;
                _by = fixed(-24) + bn::degrees_lut_cos(a) * 16 - fixed(_t - 70) / 4;
                angle = (360 - a) % 360;
            }
            else                            // ... and over your head to your other side
            {
                fixed u = fixed(_t - 130) / (ARRIVE_FRAMES - 130);
                _bx = -33 + (MEET_X + 12 + 33) * u;
                _by = -23 + (MEET_Y + 23) * u * u - bn::degrees_lut_sin((u * 180).integer()) * 22;
            }

            fixed wobble = bn::degrees_lut_sin((_t * 13) % 360) * 3;
            _baby_mat->set_rotation_angle(angle);
            bool right = _t >= 70 && (_t >= 130 || _bx >= old_x - 4);
            _by += wobble;
            baby_frame(BIG_FLY + (_t / 5) % 2, right);
            _by -= wobble;
            _baby->set_visible(true);
            _right = _bx > _px;
            _frame = sb::FRAME_SIDE;

            if(_t % 6 == 0)
            {
                add_bit(BIT_SPARKLE + 1, _bx, _by, 0, fixed(0.4), 30);
            }

            if(_t == 78)
            {
                sb::sfx(bn::sound_items::sfx_flap);
                SB_SHOT("climb_1000_loop");
            }

            if(_t >= ARRIVE_FRAMES)
            {
                // Bonk: into you, gently.
                next(step::MEET);
                sb::sfx(bn::sound_items::sfx_bump);

                for(int i = 0; i < 5; ++i)
                {
                    add_bit(BIT_SPARKLE, _bx - 6, _by - 6, bn::degrees_lut_cos(i * 72 + 18) * fixed(1.4),
                            bn::degrees_lut_sin((i * 72 + 18) % 360) * fixed(1.4), 24);
                }
            }
            break;
        }

        case step::MEET:
        {
            // Dizzy for a moment, nose to nose with you.
            step_wishes(12);
            fixed u = ease(_t, 24);
            _px = -MEET_X * u - (_t < 10 ? fixed(_t) / 3 : fixed(0));
            _feet = FLOAT_FEET + drift;
            _right = true;
            _frame = _t < 24 ? sb::FRAME_CHEER : sb::FRAME_SIDE;
            _bx = MEET_X + 12 - 12 * ease(_t - 24, 30);
            _by = MEET_Y - drift / 2;
            _baby_mat->set_rotation_angle(_t < 40 ? (_t * 2 + 340) % 360 * (_t < 10) : 0);
            baby_frame(_t < 44 ? BIG_DIZZY : BIG_BLINK, false);

            if(_t >= MEET_FRAMES)
            {
                next(step::TALK);
                _line = 0;
                show_line();
            }
            break;
        }

        case step::TALK:
        {
            step_wishes(7);
            step_rays(sky_ready ? fixed(0.5) : fixed(0));
            _feet = FLOAT_FEET + drift;
            _by = MEET_Y - drift / 2;
            bool talking = _t < 70;
            int look = LINES[_line].frame;
            baby_frame(look == BIG_JOY ? BIG_JOY + (_t / 8) % 2 :
                       talking ? BIG_TALK + (_t / 6) % 2 : (_t % 100 < 6 ? int(BIG_BLINK) : int(BIG_FLY)), false);

            if(_t < 20)
            {
                _arrow.clear();
            }
            else if(_t % 16 == 0)
            {
                if((_t / 16) % 2)
                {
                    _arrow.set(27 * 8 + 0 - 120, 18 * 8 + 8 - 80 - 4, "_", sb::text_color::RED);
                }
                else
                {
                    _arrow.clear();
                }
            }

            if(_t == 30)
            {
                SB_SHOT("climb_1000_talk");
            }

            // (Not in the first frames, so a press meant for the climb never skips a box.)
            if(go && _t > 16)
            {
                sb::sfx(bn::sound_items::sfx_select);

                if(++_line < LINE_COUNT)
                {
                    _t = 0;
                    show_line();
                }
                else
                {
                    for(sb::label& l : _text)
                    {
                        l.clear();
                    }

                    _arrow.clear();
                    sb::panel_clear();
                    next(step::JOY);
                    sb::play_jingle(bn::music_items::jingle_record);
                    _joined1.set(0, -66, "Crumb", sb::text_color::YELLOW, sb::align::CENTER);
                    _joined2.set(0, -51, "joined you!", sb::text_color::YELLOW, sb::align::CENTER);
                }
            }
            break;
        }

        case step::JOY:
        {
            // Hearts, and laps of joy round you (a wide, flat ring: behind you on the far side).
            step_wishes(_t < 120 ? 18 : 4);
            step_rays(_t < 150 ? fixed(0.4) : fixed(0));
            _px = -MEET_X * (1 - ease(_t, 30));
            _feet = FLOAT_FEET + drift;
            _frame = _t < 170 ? sb::FRAME_CHEER : sb::FRAME_DOWN;
            int lap = bn::min(_t, 180) * 4 % 360;
            fixed r = fixed(MEET_X) + 11 * ease(_t, 30);
            _bx = bn::degrees_lut_cos(lap) * r;
            _by = MEET_Y + bn::degrees_lut_sin(lap) * 9 - 3 * ease(_t, 30) + drift;
            _baby->set_z_order(lap < 180 ? -1 : 1);
            baby_frame(BIG_JOY + (_t / 6) % 2, lap > 180 || _t > 180);

            if(_t % 9 == 1 && _t < 160)
            {
                add_bit(BIT_HEART + (_t / 9) % 2, sb::rand_range(-34, 34), sb::rand_range(-22, 10),
                        fixed(sb::rand_range(-10, 10)) / 40, fixed(-0.6), 64);
            }

            if(_t == 70)
            {
                SB_SHOT("climb_1000_joined");
            }

            if(_t >= JOY_FRAMES)
            {
                _joined1.clear();
                _joined2.clear();
                _x0 = _px;
                _y0 = _feet;
                next(step::DOWN);
                sb::play_music(bn::music_items::catch_song);
            }
            break;
        }

        case step::DOWN:
        {
            // Down onto a safe platform under the North Star, and the climb goes on.
            step_wishes(0);
            step_rays(0);
            fixed u = ease(_t, DOWN_FRAMES - 16);
            _px = _x0 * (1 - u);
            _feet = _y0 + (PERCH_Y - _y0) * u;
            _zoom = 1 - (1 - CLIMB_ZOOM) * u;
            _frame = sb::FRAME_DOWN;
            _bx = fixed(28) - 8 * u;
            _by = _feet - 18 + 6 * u;
            _baby_mat->set_scale(1 - fixed(0.45) * u);      // (down to the size it has in the climb)
            baby_frame(BIG_FLY + (_t / 6) % 2, false);

            if(_t >= DOWN_FRAMES)
            {
                _baby.reset();
                _wishes.clear();
                _bits.clear();
                _rays.clear();
                bn::blending::set_transparency_alpha(1);
                _done = true;
                SB_EV("climb moment done");
                return false;
            }
            break;
        }

        default:
            break;
        }

        return true;
    }

    // ============================================================================================== the results
    namespace
    {
        constexpr int RESULT_X = -75, RESULT_Y = 4;         // Crumb's middle, in the result box
        constexpr int RESULT_TEXT_X = -50;
        [[maybe_unused]] constexpr int RESULT_TEXT_W = 138;
        constexpr int RESULT_LINES = 4;

        // By mood. Two lines each, at most RESULT_TEXT_W px wide.
        constexpr const char* RESULT_SAYS[3][RESULT_LINES][2] = {
            {
                { "New best! I'd clap, but", "my hands are cookies!" },
                { "You're the icing on", "the whole tower!" },
                { "So high! My buttons", "nearly popped off!" },
                { "New best! I only", "screamed twice." },
            },
            {
                { "Oh no! Have a crumb.", "It was my elbow." },
                { "A crumb? It's warm.", "I've got plenty of me." },
                { "Oops! Here, a crumb.", "Cinnamon helps." },
                { "I crumble too. Here,", "have a bit of me!" },
            },
            {
                { "Nice climb! I only lost", "three sprinkles." },
                { "That was fun! Again,", "before I go stale?" },
                { "Great jumps! You must", "be part gumdrop." },
                { "You're a good friend.", "You never nibble me." },
            },
        };
    }

    results_crumb::results_crumb(mood look, int pick) :
        _mood(look),
        _man(make(bn::sprite_items::climb_baby_big, BIG_FLY, 0))
    {
#ifdef SB_DEV
        // Every line fits (checked each time, whichever one shows).
        for(const auto& says : RESULT_SAYS)
        {
            for(const auto& lines : says)
            {
                for(const char* line : lines)
                {
                    SB_CHECK(text_width(line) <= RESULT_TEXT_W, "climb crumb line too wide ", text_width(line), " ", line);
                }
            }
        }
#endif

        static int s_last[3] = { -1, -1, -1 };
        int& last = s_last[int(look)];
        pick %= RESULT_LINES;
        pick = pick == last ? (pick + 1) % RESULT_LINES : pick;
        last = pick;
        _man.set_bg_priority(0);

        if(look == mood::OFFER)
        {
            _bit = make(bn::sprite_items::climb_bits, BIT_OFFER, -1);
            _bit->set_bg_priority(0);
        }

        for(int i = 0; i < 2; ++i)
        {
            _text[i].set(RESULT_TEXT_X, -2 + i * 14, RESULT_SAYS[int(look)][pick][i]);
        }

        SB_EV("climb results crumb ", int(look), " line ", pick);
        update();
    }

    void results_crumb::update()
    {
        int frame = _t % 130 > 123 ? int(BIG_BLINK) : _t < 70 ? BIG_TALK + (_t / 6) % 2 : int(BIG_FLY);
        int hop = 0;

        if(_mood == mood::CHEER)
        {
            // Arms up, hopping: for a while, then now and then.
            if(_t < 144 || _t % 144 < 48)
            {
                int beat = _t % 24;
                frame = BIG_JOY + (_t / 8) % 2;
                hop = beat * (24 - beat) / 24;
            }
        }

        _man.set_tiles(bn::sprite_items::climb_baby_big.tiles_item(), frame);
        _man.set_position(RESULT_X, RESULT_Y - hop);

        if(_bit)
        {
            _bit->set_position(RESULT_X + 14, RESULT_Y - 4 - ((_t / 16) % 4 == 1));
        }

        ++_t;
    }
}
