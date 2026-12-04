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
    // Which pages: the arena in either format, or Endless cross-country.
    enum howto_set
    {
        HOWTO_COURSE, HOWTO_ACCUMULATOR, HOWTO_CROSS_COUNTRY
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
        };

        scene* _scene = nullptr;
        howto_set _set = HOWTO_COURSE;
        bool _open = false;

        bn::optional<bn::sprite_affine_mat_ptr> _mat, _mat_flip;
        bn::optional<bn::sprite_ptr> _horse, _rider, _extra;   // _extra: the speed bar or the takeoff pin
        bn::vector<prop, 8> _props;
        bn::vector<bn::sprite_ptr, 6> _plates;
        bn::vector<int, 6> _plate_x;            // the world x of each board ...
        bn::vector<short, 6> _plate_dx;         // ... and its text sprite's offset from it
        bn::vector<bn::sprite_ptr, 3> _shoes;
        sb::label _note, _note2;
        int _act = -1;
        int _loop = -1;

        // The little ride (the same physics as the game, in world px).
        bn::fixed _d, _speed, _target, _h, _vy, _anim, _refuse_from;
        bool _air = false;
        bool _flip = false;
        int _refuse = 0;
        int _back = 60;         // how far back a refusal circles
        int _pose = 0;
        int _mark = 0;          // an act's own frame mark (the clock: the frame it finished)
        int _frame = 0;
        int _bank_x0 = 0, _bank_x1 = -1;
        bool _done[4] = {};     // per prop: knocked / scored / landed in

        void build(int act, int loop);
        void reset_ride(bn::fixed speed);
        bool ride_step(bool jump, int dpad);       // true the frame it lands
        void refuse(int back);
        int ground(int x) const;
        void add_prop(const bn::sprite_item& item, int frame, int x, int up, bool scaled = true);
        void add_plate(const char* text, int x);
        void draw_all();
        void note(const char* text, sb::text_color color = sb::text_color::WHITE);
        void note2(const char* text, sb::text_color color = sb::text_color::WHITE);
        bool pause_blip(int k, int period, sb::controls_state& state);

        sb::controls_state act_ride(int t);
        sb::controls_state act_jump(int t, bool cross_country);
        sb::controls_state act_double(int t);
        sb::controls_state act_faults(int t);
        sb::controls_state act_clock(int t, bool accumulator);
        sb::controls_state act_points(int t);
        sb::controls_state act_joker(int t);
        sb::controls_state act_banks(int t);
        sb::controls_state act_strikes(int t);
    };
}

#endif
