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
    // One cross-country ride after another, over natural obstacles that never end: logs, open ditches,
    // water, banks, then post and rails and stone walls. It gets harder as you go (closer obstacles,
    // combinations). No hints and no takeoff marker, ever: you read each obstacle yourself (Adam's playtest).
    // A knockdown, a refusal, a fall or a splash is a strike: three strikes and you're out. Score = obstacles
    // jumped clear, plus a bonus for clean streaks (every 5 in a row raises the points per jump, up to 5). The
    // best score is record_slot::HORSE_ENDLESS. No ornaments.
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
            int x = 0;                                  // world x of its middle (a bank: of its face)
            int kind = 0;
            int length = 0;                             // a bank's length
            bn::vector<bn::sprite_ptr, 5> sprites;
            bn::vector<short, 5> dx;                    // each sprite's x from x
            bn::vector<short, 5> dy;                    // ... and its y
            int refusals = 0;
            bool faulted = false;                       // a strike here: no points for it
            bool knocked = false;                       // knocked down (a bank: hit its face), counted once
            bool landed_on = false;                     // came down on it (a knockdown, not a refusal)
            bool skipped = false;                       // refused twice: taken out of the way
            bool done = false;                          // behind you: the next one is up
        };

        ride _ride;
        bn::vector<obstacle, 8> _obstacles;
        bn::vector<bn::sprite_ptr, 3> _shoes;           // strikes left (top right)
        sb::label _score_label, _streak_label;
        banner _banner;

        int _cursor = 0;                // world x where the last obstacle laid out ends
        int _last_kind = -1;
        int _passed = 0;                // obstacles behind you (clear or not): the stage
        int _clear = 0;                 // obstacles jumped clear
        int _score = 0;
        int _streak = 0;
        int _best_streak = 0;
        int _strikes = 0;
        int _knockdowns = 0;
        int _refusals = 0;
        int _falls = 0;
        int _splashes = 0;
        int _ending = 0;                // > 0: out, counting down to the result box
        int _shown_score = -1;
        int _shown_streak = -1;
        int _shown_stage = 0;
        bool _hud_visible = false;
        bool _scene_hidden = false;     // the controls pages are open
#ifdef HORSE_AUTOPILOT
        int _auto_for = -1;             // the obstacle the autopilot planned for, and its plan
        int _auto_dx = 0;
        bn::fixed _auto_speed;
#endif

        int stage() const;
        void countdown();
        bool step();                    // one frame; true when the ride is over
        void spawn_ahead();
        void spawn(int kind, int gap);
        int pick_kind(bool combination) const;
        obstacle* next_obstacle();
        int next_index() const;
        void judge();
        void judge_fence(obstacle& o);
        void judge_gap(obstacle& o);
        void judge_bank(obstacle& o);
        void refusal_check(obstacle& o);
        void pass(obstacle& o);
        void strike(obstacle& o, const char* text);
        void update_hud();
        void draw();
        int takeoff_for(const obstacle& o, bn::fixed speed) const;
        bool results();
        void autopilot(bool& faster, bool& slower, bool& jump);
    };
}

#endif
