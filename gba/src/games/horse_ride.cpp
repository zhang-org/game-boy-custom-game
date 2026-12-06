// Show Jumping's riding core (see horse_ride.h).
#include "horse_ride.h"

#include "bn_assert.h"
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_math.h"
#include "bn_sprite_builder.h"
#include "bn_sprite_double_size_mode.h"
#include "bn_sprite_shape_size.h"
#include "bn_tile.h"

#include "bn_regular_bg_items_horse_far.h"
#include "bn_regular_bg_items_horse_mid.h"
#include "bn_regular_bg_items_horse_near.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_banner.h"
#include "bn_sprite_items_horse_horse.h"
#include "bn_sprite_items_horse_pins.h"
#include "bn_sprite_items_horse_puff.h"

#include "sb_audio.h"
#include "sb_characters.h"
#include "sb_controls.h"
#include "sb_core.h"

namespace sb::horse
{
    namespace
    {
        constexpr int RIDER_DX = -2;                // rider sprite centre relative to the horse sprite centre
        constexpr int RIDER_DY = -21;

        // Horse sheet frames.
        enum horse_frame
        {
            HF_GALLOP = 0, HF_JUMP = 4, HF_DUCK = 5, HF_STAND = 6
        };

        constexpr int frame_bob[] = { -1, 0, 1, 0, -1, 2, 0 };
        constexpr int KNOCKED_POSE_FRAMES = 10;     // the head-down pose after hitting a pole
    }

    // The same steps as ride::physics(), from takeoff to landing on flat ground.
    jump_shape jump_path(int hold, bn::fixed pace)
    {
        jump_shape shape;
        bn::fixed h = 0;
        bn::fixed vy = JUMP_VY;
        bn::fixed best = 0;

        for(int t = 1; t < 200; ++t)
        {
            h += vy;
            vy -= t <= hold && t <= HOLD_MAX && vy > 0 ? HOLD_GRAVITY : GRAVITY;

            if(h > best)
            {
                best = h;
                shape.to_apex = (pace * t).integer();
            }

            if(h <= 0 && vy < 0)
            {
                shape.length = (pace * t).integer();
                break;
            }
        }

        shape.height = best.integer();
        return shape;
    }

    // ------------------------------------------------------------------------------------------- banner
    void banner::show(const bn::string_view& text, sb::text_color color, int frames)
    {
        message m;
        m.text = text.substr(0, bn::min(text.size(), 40));
        m.color = color;
        m.frames = frames;

        if(_age < 0)
        {
            start(m);
        }
        else if(! _waiting.full())
        {
            _waiting.push_back(m);
        }
        else
        {
            _waiting.back() = m;            // (never happens in play: 4 messages within 40 frames)
        }
    }

    void banner::start(const message& m)
    {
        _current = m;
        _age = 0;
        _label.set(0, Y, _current.text, _current.color, sb::align::CENTER);
        _label.set_visible(_visible);

        // The plate: 16 px pieces, a little wider than the text, centred.
        int pieces = bn::max(2, (sb::text_width(_current.text) + 12 + 15) / 16);
        pieces = bn::min(pieces, _plate.max_size());
        int left = -pieces * 8 + 8;
        _plate.clear();

        for(int i = 0; i < pieces; ++i)
        {
            int frame = i == 0 ? 0 : i == pieces - 1 ? 2 : 1;
            bn::sprite_ptr piece = bn::sprite_items::horse_banner.create_sprite(left + i * 16, Y, frame);
            piece.set_bg_priority(0);
            piece.set_z_order(1);           // behind the text (BG priority 0, z 0)
            piece.set_visible(_visible);
            _plate.push_back(bn::move(piece));
        }
    }

    void banner::update()
    {
        if(_age < 0)
        {
            return;
        }

        ++_age;

        if(_age >= _current.frames || (! _waiting.empty() && _age >= MIN_FRAMES))
        {
            if(_waiting.empty())
            {
                _label.clear();
                _plate.clear();
                _age = -1;
            }
            else
            {
                message next = _waiting.front();
                _waiting.erase(_waiting.begin());
                start(next);
            }
        }
    }

