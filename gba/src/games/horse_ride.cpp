// Winter Derby's riding core (see horse_ride.h).
#include "horse_ride.h"

#include "bn_assert.h"
#include "bn_bg_palettes.h"
#include "bn_color.h"
#include "bn_math.h"
#include "bn_sprite_builder.h"
#include "bn_sprite_shape_size.h"
#include "bn_tile.h"
#include "bn_vector.h"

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
#include "sb_devlog.h"
#include "sb_core.h"
#include "sb_progress.h"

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
        constexpr int HARNESS_FRAMES = 7;           // horse_horse: the same 7 frames again, with the harness on
        constexpr bn::fixed BELLS_VOLUME = 0.45;    // (sfx_jump plays at 0.7)
        constexpr int KNOCKED_POSE_FRAMES = 10;     // the head-down pose after hitting a pole

        // The farmhouse's chimney smoke (decision 0060), timed like the town map's chimneys (world_map.cpp): 4 puffs,
        // each rising for SMOKE_LIFE frames (0.3 px up and 0.2 px right a frame), growing every SMOKE_GROW frames and
        // gone for the last few. The chimney's top in horse_mid (make_horse.py prints it), and the layer's size.
        constexpr int CHIMNEY_X = 88;
        constexpr int CHIMNEY_Y = 41;
        constexpr int MID_W = 512;
        constexpr int MID_H = 256;
        constexpr int SMOKE_LIFE = 120;
        constexpr int SMOKE_SHOWN = 110;
        constexpr int SMOKE_GROW = 36;
        constexpr int SMOKE_FRAME = 3;              // horse_puff: the smallest smoke puff (then 4 and 5)

        // The harness's bells, softly on each takeoff (decision 0113), a little higher or lower each time so a long ride
        // doesn't sound the same over and over. Below every other sound: with no channel free they stay quiet, and
        // any other sound may take theirs.
        void jingle()
        {
            if(progress::bells_unlocked())
            {
                constexpr bn::fixed SPEEDS[4] = { 1, 1.06, 0.95, 1.03 };
                static int turn = 0;
                turn = (turn + 1) % 4;
                bn::sound_items::sfx_bells.play_with_priority_optional(-1, BELLS_VOLUME, SPEEDS[turn], 0);
            }
        }
    }

    int dressed_frame(int frame)
    {
        return frame + (progress::bells_unlocked() ? HARNESS_FRAMES : 0);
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
        // The crouch is drawn once, when the rider is made, into one 64x32 sprite (decision 0060; it used to be two
        // sprites, the legs and a turned torso, which could leave a gap where they met). The sitting frame's middle,
        // sunk CROUCH_DROP px into the saddle, is at CROUCH_FX, CROUCH_FY in it.
        constexpr int FRAME_W = 16;
        constexpr int FRAME_H = 32;
        constexpr int LEGS_ROW = 24;                // the sitting frame's rows 24-31: the legs, which stay put
        constexpr int CROUCH_W = 64;
        constexpr int CROUCH_H = 32;
        constexpr int CROUCH_FX = 24;
        constexpr int CROUCH_FY = 14;

        int frame_pixel(const bn::span<const bn::tile>& frame, int x, int y)
        {
            const bn::tile& tile = frame[(y / 8) * (FRAME_W / 8) + x / 8];
            return int(tile.data[y % 8] >> (4 * (x % 8))) & 15;
        }

        // The crouched rider, from the player's own sitting frame (so it works for everyone, hats and hair too):
        // the legs stay in the saddle, and the head and body (rows 0-23) turn CROUCH_ANGLE degrees forward about
        // the waist (the top middle of the legs' rows), over the horse's neck. Then any see-through pixel shut in by
        // the rider (where the turned body meets the legs, or inside the turned head) takes the colour beside it,
        // so no rider ever shows a hole.
        bn::sprite_tiles_ptr crouch_tiles()
        {
            bn::span<const bn::tile> frame = sb::character_sprite(sb::player_character()).tiles_item()
                                                 .graphics_tiles_ref(sb::FRAME_SIDE_SIT);
            alignas(4) unsigned char px[CROUCH_H][CROUCH_W] = {};

            // The head and body, turned about their middle (8 px above the waist), which goes 8 px out along the turn.
            bn::fixed s = bn::degrees_lut_sin(CROUCH_ANGLE);
            bn::fixed c = bn::degrees_lut_cos(CROUCH_ANGLE);
            bn::fixed tcx = CROUCH_FX + 8 * s;
            bn::fixed tcy = CROUCH_FY + 8 - 8 * c;

            for(int y = 0; y < CROUCH_H; ++y)
            {
                for(int x = 0; x < CROUCH_W; ++x)
                {
                    bn::fixed dx = bn::fixed(x) + bn::fixed(0.5) - tcx;
                    bn::fixed dy = bn::fixed(y) + bn::fixed(0.5) - tcy;
                    // (back from the screen to the frame: the turn is clockwise on screen)
                    int fx = (dx * c + dy * s).floor_integer() + FRAME_W / 2;
                    int fy = (dy * c - dx * s).floor_integer() + FRAME_H / 2;

                    if(fx >= 0 && fx < FRAME_W && fy >= 0 && fy < LEGS_ROW)
                    {
                        px[y][x] = (unsigned char) frame_pixel(frame, fx, fy);
                    }
                }
            }

            // The legs, where they were (under the turned body where they meet: the lap is in front of the body).
            for(int fy = LEGS_ROW; fy < FRAME_H; ++fy)
            {
                for(int fx = 0; fx < FRAME_W; ++fx)
                {
                    int v = frame_pixel(frame, fx, fy);
                    int x = CROUCH_FX - FRAME_W / 2 + fx;
                    int y = CROUCH_FY - FRAME_H / 2 + fy;

                    if(v && y < CROUCH_H)
                    {
                        px[y][x] = (unsigned char) v;
                    }
                }
            }

            // Holes: the see-through pixels that can't reach the sprite's edge through other see-through pixels.
            // out[][] marks the outside: the see-through edge pixels, then (sweeping down and up again until nothing
            // changes) every see-through pixel next to one.
            alignas(4) unsigned char out[CROUCH_H][CROUCH_W] = {};

            for(int y = 0; y < CROUCH_H; ++y)
            {
                for(int x = 0; x < CROUCH_W; ++x)
                {
                    bool edge = x == 0 || y == 0 || x == CROUCH_W - 1 || y == CROUCH_H - 1;
                    out[y][x] = edge && ! px[y][x];
                }
            }

            for(bool changed = true; changed; )
            {
                changed = false;

                for(int pass = 0; pass < 2; ++pass)
                {
                    for(int k = 0; k < CROUCH_W * CROUCH_H; ++k)
                    {
                        int i = pass == 0 ? k : CROUCH_W * CROUCH_H - 1 - k;
                        int x = i % CROUCH_W, y = i / CROUCH_W;

                        if(px[y][x] || out[y][x])
                        {
                            continue;
                        }

                        if((x > 0 && out[y][x - 1]) || (x < CROUCH_W - 1 && out[y][x + 1]) ||
                           (y > 0 && out[y - 1][x]) || (y < CROUCH_H - 1 && out[y + 1][x]))
                        {
                            out[y][x] = 1;
                            changed = true;
                        }
                    }
                }
            }

            int filled = 0;

            for(int pass = 0; pass < 8; ++pass)
            {
                bool left = false;

                for(int y = 1; y < CROUCH_H - 1; ++y)
                {
                    for(int x = 1; x < CROUCH_W - 1; ++x)
                    {
                        if(px[y][x] || out[y][x])
                        {
                            continue;
                        }

                        // the colour to the left, else above, right or below (a pass at a time from the hole's edge)
                        int v = px[y][x - 1] ? px[y][x - 1] : px[y - 1][x] ? px[y - 1][x] :
                                px[y][x + 1] ? px[y][x + 1] : px[y + 1][x];

                        if(v)
                        {
                            px[y][x] = (unsigned char) v;
                            ++filled;
                        }
                        else
                        {
                            left = true;
                        }
                    }
                }

                if(! left)
                {
                    break;
                }
            }

            SB_EV("horse crouch ", sb::character_name(sb::player_character()), " holes_filled ", filled);
            (void) filled;

            constexpr int TILES = (CROUCH_W / 8) * (CROUCH_H / 8);
            bn::sprite_tiles_ptr tiles = bn::sprite_tiles_ptr::allocate(TILES, bn::bpp_mode::BPP_4);
            bn::span<bn::tile> vram = *tiles.vram();

            for(int t = 0; t < TILES; ++t)
            {
                bn::tile tile;
                int tx = (t % (CROUCH_W / 8)) * 8, ty = (t / (CROUCH_W / 8)) * 8;

                for(int row = 0; row < 8; ++row)
                {
                    uint32_t bits = 0;

                    for(int col = 0; col < 8; ++col)
                    {
                        bits |= uint32_t(px[ty + row][tx + col]) << (4 * col);
                    }

                    tile.data[row] = bits;
                }

                vram[t] = tile;
            }

            return tiles;
        }
    }

    rider::rider(int bg_priority, int z_order, bn::fixed scale) :
        _crouch_tiles(crouch_tiles()),
        _body(sb::character_sprite(sb::player_character()).create_sprite(0, 0, sb::FRAME_SIDE_SIT)),
        _crouch([&] {
            bn::sprite_builder builder(bn::sprite_shape_size(CROUCH_W, CROUCH_H), _crouch_tiles,
                                       sb::character_sprite(sb::player_character()).palette_item().create_palette());
            builder.set_bg_priority(bg_priority);
            builder.set_z_order(z_order);
            builder.set_visible(false);
            return builder.release_build();
        }()),
        _scale(scale)
    {
        _body.set_bg_priority(bg_priority);
        _body.set_z_order(z_order);

        if(scale != 1)
        {
            _body.set_scale(scale);
            _crouch.set_scale(scale);
        }
    }

    void rider::place(bn::fixed x, bn::fixed y, bool crouched)
    {
        if(crouched != _crouched)
        {
            _crouched = crouched;
            _body.set_visible(! crouched && _visible);
            _crouch.set_visible(crouched && _visible);
        }

        if(! crouched)
        {
            _body.set_position(x, y);
            return;
        }

        // The sitting frame's middle sinks CROUCH_DROP px; the crouch sprite's middle is (32, 16), that is
        // (CROUCH_W / 2 - CROUCH_FX, CROUCH_H / 2 - CROUCH_FY) from it, scaled with the rest.
        bn::fixed drop = CROUCH_DROP * _scale;
        _crouch.set_position(x + (CROUCH_W / 2 - CROUCH_FX) * _scale, y + drop + (CROUCH_H / 2 - CROUCH_FY) * _scale);
    }

    void rider::set_visible(bool visible)
    {
        _visible = visible;
        _body.set_visible(visible && ! _crouched);
        _crouch.set_visible(visible && _crouched);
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
        ++_smoke_t;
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
        ++_smoke_t;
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
                jingle();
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

    void ride::draw_smoke(int mid_x)
    {
        // The chimney on screen: the layer's middle is at (mid_x, its y), and it repeats every MID_W px.
        int sx = mid_x + CHIMNEY_X - MID_W / 2;
        sx = ((sx + MID_W / 2) % MID_W + MID_W) % MID_W - MID_W / 2;
        int sy = _mid.y().integer() + CHIMNEY_Y - MID_H / 2;

        if(sx < -150 || sx > 140)
        {
            _smoke.clear();         // (off screen: no sprites)
            return;
        }

        while(! _smoke.full())
        {
            bn::sprite_ptr sprite = bn::sprite_items::horse_puff.create_sprite(0, 0, SMOKE_FRAME);
            sprite.set_bg_priority(3);        // on the hills, behind the track and everything on it
            _smoke_frame[_smoke.size()] = SMOKE_FRAME;
            _smoke.push_back(bn::move(sprite));
        }

        for(int i = 0; i < _smoke.size(); ++i)
        {
            int t = (_smoke_t + i * SMOKE_LIFE / _smoke.max_size()) % SMOKE_LIFE;
            bn::sprite_ptr& sprite = _smoke[i];
            // (its 16x16 frame's middle is 1 px above the puff's middle: the smallest puff starts on the chimney top)
            sprite.set_position(bn::fixed(sx) + bn::fixed(t) / 5, bn::fixed(sy - 2) - bn::fixed(t * 3) / 10);
            sprite.set_visible(t < SMOKE_SHOWN && ! _howto);
            int frame = SMOKE_FRAME + bn::min(t / SMOKE_GROW, 2);

            if(frame != _smoke_frame[i])
            {
                sprite.set_tiles(bn::sprite_items::horse_puff.tiles_item(), frame);
                _smoke_frame[i] = frame;
            }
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
        draw_smoke(_mid.x().integer());

        int bob = frame_bob[_horse_frame];
        int hy = GROUND_Y - 15 - _height.integer();
        _horse.set_tiles(bn::sprite_items::horse_horse.tiles_item(), dressed_frame(_horse_frame));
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
        _smoke.clear();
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
