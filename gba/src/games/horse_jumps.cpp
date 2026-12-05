// Show Jumping's obstacles (see horse_jumps.h and decision 0032).
#include "horse_jumps.h"

#include "bn_math.h"

#include "bn_sprite_items_horse_fences.h"
#include "bn_sprite_items_horse_ribbon.h"
#include "bn_sprite_items_horse_rings.h"

namespace sb::horse
{
    namespace
    {
        constexpr int TAP = 3;
        constexpr int HOLD = HOLD_MAX;

        // Rings: a hoof height window at the ring's middle. A tap tops out at ~21 px, a full hold at ~35, so the low
        // ring wants a tap and the high ring a hold. The wreath's middle is drawn this high (px above the ground),
        // so a horse and rider inside the window are inside the wreath (make_horse.py: RING_R).
        constexpr int RING_LOW_MIN = 8, RING_LOW_MAX = 27, RING_LOW_CENTRE = 40;
        constexpr int RING_HIGH_MIN = 26, RING_HIGH_MAX = 42, RING_HIGH_CENTRE = 58;

        // The garland: the rider (the horse's middle + RIDER_X) must be ducking while within this of its middle.
        constexpr int RIDER_X = -2;
        constexpr int GARLAND_REACH = 8;

        constexpr obstacle_type TYPES[K_COUNT] = {
            { obstacle_group::SMALL, 6, 15, 0, TAP, "Small fence: tap A", "small" },
            { obstacle_group::SMALL, 6, 15, 0, TAP, "Small fence: tap A", "small" },
            { obstacle_group::TALL, 6, 25, 0, HOLD, "Tall fence: hold A", "tall" },
            { obstacle_group::TALL, 6, 25, 0, HOLD, "Tall fence: hold A", "tall" },
            { obstacle_group::TALL, 9, 29, 0, HOLD, "Tall fence: hold A", "wall" },      // the wall: a bit wider
            { obstacle_group::DUCK, 8, 0, 0, 0, "Garland: hold Down", "garland" },
            { obstacle_group::RING_LOW, 7, RING_LOW_MIN, RING_LOW_MAX, TAP, "Low ring: tap A", "lowring" },
            { obstacle_group::RING_HIGH, 7, RING_HIGH_MIN, RING_HIGH_MAX, HOLD, "High ring: hold A", "highring" },
        };

        constexpr int FENCE_Y = GROUND_Y - 23;      // the 32x64 fence frames: the ground under the middle on row 55
        constexpr int FALL_FRAMES = 10;             // a knocked pole shows its falling frame this long
        constexpr int Z_RING_FRONT = 0;             // the ring's near half: in front of the rider (Z_FRONT)

        bool is_ring(int kind)
        {
            return kind == K_RING_LOW || kind == K_RING_HIGH;
        }
    }

    const obstacle_type& obstacle_info(int kind)
    {
        return TYPES[bn::clamp(kind, 0, K_COUNT - 1)];
    }

    int takeoff_lead(int kind, bn::fixed pace)
    {
        const obstacle_type& t = obstacle_info(kind);
        return t.hold > 0 ? jump_path(t.hold, pace).to_apex : -1;
    }

    const char* obstacle::knock_text(int kind, miss why)
    {
        switch(obstacle_info(kind).group)
        {
        case obstacle_group::DUCK:
            return why == miss::TOO_HIGH ? "Don't jump: duck!" : "Duck! Hold Down";
        case obstacle_group::RING_LOW:
        case obstacle_group::RING_HIGH:
            return why == miss::TOO_HIGH ? "Too high! Missed the ring" : "Too low! Missed the ring";
        default:
            return "Pole down!";
        }
    }