    void banner::clear()
    {
        _waiting.clear();
        _label.clear();
        _plate.clear();
        _age = -1;
    }

    void banner::set_visible(bool visible)
    {
        _visible = visible;
        _label.set_visible(visible);

        for(bn::sprite_ptr& piece : _plate)
        {
            piece.set_visible(visible);
        }
    }

    // -------------------------------------------------------------------------------------------- rider
    namespace
    {
        constexpr int FRAME_TILES = 8;              // a 16x32 frame: 2 tiles across, 4 down (row-major)
        constexpr int LEGS_FIRST_TILE = 6;          // its bottom tile row: rows 24-31, the legs

        // A copy of the player's sitting frame with only tiles [first, last) kept (the others clear).
        bn::sprite_tiles_ptr frame_part(int first, int last)
        {
            bn::span<const bn::tile> frame = sb::character_sprite(sb::player_character()).tiles_item()
                                                 .graphics_tiles_ref(sb::FRAME_SIDE_SIT);
            bn::sprite_tiles_ptr part = bn::sprite_tiles_ptr::allocate(FRAME_TILES, bn::bpp_mode::BPP_4);
            bn::span<bn::tile> vram = *part.vram();

            for(int i = 0; i < FRAME_TILES; ++i)
            {
                vram[i] = i >= first && i < last ? frame[i] : bn::tile();
            }

            return part;
        }

        bn::sprite_ptr rider_sprite(const bn::sprite_tiles_ptr& tiles, int bg_priority, int z_order)
        {
            bn::sprite_builder builder(bn::sprite_shape_size(16, 32),
                                       tiles, sb::character_sprite(sb::player_character()).palette_item()
                                                  .create_palette());
            builder.set_bg_priority(bg_priority);
            builder.set_z_order(z_order);
            return builder.release_build();
        }
    }

