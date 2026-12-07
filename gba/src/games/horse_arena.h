// Winter Derby's main mode: a round in the show jumping arena (horse_arena.cpp). Used by horse_run() in horse.cpp.
#ifndef SB_HORSE_ARENA_H
#define SB_HORSE_ARENA_H

#include "bn_optional.h"
#include "bn_sprite_ptr.h"
#include "sb_test_flags.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "horse_jumps.h"
#include "horse_ride.h"
#include "sb_text.h"

namespace sb::horse
{
    // A round over a course of fences (decisions 0025 and 0032). The horse gallops on its own: tap A for a small
    // fence, hold A for a tall one. A jump that's too small knocks a pole down; a jump that's too big is fine. Rings
    // must be jumped through at the right height (low: tap, high: hold), and garlands ducked under (hold B). The
    // HUD counts what's knocked ("Knocked: 2"); fewest is best. Easy, Medium and Hard (Bronze, Silver, Gold) are
    // three courses: each one faster, with more tall fences, rings and garlands. Only Easy has the helpers: the
    // "Small fence: tap A" line at the top and the takeoff pin on the ground.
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
        ride _ride;
        bn::vector<obstacle, MAX_FENCES> _fences;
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
#ifdef SBT_HORSE_BOT
        int _auto_for = -1;
        int _auto_dx = 0;
        int _auto_hold = 0;
        int _auto_held = -1;            // frames A has been held for this jump (-1: not jumping)
        int _auto_duck = 0;             // where it starts and stops ducking (a garland), from its middle
        int _auto_unduck = 0;
        int _auto_dash = 0;             // SBT_HORSE_BOT_DASH: its timing error (frames)
#endif

        bool helpers() const;

        void countdown();
        bool step();                    // one frame; true when the round is over
        void judge();
        void knock(obstacle& f);
        void pass(obstacle& f);
        void cross_finish();
        void update_hud();
        void draw();
        bool results();
        void autopilot(bool& pressed, bool& held, bool& duck);
        int takeoff_for(const obstacle& f) const;
    };
}

#endif
