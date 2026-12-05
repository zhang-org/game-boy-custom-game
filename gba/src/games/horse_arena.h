// Show Jumping's main mode: a round in the show jumping arena (horse_arena.cpp). Used by horse_run() in horse.cpp.
#ifndef SB_HORSE_ARENA_H
#define SB_HORSE_ARENA_H

#include "bn_optional.h"
#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "horse_ride.h"
#include "sb_text.h"

namespace sb::horse
{
    // A round over a course of fences (decision 0025). The horse gallops on its own: tap A for a small fence,
    // hold A for a tall one. A jump that's too small knocks a pole down; a jump that's too big is fine. The HUD
    // counts the poles knocked ("Knocked: 2"); fewest is best. Easy, Medium and Hard (Bronze, Silver, Gold) are
    // three courses: each one faster, with more tall fences. Only Easy has the helpers: the "Small fence: tap A"
    // line at the top and the takeoff pin on the ground.
    class arena : public scene
    {
    public:
        arena();

        // A new round on this course (0 Easy, 1 Medium, 2 Hard): back to the start, HUD hidden.
        void reset(int level);

        // Plays one round: countdown, riding (Start pauses), then the results card. Returns true for "Ride
        // again" (back to the mode menu), false to go back to the map (also after quitting from the pause menu).
        bool play();

        void set_hud_visible(bool visible);

        // The controls pages (scene, horse_ride.h).
        ride& riding() override { return _ride; }
        void set_scene_visible(bool visible) override;

        // The record (record_slot::HORSE_FIRST + level): "0 knocked", "3 knocked" (older records, saved in
        // faults, are shown as poles knocked too, and any new round beats them).
        static bn::string<16> record_value_text(int value);

        static constexpr int MAX_FENCES = 16;

    private:
        struct fence
        {
            int x = 0;                                  // world x of its middle
            int kind = 0;
            bn::optional<bn::sprite_ptr> sprite;        // only while it's near the screen
            bool knocked = false;                       // a pole came down
            int falling = 0;                            // frames left of the pole falling
            bool done = false;                          // behind you: the next one is up
        };

        ride _ride;
        bn::vector<fence, MAX_FENCES> _fences;
        bn::optional<bn::sprite_ptr> _finish, _finish_strip;
        sb::label _knocked_label, _hint_label;
        banner _banner;

        int _level = 0;
        int _finish_x = 0;
        bool _finished = false;
        int _finish_frames = 0;
        int _coast = 0;
        int _next = 0;                  // index of the next fence
        int _knocked = 0;               // poles knocked this round

        int _shown_knocked = -1;
        int _shown_hint = -1;
        bool _hud_visible = false;
        bool _scene_hidden = false;
#ifdef HORSE_AUTOPILOT
        int _auto_for = -1;
        int _auto_dx = 0;
        int _auto_hold = 0;
        int _auto_held = -1;            // frames A has been held for this jump (-1: not jumping)
#endif

        bool helpers() const;

        void countdown();
        bool step();                    // one frame; true when the round is over
        void set_frame(fence& f);
        void judge();
        void knock(fence& f);
        void pass(fence& f);
        void cross_finish();
        void update_hud();
        void draw();
        bool results();
        void autopilot(bool& pressed, bool& held);
        int takeoff_for(const fence& f) const;
    };
}

#endif