    rider::rider(int bg_priority, int z_order, bn::fixed scale) :
        _torso_tiles(frame_part(0, LEGS_FIRST_TILE)),
        _legs_tiles(frame_part(LEGS_FIRST_TILE, FRAME_TILES)),
        _body(sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_SIDE_SIT)),
        _torso(rider_sprite(_torso_tiles, bg_priority, z_order)),
        _scale(scale)
    {
        _body.set_bg_priority(bg_priority);
        _body.set_z_order(z_order);

        if(scale != 1)
        {
            _body.set_scale(scale);
        }

        // Forward is clockwise on screen (the rider faces right); Butano turns counterclockwise.
        _torso.set_rotation_angle(360 - CROUCH_ANGLE);
        _torso.set_scale(scale);
        _torso.set_double_size_mode(bn::sprite_double_size_mode::ENABLED);   // room for the turned frame
        _torso.set_visible(false);
    }

    void rider::place(bn::fixed x, bn::fixed y, bool crouched)
    {
        if(crouched != _crouched)
        {
            _crouched = crouched;

            if(crouched)
            {
                _body.set_tiles(_legs_tiles);
            }
            else
            {
                _body.set_tiles(sb::character_sprite(sb::player_character()).tiles_item(), sb::FRAME_SIDE_SIT);
            }

            _torso.set_visible(crouched && _visible);
        }

        if(! crouched)
        {
            _body.set_position(x, y);
            return;
        }

        // The waist (the top of the legs' row, 8 px below the frame's centre) stays where it was, a little
        // lower; the head and body turn about it. The torso's centre is 8 px above the waist before the turn.
        bn::fixed drop = CROUCH_DROP * _scale;
        bn::fixed waist_y = y + 8 * _scale + drop;
        bn::fixed half = 8 * _scale;
        bn::fixed s = bn::degrees_lut_sin(CROUCH_ANGLE);
        bn::fixed c = bn::degrees_lut_cos(CROUCH_ANGLE);
        _body.set_position(x, y + drop);
        _torso.set_position(x + half * s, waist_y - half * c);
    }

    void rider::set_visible(bool visible)
    {
        _visible = visible;
        _body.set_visible(visible);
        _torso.set_visible(visible && _crouched);
    }

    // --------------------------------------------------------------------------------------------- ride
    ride::ride() :
        _far(bn::regular_bg_items::horse_far.create_bg(8, 48)),
        _mid(bn::regular_bg_items::horse_mid.create_bg(136, 48)),
        _near(bn::regular_bg_items::horse_near.create_bg(8, 48)),
        _horse(bn::sprite_items::horse_horse.create_sprite(PLAYER_X, GROUND_Y - 15, HF_STAND)),
        _rider(1, Z_FRONT),
        _marker(bn::sprite_items::horse_pins.create_sprite(0, GROUND_Y + 5, 0)),
        _snow(14, 1)
    {
        bn::bg_palettes::set_transparent_color(bn::color(13, 21, 29));
        _far->set_priority(3);
        _far->set_z_order(2);
        _mid.set_priority(3);
        _mid.set_z_order(1);
        _near.set_priority(2);

        _horse.set_bg_priority(1);
        _horse.set_z_order(Z_HORSE);
        _marker.set_bg_priority(1);
        _marker.set_z_order(Z_BACK);
        _marker.set_visible(false);
        _pace = START_PACE;
        reset();
    }

    void ride::reset()
    {
        _puffs.clear();
        _kicks.clear();
        _distance = 0;
        _speed = 0;
        _gallop = 0;
        _boost_t = 0;
        _boost = 0;
        _height = 0;
        _vy = 0;
        _anim = 0;
        _airborne = false;
        _holding = false;
        _ducking = false;
        _stopping = false;
        _just_landed = false;
        _just_took_off = false;
        _hold_t = 0;
        _buffer = 0;
        _recover = 0;
        _pose = 0;
        _t = 0;
        _ground_t = -1;
        _min_ground = -1;
        _horse_frame = HF_STAND;
        set_hud_visible(false);
        draw();
    }

    void ride::step(bool jump_pressed, bool jump_held, bool duck_held)
    {
        _just_landed = false;
        _just_took_off = false;

        if(_stopping)
        {
            _gallop = bn::max(bn::fixed(0), _gallop - bn::fixed(0.04));
        }
        else
        {
            ++_t;

            // The horse eases to its pace (from a standstill at "GO!").
            if(_gallop < _pace)
            {
                _gallop = bn::min(_pace, _gallop + bn::fixed(0.06));
            }
            else
            {
                _gallop = bn::max(_pace, _gallop - bn::fixed(0.08));
            }
        }

        update_boost();
        _speed = _gallop + _gallop * DUCK_BOOST * _boost;
        _distance += _speed;
        physics(jump_pressed, jump_held, duck_held);
        update_puffs();

        if(_pose > 0)
        {
            --_pose;
        }

        animate();
        _snow.update(-_speed / 3, 0);
    }

    void ride::update_boost()
    {
        // The duck dash (decision 0043): ramps up while ducking (last frame's duck), down otherwise, eased.
        if(_ducking && ! _stopping)
        {
            _boost_t = bn::min(bn::fixed(1), _boost_t + bn::fixed(1) / DUCK_BOOST_IN);
        }
        else
        {
            _boost_t = bn::max(bn::fixed(0), _boost_t - bn::fixed(1) / DUCK_BOOST_OUT);
        }

        _boost = _boost_t * _boost_t * (3 - 2 * _boost_t);

        // Little snow kicks behind the hooves while dashing (the world scrolls them away behind the horse).
        if(_boost >= bn::fixed(0.5) && ! _airborne && ! _howto && _t % 4 == 0)
        {
            if(_kicks.full())
            {
                _kicks.erase(_kicks.begin());
            }

            int x = centre() - 16 + (_t % 8 == 0 ? 0 : 5);
            bn::sprite_ptr sprite = bn::sprite_items::horse_puff.create_sprite(screen_x(x), GROUND_Y - 6, 0);
            sprite.set_bg_priority(1);
            sprite.set_z_order(Z_FRONT);
            _kicks.push_back({ sprite, x, 0 });
        }
    }

    void ride::idle()
    {
        _snow.update();
    }

    void ride::physics(bool jump_pressed, bool jump_held, bool duck_held)
    {
        _ducking = duck_held && ! _airborne && ! _stopping;

        if(jump_pressed)
        {
            _buffer = BUFFER_FRAMES;
        }
        else if(_buffer > 0)
        {
            --_buffer;
        }

        if(_ducking)
        {
            // An A press while ducking (B held) is dropped, so letting go of B doesn't set off a late jump.
            _buffer = 0;
        }

        if(! _airborne)
        {
            if(_recover > 0)
            {
                --_recover;
            }

            if(_ground_t >= 0)
            {
                ++_ground_t;
            }

            if(! _stopping && ! _ducking && _t > 1 && _buffer > 0 && _recover == 0)
            {
                // A buffered press that was already let go is a small jump.
                if(_ground_t >= 0)
                {
                    _min_ground = _min_ground < 0 ? _ground_t : bn::min(_min_ground, _ground_t);
                }

                _airborne = true;
                _just_took_off = true;
                _holding = jump_held;
                _hold_t = 0;
                _buffer = 0;
                _vy = JUMP_VY;
                sb::sfx(bn::sound_items::sfx_jump);
                return;
            }

            _height = 0;
            return;
        }

        if(! jump_held)
        {
            _holding = false;
        }

        ++_hold_t;
        _height += _vy;
        _vy -= _holding && _hold_t <= HOLD_MAX && _vy > 0 ? HOLD_GRAVITY : GRAVITY;

        if(_height <= 0 && _vy < 0)
        {
            _height = 0;
            _vy = 0;
            _airborne = false;
            _holding = false;
            _ducking = duck_held && ! _stopping;
            _just_landed = true;
            _recover = RECOVER_FRAMES;
            _ground_t = 0;
            sb::sfx(bn::sound_items::sfx_land);
            add_puff(centre() - 8);
            add_puff(centre() + 12);
        }
    }

    void ride::knocked()
    {
        _pose = bn::max(_pose, KNOCKED_POSE_FRAMES);
    }

    void ride::stop()
    {
        _stopping = true;
    }

    void ride::shift_world(int dx)
    {
        BN_ASSERT(dx % WORLD_SHIFT_STEP == 0, "shift_world: not a multiple of WORLD_SHIFT_STEP: ", dx);
        _distance -= dx;

        for(puff& p : _puffs)
        {
            p.x -= dx;
        }

        for(puff& p : _kicks)
        {
            p.x -= dx;
        }
    }

    void ride::add_puff(int world_x)
    {
        if(_puffs.full())
        {
            _puffs.erase(_puffs.begin());
        }

        int y = GROUND_Y - 7;
        bn::sprite_ptr sprite = bn::sprite_items::horse_puff.create_sprite(screen_x(world_x), y, 0);
        sprite.set_bg_priority(1);
        sprite.set_z_order(Z_FRONT);
        _puffs.push_back({ sprite, world_x, 0 });
    }

    void ride::update_puffs()
    {
        for(int i = 0; i < _puffs.size(); )
        {
            puff& p = _puffs[i];
            ++p.timer;

            if(p.timer >= 15)
            {
                _puffs.erase(_puffs.begin() + i);
                continue;
            }

            p.sprite.set_tiles(bn::sprite_items::horse_puff.tiles_item(), p.timer / 5);
            p.sprite.set_x(screen_x(p.x));
            ++i;
        }

        // The dash's kicks: the small puff for a moment, then the bluish fading one (it shows on the white track).
        for(int i = 0; i < _kicks.size(); )
        {
            puff& p = _kicks[i];
            ++p.timer;

            if(p.timer >= 14)
            {
                _kicks.erase(_kicks.begin() + i);
                continue;
            }

            p.sprite.set_tiles(bn::sprite_items::horse_puff.tiles_item(), p.timer < 3 ? 0 : 2);
            p.sprite.set_x(screen_x(p.x));
            ++i;
        }
    }

    void ride::animate()
    {
        if(_pose > 0)
        {
            _horse_frame = HF_DUCK;
        }
        else if(_airborne)
        {
            _horse_frame = HF_JUMP;
        }
        else if(_speed < bn::fixed(0.3))
        {
            _horse_frame = HF_STAND;
        }
        else
        {
            // Four gallop poses per stride; a clip-clop on every stride.
            _anim += _speed * bn::fixed(0.085);

            if(_anim >= 4)
            {
                _anim -= 4;

                if(! _stopping || _speed > 1)
                {
                    sb::sfx(bn::sound_items::sfx_gallop);
                }
            }

            _horse_frame = HF_GALLOP + _anim.integer();
        }
    }

    void ride::set_hud_visible(bool visible)
    {
        _hud_visible = visible;

        if(! visible)
        {
            _marker.set_visible(false);
        }
    }

    void ride::draw(int marker_takeoff)
    {
        if(_howto)
        {
            return;     // the controls pages are showing the track (howto_track())
        }

        int d = _distance.integer();
        _far->set_x(8 - (d / 8) % 256);
        _mid.set_x(136 - (d / 3) % 512);
        _near.set_x(8 - d % 256);

        int bob = frame_bob[_horse_frame];
        int hy = GROUND_Y - 15 - _height.integer();
        _horse.set_tiles(bn::sprite_items::horse_horse.tiles_item(), _horse_frame);
        _horse.set_position(PLAYER_X, hy);
        _rider.place(PLAYER_X + RIDER_DX, hy + RIDER_DY + bob, _ducking);

        bool marker = false;

        if(marker_takeoff >= 0 && ! _airborne && ! _stopping)
        {
            int sx = screen_x(marker_takeoff);

            if(sx > PLAYER_X - 4 && sx < 130)
            {
                _marker.set_position(sx, GROUND_Y + 5);
                marker = true;
            }
        }

        _marker.set_visible(marker && _hud_visible);
    }

    // ------------------------------------------------------------------------------------- controls pages
    void ride::howto_open()
    {
        _howto = true;
        _far.reset();           // the page's background takes its place
        _horse.set_visible(false);
        _rider.set_visible(false);
        _marker.set_visible(false);
        _snow.set_visible(false);

        for(puff& p : _puffs)
        {
            p.sprite.set_visible(false);
        }

        _kicks.clear();
    }

    void ride::howto_track(int scroll, int crop_x, int crop_y)
    {
        // The track is the near layer (256 px wide, it repeats); the hills behind it never show in the Miyoo's
        // small screen (the near layer is solid from the paddock fence down).
        int x = 8 + sb::CONTROLS_SCREEN_X - crop_x - ((scroll % 256) + 256) % 256;
        _near.set_position(x, 48 + sb::CONTROLS_SCREEN_Y - crop_y);
    }

    void ride::howto_close()
    {
        if(! _far)
        {
            _far = bn::regular_bg_items::horse_far.create_bg(8, 48);
            _far->set_priority(3);
            _far->set_z_order(2);
        }

        _howto = false;
        _near.set_y(48);
        _horse.set_visible(true);
        _rider.set_visible(true);
        _snow.set_visible(true);

        for(puff& p : _puffs)
        {
            p.sprite.set_visible(true);
        }

        set_hud_visible(_hud_visible);
        draw();
    }
}
