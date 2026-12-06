// Show Jumping's how to play: the picture controls pages (sb_controls.h), one set per mode, acted out by a
// little horse on the scene's own track in the Miyoo's screen (horse_howto.cpp). The shared next-ornament card
// comes after them on its own.
#ifndef SB_HORSE_HOWTO_H
#define SB_HORSE_HOWTO_H

#include "bn_fixed.h"
#include "bn_optional.h"
#include "bn_span.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_ptr.h"
#include "bn_vector.h"

#include "horse_ride.h"
#include "sb_controls.h"
#include "sb_text.h"

namespace sb::horse
{
    // Which pages: the arena, or Endless cross-country.
    enum howto_set
    {
        HOWTO_COURSE, HOWTO_CROSS_COUNTRY
    };

    class howto : public sb::controls_animation
    {
    public:
        // The scene whose track the pages show (the one alive: the arena or cross-country). Set it again
        // whenever the scene changes (never while the pages are open).
        void set_scene(scene* s) { _scene = s; }

        void set_pages(howto_set set) { _set = set; }
        bn::span<const sb::controls_page> pages() const;

        void open() override;
        sb::controls_state frame(int page, int t) override;
        void close() override;

    private:
        struct prop
        {
            bn::sprite_ptr sprite;
            int x;              // world x (px along the track)
            int up;             // its middle, px above the ground (unscaled)
            bool scaled;
            bool hidden;
        };

        struct jump_plan
        {
            int at;             // takeoff: world x
            int hold;           // A held this many frames after takeoff
        };

        scene* _scene = nullptr;
        howto_set _set = HOWTO_COURSE;
        bool _open = false;

        bn::optional<bn::sprite_affine_mat_ptr> _mat;
        bn::optional<bn::sprite_ptr> _horse, _extra;   // _extra: the takeoff pin
        bn::optional<rider> _rider;
        bn::vector<prop, 6> _props;
        bn::vector<bn::sprite_ptr, 3> _shoes;
        bn::vector<jump_plan, 3> _plans;
        sb::label _note, _note2;
        int _act = -1;
        int _loop = -1;

        // The little ride (the same physics as the game, in world px).
        bn::fixed _d, _speed, _h, _vy, _anim;
        bool _air = false;
        bool _holding = false;
        bool _duck = false;     // the rider is ducking (B held)
        int _hold_t = 0;
        int _held = -1;         // frames A has been held for the planned jump (-1: not now)
        int _hold_for = 0;
        int _pose = 0;
        int _mark = 0;          // an act's own frame mark
        int _frame = 0;
        bool _done[6] = {};     // per prop: knocked / landed

        void build(int loop);
        void reset_ride(bn::fixed speed);
        void plan(int fence_x, int hold);           // a jump with the top over fence_x
        bool drive(sb::controls_state& state);      // the planned jumps: presses A; true the frame it lands
        bool ride_step(bool pressed, bool held);    // true the frame it lands
        void add_prop(const bn::sprite_item& item, int frame, int x, int up, bool scaled = true, int z = -1);
        void add_fence(int element, int x);         // two props: the fence, then its near half (in front)
        void set_fence_state(int prop, int element, int state);    // the fence at _props[prop] and its near half
        void add_ring(bool high, int x);           // two props: the far half, then the near half
        void knock_ring(int prop);                 // the ring at _props[prop] drops: lies on the ground
        void draw_all();
        void note(const char* text, sb::text_color color = sb::text_color::WHITE);
        void note2(const char* text, sb::text_color color = sb::text_color::WHITE);
        bool pause_blip(int k, int period, sb::controls_state& state);

        sb::controls_state act_jump(int t);
        sb::controls_state act_rings(int t);
        sb::controls_state act_duck(int t);
        sb::controls_state act_knocked(int t);
        sb::controls_state act_pause(int t);
        sb::controls_state act_out(int t);
    };
}

#endif
