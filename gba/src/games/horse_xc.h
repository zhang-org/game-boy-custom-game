// Show Jumping's Endless mode: a cross-country ride (horse_xc.cpp). Used by horse_run() in horse.cpp.
#ifndef SB_HORSE_XC_H
#define SB_HORSE_XC_H

#include "bn_sprite_ptr.h"
#include "bn_string.h"
#include "bn_vector.h"

#include "horse_ride.h"
#include "sb_text.h"

namespace sb::horse
{
    // One cross-country ride that never ends, with the arena's mechanic (decision 0025): small fences (logs) need
    // a tap of A, tall ones (post and rails, stone walls) a hold. A jump that's too small knocks it; too big is fine.
    // It gets harder as you go (more tall fences, closer together, sometimes two in a row), and the horse gallops a
    // little faster every stage. No hints and no takeoff marker, ever: you read each fence yourself (Adam's
    // playtest). Knock 3 and you're out. Score = fences jumped without a knock, plus a bonus for jumps in a row
    // (every 5 in a row raises the points per jump, up to 5). The best score is record_slot::HORSE_ENDLESS, shown
    // as "Cross-country" everywhere. No ornaments.
    class endless : public scene
    {
    public:
        endless();

        // A new ride: back to the start, new obstacles, HUD hidden (shown by play()).
        void reset();

        // Plays one ride: countdown, riding (Start pauses), then the result box with the best score.
        // Returns true for "Ride again" (back to the mode menu), false to go back to the map.
        bool play();

        void set_hud_visible(bool visible);

        // The controls pages (scene, horse_ride.h).
        ride& riding() override { return _ride; }
        void set_scene_visible(bool visible) override;

        // The record text for the High scores screen ("123  Ella"), empty if there's none yet.
        static bn::string<40> record_text();

    private:
        struct obstacle
        {
            int x = 0;                                  // world x of its middle
            int kind = 0;
            bn::sprite_ptr sprite;
            bool knocked = false;                       // knocked down: no points for it, counted once
            bool done = false;                          // behind you: the next one is up
        };

        ride _ride;
        bn::vector<obstacle, 8> _obstacles;
        bn::vector<bn::sprite_ptr, 3> _shoes;           // knocks left (top right)
        sb::label _score_label, _streak_label;
        banner _banner;

        int _cursor = 0;                // world x where the last obstacle laid out ends
        int _last_kind = -1;
        int _passed = 0;                // fences behind you (knocked or not): the stage
        int _clear = 0;                 // fences jumped without a knock
        int _score = 0;
        int _streak = 0;                // jumps in a row without a knock
        int _best_streak = 0;
        int _knocked = 0;
        int _ending = 0;                // > 0: out, counting down to the result box
        int _shown_score = -1;
        int _shown_streak = -1;
        int _shown_run = -1;         // the "N in a row" label's N (a knock resets it without changing the score)
        int _shown_stage = 0;
        bool _hud_visible = false;
        bool _scene_hidden = false;     // the controls pages are open
#ifdef HORSE_AUTOPILOT
        int _auto_for = -1;             // the obstacle the autopilot planned for, and its plan
        int _auto_dx = 0;
        int _auto_hold = 0;
        int _auto_held = -1;            // frames A has been held for this jump (-1: not jumping)
#endif

        int stage() const;
        void countdown();
        bool step();                    // one frame; true when the ride is over
        void spawn_ahead();
        void spawn(int kind, int gap);
        int pick_kind(bool pair) const;
        obstacle* next_obstacle();
        int next_index() const;
        void judge();
        void knock(obstacle& o);
        void pass(obstacle& o);
        void update_hud();
        void draw();
        bool results();
        void autopilot(bool& pressed, bool& held);
    };
}

#endif
