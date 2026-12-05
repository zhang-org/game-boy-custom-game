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
    // A round over a course of numbered fences (decision 0020). The horse gallops on its own; A jumps, held
    // longer for the tall and wide fences (a low fence jumped far too big lands heavy: a stumble, no faults, but
    // no time for the next fence in a double or a line). Faults: a knockdown 4, a foot in the water 4. No time
    // allowed, no refusals (the auto-run horse always goes). Fewest faults is best; no faults is a clear round.
    // Easy, Medium and Hard are three different courses (Bronze, Silver, Gold), each a little faster than the one
    // before. Only Easy has the helpers: the "what's next" line at the top and the takeoff pin on the ground.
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

        // The record (record_slot::HORSE_FIRST + level): "Clear round" / "8 faults" (and the old speed version's
        // "Clear 41.3s" / "4f 45.2s", which any new round beats).
        static bn::string<16> record_value_text(int value);

        static constexpr int MAX_FENCES = 16;

    private:
        struct fence
        {
            int x = 0;                                  // world x of its middle
            int kind = 0;
            int number = 0;                             // 1, 2, 3 ...
            int letter = -1;                            // in a combination: 0 = a, 1 = b, 2 = c (-1: on its own)
            bn::vector<bn::sprite_ptr, 3> sprites;
            bn::vector<short, 3> dx;
            bn::vector<bn::sprite_ptr, 2> plate;        // the number above it
            bn::vector<short, 2> plate_dx;
            bool knocked = false;                       // knocked down (or splashed)
            int knocked_pole = -1;                      // ... which pole came down
            int falling = 0;                            // frames left of the pole falling
            bool done = false;                          // behind you: the next one is up
        };

        ride _ride;
        bn::vector<fence, MAX_FENCES> _fences;
        bn::optional<bn::sprite_ptr> _finish, _finish_strip;
        sb::label _fence_label, _score_label, _hint_label;
        banner _banner;

        int _level = 0;
        int _finish_x = 0;
        int _fence_count = 0;           // numbered fences (a combination is one number)
        bool _finished = false;
        int _finish_frames = 0;
        int _coast = 0;
        int _next = 0;                  // index of the next fence

        // The round's tally.
        int _knockdowns = 0;
        int _splashes = 0;
        int _heavy = 0;                 // heavy landings (a low fence jumped too big: no faults)
        int _jump_for = -1;             // index of the fence the horse took off for (-1: none)

        int _shown_score = -1;
        int _shown_hint = -1;
        int _shown_fence = -1;
        bool _hud_visible = false;
        bool _scene_hidden = false;
#ifdef HORSE_AUTOPILOT
        int _auto_for = -1;
        int _auto_dx = 0;
        int _auto_hold = 0;
        int _auto_held = -1;            // frames A has been held for this jump (-1: not jumping)
#endif

        bool helpers() const;
        int faults() const;
        int count_clean() const;

        void countdown();
        bool step();                    // one frame; true when the round is over
        void add_fence(int x, int kind, int number, int letter);
        void make_sprites(fence& f);
        void free_sprites(fence& f);
        void set_piece_frames(fence& f);
        void judge();
        void judge_poles(fence& f);
        void judge_water(fence& f);
        void check_landing();
        void knock(fence& f, int pole);
        void splash(fence& f);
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
