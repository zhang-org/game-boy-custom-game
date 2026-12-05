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
    // The two formats of the main mode (the dev variant HORSE_FORMAT, sb_variants.h, picks one):
    //   * COURSE (A, the default): a clear round. Faults: knockdown 4, refusal or run-out 4, a foot in the water 4,
    //     1 for each second (or part of one) over the time allowed. Fewest faults, then the fastest time.
    //   * ACCUMULATOR (B): fences 1-8 are worth 1-8 points each, if you jump them clear; then the joker, a big
    //     fence worth +16 clear or -16 knocked down (ride around it for 0). 1 point off for each second over the
    //     time allowed.
    // Easy, Medium and Hard are three different courses (Bronze, Silver, Gold). Only Easy has the helpers: the
    // "what's next" line at the top and the takeoff marker on the ground.
    enum format
    {
        FORMAT_COURSE, FORMAT_ACCUMULATOR
    };

    class arena : public scene
    {
    public:
        arena();

        // A new round on this course (0 Easy, 1 Medium, 2 Hard) in this format: back to the start, HUD hidden.
        void reset(int level, int format);

        // Plays one round: countdown, riding (Start pauses), then the results card. Returns true for "Ride
        // again" (back to the mode menu), false to go back to the map (also after quitting from the pause menu).
        bool play();

        void set_hud_visible(bool visible);

        // The controls pages (scene, horse_ride.h).
        ride& riding() override { return _ride; }
        void set_scene_visible(bool visible) override;

        // The course format's record (record_slot::HORSE_FIRST + level): "Clear 41.3s" / "4f 45.2s".
        static bn::string<16> record_value_text(int value);

        // The Accumulator format's record (record_slot::HORSE_ACCUM_FIRST + level): "40 pts".
        static bn::string<16> accumulator_value_text(int value);

        static constexpr int MAX_FENCES = 16;

    private:
        struct fence
        {
            int x = 0;                                  // world x of its middle
            int kind = 0;
            int number = 0;                             // 1, 2, 3 ... (the joker: 0)
            int letter = -1;                            // in a combination: 0 = a, 1 = b, 2 = c (-1: on its own)
            int combination_start = 0;                  // index of its combination's first element (or itself)
            bn::vector<bn::sprite_ptr, 3> sprites;
            bn::vector<short, 3> dx;
            bn::vector<bn::sprite_ptr, 2> plate;        // the number above it
            bn::vector<short, 2> plate_dx;
            int refusals = 0;                           // at this fence (a combination: on its first element)
            bool knocked = false;                       // knocked down (or splashed) on this attempt
            int knocked_pole = -1;                      // ... which pole came down
            bool faulted_ever = false;                  // any fault here, ever (for "clean jumps")
            bool landed_on = false;                     // came down on it: a knockdown, not a refusal
            bool around = false;                        // the joker, ridden around
            bool skipped = false;                       // refused twice: taken out of the way
            bool done = false;                          // behind you: the next one is up
        };

        ride _ride;
        bn::vector<fence, MAX_FENCES> _fences;
        bn::optional<bn::sprite_ptr> _finish, _finish_strip;
        sb::label _time_label, _score_label, _hint_label;
        banner _banner;

        int _level = 0;
        int _format = FORMAT_COURSE;
        int _finish_x = 0;
        int _time_allowed = 0;          // frames
        bool _finished = false;
        int _finish_frames = 0;
        int _coast = 0;
        int _next = 0;                  // index of the next fence

        // The round's tally.
        int _knockdowns = 0;
        int _refusals = 0;              // refusals and run-outs
        int _runouts = 0;
        int _splashes = 0;
        int _time_faults = 0;           // COURSE: faults; ACCUMULATOR: points off
        int _points = 0;                // ACCUMULATOR: points from fences 1-8
        int _fences_clear = 0;          // ACCUMULATOR: fences 1-8 jumped clear
        int _joker = 0;                 // ACCUMULATOR: +16, -16 or 0
        int _joker_state = 0;           // 0 not reached, 1 clear, 2 knocked down, 3 ridden around

        int _shown_tenths = -1;
        int _shown_score = -1;
        int _shown_hint = -1;
        bool _hud_visible = false;
        bool _scene_hidden = false;
#ifdef HORSE_AUTOPILOT
        int _auto_for = -1;
        int _auto_dx = 0;
        bn::fixed _auto_speed;
#endif

        bool helpers() const;
        int faults() const;             // COURSE: total faults
        int score() const;              // ACCUMULATOR: total points (never below 0)
        int result_value() const;       // what the round reports to the ornaments: faults or points
        int count_clean() const;

        void countdown();
        bool step();                    // one frame; true when the round is over
        void add_fence(int x, int kind, int number, int letter, int combination_start);
        void make_sprites(fence& f);
        void free_sprites(fence& f);
        void judge();
        void judge_poles(fence& f);
        void judge_water(fence& f);
        void refusal_check(fence& f);
        void knock(fence& f, int pole);
        void pass(fence& f);
        void retake_combination(int start);
        void cross_finish();
        void update_hud();
        void draw();
        bool results();
        void autopilot(bool& faster, bool& slower, bool& jump);
        int takeoff_for(const fence& f, bn::fixed speed) const;
    };
}

#endif
