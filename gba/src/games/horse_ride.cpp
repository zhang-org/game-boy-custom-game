// Show Jumping's riding core (see horse_ride.h).
#include "horse_ride.h"

#include "bn_assert.h"
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_math.h"

#include "bn_regular_bg_items_horse_far.h"
#include "bn_regular_bg_items_horse_mid.h"
#include "bn_regular_bg_items_horse_near.h"
#include "bn_sound_items.h"
#include "bn_sprite_items_horse_banner.h"
#include "bn_sprite_items_horse_horse.h"
#include "bn_sprite_items_horse_pins.h"
#include "bn_sprite_items_horse_puff.h"
#include "bn_sprite_items_horse_stamina.h"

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
            HF_GALLOP = 0, HF_JUMP = 4, HF_STUMBLE = 5, HF_STAND = 6
        };

        constexpr int frame_bob[] = { -1, 0, 1, 0, -1, 2, 0 };
        constexpr bn::fixed SLOW_FACTOR = 0.8;      // speed while stumbling
    }

    bn::fixed jump_vy(bn::fixed speed)
    {
        return JUMP_VY_FAST + (MAX_SPEED - speed) * JUMP_VY_PER_SPEED;
    }

    bn::fixed jump_length(bn::fixed speed)
    {
        return speed * jump_vy(speed) * 2 / GRAVITY;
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

    // --------------------------------------------------------------------------------------------- ride
    ride::ride() :
        _far(bn::regular_bg_items::horse_far.create_bg(8, 48)),
        _mid(bn::regular_bg_items::horse_mid.create_bg(136, 48)),
        _near(bn::regular_bg_items::horse_near.create_bg(8, 48)),
        _horse(bn::sprite_items::horse_horse.create_sprite(PLAYER_X, GROUND_Y - 15, HF_STAND)),
        _rider(sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_SIDE_SIT)),
        _speed_bar(bn::sprite_items::horse_stamina.create_sprite(SPEED_BAR_X, SPEED_BAR_Y, 0)),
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
        _rider.set_bg_priority(1);
        _rider.set_z_order(Z_FRONT);
        _speed_bar.set_bg_priority(0);
        _speed_bar.set_z_order(Z_HORSE);
        _marker.set_bg_priority(1);
        _marker.set_z_order(Z_BACK);
        _marker.set_visible(false);
        reset();
    }

    void ride::reset()
    {
        _ground.clear();
        _puffs.clear();
        _distance = 0;
        _speed = 0;
        _target_speed = START_SPEED;
        _height = 0;
        _vy = 0;
        _anim = 0;
        _refusal_from = 0;
        _airborne = false;
        _stopping = false;
        _just_landed = false;
        _just_took_off = false;
        _refusal = 0;
        _refusal_back = REFUSAL_BACK_PX;
        _slow = 0;
        _pose = 0;
        _t = 0;
        _horse_frame = HF_STAND;
        set_hud_visible(false);
        draw();
    }

    void ride::step(bool faster, bool slower, bool jump)
    {
        _just_landed = false;
        _just_took_off = false;

        if(_stopping)
        {
            _speed = bn::max(bn::fixed(0), _speed - bn::fixed(0.04));
        }
        else
        {
            ++_t;
            control_speed(faster, slower);
        }

        if(_refusal > 0)
        {
            update_refusal();
        }
        else
        {
            _distance += _slow > 0 ? _speed * SLOW_FACTOR : _speed;
        }

        physics(jump);
        update_puffs();

        if(_slow > 0)
        {
            --_slow;
        }

        if(_pose > 0)
        {
            --_pose;
        }

        animate();
        _snow.update(-_speed / 3, 0);
    }

    void ride::idle()
    {
        _snow.update();
    }

    void ride::control_speed(bool faster, bool slower)
    {
        if(_refusal > 0 || _airborne)
        {
            return;
        }

        if(faster && ! slower)
        {
            _target_speed = bn::min(MAX_SPEED, _target_speed + SPEED_UP);
        }
        else if(slower && ! faster)
        {
            _target_speed = bn::max(MIN_SPEED, _target_speed - SLOW_DOWN);
        }

        // The horse follows quickly (it starts from a standstill at "GO!").
        if(_speed < _target_speed)
        {
            _speed = bn::min(_target_speed, _speed + bn::fixed(0.06));
        }
        else
        {
            _speed = bn::max(_target_speed, _speed - bn::fixed(0.08));
        }
    }

    void ride::physics(bool jump)
    {
        int ground = ground_at(centre());

        if(! _airborne)
        {
            if(! _stopping && _refusal == 0 && _t > 1 && jump)
            {
                _airborne = true;
                _just_took_off = true;
                _vy = jump_vy(_speed);
                sb::sfx(bn::sound_items::sfx_jump);
                return;
            }

            if(_height > ground && _refusal == 0)
            {
                // Rode off the end of a bank: drop down.
                _airborne = true;
                _vy = 0;
            }
            else
            {
                _height = ground;
                return;
            }
        }

        _height += _vy;
        _vy -= GRAVITY;

        if(_height <= ground && _vy < 0)
        {
            _height = ground;
            _vy = 0;
            _airborne = false;
            _just_landed = true;
            sb::sfx(bn::sound_items::sfx_land);
            add_puff(centre() - 8);
            add_puff(centre() + 12);
        }
    }

    void ride::refuse(int back_px)
    {
        _refusal = REFUSAL_FRAMES;
        _refusal_from = _distance;
        _refusal_back = bn::max(0, back_px);
        _speed = 0;
        _pose = 24;
        sb::sfx(bn::sound_items::sfx_miss);
    }

    // Stop, then circle back to try again (shown as backing away from the obstacle).
    void ride::update_refusal()
    {
        --_refusal;
        int t = REFUSAL_FRAMES - _refusal;

        if(t > 20)
        {
            // Ease back _refusal_back px over the remaining frames.
            bn::fixed k = bn::fixed(t - 20) / (REFUSAL_FRAMES - 20);
            _distance = _refusal_from - k * (2 - k) * _refusal_back;
        }

        if(_refusal == 0)
        {
            _target_speed = bn::max(MIN_SPEED, bn::min(_target_speed, START_SPEED));
            _speed = MIN_SPEED;
        }
    }

    void ride::stumble(int slow_frames, int pose_frames)
    {
        _slow = bn::max(_slow, slow_frames);
        _pose = bn::max(_pose, pose_frames);
    }

    void ride::put_on(int ground_height)
    {
        _height = ground_height;
        _vy = 0;
        _airborne = false;
    }

    void ride::stop()
    {
        _stopping = true;
    }

    void ride::add_bank(int x0, int x1, int height)
    {
        if(_ground.full())
        {
            _ground.erase(_ground.begin());     // the oldest one, long behind the horse
        }

        _ground.push_back({ x0, x1, height });
    }

    void ride::remove_bank(int x0)
    {
        for(int i = 0; i < _ground.size(); ++i)
        {
            if(_ground[i].x0 == x0)
            {
                _ground.erase(_ground.begin() + i);
                return;
            }
        }
    }

    int ride::ground_at(int world_x) const
    {
        int result = 0;

        for(const ground_span& g : _ground)
        {
            if(world_x >= g.x0 && world_x <= g.x1)
            {
                result = bn::max(result, g.height);
            }
        }

        return result;
    }

    void ride::shift_world(int dx)
    {
        BN_ASSERT(dx % WORLD_SHIFT_STEP == 0, "shift_world: not a multiple of WORLD_SHIFT_STEP: ", dx);
        _distance -= dx;
        _refusal_from -= dx;

        for(ground_span& g : _ground)
        {
            g.x0 -= dx;
            g.x1 -= dx;
        }

        for(puff& p : _puffs)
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

        int y = GROUND_Y - 7 - ground_at(world_x);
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
    }

    void ride::animate()
    {
        if(_pose > 0)
        {
            _horse_frame = HF_STUMBLE;
        }
        else if(_airborne)
        {
            _horse_frame = HF_JUMP;
        }
        else if(_speed < bn::fixed(0.3) && _refusal == 0)
        {
            _horse_frame = HF_STAND;
        }
        else
        {
            // Four gallop poses per stride; a clip-clop on every stride.
            bn::fixed pace = _refusal > 0 ? bn::fixed(1.6) : _speed;
            _anim += pace * bn::fixed(0.085);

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
        _speed_bar.set_visible(visible);

        if(visible && _speed_label.empty())
        {
            _speed_label.set(SPEED_BAR_X + 18, SPEED_BAR_Y, "Speed", sb::text_color::WHITE);
        }

        _speed_label.set_visible(visible);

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
        bool turned = _refusal > 20 && _refusal < REFUSAL_FRAMES - 4;     // turning away
        _horse.set_tiles(bn::sprite_items::horse_horse.tiles_item(), _horse_frame);
        _horse.set_position(PLAYER_X, hy);
        _horse.set_horizontal_flip(turned);
        _rider.set_horizontal_flip(turned);
        _rider.set_position(PLAYER_X + (turned ? -RIDER_DX : RIDER_DX), hy + RIDER_DY + bob);

        bool marker = false;

        if(marker_takeoff >= 0 && ! _airborne && _refusal == 0 && ! _stopping)
        {
            int sx = screen_x(marker_takeoff);

            if(sx > PLAYER_X - 4 && sx < 130)
            {
                _marker.set_position(sx, GROUND_Y + 5 - ground_at(marker_takeoff));
                marker = true;
            }
        }

        _marker.set_visible(marker && _hud_visible);

        bn::fixed shown = _refusal > 0 ? bn::fixed(0) : _target_speed;
        int level = ((shown - MIN_SPEED) * 8 / (MAX_SPEED - MIN_SPEED)).round_integer();
        _speed_bar.set_tiles(bn::sprite_items::horse_stamina.tiles_item(), bn::clamp(level, 0, 8));
    }

    // ------------------------------------------------------------------------------------- controls pages
    void ride::howto_open()
    {
        _howto = true;
        _far.reset();           // the page's background takes its place
        _horse.set_visible(false);
        _rider.set_visible(false);
        _speed_bar.set_visible(false);
        _speed_label.set_visible(false);
        _marker.set_visible(false);
        _snow.set_visible(false);

        for(puff& p : _puffs)
        {
            p.sprite.set_visible(false);
        }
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