    bool obstacle::judge(const ride& r)
    {
        if(_done)
        {
            return false;
        }

        const obstacle_type& t = info();
        miss why = miss::NONE;

        if(! knocked())
        {
            switch(t.group)
            {
            case obstacle_group::DUCK:
                // Sitting up (or jumping) while under it.
                if(bn::abs(r.centre() + RIDER_X - _x) <= GARLAND_REACH && ! r.ducking())
                {
                    why = r.airborne() ? miss::TOO_HIGH : miss::NO_DUCK;
                }
                break;

            case obstacle_group::RING_LOW:
            case obstacle_group::RING_HIGH:
                // Through the ring, or not: the hooves' height as the horse's middle passes its middle.
                if(! _ring_judged && r.centre() >= _x)
                {
                    _ring_judged = true;

                    if(r.height() < t.height)
                    {
                        why = miss::TOO_LOW;
                    }
                    else if(r.height() > t.top)
                    {
                        why = miss::TOO_HIGH;
                    }
                }
                break;

            default:
                // Hooves below the top pole while over it knock it down. On the ground the horse runs straight into
                // it: that knocks it too.
                if(_x - t.half < r.front() && _x + t.half > r.back() && r.height() < t.height - HIT_TOLERANCE)
                {
                    why = miss::TOO_LOW;
                }
                break;
            }
        }

        if(why != miss::NONE)
        {
            knock(why);
        }

        if(r.back() > right())
        {
            _done = true;
        }

        return why != miss::NONE;
    }

    void obstacle::knock(miss why)
    {
        _why = why;

        if(is_ring(_kind))
        {
            _drop = 0;
            _drop_v = 1;
        }
        else
        {
            _falling = FALL_FRAMES;
        }

        set_frame();
    }

    void obstacle::update()
    {
        if(_falling > 0)
        {
            --_falling;

            if(_falling == 0)
            {
                set_frame();
            }
        }

        if(knocked() && is_ring(_kind) && ! _fallen)
        {
            // The ribbon snapped: the wreath drops to the ground and lies there.
            _drop += _drop_v;
            _drop_v = bn::min(_drop_v + 1, 8);
            int bottom = (_kind == K_RING_LOW ? RING_LOW_CENTRE : RING_HIGH_CENTRE) - 30;

            if(_drop >= bottom)
            {
                _fallen = true;
                set_frame();
            }
        }
    }

    void obstacle::set_frame()
    {
        if(! _main)
        {
            return;
        }

        if(is_ring(_kind))
        {
            _main->set_tiles(bn::sprite_items::horse_rings.tiles_item(), _fallen ? 2 : 0);
        }
        else
        {
            int state = knocked() ? (_falling > 0 ? 1 : 2) : 0;
            _main->set_tiles(bn::sprite_items::horse_fences.tiles_item(), _kind * 3 + state);
        }
    }

    void obstacle::draw(const ride& r, bool hidden)
    {
        int sx = r.screen_x(_x);
        bool near = sx > -200 && sx < 200;

        if(! near)
        {
            _main.reset();
            _front.reset();
            _ribbon.clear();
            return;
        }

        bool ring = is_ring(_kind);
        int centre = _kind == K_RING_LOW ? RING_LOW_CENTRE : RING_HIGH_CENTRE;
        int ring_y = GROUND_Y - centre;             // the ring sprite's middle (before it drops)

        if(! _main)
        {
            if(ring)
            {
                _main = bn::sprite_items::horse_rings.create_sprite(sx, ring_y, 0);
                _front = bn::sprite_items::horse_rings.create_sprite(sx, ring_y, 1);
                _front->set_bg_priority(1);
                _front->set_z_order(Z_RING_FRONT);

                // The ribbon, from the top of the ring sprite up past the top of the screen.
                for(int y = ring_y - 32 - 16; y > -80 - 16 && ! _ribbon.full(); y -= 32)
                {
                    bn::sprite_ptr piece = bn::sprite_items::horse_ribbon.create_sprite(sx, y);
                    piece.set_bg_priority(1);
                    piece.set_z_order(Z_BACK);
                    _ribbon.push_back(bn::move(piece));
                }
            }
            else
            {
                _main = bn::sprite_items::horse_fences.create_sprite(sx, FENCE_Y, _kind * 3);
            }

            _main->set_bg_priority(1);
            _main->set_z_order(Z_BACK);
            set_frame();
        }

        bool visible = sx > -160 && sx < 160 && ! hidden;
        _main->set_x(sx);
        _main->set_visible(visible);

        if(ring)
        {
            _main->set_y(_fallen ? FENCE_Y : ring_y + _drop);
            _front->set_position(sx, ring_y + _drop);
            _front->set_visible(visible && ! _fallen);

            for(bn::sprite_ptr& piece : _ribbon)
            {
                piece.set_x(sx);
                piece.set_visible(visible);
            }
        }
    }
}
